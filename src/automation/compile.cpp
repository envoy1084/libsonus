#include "../catalog/identifier.hpp"
#include "../graph/render_plan.hpp"
#include <cmath>
#include <set>

namespace sonus::graph_detail {
namespace {
void compile_lane(Graph &graph, const AutomationLane &lane, const std::string &path,
                  Target &target) {
  if (!target.lane.empty() || lane.points.empty()) {
    graph.error(PatchError::invalid_field, path,
                "Empty lane or duplicate owner: " + lane.id,
                "Use one nonempty lane per target.");
    return;
  }
  target.lane = lane.id;
  auto points = lane.points;
  for (std::size_t i = 0; i < points.size(); ++i) {
    const auto &p = points[i];
    if (p.frame == UINT64_MAX || !target.range.contains(p.value) ||
        (p.curve != Curve::step && p.curve != Curve::linear &&
         p.curve != Curve::exponential)) {
      graph.error(PatchError::invalid_parameter, path + "/points/" + std::to_string(i),
                  "Invalid point in " + lane.id,
                  "Check frame, curve and parameter domain.");
      return;
    }
  }
  std::ranges::stable_sort(points, {}, &AutomationPoint::frame);
  auto &segments = target.segments;
  for (auto point : points) {
    if (!segments.empty() && segments.back().point.frame == point.frame)
      segments.back().point = point;
    else
      segments.push_back({point});
  }
  for (std::size_t i = 1; i < segments.size(); ++i) {
    auto &prev = segments[i - 1];
    if (prev.point.curve != Curve::exponential)
      continue;
    if (prev.point.value <= 0 || segments[i].point.value <= 0) {
      graph.error(PatchError::invalid_parameter, path + "/points",
                  "Nonpositive exponential endpoint in " + lane.id,
                  "Use linear interpolation at zero.");
      return;
    }
    prev.log_start = std::log(prev.point.value);
    prev.log_end = std::log(segments[i].point.value);
  }
}
} // namespace
void compile_controls(Graph &graph, RenderPlan &plan, std::span<const std::size_t> slots) {
  const auto &patch = graph.patch;
  const auto &limits = graph.options.limits;
  if (patch.automation.size() > limits.lanes) {
    graph.error(PatchError::limit, "/automation", "Lane limit exceeded",
                "Reduce the lane count.");
    return;
  }
  std::map<std::string, std::size_t> targets;
  auto bind = [&](const std::string &name,
                  const std::string &path) -> std::optional<std::size_t> {
    if (auto it = targets.find(name); it != targets.end())
      return it->second;
    const auto dot = name.find('.');
    const auto node = name.substr(0, dot);
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
      const auto &item = graph.nodes[i];
      if (!item.active || patch.nodes[item.source].id.value != node)
        continue;
      const auto &params = item.type->parameters;
      for (std::size_t p = 0; p < params.size(); ++p) {
        const auto &param = params[p];
        if (param.id != name.substr(dot + 1))
          continue;
        if (!param.automatable || param.type != ParameterType::real ||
            param.update != UpdateRate::sample)
          break;
        auto range = param.range;
        if (item.type->id == "sonus.oscillator.sine" && p == 0)
          range.maximum = patch.sample_rate / 2.0;
        const auto index = plan.targets.size();
        targets.emplace(name, index);
        auto &op = plan.operations[slots[i]];
        plan.targets.push_back({slots[i], p, op.settings[p], name, range});
        op.controls.push_back(index);
        return index;
      }
    }
    graph.error(PatchError::unsupported_update, path,
                "Unknown or unsupported target " + name,
                "Choose an active sample-accurate real parameter.");
    return {};
  };
  std::set<std::string> ids;
  std::size_t remaining = limits.points;
  for (std::size_t i = 0; i < patch.automation.size(); ++i) {
    const auto &lane = patch.automation[i];
    const auto path = "/automation/" + std::to_string(i);
    if (!detail::identifier(lane.node) || !detail::identifier(lane.parameter) ||
        !detail::identifier(lane.id) || !ids.insert(lane.id).second) {
      graph.error(PatchError::invalid_field, path + "/id", "Invalid or duplicate lane ID",
                  "Choose a unique identifier.");
      continue;
    }
    if (lane.points.size() > remaining) {
      graph.error(PatchError::limit, path + "/points", "Point limit exceeded",
                  "Reduce the number of points.");
      return;
    }
    remaining -= lane.points.size();
    if (auto index = bind(lane.node + "." + lane.parameter, path))
      compile_lane(graph, lane, path, plan.targets[*index]);
  }
  for (const auto &event : plan.events)
    if (event.smoothing.mode != Smoothing::none)
      bind(plan.operations[event.slot].id + "." + event.parameter_id, "/events");
  for (auto &event : plan.events) {
    const auto &op = plan.operations[event.slot];
    const auto &name = op.id + "." + event.parameter_id;
    if (auto it = targets.find(name); it != targets.end())
      event.control = it->second;
  }
}
} // namespace sonus::graph_detail
