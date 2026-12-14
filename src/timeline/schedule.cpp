#include "../graph/render_plan.hpp"
#include "../graph/resolve.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <sonus/automation/smoothing.hpp>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/patch/reader.hpp>
#include <span>
#include <string>
#include <string_view>

namespace sonus::graph_detail
{
namespace
{
bool within_budget(const RenderPlan &plan, const GraphLimits &limits)
{
    // Check every possible host block, including blocks starting between events.
    std::size_t first = 0, groups = 0;
    const auto &events = plan.events;
    for (std::size_t i = 0; i < events.size();)
    {
        const auto frame = events[i].frame;
        while (frame - events[first].frame >= plan.format.max_block_size)
        {
            const auto old = events[first].frame;
            while (events[first].frame == old)
                ++first;
            --groups;
        }
        const auto start = i;
        while (i < events.size() && events[i].frame == frame)
            ++i;
        ++groups;
        if (i - start > limits.simultaneous_events || i - first > limits.events_per_block ||
            groups > limits.event_frames_per_block)
            return false;
    }
    return true;
}
} // namespace
void schedule_events(Graph &graph, RenderPlan &plan, std::span<const std::size_t> slots)
{
    const auto &events = graph.patch.events;
    if (events.empty())
        return;
    const auto &limits = graph.options.limits;
    if (events.size() > limits.events - graph.report.events)
    {
        graph.error(PatchError::event_limit, "/events", "Event budget exceeded", "Reduce the event count.");
        return;
    }
    std::map<std::string_view, std::size_t> active;
    for (std::size_t i = 0; i < graph.nodes.size(); ++i)
        if (graph.nodes[i].active)
            active.emplace(plan.operations[slots[i]].id, i);
    plan.events.reserve(events.size());
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        const auto &event = events[i];
        const auto path = "/events/" + std::to_string(i);
        const auto target = active.find(event.node.value);
        if (target == active.end())
        {
            graph.error(PatchError::unknown_event_target, path + "/node", "Unknown or inactive target",
                        "Choose an active node ID.");
            continue;
        }
        const auto &params = graph.nodes[target->second].type->parameters;
        const auto param = std::ranges::find(params, event.parameter, &ParameterDescriptor::id);
        if (event.frame == UINT64_MAX)
            graph.error(PatchError::event_frame, path + "/frame", "Frame has no representable end",
                        "Use an earlier frame.");
        else if (param == params.end())
            graph.error(PatchError::unknown_parameter, path + "/parameter", "Unknown event parameter",
                        "Check the catalog.");
        else if (param->update != UpdateRate::sample || !param->automatable)
            graph.error(PatchError::unsupported_update, path + "/parameter",
                        "Parameter cannot change at a sample boundary", "Choose a sample-accurate parameter.");
        else if (!param->accepts(event.value) ||
                 (graph.nodes[target->second].type->id == "sonus.oscillator.sine" && param->id == "frequency" &&
                  event.value >= plan.format.sample_rate / 2.0) ||
                 (event.smoothing != Transition{} &&
                  (event.smoothing.mode != Smoothing::linear && event.smoothing.mode != Smoothing::exponential)))
            graph.error(PatchError::invalid_parameter, path + "/value", "Invalid event value",
                        "Check the parameter range.");
        else
            plan.events.push_back({event.frame, slots[target->second], static_cast<std::size_t>(param - params.begin()),
                                   event.value, event.smoothing, param->id});
    }
    graph.report.events += plan.events.size();
    std::ranges::stable_sort(plan.events, {}, &ScheduledEvent::frame);
    if (!within_budget(plan, limits))
        graph.error(PatchError::event_density, "/events", "Too many updates in a frame or block",
                    "Space events farther apart or increase the host limits.");
}
} // namespace sonus::graph_detail
