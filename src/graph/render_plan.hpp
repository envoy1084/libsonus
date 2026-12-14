#pragma once
#include "../automation/program.hpp"
#include "memory_layout.hpp"
#include "resolve.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <sonus/automation/smoothing.hpp>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <span>
#include <string>
#include <vector>

namespace sonus::graph_detail
{
struct ScheduledEvent
{
    FrameIndex frame;
    std::size_t slot;
    std::size_t parameter;
    double value;
    Transition smoothing;
    std::string parameter_id;
    std::optional<std::size_t> control{};
};
struct Binding
{
    std::size_t slot;
    std::size_t source_port;
    std::size_t target_port;
    bool operator==(const Binding &) const = default;
};
struct Operation
{
    std::string id;
    std::string type;
    std::uint32_t revision;
    ExecutionInfo execution;
    std::vector<double> settings;
    std::vector<Binding> inputs{};
    std::vector<std::size_t> controls{};
};
} // namespace sonus::graph_detail
namespace sonus
{
class RenderPlan
{
  public:
    RenderSpec format{};
    graph_detail::MemoryLayout memory;
    std::uint64_t seed{};
    std::vector<graph_detail::Operation> operations;
    std::vector<graph_detail::ScheduledEvent> events;
    std::vector<graph_detail::Target> targets;
    std::vector<std::size_t> control_order;
    std::optional<FrameIndex> trace_frame{};
    std::size_t trace_entries{};
    std::size_t output_slot{};
    std::size_t output_port{};
};
namespace graph_detail
{
void schedule_events(Graph &graph, RenderPlan &plan, std::span<const std::size_t> slots);
void layout(Graph &graph, RenderPlan &plan);
void schedule(Graph &graph, RenderPlan &plan);
} // namespace graph_detail
} // namespace sonus
