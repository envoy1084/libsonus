#include "../catalog/identifier.hpp"
#include "../graph/render_plan.hpp"
#include "../graph/resolve.hpp"
#include "program.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <sonus/automation/lane.hpp>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/modulation/routing.hpp>
#include <sonus/patch/reader.hpp>
#include <span>
#include <string>

namespace sonus::graph_detail
{
namespace
{
void compile_lane(Graph &graph, const AutomationLane &lane, const std::string &path, Target &target)
{
    if (!target.lane.empty() || lane.points.empty())
    {
        graph.error(PatchError::invalid_field, path, "Empty lane or duplicate owner: " + lane.id,
                    "Use one nonempty lane per target.");
        return;
    }
    target.lane = lane.id;
    auto points = lane.points;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const auto &p = points[i];
        if (p.frame == UINT64_MAX || !target.range.contains(p.value) ||
            (p.curve != Curve::step && p.curve != Curve::linear && p.curve != Curve::exponential))
        {
            graph.error(PatchError::invalid_parameter, path + "/points/" + std::to_string(i),
                        "Invalid point in " + lane.id, "Check frame, curve and parameter domain.");
            return;
        }
    }
    std::ranges::stable_sort(points, {}, &AutomationPoint::frame);
    auto &segments = target.segments;
    for (auto point : points)
    {
        if (!segments.empty() && segments.back().point.frame == point.frame)
            segments.back().point = point;
        else
            segments.push_back({point});
    }
    for (std::size_t i = 1; i < segments.size(); ++i)
    {
        auto &prev = segments[i - 1];
        if (prev.point.curve != Curve::exponential)
            continue;
        if (prev.point.value <= 0 || segments[i].point.value <= 0)
        {
            graph.error(PatchError::invalid_parameter, path + "/points",
                        "Nonpositive exponential endpoint in " + lane.id, "Use linear interpolation at zero.");
            return;
        }
        prev.log_start = std::log(prev.point.value);
        prev.log_end = std::log(segments[i].point.value);
    }
}
} // namespace
void compile_controls(Graph &graph, RenderPlan &plan, std::span<const std::size_t> slots)
{
    const auto &patch = graph.patch;
    const auto &limits = graph.options.limits;
    if (patch.automation.size() > limits.lanes)
    {
        graph.error(PatchError::limit, "/automation", "Lane limit exceeded", "Reduce the lane count.");
        return;
    }
    if (patch.controls.size() > limits.sources || patch.macros.size() > limits.sources - patch.controls.size() ||
        patch.routes.size() > limits.routes)
    {
        graph.error(PatchError::limit, "/controls", "Control budget exceeded", "Reduce sources or routes.");
        return;
    }
    TargetIndex targets;
    register_sources(graph, plan, targets);
    if (!graph.report.valid())
        return;
    auto bind = [&](const std::string &name, const std::string &path) -> std::optional<std::size_t> {
        if (auto it = targets.find(name); it != targets.end())
            return it->second;
        const auto dot = name.find('.');
        if (dot == std::string::npos)
        {
            graph.error(PatchError::invalid_field, path, "Invalid route target", "Use node.parameter.");
            return {};
        }
        const auto node = name.substr(0, dot);
        for (std::size_t i = 0; i < graph.nodes.size(); ++i)
        {
            const auto &item = graph.nodes[i];
            if (!item.active || patch.nodes[item.source].id.value != node)
                continue;
            const auto &params = item.type->parameters;
            for (std::size_t p = 0; p < params.size(); ++p)
            {
                const auto &param = params[p];
                if (param.id != name.substr(dot + 1))
                    continue;
                if (!param.automatable || param.type != ParameterType::real || param.update != UpdateRate::sample)
                    break;
                auto range = param.range;
                if (item.type->id == "sonus.oscillator.sine" && p == 0)
                    range.maximum = patch.sample_rate / 2.0;
                const auto index = plan.targets.size();
                targets.emplace(name, index);
                auto &op = plan.operations[slots[i]];
                plan.targets.push_back({slots[i], p, op.settings[p], name, range});
                plan.targets.back().modulatable = param.modulatable;
                op.controls.push_back(index);
                return index;
            }
        }
        graph.error(PatchError::unsupported_update, path, "Unknown or unsupported target " + name,
                    "Choose an active sample-accurate real parameter.");
        return {};
    };
    std::set<std::string> ids;
    std::size_t remaining = limits.points;
    for (std::size_t i = 0; i < patch.automation.size(); ++i)
    {
        const auto &lane = patch.automation[i];
        const auto path = "/automation/" + std::to_string(i);
        if (!detail::identifier(lane.node) || !detail::identifier(lane.parameter) || !detail::identifier(lane.id) ||
            !ids.insert(lane.id).second)
        {
            graph.error(PatchError::invalid_field, path + "/id", "Invalid or duplicate lane ID",
                        "Choose a unique identifier.");
            continue;
        }
        if (lane.points.size() > remaining)
        {
            graph.error(PatchError::limit, path + "/points", "Point limit exceeded", "Reduce the number of points.");
            return;
        }
        remaining -= lane.points.size();
        if (auto index = bind(lane.node + "." + lane.parameter, path))
        {
            if (plan.targets[*index].kind == SourceKind::sample_hold)
                graph.error(PatchError::unsupported_update, path, "Cannot automate a held random output",
                            "Automate its destination.");
            else
                compile_lane(graph, lane, path, plan.targets[*index]);
        }
    }
    for (std::size_t i = 0; i < patch.routes.size(); ++i)
        bind(patch.routes[i].target, "/routes/" + std::to_string(i) + "/target");
    for (const auto &event : plan.events)
        if (event.smoothing.mode != Smoothing::none)
            bind(plan.operations[event.slot].id + "." + event.parameter_id, "/events");
    for (auto &event : plan.events)
    {
        const auto &op = plan.operations[event.slot];
        const auto &name = op.id + "." + event.parameter_id;
        if (auto it = targets.find(name); it != targets.end())
        {
            event.control = it->second;
            plan.targets[it->second].has_events = true;
        }
    }
    if (!graph.report.valid())
        return;
    route_controls(graph, plan, targets);
    if (graph.options.trace_frame)
    {
        plan.trace_frame = graph.options.trace_frame;
        plan.trace_entries = plan.targets.size() + patch.routes.size();
        if (plan.trace_entries > limits.trace_entries || *plan.trace_frame == UINT64_MAX)
            graph.error(PatchError::limit, "/controls", "Invalid trace position or capacity",
                        "Choose a smaller trace.");
    }
}
} // namespace sonus::graph_detail
