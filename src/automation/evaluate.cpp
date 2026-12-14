#include "program.hpp"
#include <algorithm>
#include <cmath>
#include <sonus/automation/lane.hpp>
#include <sonus/core/types.hpp>
namespace sonus::graph_detail
{
double ControlState::evaluate(FrameIndex frame, const Target &target, double fallback) noexcept
{
    const auto &segments = target.segments;
    if (segments.empty() || frame < segments.front().point.frame)
        return fallback;
    while (cursor + 1 < segments.size() && segments[cursor + 1].point.frame <= frame)
        ++cursor;
    const auto &segment = segments[cursor];
    const auto &left = segment.point;
    if (frame == left.frame || left.curve == Curve::step || cursor + 1 == segments.size())
        return left.value;
    const auto &right = segments[cursor + 1].point;
    const auto t = static_cast<double>(frame - left.frame) / static_cast<double>(right.frame - left.frame);
    if (left.curve == Curve::linear)
        return std::lerp(left.value, right.value, t);
    return std::clamp(std::exp(std::lerp(segment.log_start, segment.log_end, t)), std::min(left.value, right.value),
                      std::max(left.value, right.value));
}
} // namespace sonus::graph_detail
