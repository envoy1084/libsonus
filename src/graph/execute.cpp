#include "arena.hpp"
#include <sonus/graph/render_instance.hpp>

namespace sonus {
namespace {
using graph_detail::Arena;

struct Step {
  std::unique_ptr<Processor> processor;
  AudioBlock output;
  std::span<std::byte> scratch;
  std::vector<ReadBlock> sources{};
};

bool compatible(const ProcessorInfo &actual, const ProcessorInfo &declared) noexcept {
  // A conservative descriptor may disable aliasing or reserve extra scratch.
  return actual.has_input == declared.has_input &&
         (!declared.in_place || actual.in_place) && actual.latency == declared.latency &&
         actual.tail.kind == declared.tail.kind &&
         actual.tail.frames == declared.tail.frames &&
         actual.scratch.bytes <= declared.scratch.bytes &&
         (!actual.scratch.bytes || actual.scratch.alignment <= declared.scratch.alignment);
}

struct BlockTime {
  FrameIndex origin;
  FrameCount frames;
};
Status run(Step &step, BlockTime time) noexcept {
  const auto [origin, frames] = time;
  auto output = *step.output.subblock(0, frames);
  ProcessContext context{origin, output, {}, step.scratch};
  if (!step.processor->info().has_input)
    return step.processor->process(context);

  // A summed port gets a fresh output buffer from the planner. An optional
  // unconnected input uses the same path to supply silence.
  auto input = output.read();
  if (step.sources.size() == 1)
    input = *step.sources.front().subblock(0, frames);
  else {
    output.clear();
    for (const auto &source : step.sources) {
      for (ChannelCount ch = 0; ch < output.channels(); ++ch) {
        auto dst = *output.channel(ch);
        const auto src = *source.channel(ch);
        for (std::size_t i = 0; i < dst.size(); ++i)
          dst[i] += src[i];
      }
    }
  }
  context.inputs = std::span(&input, 1);
  return step.processor->process(context);
}
} // namespace

struct RenderInstance::State {
  Arena arena;
  RenderSpec format;
  std::size_t output_slot;
  std::vector<Step> steps{};
  FrameIndex position{};
  std::optional<std::size_t> failed{};
};

RenderInstance::RenderInstance(std::unique_ptr<State> state) noexcept
    : state_(std::move(state)) {}
RenderInstance::~RenderInstance() = default;
RenderInstance::RenderInstance(RenderInstance &&) noexcept = default;
RenderInstance &RenderInstance::operator=(RenderInstance &&) noexcept = default;

std::expected<RenderInstance, RenderError>
RenderInstance::create(std::shared_ptr<const RenderPlan> plan,
                       bool poison_retired) noexcept {
  auto arena = Arena::create(plan, poison_retired);
  if (!arena)
    return std::unexpected(RenderError{arena.error()});
  std::optional<std::size_t> slot;
  try {
    auto state =
        std::make_unique<State>(State{std::move(*arena), plan->format, plan->output_slot});
    state->steps.reserve(plan->operations.size());
    for (const auto &op : plan->operations) {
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
      step.sources.reserve(op.inputs.size());
      for (const auto &binding : op.inputs)
        step.sources.push_back(state->steps[binding.slot].output.read());
      state->steps.push_back(std::move(step));
    }
    return RenderInstance(std::move(state));
  } catch (const std::bad_alloc &) {
    return std::unexpected(RenderError{Status::allocation_failed, slot});
  } catch (...) {
    // The registry allows host factories with no exception specification.
    return std::unexpected(RenderError{Status::factory_failed, slot});
  }
}

std::expected<ReadBlock, Status> RenderInstance::process(FrameCount frames) & noexcept {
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
  for (std::size_t i = 0; i < state.steps.size(); ++i) {
    if (auto status = run(state.steps[i], {state.position, frames}); status != Status::ok) {
      // Earlier processors may have advanced. Retrying would desynchronize them.
      state.failed = i;
      output.clear();
      return std::unexpected(status);
    }
    state.arena.retire(i);
  }
  state.position = end;
  return output.read();
}

void RenderInstance::reset() noexcept {
  if (!state_)
    return;
  for (auto &step : state_->steps)
    step.processor->reset();
  state_->position = 0;
  state_->failed.reset();
}
FrameIndex RenderInstance::position() const noexcept {
  return state_ ? state_->position : 0;
}
RenderSpec RenderInstance::format() const noexcept {
  return state_ ? state_->format : RenderSpec{};
}
std::optional<std::size_t> RenderInstance::failed_slot() const noexcept {
  return state_ ? state_->failed : std::nullopt;
}
} // namespace sonus
