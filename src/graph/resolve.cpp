#include "resolve.hpp"
#include "../catalog/identifier.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/status.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <string_view>
#include <utility>

namespace sonus::graph_detail
{
namespace
{
using Index = std::map<std::string_view, std::size_t>;
struct Port
{
    std::size_t node;
    std::size_t index;
    const PortDescriptor *descriptor;
};
std::optional<Port> lookup(Graph &graph, const Index &ids, const Endpoint &endpoint, Direction direction,
                           const std::string &path)
{
    const auto found = ids.find(endpoint.node.value);
    if (found != ids.end())
    {
        const auto &ports = graph.nodes[found->second].type->ports;
        const auto it = std::ranges::find(ports, endpoint.port, &PortDescriptor::id);
        if (it != ports.end() && it->direction == direction)
        {
            if (it->kind == PortKind::audio &&
                (graph.patch.channels < it->min_channels || graph.patch.channels > it->max_channels))
            {
                graph.report_issue({{PatchError::incompatible_channels, path, "Incompatible channel count"},
                                    "Use a compatible channel layout.",
                                    Severity::error,
                                    endpoint.node.value + "." + it->id});
                return {};
            }
            return Port{found->second, static_cast<std::size_t>(it - ports.begin()), &*it};
        }
    }
    graph.error(PatchError::invalid_endpoint, path, "Unknown port or incorrect direction",
                direction == Direction::input ? "Choose an input port." : "Choose an output port.");
    return {};
}

void route(Graph &graph, const Index &ids)
{
    std::map<std::pair<std::size_t, std::size_t>, std::size_t> drivers;
    std::map<std::array<std::size_t, 4>, std::size_t> connections;
    for (std::size_t i = 0; i < graph.patch.connections.size(); ++i)
    {
        const auto &edge = graph.patch.connections[i];
        const auto path = "/connections/" + std::to_string(i);
        auto from = lookup(graph, ids, edge.from, Direction::output, path + "/from");
        auto to = lookup(graph, ids, edge.to, Direction::input, path + "/to");
        if (!from || !to)
            continue;
        if (from->descriptor->kind != to->descriptor->kind)
        {
            graph.error(PatchError::incompatible_kind, path + "/to", "Incompatible port kinds",
                        "Use an explicit conversion.");
            continue;
        }
        const auto [first, inserted] = drivers.emplace(std::pair{to->node, to->index}, i);
        const auto original = connections.emplace(std::array{from->node, from->index, to->node, to->index}, i);
        const bool duplicate = !original.second;
        if (duplicate || (!inserted && to->descriptor->fan_in == FanIn::single))
        {
            graph.report_issue(
                {{duplicate ? PatchError::duplicate_connection : PatchError::multiple_input_drivers, path + "/to",
                  duplicate ? "Duplicate connection" : "Input already connected"},
                 duplicate ? "Remove the repeated route." : "Keep one source or insert a mixer.",
                 Severity::error,
                 edge.to.node.value + "." + edge.to.port,
                 "/connections/" + std::to_string(duplicate ? original.first->second : first->second) + "/to"});
            continue;
        }
        graph.nodes[to->node].inputs.push_back({from->node, from->index, to->index, i});
    }
    for (const auto &node : graph.nodes)
    {
        const auto &ports = node.type->ports;
        for (std::size_t i = 0; i < ports.size(); ++i)
        {
            const auto &port = ports[i];
            if (port.required && port.direction == Direction::input &&
                !drivers.contains({ids.at(graph.patch.nodes[node.source].id.value), i}))
                graph.report_issue({{PatchError::missing_input, "/nodes/" + std::to_string(node.source),
                                     "Required input is disconnected"},
                                    "Connect a compatible output.",
                                    Severity::error,
                                    graph.patch.nodes[node.source].id.value + "." + port.id});
        }
    }
    auto output = lookup(graph, ids, graph.patch.output, Direction::output, "/output");
    if (!output)
        return;
    if (output->descriptor->kind != PortKind::audio)
    {
        graph.error(PatchError::incompatible_kind, "/output", "Output must be audio", "Select an audio output.");
        return;
    }
    graph.output = output->node;
    graph.output_port = output->index;
}
} // namespace

void resolve(Graph &graph, const Registry &registry)
{
    const auto &patch = graph.patch;
    Index ids;
    for (std::size_t i = 0; i < patch.nodes.size(); ++i)
    {
        const auto &id = patch.nodes[i].id.value;
        const auto path = "/nodes/" + std::to_string(i) + "/id";
        if (!detail::identifier(id))
            graph.error(PatchError::invalid_field, path, "Invalid node ID", "Use a lowercase ASCII identifier.");
        else if (!ids.emplace(id, i).second)
            graph.error(PatchError::duplicate_node, path, "Duplicate node ID", "Give each node a unique ID.");
    }
    if (!graph.report.valid())
        return;
    for (auto &[id, index] : ids)
    {
        const auto &node = patch.nodes[index];
        const auto path = "/nodes/" + std::to_string(index);
        const auto *type = registry.find(node.type);
        if (!type)
        {
            graph.error(PatchError::unknown_processor, path + "/type", "Unknown processor",
                        "Choose a registered type.");
            continue;
        }
        if (type->version != node.version)
            graph.error(PatchError::unsupported_revision, path + "/version", "Unknown revision",
                        "Use the registered revision.");
        auto &resolved = graph.nodes.emplace_back(Node{index, type});
        index = graph.nodes.size() - 1;
        for (const auto &[key, value] : node.parameters)
            if (std::ranges::find(type->parameters, key, &ParameterDescriptor::id) == type->parameters.end())
                graph.error(PatchError::unknown_parameter, path + "/parameters", "Unknown control",
                            "Use a catalog parameter ID.");
        for (const auto &parameter : type->parameters)
        {
            auto it = node.parameters.find(parameter.id);
            resolved.settings.push_back(it == node.parameters.end() ? parameter.default_value : it->second);
        }
        if (type->check_settings({patch.sample_rate, patch.channels, graph.options.block_size}, resolved.settings) !=
            Status::ok)
            graph.error(PatchError::invalid_parameter, path + "/parameters", "Invalid processor settings",
                        "Check ranges and sample rate.");
    }
    if (graph.report.valid())
        route(graph, ids);
}
} // namespace sonus::graph_detail
