#pragma once
#include <sonus/patch/patch.hpp>
#include <span>
namespace sonus::graph_detail {
struct Segment {
  AutomationPoint point;
  double log_start{}, log_end{};
};
struct Target {
  std::size_t slot;
  std::size_t parameter;
  double initial;
  std::string name;
  Range range;
  std::string lane{};
  std::vector<Segment> segments{};
};
struct ControlState {
  std::size_t cursor{};
  Smoother base;
  [[nodiscard]] double evaluate(const Target &target, FrameIndex frame) noexcept;
};
struct Graph;
} // namespace sonus::graph_detail
namespace sonus {
class RenderPlan;
namespace graph_detail {
void compile_controls(Graph &graph, RenderPlan &plan, std::span<const std::size_t> slots);
}
} // namespace sonus
