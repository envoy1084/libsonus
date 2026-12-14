#include "../automation/program.hpp"
#include "../modulation/render.hpp"
#include "arena.hpp"
#include "render_plan.hpp"
#include <algorithm>
#include <cstddef>
#include <expected>
#include <memory>
#include <new>
#include <optional>
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/processing/processor.hpp>
#include <span>
#include <utility>
#include <vector>

namespace sonus
{
namespace
{
using graph_detail::Arena;

struct Step
{
    std::unique_ptr<Processor> processor;
    AudioBlock output;
    std::span<std::byte> scratch;
    std::vector<ReadBlock> sources{};
    std::vector<ParameterBlock> parameters{};
};

bool compatible(const ProcessorInfo &actual, const ProcessorInfo &declared) noexcept
{
    // A conservative descriptor may disable aliasing or reserve extra scratch.
    return actual.has_input == declared.has_input && (!declared.in_place || actual.in_place) &&
           actual.latency == declared.latency && actual.tail.kind == declared.tail.kind &&
           actual.tail.frames == declared.tail.frames && actual.scratch.bytes <= declared.scratch.bytes &&
           (!actual.scratch.bytes || actual.scratch.alignment <= declared.scratch.alignment);
}

struct BlockTime
{
    FrameIndex origin;
    FrameCount frames;
    FrameCount offset;
};
Status run(Step &step, BlockTime time) noexcept
{
    const auto [origin, frames, offset] = time;
    auto output = *step.output.subblock(offset, frames);
    for (auto &parameter : step.parameters)
        parameter.values = std::span(parameter.values.data(), frames);
    ProcessContext context{origin, output, {}, step.scratch, step.parameters};
    if (!step.processor->info().has_input)
        return step.processor->process(context);

    // A summed port gets a fresh output buffer from the planner. An optional
    // unconnected input uses the same path to supply silence.
    auto input = output.read();
    if (step.sources.size() == 1)
        input = *step.sources.front().subblock(offset, frames);
    else
    {
        output.clear();
        for (const auto &source : step.sources)
        {
            for (ChannelCount ch = 0; ch < output.channels(); ++ch)
            {
                auto dst = *output.channel(ch);
                const auto src = source.channel(ch)->subspan(offset, frames);
                for (std::size_t i = 0; i < dst.size(); ++i)
                    dst[i] += src[i];
            }
        }
    }
    context.inputs = std::span(&input, 1);
    return step.processor->process(context);
}
} // namespace

struct RenderInstance::State
{
    Arena arena;
    RenderSpec format;
    std::size_t output_slot;
    std::span<const graph_detail::ScheduledEvent> events;
    const RenderPlan &plan;
    graph_detail::TraceBuffer trace{};
    std::vector<graph_detail::ControlState> controls{};
    std::size_t cursor{};
    FrameIndex splits{};
    std::vector<Step> steps{};
    FrameIndex position{};
    std::optional<std::size_t> failed{};
};

RenderInstance::RenderInstance(std::unique_ptr<State> state) noexcept : state_(std::move(state))
{
}
RenderInstance::~RenderInstance() = default;
RenderInstance::RenderInstance(RenderInstance &&) noexcept = default;
RenderInstance &RenderInstance::operator=(RenderInstance &&) noexcept = default;

std::expected<RenderInstance, RenderError> RenderInstance::create(const std::shared_ptr<const RenderPlan> &plan,
                                                                  bool poison_retired) noexcept
{
    auto arena = Arena::create(plan, poison_retired);
    if (!arena)
        return std::unexpected(RenderError{arena.error()});
    std::optional<std::size_t> slot;
    try
    {
        auto state =
            std::make_unique<State>(State{std::move(*arena), plan->format, plan->output_slot, plan->events, *plan});
        state->trace.entries.resize(plan->trace_entries);
        state->controls.resize(plan->targets.size());
        for (std::size_t i = 0; i < plan->targets.size(); ++i)
        {
            state->controls[i].base.reset(plan->targets[i].initial);
            state->controls[i].phase = plan->targets[i].phase;
        }
        state->steps.reserve(plan->operations.size());
        for (const auto &op : plan->operations)
        {
            const auto index = state->steps.size();
            slot = index;
            auto processor = op.execution.create(op.settings);
            if (!processor)
                return std::unexpected(RenderError{Status::factory_failed, index});
            const auto info = processor->info();
            if (!compatible(info, op.execution.processor) ||
                (info.has_input && op.inputs.size() != 1 && !info.in_place))
                return std::unexpected(RenderError{Status::incompatible_processor, index});
            if (auto status = processor->prepare(plan->format); status != Status::ok)
                return std::unexpected(RenderError{status, index});
            auto block = state->arena.block({index, plan->format.max_block_size});
            if (!block)
                return std::unexpected(RenderError{block.error(), index});
            Step step{std::move(processor), *block, state->arena.scratch(index)};
            for (auto target : op.controls)
            {
                const auto capacity = plan->format.max_block_size;
                step.parameters.push_back(
                    {plan->targets[target].parameter,
                     state->arena.controls().subspan(plan->targets[target].buffer * capacity, capacity)});
            }
            step.sources.reserve(op.inputs.size());
            for (const auto &binding : op.inputs)
                step.sources.push_back(state->steps[binding.slot].output.read());
            state->steps.push_back(std::move(step));
        }
        return RenderInstance(std::move(state));
    }
    catch (const std::bad_alloc &)
    {
        return std::unexpected(RenderError{Status::allocation_failed, slot});
    }
    catch (...)
    {
        // The registry allows host factories with no exception specification.
        return std::unexpected(RenderError{Status::factory_failed, slot});
    }
}

std::expected<ReadBlock, Status> RenderInstance::process(FrameCount frames) & noexcept
{
    if (!state_)
        return std::unexpected(Status::unprepared);
    auto &state = *state_;
    if (state.failed)
        return std::unexpected(Status::reset_required);
    if (frames > state.format.max_block_size)
        return std::unexpected(Status::invalid_block_size);
    auto end = state.position;
    if (auto status = advance(end, frames); status != Status::ok)
        return std::unexpected(status);
    auto output = *state.steps[state.output_slot].output.subblock(0, frames);
    if (!frames)
        return output.read();
    auto fail = [&](std::size_t slot, Status status) -> std::expected<ReadBlock, Status> {
        state.failed = slot;
        output.clear();
        return std::unexpected(status);
    };
    auto cursor = state.cursor;
    auto origin = state.position;
    FrameIndex splits = 0;
    while (origin < end)
    {
        while (cursor < state.events.size() && state.events[cursor].frame == origin)
        {
            const auto &event = state.events[cursor++];
            if (event.control)
            {
                if (auto status = state.controls[*event.control].base.retarget({event.value, event.smoothing});
                    status != Status::ok)
                    return fail(event.slot, status);
                continue;
            }
            if (auto status = state.steps[event.slot].processor->set_parameter({event.parameter, event.value});
                status != Status::ok)
                return fail(event.slot, status);
        }
        const auto next = cursor == state.events.size() ? end : std::min(end, state.events[cursor].frame);
        const BlockTime time{origin, static_cast<FrameCount>(next - origin),
                             static_cast<FrameCount>(origin - state.position)};
        if (!state.controls.empty())
        {
            graph_detail::ControlBlock block{origin, time.frames, state.arena.controls(), state.controls, state.trace};
            if (auto invalid = graph_detail::render_controls(state.plan, block))
                return fail(*invalid, Status::invalid_parameter);
        }
        for (std::size_t i = 0; i < state.steps.size(); ++i)
        {
            if (auto status = run(state.steps[i], time); status != Status::ok)
                return fail(i, status);
            state.arena.retire({i, time.frames}, time.offset);
        }
        if (next < end)
            ++splits;
        origin = next;
    }
    state.cursor = cursor;
    state.splits += splits;
    state.position = end;
    return output.read();
}

EventProgress RenderInstance::event_progress() const noexcept
{
    if (!state_)
        return {};
    return {state_->cursor, state_->events.size() - state_->cursor, state_->splits, state_->trace.saturations};
}
std::span<const ControlTrace> RenderInstance::control_trace() const & noexcept
{
    if (!state_ || !state_->trace.ready || state_->failed)
        return {};
    return state_->trace.entries;
}
void RenderInstance::reset() noexcept
{
    if (!state_)
        return;
    for (auto &step : state_->steps)
        step.processor->reset();
    for (std::size_t i = 0; i < state_->controls.size(); ++i)
    {
        state_->controls[i].cursor = 0;
        state_->controls[i].base.reset(state_->plan.targets[i].initial);
        state_->controls[i].phase = state_->plan.targets[i].phase;
    }
    state_->trace.ready = false;
    state_->trace.saturations = 0;
    state_->cursor = 0;
    state_->splits = 0;
    state_->position = 0;
    state_->failed.reset();
}
FrameIndex RenderInstance::position() const noexcept
{
    return state_ ? state_->position : 0;
}
RenderSpec RenderInstance::format() const noexcept
{
    return state_ ? state_->format : RenderSpec{};
}
std::optional<std::size_t> RenderInstance::failed_slot() const noexcept
{
    return state_ ? state_->failed : std::nullopt;
}
} // namespace sonus
