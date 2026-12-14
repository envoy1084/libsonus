#include "render_plan.hpp"
#include "resolve.hpp"
#include <algorithm>
#include <bit>
#include <cstddef>
#include <limits>
#include <memory>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sonus::graph_detail
{
void Graph::report_issue(GraphDiagnostic diagnostic)
{
    if (diagnostic.severity == Severity::error)
        ++report.errors;
    else
        ++report.warnings;
    if (report.diagnostics.size() < options.limits.diagnostics)
    {
        report.diagnostics.push_back(std::move(diagnostic));
    }
    else if (diagnostic.severity == Severity::error && !report.diagnostics.empty() &&
             report.diagnostics.back().severity == Severity::warning)
    {
        report.diagnostics.back() = std::move(diagnostic);
    }
}
void Graph::error(PatchError code, std::string path, std::string message, std::string suggestion)
{
    report_issue({{code, std::move(path), std::move(message)}, std::move(suggestion)});
}
namespace
{
void activate(Graph &graph)
{
    std::vector<std::size_t> pending{graph.output};
    for (std::size_t i = 0; i < graph.nodes.size(); ++i)
        if (graph.nodes[i].type->execution.required_side_effect)
            pending.push_back(i);
    while (!pending.empty())
    {
        auto &node = graph.nodes[pending.back()];
        pending.pop_back();
        if (node.active)
            continue;
        node.active = true;
        ++graph.report.operations;
        for (const auto &input : node.inputs)
            pending.push_back(input.producer);
    }
}
void validate(Graph &graph, const Registry &registry)
{
    const auto &patch = graph.patch;
    const auto &limits = graph.options.limits;
    const RenderSpec spec{patch.sample_rate, patch.channels, graph.options.block_size};
    if (patch.version != patch_version)
        graph.error(PatchError::unsupported_version, "/version", "Unknown patch version",
                    "Use the current patch schema.");
    if (sonus::validate(spec) != Status::ok)
        graph.error(PatchError::invalid_field, "", "Invalid render format",
                    "Check sample rate, channels and block size.");
    if (patch.events.size() > limits.events)
        graph.error(PatchError::event_limit, "/events", "Too many events", "Reduce the event count.");
    if (patch.nodes.empty() || patch.nodes.size() > limits.nodes)
        graph.error(PatchError::limit, "/nodes", "Node count outside budget", "Check the node budget.");
    if (patch.connections.size() > limits.connections)
        graph.error(PatchError::limit, "/connections", "Connection budget exceeded", "Reduce the route count.");
    if (!graph.report.valid())
        return;
    resolve(graph, registry);
    if (!graph.report.valid())
        return;
    activate(graph);
    if (graph.report.operations > limits.operations)
        graph.error(PatchError::operation_limit, "/nodes", "Operation budget exceeded", "Reduce the active graph.");
    std::size_t extra = 0;
    for (const auto &node : graph.nodes)
    {
        const auto path = "/nodes/" + std::to_string(node.source);
        if (!node.active)
            continue;
        const auto &execution = node.type->execution;
        if (execution.event_capacity > limits.events - graph.report.events)
            graph.error(PatchError::event_limit, path, "Event capacity exceeded", "Reduce event capacity.");
        else
            graph.report.events += execution.event_capacity;
        if (!std::has_single_bit(execution.processor.scratch.alignment))
            graph.error(PatchError::unsupported_layout, path, "Invalid scratch alignment", "Use a power of two.");
        extra = std::max(extra, execution.processor.scratch.bytes);
    }
    const auto bytes = spec.sample_bytes(spec.max_block_size);
    if (!bytes || extra > std::numeric_limits<std::size_t>::max() - *bytes)
        graph.error(PatchError::size_overflow, "/nodes", "Memory size overflow", "Reduce the working set.");
    for (const auto &node : graph.nodes)
        if (!node.active)
            graph.report_issue({{PatchError::unreachable_node, "/nodes/" + std::to_string(node.source),
                                 "Node does not contribute to output"},
                                "Connect it or remove it.",
                                Severity::warning,
                                patch.nodes[node.source].id.value});
}
} // namespace
} // namespace sonus::graph_detail
namespace sonus
{
GraphReport validate_graph(const Patch &patch, const Registry &registry, GraphOptions options)
{
    return compile_graph(patch, registry, std::move(options)).report;
}
Compilation compile_graph(const Patch &patch, const Registry &registry, GraphOptions options)
{
    graph_detail::Graph graph{patch, std::move(options)};
    graph_detail::validate(graph, registry);
    if (!graph.report.valid())
        return {std::move(graph.report), {}};
    auto plan = std::make_shared<RenderPlan>();
    graph_detail::schedule(graph, *plan);
    if (graph.report.valid())
        graph_detail::layout(graph, *plan);
    if (!graph.report.valid())
        plan.reset();
    return {std::move(graph.report), std::move(plan)};
}
} // namespace sonus
namespace sonus
{
std::string_view diagnostic_code(PatchError error) noexcept
{
    switch (error)
    {
    case PatchError::syntax:
        return "syntax";
    case PatchError::duplicate_key:
        return "duplicate_key";
    case PatchError::limit:
        return "limit";
    case PatchError::invalid_number:
        return "invalid_number";
    case PatchError::invalid_field:
        return "invalid_field";
    case PatchError::unsupported_version:
        return "unsupported_version";
    case PatchError::duplicate_node:
        return "duplicate_node";
    case PatchError::unknown_processor:
        return "unknown_processor";
    case PatchError::unsupported_revision:
        return "unsupported_revision";
    case PatchError::unknown_parameter:
        return "unknown_parameter";
    case PatchError::invalid_parameter:
        return "invalid_parameter";
    case PatchError::invalid_endpoint:
        return "invalid_endpoint";
    case PatchError::missing_input:
        return "missing_input";
    case PatchError::multiple_input_drivers:
        return "multiple_input_drivers";
    case PatchError::duplicate_connection:
        return "duplicate_connection";
    case PatchError::unreachable_node:
        return "unreachable_node";
    case PatchError::incompatible_channels:
        return "incompatible_channels";
    case PatchError::incompatible_kind:
        return "incompatible_kind";
    case PatchError::graph_cycle:
        return "graph_cycle";
    case PatchError::unsupported_layout:
        return "unsupported_layout";
    case PatchError::operation_limit:
        return "operation_limit";
    case PatchError::event_limit:
        return "event_limit";
    case PatchError::scratch_limit:
        return "scratch_limit";
    case PatchError::size_overflow:
        return "size_overflow";
    case PatchError::unknown_event_target:
        return "unknown_event_target";
    case PatchError::unsupported_update:
        return "unsupported_update";
    case PatchError::event_density:
        return "event_density";
    case PatchError::event_frame:
        return "event_frame";
    case PatchError::io:
        return "io";
    }
    return "unknown";
}
} // namespace sonus
