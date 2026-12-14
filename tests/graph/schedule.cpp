#include "check.hpp"
#include "fixture.hpp"
#include "graph/render_plan.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <sonus/catalog/registry.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <string_view>
#include <vector>

namespace
{
using namespace fixture;
void stable_order_preserves_input_order()
{
    auto patch = diamond();
    auto original = patch;
    auto first = compile_graph(patch, catalog());
    check(first.plan && patch == original);
    std::ranges::reverse(patch.nodes);
    auto second = compile_graph(patch, catalog());
    check(second.plan && second.plan->output_slot == 3 && first.plan->output_slot == second.plan->output_slot);
    const std::array<std::string_view, 4> expected{"source", "left", "right", "mix"};
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const auto &a = first.plan->operations.at(i);
        const auto &b = second.plan->operations.at(i);
        check(a.id == expected[i] && b.id == a.id && a.inputs == b.inputs);
    }
    const auto &inputs = first.plan->operations.back().inputs;
    check(inputs.size() == 2 && inputs[0].slot == 2 && inputs[1].slot == 1);
}
void excludes_downstream_nodes_from_cycle()
{
    auto patch = diamond();
    // Visit the downstream sink first when looking for the cycle.
    patch.nodes.back().id.value = "after";
    patch.connections[2].to.node.value = "after";
    patch.connections[3].to.node.value = "after";
    patch.output.node.value = "after";
    patch.connections[0].from.node.value = "right";
    patch.connections[1].from.node.value = "left";
    auto result = compile_graph(patch, catalog());
    check(!result.plan && result.report.errors == 1);
    const auto &issue = result.report.diagnostics.back();
    check(issue.issue.code == PatchError::graph_cycle && issue.cycle.size() == 2);
    check(std::ranges::find(issue.cycle, "right.out -> left.in") != issue.cycle.end());
    check(std::ranges::find(issue.cycle, "left.out -> right.in") != issue.cycle.end());
    patch.connections[0].from.node.value = "left";
    auto self = compile_graph(patch, catalog(), {.limits = {.diagnostics = 1}});
    check(!self.plan && self.report.diagnostics.front().cycle == std::vector<std::string>{"left.out -> left.in"});
}
void schedules_full_length_chain()
{
    Patch patch;
    patch.nodes.push_back({{"a"}, "sonus.oscillator.sine", 0, {}, {}});
    for (std::size_t i = 1; i < 1024; ++i)
    {
        NodeId id{"n" + std::to_string(i)};
        patch.connections.push_back({{patch.nodes.back().id, "out"}, {id, "in"}});
        patch.nodes.push_back({id, "sonus.effect.gain", 0, {}, {}});
    }
    patch.output = {patch.nodes.back().id, "out"};
    auto result = compile_graph(patch, builtin_catalog());
    check(result.plan && result.plan->operations.size() == 1024 && result.plan->output_slot == 1023);
}
} // namespace
int main()
try
{
    stable_order_preserves_input_order();
    excludes_downstream_nodes_from_cycle();
    schedules_full_length_chain();
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
