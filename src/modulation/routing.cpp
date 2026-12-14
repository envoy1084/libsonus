#include "../automation/program.hpp"
#include "../catalog/identifier.hpp"
#include "../graph/render_plan.hpp"
#include "../graph/resolve.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/modulation/routing.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
namespace sonus::graph_detail
{
void register_sources(Graph &graph, RenderPlan &plan, TargetIndex &targets)
{
    const auto &patch = graph.patch;
    std::set<std::string> names;
    for (const auto &node : patch.nodes)
        names.insert(node.id.value);
    auto valid = [&](const std::string &id, const std::string &path) {
        if (detail::identifier(id) && names.insert(id).second)
            return true;
        graph.error(PatchError::invalid_field, path + "/id", "Duplicate or invalid control ID",
                    "Use an ID distinct from audio nodes and controls.");
        return false;
    };
    for (std::size_t i = 0; i < patch.macros.size(); ++i)
    {
        const auto &m = patch.macros[i];
        auto path = "/macros/" + std::to_string(i);
        if (!valid(m.id, path))
            continue;
        const Range range{m.minimum, m.maximum};
        const auto override = graph.options.macro_values.find(m.id);
        const double value =
            override == graph.options.macro_values.end() ? m.value.value_or(m.default_value) : override->second;
        if (!(m.maximum > m.minimum) || !std::isfinite(m.maximum - m.minimum) || !range.contains(m.default_value) ||
            !range.contains(m.value.value_or(m.default_value)) || !range.contains(value))
        {
            graph.error(PatchError::invalid_parameter, path, "Invalid macro range or value for " + m.id,
                        "Check the minimum, maximum, default and override.");
            continue;
        }
        targets.emplace(m.id + ".value", plan.targets.size());
        plan.targets.push_back({SIZE_MAX, 0, value, m.id + ".value", range});
    }
    for (const auto &[key, value] : graph.options.macro_values)
        if (!targets.contains(key + ".value"))
            graph.error(PatchError::invalid_field, "/macros", "Unknown macro " + key, "Choose an existing macro ID.");
    for (std::size_t i = 0; i < patch.controls.size(); ++i)
    {
        const auto &c = patch.controls[i];
        const auto path = "/controls/" + std::to_string(i);
        if (!valid(c.id, path))
            continue;
        const bool lfo = c.kind == SourceKind::sine || c.kind == SourceKind::triangle;
        const auto name = c.id + (lfo ? ".rate" : ".value");
        const Range range = lfo ? Range{0, patch.sample_rate / 2.0, false, false} : Range{0, 1};
        const double initial = lfo ? c.rate : c.value;
        if (!range.contains(initial) || !(c.phase >= 0 && c.phase < 1) || !c.period ||
            c.kind > SourceKind::sample_hold || c.kind < SourceKind::constant)
        {
            graph.error(PatchError::invalid_parameter, path, "Invalid source " + c.id,
                        "Check frequency, phase, period and value.");
            continue;
        }
        targets.emplace(name, plan.targets.size());
        auto &target = plan.targets.emplace_back(Target{SIZE_MAX, 0, initial, name, range});
        target.kind = c.kind;
        target.phase = c.phase;
        target.period = c.period;
        target.random = RandomKey::derive(patch.seed, c.id, "hold");
    }
}
namespace
{
struct Bounds
{
    double low, high;
    void include(double v)
    {
        low = std::min(low, v);
        high = std::max(high, v);
    }
};
bool safe(const Target &target, const RenderPlan &plan)
{
    Bounds b{target.initial, target.initial};
    for (const auto &segment : target.segments)
        b.include(segment.point.value);
    for (const auto &e : plan.events)
        if (e.control && &plan.targets[*e.control] == &target)
            b.include(e.value);
    for (const auto &route : target.routes)
    {
        const auto a = route.map(0), z = route.map(1);
        const auto lo = std::min(a, z), hi = std::max(a, z);
        if (route.spec.mode == Combine::replace)
            b = {lo, hi};
        else if (route.spec.mode == Combine::add)
            b = {b.low + lo, b.high + hi};
        else
        {
            const std::array products{b.low * lo, b.low * hi, b.high * lo, b.high * hi};
            b = {std::ranges::min(products), std::ranges::max(products)};
        }
        if (!std::isfinite(b.low) || !std::isfinite(b.high))
            return false;
    }
    return target.clamp || (target.range.contains(b.low) && target.range.contains(b.high));
}
bool valid_route(const ModulationRoute &r)
{
    if (!detail::identifier(r.id) || r.mode < Combine::replace || r.mode > Combine::multiply ||
        (r.policy != RangePolicy::reject && r.policy != RangePolicy::clamp))
        return false;
    if (r.mode == Combine::replace)
        return std::isfinite(r.minimum) && std::isfinite(r.maximum) &&
               (r.mapping == Mapping::linear || (r.mapping == Mapping::logarithmic && r.minimum > 0 && r.maximum > 0));
    return std::isfinite(r.depth) && std::isfinite(r.offset) &&
           (r.polarity == Polarity::bipolar || r.polarity == Polarity::unipolar);
}
void order(Graph &graph, RenderPlan &plan)
{
    const auto count = plan.targets.size();
    std::vector<std::size_t> degree(count);
    std::vector<std::vector<std::size_t>> outputs(count);
    std::set<std::pair<std::string_view, std::size_t>> ready;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto &target = plan.targets[i];
        for (const auto &r : target.routes)
            outputs[r.source].push_back(i);
        degree[i] = target.routes.size();
        if (!degree[i])
            ready.emplace(target.name, i);
    }
    while (!ready.empty())
    {
        auto i = ready.begin()->second;
        ready.erase(ready.begin());
        plan.control_order.push_back(i);
        for (auto next : outputs[i])
            if (--degree[next] == 0)
                ready.emplace(plan.targets[next].name, next);
    }
    if (plan.control_order.size() == count)
        return;
    auto i = static_cast<std::size_t>(std::ranges::find_if(degree, [](auto d) { return d != 0; }) - degree.begin());
    std::vector<std::size_t> seen(count, count);
    std::vector<std::string> cycle;
    while (seen[i] == count)
    {
        seen[i] = cycle.size();
        const auto &edge =
            *std::ranges::find_if(plan.targets[i].routes, [&](const auto &r) { return degree[r.source] != 0; });
        cycle.push_back(edge.spec.id);
        i = edge.source;
    }
    GraphDiagnostic d{{PatchError::graph_cycle, "/routes", "Instantaneous control cycle"},
                      "Remove a route in the cycle."};
    d.cycle.assign(cycle.begin() + static_cast<std::ptrdiff_t>(seen[i]), cycle.end());
    std::ranges::reverse(d.cycle);
    graph.report_issue(std::move(d));
}
} // namespace
void route_controls(Graph &graph, RenderPlan &plan, const TargetIndex &targets)
{
    TargetIndex sources;
    for (std::size_t i = 0; i < plan.targets.size(); ++i)
    {
        const auto &t = plan.targets[i];
        if (t.slot == SIZE_MAX)
            sources.emplace(t.name.substr(0, t.name.find('.')), i);
    }
    for (std::size_t i = 0; i < plan.targets.size(); ++i)
    {
        const auto &t = plan.targets[i];
        if (!t.lane.empty() && !sources.emplace(t.lane, i).second)
            graph.error(PatchError::invalid_field, "/automation", "Ambiguous source " + t.lane,
                        "Use unique lane and source names.");
    }
    std::set<std::string> ids;
    for (std::size_t i = 0; i < graph.patch.routes.size(); ++i)
    {
        const auto &r = graph.patch.routes[i];
        const auto path = "/routes/" + std::to_string(i);
        if (!valid_route(r) || !ids.insert(r.id).second)
        {
            graph.error(PatchError::invalid_field, path, "Invalid or duplicate route " + r.id,
                        "Check the ID and numeric mapping.");
            continue;
        }
        const auto src = sources.find(r.source);
        if (src == sources.end())
        {
            graph.error(PatchError::invalid_field, path + "/source", "Unknown source " + r.source,
                        "Choose a macro, lane or control.");
            continue;
        }
        auto &t = plan.targets[targets.at(r.target)];
        if (!t.modulatable || t.kind == SourceKind::sample_hold ||
            (r.mode == Combine::replace &&
             (!t.lane.empty() ||
              std::ranges::any_of(t.routes, [](auto &e) { return e.spec.mode == Combine::replace; }))) ||
            (!t.routes.empty() && t.clamp != (r.policy == RangePolicy::clamp)))
        {
            graph.error(PatchError::unsupported_update, path + "/target", "Conflicting or unsupported route " + r.id,
                        "Use one owner, a modulatable target and one range policy per target.");
            continue;
        }
        t.clamp = r.policy == RangePolicy::clamp;
        auto &edge = t.routes.emplace_back(Route{r, src->second});
        if (r.mapping == Mapping::logarithmic)
        {
            edge.log_start = std::log(r.minimum);
            edge.log_end = std::log(r.maximum);
        }
    }
    if (!graph.report.valid())
        return;
    for (auto &t : plan.targets)
        std::ranges::sort(t.routes, [](const Route &a, const Route &b) {
            return std::tie(a.spec.mode, a.spec.id) < std::tie(b.spec.mode, b.spec.id);
        });
    order(graph, plan);
    if (!graph.report.valid())
        return;
    for (const auto &t : plan.targets)
        if (!t.routes.empty() && !safe(t, plan))
            graph.error(PatchError::invalid_parameter, "/routes", "Unsafe modulation bounds for " + t.name,
                        "Reduce depth or specify clamp on every incoming route.");
}
} // namespace sonus::graph_detail
