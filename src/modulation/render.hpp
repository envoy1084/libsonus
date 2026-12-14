#pragma once
#include "../graph/render_plan.hpp"
#include <sonus/graph/render_instance.hpp>

namespace sonus::graph_detail {
struct TraceBuffer {
  std::vector<ControlTrace> entries;
  FrameIndex saturations{};
  bool ready{};
};
struct ControlBlock {
  FrameIndex origin;
  FrameCount frames;
  std::span<double> storage;
  std::span<ControlState> states;
  TraceBuffer &trace;
};
[[nodiscard]] std::optional<std::size_t> render_controls(const RenderPlan &plan,
                                                         ControlBlock block) noexcept;
} // namespace sonus::graph_detail
