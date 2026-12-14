#include <algorithm>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <sonus/audio/audio_block.hpp>
#include <sonus/audio/prepared_buffer.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/timeline/transport.hpp>
#include <utility>

namespace sonus
{
Transport::Transport(RenderInstance instance, PreparedBuffer output, TransportOptions options) noexcept
    : instance_(std::move(instance)), output_(std::move(output)), options_(options), events_(instance_.event_progress())
{
}

std::expected<Transport, RenderError> Transport::create(const std::shared_ptr<const RenderPlan> &plan,
                                                        TransportOptions options) noexcept
{
    auto instance = RenderInstance::create(plan);
    if (!instance)
        return std::unexpected(instance.error());
    auto output = PreparedBuffer::create(instance->format());
    if (!output)
        return std::unexpected(RenderError{output.error()});
    return Transport(std::move(*instance), std::move(*output), options);
}

Status Transport::set_loop(std::optional<LoopRegion> region) noexcept
{
    if (region && (region->start >= region->end || position_.project_frame >= region->end))
        return Status::invalid_loop;
    if (loop_ != region)
    {
        loop_ = region;
        ++position_.generation;
    }
    return Status::ok;
}

void Transport::reset() noexcept
{
    instance_.reset();
    playback_ = Playback::stopped;
    loop_.reset();
    position_ = {.generation = position_.generation + 1};
    events_ = instance_.event_progress();
    failed_ = false;
}

Status Transport::replay(FrameIndex frame) noexcept
{
    instance_.reset();
    while (instance_.position() < frame)
    {
        if (options_.cancelled && options_.cancelled())
            return Status::cancelled;
        const auto count = std::min<FrameIndex>(frame - instance_.position(), format().max_block_size);
        auto block = instance_.process(static_cast<FrameCount>(count));
        if (!block)
            return block.error();
    }
    events_.pending = instance_.event_progress().pending;
    return Status::ok;
}

Status Transport::seek(FrameIndex frame) noexcept
{
    if (!format().max_block_size)
        return Status::unprepared;
    if (loop_ && frame >= loop_->end)
        return Status::invalid_loop;
    if (frame == UINT64_MAX)
        return Status::frame_overflow;
    if (auto status = replay(frame); status != Status::ok)
    {
        failed_ = true;
        return status;
    }
    failed_ = false;
    position_.project_frame = frame;
    ++position_.generation;
    return Status::ok;
}

Status Transport::stop() noexcept
{
    if (auto status = seek(loop_ ? loop_->start : 0); status != Status::ok)
        return status;
    playback_ = Playback::stopped;
    return Status::ok;
}

Status Transport::render(AudioBlock output) noexcept
{
    FrameCount offset = 0;
    while (offset < output.frames())
    {
        if (options_.cancelled && options_.cancelled())
            return Status::cancelled;
        const auto available = loop_ ? loop_->end - instance_.position() : UINT64_MAX;
        const auto count = static_cast<FrameCount>(std::min<FrameIndex>(available, output.frames() - offset));
        const auto before = instance_.event_progress();
        auto block = instance_.process(count);
        if (!block)
            return block.error();
        const auto after = instance_.event_progress();
        events_.saturations += after.saturations - before.saturations;
        events_.applied += after.applied - before.applied;
        events_.splits += after.splits - before.splits;
        events_.pending = after.pending;
        for (ChannelCount ch = 0; ch < output.channels(); ++ch)
            std::ranges::copy(*block->channel(ch), output.channel(ch)->subspan(offset, count).begin());
        offset += count;
        if (loop_ && instance_.position() == loop_->end)
        {
            if (auto status = replay(loop_->start); status != Status::ok)
                return status;
            ++position_.generation;
            ++position_.wraps;
        }
    }
    position_.project_frame = instance_.position();
    return Status::ok;
}

std::expected<ReadBlock, Status> Transport::process(FrameCount frames) & noexcept
{
    if (!format().max_block_size)
        return std::unexpected(Status::unprepared);
    if (failed_)
        return std::unexpected(Status::reset_required);
    if (frames > format().max_block_size)
        return std::unexpected(Status::invalid_block_size);
    auto end = position_.rendered_frames;
    if (auto status = advance(end, frames); status != Status::ok)
        return std::unexpected(status);
    auto output = *output_.block().subblock(0, frames);
    if (playback_ != Playback::playing)
        output.clear();
    else if (frames)
    {
        if (loop_)
        {
            const auto until_wrap = loop_->end - position_.project_frame;
            if (frames >= until_wrap &&
                (frames - until_wrap) / (loop_->end - loop_->start) >= options_.max_wraps_per_call)
                return std::unexpected(Status::wrap_limit);
        }
        else if (frames > UINT64_MAX - position_.project_frame)
            return std::unexpected(Status::frame_overflow);
        const auto prior = position_;
        const auto stats = events_;
        if (auto status = render(output); status != Status::ok)
        {
            position_ = prior;
            events_ = stats;
            failed_ = true;
            output.clear();
            return std::unexpected(status);
        }
    }
    position_.rendered_frames = end;
    return output.read();
}
} // namespace sonus
