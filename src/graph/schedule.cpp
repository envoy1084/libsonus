#include "../automation/program.hpp"
#include "render_plan.hpp"
#include "resolve.hpp"
#include <algorithm>
#include <cstddef>
#include <set>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <utility>
#include <vector>

namespace sonus::graph_detail
{
namespace
{
// Remaining nodes include downstream consumers. Following just one unresolved
// predecessor per node isolates a cycle without recursing down long chains.
void cycle(Graph &graph, const std::vector<std::size_t> &degree)
{
    const auto count = graph.nodes.size();
    std::vector<std::size_t> seen(count, count);
    std::vector<std::size_t> routes;
    auto current =
        static_cast<std::size_t>(std::ranges::find_if(degree, [](auto n) { return n > 0; }) - degree.begin());
    while (seen[current] == count)
    {
        seen[current] = routes.size();
        const auto &links = graph.nodes[current].inputs;
        const auto &link = *std::ranges::find_if(links, [&](const Link &edge) { return degree[edge.producer] > 0; });
        routes.push_back(link.route);
        current = link.producer;
    }
    GraphDiagnostic issue{
        {PatchError::graph_cycle, "/connections/" + std::to_string(routes.back()), "Circular dependency"},
        "Break the cycle before rendering."};
    for (auto i = routes.size(); i > seen[current]; --i)
    {
        const auto &route = graph.patch.connections[routes[i - 1]];
        issue.cycle.push_back(route.from.node.value + "." + route.from.port + " -> " + route.to.node.value + "." +
                              route.to.port);
    }
    graph.report_issue(std::move(issue));
}
bool supported(const NodeDescriptor &type)
{
    const auto &execution = type.execution;
    std::size_t inputs = 0, outputs = 0;
    for (const auto &port : type.ports)
    {
        if (port.kind != PortKind::audio)
            return false;
        if (port.direction == Direction::input)
            ++inputs;
        else
            ++outputs;
    }
    return execution.create && outputs == 1 && inputs == static_cast<std::size_t>(execution.processor.has_input);
}
} // namespace
void schedule(Graph &graph, RenderPlan &plan)
{
    const auto count = graph.nodes.size();
    std::vector<std::vector<std::size_t>> successors(count);
    std::vector<std::size_t> degree(count);
    // Node indices follow the sorted registry-independent instance IDs.
    std::set<std::size_t> ready;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto &node = graph.nodes[i];
        degree[i] = node.inputs.size();
        if (!degree[i])
            ready.insert(i);
        for (const auto &link : node.inputs)
            successors[link.producer].push_back(i);
    }
    std::vector<std::size_t> slots(count);
    std::size_t visited = 0;
    plan.operations.reserve(graph.report.operations);
    while (!ready.empty())
    {
        const auto next = *ready.begin();
        ready.erase(ready.begin());
        ++visited;
        for (auto consumer : successors[next])
            if (--degree[consumer] == 0)
                ready.insert(consumer);
        auto &node = graph.nodes[next];
        if (!node.active)
            continue;
        if (!supported(*node.type))
        {
            graph.error(PatchError::unsupported_layout, "/nodes/" + std::to_string(node.source),
                        "Missing factory or unsupported port layout",
                        "Use an audio processor with one output and at most one input port.");
            return;
        }
        slots[next] = plan.operations.size();
        const auto &source = graph.patch.nodes[node.source];
        auto &op = plan.operations.emplace_back(
            Operation{source.id.value, source.type, source.version, node.type->execution, std::move(node.settings)});
        for (const auto &link : node.inputs)
            op.inputs.push_back({slots[link.producer], link.source_port, link.target_port});
    }
    if (visited != count)
    {
        cycle(graph, degree);
        return;
    }
    plan.format = {graph.patch.sample_rate, graph.patch.channels, graph.options.block_size};
    plan.seed = graph.patch.seed;
    plan.output_slot = slots[graph.output];
    plan.output_port = graph.output_port;
    schedule_events(graph, plan, slots);
    if (graph.report.valid())
        compile_controls(graph, plan, slots);
}
} // namespace sonus::graph_detail
