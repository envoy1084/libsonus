#include "render.hpp"
#include "../automation/program.hpp"
#include "../graph/render_plan.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/types.hpp>
#include <sonus/modulation/routing.hpp>
#include <sonus/random/stream.hpp>
#include <span>

namespace sonus::graph_detail
{
double Route::map(double normalized) const noexcept
{
    if (spec.mode == Combine::replace)
    {
        if (normalized == 0)
            return spec.minimum;
        if (normalized == 1)
            return spec.maximum;
        if (spec.mapping == Mapping::linear)
            return std::lerp(spec.minimum, spec.maximum, normalized);
        return std::clamp(std::exp(std::lerp(log_start, log_end, normalized)), std::min(spec.minimum, spec.maximum),
                          std::max(spec.minimum, spec.maximum));
    }
    const auto x = spec.polarity == Polarity::bipolar ? 2 * normalized - 1 : normalized;
    return spec.offset + spec.depth * x;
}
namespace
{
double normalized(const Target &source, double value) noexcept
{
    if (source.kind != SourceKind::constant)
        return value;
    return std::clamp((value - source.range.minimum) / (source.range.maximum - source.range.minimum), 0.0, 1.0);
}
double signal(const Target &target, ControlState &state, double value, const RenderSpec &spec) noexcept
{
    if (target.kind == SourceKind::constant || target.kind == SourceKind::sample_hold)
        return value;
    const auto phase = state.phase;
    state.phase += value / spec.sample_rate;
    if (state.phase >= 1)
        state.phase -= 1;
    return target.kind == SourceKind::sine ? 0.5 + 0.5 * std::sin(2 * std::numbers::pi * phase)
                                           : 1 - std::abs(2 * phase - 1);
}
// Standalone sources have no parameter events. Their validated rate or value
// stays fixed until a lane or an incoming route takes ownership.
void render_source(const Target &target, ControlState &state, FrameIndex frame, std::span<double> out,
                   const RenderSpec &format) noexcept
{
    if (target.kind == SourceKind::constant)
    {
        std::ranges::fill(out, target.initial);
        return;
    }
    if (target.kind == SourceKind::sample_hold)
    {
        const RandomStream stream(target.random);
        while (!out.empty())
        {
            const auto remaining = target.period - frame % target.period;
            const auto count = std::min<std::size_t>(static_cast<std::size_t>(remaining), out.size());
            std::ranges::fill(out.first(count), stream.uniform({frame / target.period}));
            out = out.subspan(count);
            frame += count;
        }
        return;
    }
    for (auto &sample : out)
        sample = signal(target, state, target.initial, format);
}
double limit(double value, const Range &r) noexcept
{
    const double low = r.min_inclusive ? r.minimum : std::nextafter(r.minimum, r.maximum);
    const double high = r.max_inclusive ? r.maximum : std::nextafter(r.maximum, r.minimum);
    return std::clamp(value, low, high);
}
} // namespace
std::optional<std::size_t> render_controls(const RenderPlan &plan, ControlBlock block) noexcept
{
    std::size_t index = 0;
    const auto stride = plan.format.max_block_size;
    const bool tracing_block =
        plan.trace_frame && *plan.trace_frame >= block.origin && *plan.trace_frame - block.origin < block.frames;
    for (const auto slot : plan.control_order)
    {
        const auto &target = plan.targets[slot];
        auto &state = block.states[slot];
        auto out = block.storage.subspan(slot * stride, block.frames);
        if (!tracing_block && target.slot == SIZE_MAX && target.segments.empty() && target.routes.empty())
        {
            render_source(target, state, block.origin, out, plan.format);
            continue;
        }
        for (FrameCount j = 0; j < block.frames; ++j)
        {
            const auto frame = block.origin + j;
            const bool tracing = plan.trace_frame == frame;
            const double base = target.kind == SourceKind::sample_hold
                                    ? RandomStream(target.random).uniform({frame / target.period})
                                    : state.base.next();
            const double authored = state.evaluate(frame, target, base);
            auto value = authored;
            for (const auto &edge : target.routes)
            {
                const auto input = normalized(plan.targets[edge.source], block.storage[edge.source * stride + j]);
                const double contribution = edge.map(input);
                switch (edge.spec.mode)
                {
                case Combine::replace:
                    value = contribution;
                    break;
                case Combine::add:
                    value += contribution;
                    break;
                case Combine::multiply:
                    value *= contribution;
                    break;
                }
                if (tracing)
                    block.trace.entries[index++] = {target.name, edge.spec.id, input, contribution, value, false};
            }
            const bool clipped = !target.range.contains(value);
            if (clipped)
            {
                if (!target.clamp || !std::isfinite(value))
                    return target.slot;
                value = limit(value, target.range);
                ++block.trace.saturations;
            }
            out[j] = signal(target, state, value, plan.format);
            if (tracing)
                block.trace.entries[index++] = {target.name, {}, base, authored, value, clipped};
        }
    }
    if (index)
        block.trace.ready = true;
    return {};
}
} // namespace sonus::graph_detail
