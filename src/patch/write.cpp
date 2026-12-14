#include "../io/output_file.hpp"
#include "document.hpp"
#include <cmath>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <ios>
#include <sonus/automation/lane.hpp>
#include <sonus/automation/smoothing.hpp>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <sonus/patch/writer.hpp>
#include <string>
#include <system_error>
#include <utility>

namespace sonus
{
namespace
{
using namespace patch_detail;
std::string reference(const Endpoint &endpoint)
{
    return endpoint.node.value + "." + endpoint.port;
}

Json encode(const Patch &patch, const PatchLimits &limits)
{
    if (patch.version != patch_version)
        reject(PatchError::unsupported_version, "/version", "Expected patch version 0");
    if (patch.nodes.size() > limits.nodes || patch.connections.size() > limits.connections)
        reject(PatchError::limit, {}, "Too many patch entries");
    Json root = {{"version", patch.version},
                 {"seed", std::to_string(patch.seed)},
                 {"sample_rate", patch.sample_rate},
                 {"channels", patch.channels},
                 {"output", reference(patch.output)}};
    encode_modulation(patch, root);
    if (patch.events.size() > limits.events)
        reject(PatchError::event_limit, "/events", "Too many events");
    for (const auto &event : patch.events)
    {
        if (!std::isfinite(event.value))
            reject(PatchError::invalid_number, "/events/" + std::to_string(root["events"].size()) + "/value",
                   "Expected a finite number");
        root["events"].push_back({{"frame", std::to_string(event.frame)},
                                  {"node", event.node.value},
                                  {"parameter", event.parameter},
                                  {"value", event.value}});
        if (event.smoothing != Transition{})
        {
            if (event.smoothing.mode != Smoothing::linear && event.smoothing.mode != Smoothing::exponential)
                reject(PatchError::invalid_field, "/events", "Invalid smoothing");
            root["events"].back()["smoothing"] = {
                {"mode", event.smoothing.mode == Smoothing::linear ? "linear" : "exponential"},
                {"frames", event.smoothing.frames}};
        }
    }
    if (patch.automation.size() > 1024)
        reject(PatchError::limit, "/automation", "Too many lanes");
    std::size_t remaining = 65536;
    for (const auto &lane : patch.automation)
    {
        if (lane.points.size() > remaining)
            reject(PatchError::limit, "/automation", "Too many points");
        remaining -= lane.points.size();
        auto points = Json::array();
        for (auto point : lane.points)
        {
            if (!std::isfinite(point.value) ||
                (point.curve != Curve::step && point.curve != Curve::linear && point.curve != Curve::exponential))
                reject(PatchError::invalid_parameter, "/automation", "Invalid point");
            points.push_back({{"frame", std::to_string(point.frame)},
                              {"value", point.value},
                              {"curve", point.curve == Curve::step     ? "step"
                                        : point.curve == Curve::linear ? "linear"
                                                                       : "exponential"}});
        }
        root["automation"].push_back(
            {{"id", lane.id}, {"node", lane.node}, {"parameter", lane.parameter}, {"points", std::move(points)}});
    }
    auto &nodes = root["nodes"] = Json::array();
    for (const auto &node : patch.nodes)
    {
        Json object = {{"id", node.id.value}, {"type", node.type}, {"version", node.version}};
        if (node.label)
            object["label"] = *node.label;
        if (!node.parameters.empty())
        {
            for (const auto &[key, value] : node.parameters)
            {
                if (!std::isfinite(value))
                    reject(PatchError::invalid_number,
                           child("/nodes/" + std::to_string(nodes.size()) + "/parameters", key),
                           "Expected a finite number");
            }
            object["parameters"] = node.parameters;
        }
        nodes.push_back(std::move(object));
    }
    auto &connections = root["connections"] = Json::array();
    for (const auto &connection : patch.connections)
        connections.push_back({{"from", reference(connection.from)}, {"to", reference(connection.to)}});
    if (patch.metadata_json)
        root["metadata"] = parse(*patch.metadata_json, limits);
    if (patch.extensions_json)
        root["extensions"] = parse(*patch.extensions_json, limits);
    return root;
}
} // namespace

PatchResult<std::string> write_patch(const Patch &patch, const Registry &registry, PatchLimits limits)
try
{
    auto encoded = encode(patch, limits).dump();
    encoded += '\n';
    // The final aggregate can exceed limits even when every extension fits alone.
    if (auto result = read_patch(encoded, registry, limits); !result)
        return std::unexpected(result.error());
    else if (result->controls != patch.controls || result->routes != patch.routes)
        return std::unexpected(
            PatchDiagnostic{PatchError::invalid_field, {}, "Fields do not apply to the selected source or route mode"});
    return encoded;
}
catch (const patch_detail::Rejection &error)
{
    return std::unexpected(error.issue);
}
catch (const patch_detail::Json::exception &)
{
    return std::unexpected(PatchDiagnostic{PatchError::syntax, {}, "Cannot serialize invalid UTF-8"});
}

PatchResult<void> save_patch(const std::filesystem::path &file, const Patch &patch, const Registry &registry,
                             PatchLimits limits)
try
{
    auto encoded = write_patch(patch, registry, limits);
    if (!encoded)
        return std::unexpected(encoded.error());
    io::OutputFile output(file);
    if (!output.stream())
        return std::unexpected(PatchDiagnostic{PatchError::io, {}, "Cannot create temporary patch"});
    output.stream().write(encoded->data(), static_cast<std::streamsize>(encoded->size()));
    if (!output.close())
        return std::unexpected(PatchDiagnostic{PatchError::io, {}, "Failed to write or close patch"});
    if (output.replace())
        return std::unexpected(PatchDiagnostic{PatchError::io, {}, "Cannot replace destination"});
    return {};
}
catch (const std::system_error &)
{
    return std::unexpected(PatchDiagnostic{PatchError::io, {}, "Cannot prepare patch file"});
}
} // namespace sonus
