#include "check.hpp"
#include "fixture.hpp"
#include <cstdio>
#include <exception>
#include <limits>
#include <memory>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <sonus/processing/processor.hpp>
#include <span>
#include <string_view>
namespace
{
using namespace fixture;
void rejected(const GraphReport &report, PatchError code, std::string_view path)
{
    check(!report.valid() && !report.diagnostics.empty());
    const auto &first = report.diagnostics.front();
    check(first.issue.code == code && first.issue.path == path && !first.suggestion.empty());
}
void validates_connections_before_construction()
{
    auto registry = catalog();
    auto patch = diamond();
    check(validate_graph(patch, registry).operations == 4);
    patch.nodes.back().type = "sonus.effect.gain";
    auto conflict = validate_graph(patch, registry);
    rejected(conflict, PatchError::multiple_input_drivers, "/connections/3/to");
    check(conflict.diagnostics.front().related_path == "/connections/2/to");
    patch = diamond();
    patch.connections.push_back(patch.connections.back());
    auto duplicate = validate_graph(patch, registry);
    rejected(duplicate, PatchError::duplicate_connection, "/connections/4/to");
    check(duplicate.diagnostics.front().related_path == "/connections/3/to");
    patch = diamond();
    patch.connections.clear();
    auto bounded = validate_graph(patch, registry, {.limits = {.diagnostics = 1}});
    rejected(bounded, PatchError::missing_input, "/nodes/1");
    check(bounded.errors == 3 && bounded.truncated() && bounded.diagnostics.size() == 1);
    patch.nodes[1].id.value = "source";
    rejected(validate_graph(patch, registry), PatchError::duplicate_node, "/nodes/1/id");
    auto mono = *registry.find("sonus.effect.gain");
    mono.id = "test.mono";
    mono.ports.front().max_channels = 1;
    mono.execution.create = [](std::span<const double>) -> std::unique_ptr<Processor> {
        check(false);
        return {};
    };
    check(registry.add(mono).has_value());
    patch = diamond();
    patch.nodes[1].type = mono.id;
    rejected(validate_graph(patch, registry), PatchError::incompatible_channels, "/connections/0/to");
}
void validates_programmatic_edits_before_scheduling()
{
    const auto registry = catalog();
    auto patch = diamond();
    rejected(validate_graph(patch, registry, {.block_size = 0}), PatchError::invalid_field, "");
    rejected(validate_graph(patch, registry, {.limits = {.nodes = 3}}), PatchError::limit, "/nodes");
    rejected(validate_graph(patch, registry, {.limits = {.connections = 3}}), PatchError::limit, "/connections");
    patch.version = 1;
    rejected(validate_graph(patch, registry), PatchError::unsupported_version, "/version");

    patch = diamond();
    patch.nodes.front().id.value = "bad name";
    rejected(validate_graph(patch, registry), PatchError::invalid_field, "/nodes/0/id");
    patch = diamond();
    patch.nodes.front().type = "test.missing";
    rejected(validate_graph(patch, registry), PatchError::unknown_processor, "/nodes/0/type");
    patch = diamond();
    patch.nodes.front().version = 1;
    rejected(validate_graph(patch, registry), PatchError::unsupported_revision, "/nodes/0/version");
    patch = diamond();
    patch.nodes.front().parameters["frequency"] = 24'000;
    rejected(validate_graph(patch, registry), PatchError::invalid_parameter, "/nodes/0/parameters");
    patch = diamond();
    patch.nodes.front().parameters["loudness"] = 1;
    rejected(validate_graph(patch, registry), PatchError::unknown_parameter, "/nodes/0/parameters");
    patch = diamond();
    patch.output.port = "in";
    rejected(validate_graph(patch, registry), PatchError::invalid_endpoint, "/output");
}
void rejects_unsupported_host_descriptors()
{
    auto registry = catalog();
    auto patch = diamond();
    const auto gain = *registry.find("sonus.effect.gain");
    auto reject = [&](const NodeDescriptor &node, PatchError code, std::string_view path) {
        check(registry.add(node).has_value());
        patch.nodes[1].type = node.id;
        rejected(validate_graph(patch, registry), code, path);
    };
    auto node = gain;
    node.id = "test.no_factory";
    node.execution.create = nullptr;
    reject(node, PatchError::unsupported_layout, "/nodes/1");

    node = gain;
    node.id = "test.control_input";
    auto &port = node.ports.front();
    port.kind = PortKind::control;
    port.min_channels = port.max_channels = 0;
    reject(node, PatchError::incompatible_kind, "/connections/0/to");

    node = gain;
    node.id = "test.invalid_alignment";
    node.execution.processor.scratch = {4, 3};
    reject(node, PatchError::unsupported_layout, "/nodes/1");
    node.id = "test.excess_alignment";
    node.execution.processor.scratch = {4, 8192};
    reject(node, PatchError::unsupported_layout, "/nodes");
    node.id = "test.excess_storage";
    node.execution.processor.scratch = {std::numeric_limits<std::size_t>::max(), 64};
    reject(node, PatchError::size_overflow, "/nodes");
}
void respects_budgets_and_side_effects()
{
    auto registry = catalog();
    auto patch = diamond();
    rejected(validate_graph(patch, registry, {.limits = {.operations = 3}}), PatchError::operation_limit, "/nodes");
    rejected(validate_graph(patch, registry, {.limits = {.scratch_bytes = 4095}}), PatchError::scratch_limit, "/nodes");
    auto source = *registry.find("sonus.oscillator.sine");
    source.id = "test.meter";
    source.execution.required_side_effect = true;
    source.execution.event_capacity = 7;
    check(registry.add(source).has_value());
    patch.nodes.push_back({{"meter"}, source.id, 0, {}, {}});
    auto exact = validate_graph(patch, registry, {.limits = {.events = 7}});
    check(exact.valid() && exact.operations == 5 && exact.events == 7 && !exact.warnings);
    rejected(validate_graph(patch, registry, {.limits = {.events = 6}}), PatchError::event_limit, "/nodes/4");
    patch.nodes.back().type = "sonus.oscillator.sine";
    auto unused = validate_graph(patch, registry);
    check(unused.valid() && unused.operations == 4 && unused.warnings == 1 &&
          unused.diagnostics.front().endpoint == "meter");
}
} // namespace
int main()
try
{
    validates_connections_before_construction();
    validates_programmatic_edits_before_scheduling();
    rejects_unsupported_host_descriptors();
    respects_budgets_and_side_effects();
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
