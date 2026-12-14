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
#include <sonus/graph/render_instance.hpp>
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
double advance_phase(double &phase, double increment) noexcept
{
    const auto previous = phase;
    phase += increment;
    if (phase >= 1)
        phase -= 1;
    return previous;
}
double waveform(SourceKind kind, double phase) noexcept
{
    return kind == SourceKind::sine ? 0.5 + 0.5 * std::sin(2 * std::numbers::pi * phase) : 1 - std::abs(2 * phase - 1);
}
double signal(const Target &target, ControlState &state, double value, const RenderSpec &spec) noexcept
{
    if (target.kind == SourceKind::constant || target.kind == SourceKind::sample_hold)
        return value;
    return waveform(target.kind, advance_phase(state.phase, value / spec.sample_rate));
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
    const auto increment = target.initial / format.sample_rate;
    auto phase = state.phase;
    for (auto &sample : out)
        sample = waveform(target.kind, advance_phase(phase, increment));
    state.phase = phase;
}
bool fixed_source(const Target &source) noexcept
{
    return source.slot == SIZE_MAX && source.segments.empty() && source.routes.empty();
}

void apply_route(const Route &edge, const Target &source, std::span<const double> input,
                 std::span<double> output) noexcept
{
    // Keep the compiled route order for each frame. The inner loop walks contiguous samples.
    if (edge.spec.mode == Combine::replace)
    {
        if (source.kind == SourceKind::constant && fixed_source(source))
            std::ranges::fill(output, edge.map(normalized(source, input.front())));
        else if (source.kind == SourceKind::sample_hold)
        {
            double mapped = edge.map(input.front());
            for (std::size_t i = 0; i < input.size(); ++i)
            {
                if (i && input[i] != input[i - 1])
                    mapped = edge.map(input[i]);
                output[i] = mapped;
            }
        }
        else
            for (std::size_t i = 0; i < input.size(); ++i)
                output[i] = edge.map(normalized(source, input[i]));
        return;
    }
    if (source.kind != SourceKind::constant && edge.spec.mode == Combine::add)
    {
        const auto depth = edge.spec.depth;
        const auto offset = edge.spec.offset;
        if (edge.spec.polarity == Polarity::bipolar)
            for (std::size_t i = 0; i < input.size(); ++i)
                output[i] += (offset + depth * (2 * input[i] - 1));
        else
            for (std::size_t i = 0; i < input.size(); ++i)
                output[i] += (offset + depth * input[i]);
        return;
    }
    const auto contribution = [&](double value) { return edge.map(normalized(source, value)); };
    if (edge.spec.mode == Combine::add)
        for (std::size_t i = 0; i < input.size(); ++i)
            output[i] += contribution(input[i]);
    else
        for (std::size_t i = 0; i < input.size(); ++i)
            output[i] *= contribution(input[i]);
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
    const auto trace_index = tracing_block ? static_cast<std::size_t>(*plan.trace_frame - block.origin) : 0;
    for (const auto slot : plan.control_order)
    {
        const auto &target = plan.targets[slot];
        auto &state = block.states[slot];
        auto out = block.storage.subspan(target.buffer * stride, block.frames);
        if (fixed_source(target))
        {
            render_source(target, state, block.origin, out, plan.format);
            if (tracing_block)
            {
                const double value = target.kind == SourceKind::sample_hold ? out[trace_index] : target.initial;
                block.trace.entries[index++] = {target.name, {}, value, value, value, false};
            }
            continue;
        }

        if (target.has_events)
            for (auto &value : out)
                value = state.base.next();
        else
            std::ranges::fill(out, target.initial);

        const double base = tracing_block ? out[trace_index] : 0;
        if (!target.segments.empty())
            state.apply_lane(block.origin, target, out);
        const double authored = tracing_block ? out[trace_index] : 0;
        for (const auto &edge : target.routes)
        {
            const auto &source = plan.targets[edge.source];
            const auto input = block.storage.subspan(source.buffer * stride, block.frames);
            apply_route(edge, source, input, out);
            if (tracing_block)
            {
                const double value = normalized(source, input[trace_index]);
                block.trace.entries[index++] = {target.name,     edge.spec.id,     value,
                                                edge.map(value), out[trace_index], false};
            }
        }
        for (std::size_t j = 0; j < out.size(); ++j)
        {
            auto value = out[j];
            const bool clipped = !target.range.contains(value);
            if (clipped)
            {
                if (!target.clamp || !std::isfinite(value))
                    return target.slot;
                value = limit(value, target.range);
                ++block.trace.saturations;
            }
            out[j] = signal(target, state, value, plan.format);
            if (tracing_block && j == trace_index)
                block.trace.entries[index++] = {target.name, {}, base, authored, value, clipped};
        }
    }
    if (index)
        block.trace.ready = true;
    return {};
}
} // namespace sonus::graph_detail
