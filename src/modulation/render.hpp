#pragma once
#include "../automation/program.hpp"
#include "../graph/render_plan.hpp"
#include <cstddef>
#include <optional>
#include <sonus/core/types.hpp>
#include <sonus/graph/render_instance.hpp>
#include <span>
#include <vector>

namespace sonus::graph_detail
{
struct TraceBuffer
{
    std::vector<ControlTrace> entries;
    FrameIndex saturations{};
    bool ready{};
};
struct ControlBlock
{
    FrameIndex origin;
    FrameCount frames;
    std::span<double> storage;
    std::span<ControlState> states;
    TraceBuffer &trace;
};
[[nodiscard]] std::optional<std::size_t> render_controls(const RenderPlan &plan, ControlBlock block) noexcept;
} // namespace sonus::graph_detail
