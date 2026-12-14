#include "program.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <sonus/automation/lane.hpp>
#include <sonus/core/types.hpp>
#include <span>
namespace sonus::graph_detail
{
void ControlState::apply_lane(FrameIndex frame, const Target &target, std::span<double> values) noexcept
{
    const auto &segments = target.segments;
    const auto start = segments.front().point.frame;
    if (frame < start)
    {
        if (start - frame >= values.size())
            return;
        values = values.subspan(static_cast<std::size_t>(start - frame));
        frame = start;
    }
    while (!values.empty())
    {
        while (cursor + 1 < segments.size() && segments[cursor + 1].point.frame <= frame)
            ++cursor;
        const auto &segment = segments[cursor];
        const auto &left = segment.point;
        if (cursor + 1 == segments.size())
        {
            std::ranges::fill(values, left.value);
            return;
        }
        const auto &right = segments[cursor + 1].point;
        const auto count = static_cast<std::size_t>(std::min<FrameIndex>(values.size(), right.frame - frame));
        auto part = values.first(count);
        if (left.curve == Curve::step || left.value == right.value)
            std::ranges::fill(part, left.value);
        else
        {
            const auto duration = static_cast<double>(right.frame - left.frame);
            const auto low = std::min(left.value, right.value);
            const auto high = std::max(left.value, right.value);
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto offset = frame - left.frame + i;
                const double t = static_cast<double>(offset) / duration;
                part[i] = !offset ? left.value
                          : left.curve == Curve::linear
                              ? std::lerp(left.value, right.value, t)
                              : std::clamp(std::exp(std::lerp(segment.log_start, segment.log_end, t)), low, high);
            }
        }
        values = values.subspan(count);
        frame += count;
    }
}
} // namespace sonus::graph_detail
