#include <cstddef>
#include <expected>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

#include <limits>

namespace sonus
{
Status validate(const RenderSpec &spec) noexcept
{
    if (spec.sample_rate < min_sample_rate || spec.sample_rate > max_sample_rate)
        return Status::invalid_sample_rate;
    if (spec.channels == 0 || spec.channels > max_channels)
        return Status::invalid_channel_count;
    if (spec.max_block_size == 0 || spec.max_block_size > max_block_frames)
        return Status::invalid_block_size;
    return Status::ok;
}

std::expected<std::size_t, Status> RenderSpec::sample_bytes(FrameIndex frames) const noexcept
{
    if (const auto status = validate(*this); status != Status::ok)
        return std::unexpected(status);
    const auto frame_bytes = sizeof(Sample) * channels;
    if (frames > std::numeric_limits<std::size_t>::max() / frame_bytes)
        return std::unexpected(Status::size_overflow);
    return static_cast<std::size_t>(frames) * frame_bytes;
}

Status advance(FrameIndex &position, FrameCount frames) noexcept
{
    if (frames > std::numeric_limits<FrameIndex>::max() - position)
        return Status::frame_overflow;
    position += frames;
    return Status::ok;
}
} // namespace sonus
