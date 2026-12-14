#include "../catalog/identifier.hpp"
#include "document.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <optional>
#include <sonus/automation/lane.hpp>
#include <sonus/automation/smoothing.hpp>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace sonus::patch_detail
{
namespace
{
using Index = std::map<std::string, const NodeDescriptor *, std::less<>>;

void fields(const Json &object, std::string_view path, std::initializer_list<std::string_view> allowed)
{
    if (!object.is_object())
        reject(PatchError::invalid_field, std::string(path), "Expected an object");
    for (const auto &entry : object.items())
        if (std::ranges::find(allowed, entry.key()) == allowed.end())
            reject(PatchError::invalid_field, child(std::string(path), entry.key()), "Unknown field");
}

const Json &required(const Json &object, std::string_view name, std::string_view path = {})
{
    auto it = object.find(name);
    if (it == object.end())
        reject(PatchError::invalid_field, child(std::string(path), name), "Missing required field");
    return *it;
}

const std::string &text(const Json &value, std::string_view path)
{
    if (!value.is_string())
        reject(PatchError::invalid_field, std::string(path), "Expected a string");
    return value.get_ref<const std::string &>();
}

std::uint32_t integer(const Json &value, const std::string &path)
{
    if (value.is_number())
    {
        const auto n = value.get<double>();
        if (n >= 0 && n <= std::numeric_limits<std::uint32_t>::max() && std::trunc(n) == n)
            return static_cast<std::uint32_t>(n);
    }
    reject(PatchError::invalid_number, path, "Expected an unsigned 32-bit integer");
}

std::uint64_t decimal(const Json &value, const std::string &path)
{
    const auto &digits = text(value, path);
    std::uint64_t result{};
    const auto *end = digits.data() + digits.size();
    auto parsed = std::from_chars(digits.data(), end, result);
    if (parsed.ec != std::errc{} || parsed.ptr != end || (digits.size() > 1 && digits.front() == '0'))
        reject(PatchError::invalid_number, path, "Expected canonical unsigned 64-bit decimal text");
    return result;
}

FrameIndex frame_number(const Json &object, const std::string &path)
{
    const auto &frame = required(object, "frame", path);
    const auto index = frame.is_string() ? decimal(frame, path + "/frame")
                                         : (frame.is_number_unsigned() && frame.get<FrameIndex>() <= 9007199254740991ULL
                                                ? frame.get<FrameIndex>()
                                                : UINT64_MAX);
    if (index == UINT64_MAX)
        reject(PatchError::event_frame, path + "/frame", "Expected a frame with a representable end");
    return index;
}
void automation(Patch &patch, const Json &lanes)
{
    if (!lanes.is_array())
        reject(PatchError::invalid_field, "/automation", "Expected version 0 lanes");
    if (lanes.size() > 1024)
        reject(PatchError::limit, "/automation", "Too many lanes");
    std::size_t remaining = 65536;
    for (const auto &lane : lanes)
    {
        const auto path = "/automation/" + std::to_string(patch.automation.size());
        fields(lane, path, {"id", "node", "parameter", "points"});
        auto identifier = [&](const std::string &key) {
            const auto &value = text(required(lane, key, path), path + "/" + key);
            if (!detail::identifier(value))
                reject(PatchError::invalid_field, path + "/" + key, "Invalid identifier");
            return value;
        };
        AutomationLane record{identifier("id"), identifier("node"), identifier("parameter"), {}};
        const auto &points = required(lane, "points", path);
        if (!points.is_array() || points.empty())
            reject(PatchError::invalid_field, path + "/points", "Expected nonempty point array");
        if (points.size() > remaining)
            reject(PatchError::limit, path + "/points", "Too many points");
        remaining -= points.size();
        for (const auto &point : points)
        {
            const auto pos = path + "/points/" + std::to_string(record.points.size());
            fields(point, pos, {"frame", "value", "curve"});
            const auto &value = required(point, "value", pos);
            if (!value.is_number() || !std::isfinite(value.get<double>()))
                reject(PatchError::invalid_number, pos + "/value", "Expected finite value");
            auto curve = Curve::step;
            if (point.contains("curve"))
            {
                const auto &name = text(point.at("curve"), pos + "/curve");
                if (name == "linear")
                    curve = Curve::linear;
                else if (name == "exponential")
                    curve = Curve::exponential;
                else if (name != "step")
                    reject(PatchError::invalid_field, pos + "/curve", "Unknown curve");
            }
            record.points.push_back({frame_number(point, pos), value.get<double>(), curve});
        }
        patch.automation.push_back(std::move(record));
    }
}
void parameters(PatchNode &node, const Json &object, const NodeDescriptor &descriptor, const std::string &path,
                RenderSpec format)
{
    if (object.contains("parameters"))
    {
        const auto &params = object.at("parameters");
        if (!params.is_object())
            reject(PatchError::invalid_field, path, "Expected a parameter object");
        for (const auto &[key, value] : params.items())
        {
            auto it = std::ranges::find(descriptor.parameters, key, &ParameterDescriptor::id);
            if (it == descriptor.parameters.end())
                reject(PatchError::unknown_parameter, child(path, key), "Unknown parameter for this processor");
            if (!value.is_number() || !it->accepts(value.get<double>()))
                reject(PatchError::invalid_parameter, child(path, key), "Value outside the parameter domain");
            node.parameters.emplace(key, value.get<double>());
        }
    }
    std::vector<double> values;
    for (const auto &parameter : descriptor.parameters)
    {
        const auto it = node.parameters.find(parameter.id);
        values.push_back(it == node.parameters.end() ? parameter.default_value : it->second);
    }
    const auto status = descriptor.check_settings(format, values);
    if (status == Status::invalid_frequency)
        reject(PatchError::invalid_parameter, child(path, "frequency"), "Frequency must be below half the sample rate");
    if (status != Status::ok)
        reject(PatchError::invalid_parameter, path, "Settings incompatible with the render format");
}

PatchNode decode_node(const Json &object, const std::string &path, const Registry &registry, RenderSpec format,
                      Index &index)
{
    fields(object, path, {"id", "type", "version", "label", "parameters"});
    PatchNode node;
    node.id.value = text(required(object, "id", path), path + "/id");
    if (!detail::identifier(node.id.value))
        reject(PatchError::invalid_field, path + "/id", "Invalid node ID");
    node.type = text(required(object, "type", path), path + "/type");
    const auto *descriptor = registry.find(node.type);
    if (!descriptor)
        reject(PatchError::unknown_processor, path + "/type", "Processor is not registered");
    if (!index.emplace(node.id.value, descriptor).second)
        reject(PatchError::duplicate_node, path + "/id", "Duplicate node ID");
    node.version = integer(required(object, "version", path), path + "/version");
    if (node.version != descriptor->version)
        reject(PatchError::unsupported_revision, path + "/version",
               "Unsupported processor revision. Registered revision is " + std::to_string(descriptor->version));
    if (object.contains("label"))
        node.label = text(object.at("label"), path + "/label");
    parameters(node, object, *descriptor, path + "/parameters", format);
    return node;
}

struct Resolved
{
    Endpoint endpoint;
    PortKind kind;
};
Resolved resolve(const Json &value, const std::string &path, Direction direction, const Index &index,
                 ChannelCount channels)
{
    const auto &ref = text(value, path);
    const auto dot = ref.find('.');
    auto node = index.find(std::string_view(ref).substr(0, dot));
    if (dot == std::string::npos || node == index.end())
        reject(PatchError::invalid_endpoint, path, "Expected a known node.port");
    const auto &ports = node->second->ports;
    auto port = std::ranges::find(ports, std::string_view(ref).substr(dot + 1), &PortDescriptor::id);
    if (port == ports.end() || port->direction != direction)
        reject(PatchError::invalid_endpoint, path,
               direction == Direction::input ? "Expected an input port" : "Expected an output port");
    if (port->kind == PortKind::audio && (channels < port->min_channels || channels > port->max_channels))
        reject(PatchError::invalid_endpoint, path, "Port does not support this channel count");
    return {{{node->first}, port->id}, port->kind};
}

std::optional<std::string> optional_object(const Json &root, std::string_view name)
{
    auto it = root.find(name);
    if (it == root.end())
        return {};
    if (!it->is_object())
        reject(PatchError::invalid_field, child({}, name), "Expected an object");
    if (name == "extensions")
    {
        for (const auto &item : it->items())
        {
            if (!item.key().contains('.') || !detail::identifier(item.key(), true))
                reject(PatchError::invalid_field, child("/extensions", item.key()), "Expected a namespaced extension");
        }
    }
    return it->dump();
}
} // namespace

Patch decode(const Json &root, const Registry &registry)
{
    Patch patch;
    patch.version = integer(required(root, "version"), "/version");
    if (patch.version != patch_version)
        reject(PatchError::unsupported_version, "/version", "Unsupported patch version. Expected patch version 0");
    fields(root, {},
           {"version", "sample_rate", "channels", "seed", "nodes", "connections", "output", "metadata", "extensions",
            "events", "automation", "macros", "controls", "routes"});
    decode_modulation(patch, root);
    if (root.contains("automation"))
        automation(patch, root.at("automation"));
    if (auto it = root.find("events"); it != root.end())
    {
        if (!it->is_array())
            reject(PatchError::invalid_field, "/events", "Expected an event array");
        for (const auto &event : *it)
        {
            auto path = "/events/" + std::to_string(patch.events.size());
            fields(event, path, {"frame", "node", "parameter", "value", "smoothing"});
            const auto index = frame_number(event, path);
            const auto &value = required(event, "value", path);
            if (!value.is_number() || !std::isfinite(value.get<double>()))
                reject(PatchError::invalid_number, path + "/value", "Expected a finite number");
            const auto &id = text(required(event, "node", path), path + "/node");
            const auto &parameter = text(required(event, "parameter", path), path + "/parameter");
            if (!detail::identifier(id, false))
                reject(PatchError::invalid_field, path + "/node", "Invalid node ID");
            if (!detail::identifier(parameter, false))
                reject(PatchError::invalid_field, path + "/parameter", "Invalid parameter ID");
            Transition transition{};
            if (event.contains("smoothing"))
            {
                auto key = path + "/smoothing";
                const auto &smoothing = event.at("smoothing");
                fields(smoothing, key, {"mode", "frames"});
                const auto &mode = text(required(smoothing, "mode", key), key + "/mode");
                if (mode != "linear" && mode != "exponential")
                    reject(PatchError::invalid_field, key + "/mode", "Invalid smoothing mode");
                transition = {mode == "linear" ? Smoothing::linear : Smoothing::exponential,
                              integer(required(smoothing, "frames", key), key + "/frames")};
            }
            patch.events.push_back({index, {id}, parameter, value.get<double>(), transition});
        }
    }
    patch.sample_rate = integer(required(root, "sample_rate"), "/sample_rate");
    patch.channels = integer(required(root, "channels"), "/channels");
    const RenderSpec format{patch.sample_rate, patch.channels, 1};
    if (validate(format) == Status::invalid_sample_rate)
        reject(PatchError::invalid_field, "/sample_rate", "Unsupported sample rate");
    if (validate(format) != Status::ok)
        reject(PatchError::invalid_field, "/channels", "Expected mono or stereo");
    patch.seed = decimal(required(root, "seed"), "/seed");
    const auto &nodes = required(root, "nodes");
    if (!nodes.is_array() || nodes.empty())
        reject(PatchError::invalid_field, "/nodes", "Expected a nonempty node array");
    Index index;
    for (const auto &node : nodes)
        patch.nodes.push_back(
            decode_node(node, child("/nodes", std::to_string(patch.nodes.size())), registry, format, index));
    const auto &connections = required(root, "connections");
    if (!connections.is_array())
        reject(PatchError::invalid_field, "/connections", "Expected an array");
    for (const auto &route : connections)
    {
        const auto path = child("/connections", std::to_string(patch.connections.size()));
        fields(route, path, {"from", "to"});
        auto from = resolve(required(route, "from", path), path + "/from", Direction::output, index, patch.channels);
        auto to = resolve(required(route, "to", path), path + "/to", Direction::input, index, patch.channels);
        if (from.kind != to.kind)
            reject(PatchError::invalid_endpoint, path + "/to", "Incompatible port kinds");
        patch.connections.push_back({std::move(from.endpoint), std::move(to.endpoint)});
    }
    auto output = resolve(required(root, "output"), "/output", Direction::output, index, patch.channels);
    if (output.kind != PortKind::audio)
        reject(PatchError::invalid_endpoint, "/output", "Expected audio output");
    patch.output = std::move(output.endpoint);
    patch.metadata_json = optional_object(root, "metadata");
    patch.extensions_json = optional_object(root, "extensions");
    return patch;
}
} // namespace sonus::patch_detail
