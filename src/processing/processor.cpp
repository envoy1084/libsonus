#include <bit>
#include <cstdint>
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/processing/processor.hpp>

namespace sonus
{
Status Processor::prepare(RenderSpec render) noexcept
{
    render_.reset();
    if (auto status = validate(render); status != Status::ok)
        return status;
    if (!std::has_single_bit(info_.scratch.alignment))
        return Status::invalid_scratch;
    if (auto status = configure(render); status != Status::ok)
        return status;
    render_ = render;
    restart();
    return Status::ok;
}

void Processor::reset() noexcept
{
    if (prepared())
        restart();
}

Status Processor::validate_context(const ProcessContext &context) const noexcept
{
    if (!render_)
        return Status::unprepared;
    const auto output = context.output;
    if (context.inputs.size() != (info_.has_input ? 1U : 0U))
        return Status::invalid_port_count;
    if (output.channels() != render_->channels)
        return Status::invalid_channel_count;
    if (output.frames() > render_->max_block_size)
        return Status::invalid_block_size;
    for (const auto &parameter : context.parameters)
        if (parameter.values.size() != output.frames())
            return Status::invalid_parameter;
    auto end = context.origin;
    if (auto status = advance(end, output.frames()); status != Status::ok)
        return status;
    if (info_.has_input)
    {
        auto input = context.inputs.front();
        if (auto status = validate_io(input, output); status != Status::ok)
            return status;
        if (!info_.in_place && output.frames() && input.channel(0)->data() == output.channel(0)->data())
            return Status::overlapping_samples;
    }
    if (output.frames() && info_.scratch.bytes &&
        (context.scratch.size() < info_.scratch.bytes ||
         reinterpret_cast<std::uintptr_t>(context.scratch.data()) % info_.scratch.alignment != 0))
        return Status::invalid_scratch;
    return Status::ok;
}

Status Processor::process(ProcessContext context) noexcept
{
    auto status = validate_context(context);
    if (status == Status::ok && context.output.frames())
        status = render_block(context);
    if (status != Status::ok)
        context.output.clear();
    return status;
}
} // namespace sonus
