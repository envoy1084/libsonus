#include <cstddef>
#include <expected>
#include <memory>
#include <sonus/audio/audio_block.hpp>
#include <sonus/audio/prepared_buffer.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

#include <limits>
#include <new>

namespace sonus
{
std::expected<PreparedBuffer, Status> PreparedBuffer::create(const RenderSpec &spec) noexcept
{
    if (const auto status = validate(spec); status != Status::ok)
        return std::unexpected(status);

    // Reserve one alignment interval for the base and pad every plane separately.
    constexpr auto quantum = alignment / sizeof(Sample);
    constexpr auto max_samples = (max_block_frames + quantum) * max_channels + quantum;
    static_assert(max_samples <= std::numeric_limits<std::size_t>::max() / sizeof(Sample));

    PreparedBuffer buffer;
    buffer.frames_ = spec.max_block_size;
    buffer.channels_ = spec.channels;
    buffer.stride_ = (buffer.frames_ + quantum - 1) / quantum * quantum;
    const auto count = buffer.stride_ * buffer.channels_;
    const auto capacity = count + quantum - 1;
    buffer.storage_.reset(new (std::nothrow) Sample[capacity]{});
    if (!buffer.storage_)
        return std::unexpected(Status::allocation_failed);

    void *base = buffer.storage_.get();
    auto bytes = capacity * sizeof(Sample);
    if (!std::align(alignment, count * sizeof(Sample), base, bytes))
        return std::unexpected(Status::allocation_failed);
    buffer.offset_ = capacity - bytes / sizeof(Sample);
    return buffer;
}

AudioBlock PreparedBuffer::view() const noexcept
{
    AudioBlock result;
    if (!storage_)
        return result;
    result.channels_ = channels_;
    for (ChannelCount i = 0; i < channels_; ++i)
        result.planes_[i] = {storage_.get() + offset_ + i * stride_, frames_};
    return result;
}

AudioBlock PreparedBuffer::block() & noexcept
{
    return view();
}
ReadBlock PreparedBuffer::block() const & noexcept
{
    return view().read();
}
} // namespace sonus
