#pragma once

#include <expected>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

#include <algorithm>
#include <array>
#include <functional>
#include <span>
#include <type_traits>

namespace sonus
{
namespace detail
{
inline bool overlaps(std::span<const Sample> a, std::span<const Sample> b) noexcept
{
    if (a.empty() || b.empty())
        return false;
    // The planes can belong to unrelated allocations.
    const std::less<const Sample *> before;
    return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
}
} // namespace detail

template <typename T> class BasicAudioBlock
{
    static_assert(std::is_same_v<T, Sample> || std::is_same_v<T, const Sample>);

  public:
    using Plane = std::span<T>;

    // Only the spans are copied. Their backing samples must outlive every view.
    [[nodiscard]] static std::expected<BasicAudioBlock, Status> bind(std::span<const Plane> planes) noexcept
    {
        if (planes.empty() || planes.size() > max_channels)
            return std::unexpected(Status::invalid_channel_count);
        if (planes.front().size() > max_block_frames)
            return std::unexpected(Status::invalid_block_size);
        if (planes.size() == 2)
        {
            if (planes[0].size() != planes[1].size())
                return std::unexpected(Status::channel_size_mismatch);
            if (detail::overlaps(planes[0], planes[1]))
                return std::unexpected(Status::overlapping_samples);
        }
        BasicAudioBlock result;
        result.channels_ = static_cast<ChannelCount>(planes.size());
        std::ranges::copy(planes, result.planes_.begin());
        return result;
    }

    [[nodiscard]] ChannelCount channels() const noexcept
    {
        return channels_;
    }
    [[nodiscard]] FrameCount frames() const noexcept
    {
        return static_cast<FrameCount>(planes_[0].size());
    }

    [[nodiscard]] std::expected<Plane, Status> channel(ChannelCount index) const noexcept
    {
        if (index >= channels_)
            return std::unexpected(Status::out_of_bounds);
        return planes_[index];
    }

    [[nodiscard]] std::expected<BasicAudioBlock, Status> subblock(FrameCount offset, FrameCount length) const noexcept
    {
        if (offset > frames() || length > frames() - offset)
            return std::unexpected(Status::out_of_bounds);
        auto slice = *this;
        for (ChannelCount i = 0; i < channels_; ++i)
            slice.planes_[i] = planes_[i].subspan(offset, length);
        return slice;
    }

    [[nodiscard]] BasicAudioBlock<const Sample> read() const noexcept
    {
        BasicAudioBlock<const Sample> view;
        view.channels_ = channels_;
        for (ChannelCount i = 0; i < channels_; ++i)
            view.planes_[i] = planes_[i];
        return view;
    }

    void clear() const noexcept
        requires(!std::is_const_v<T>)
    {
        for (ChannelCount i = 0; i < channels_; ++i)
            std::ranges::fill(planes_[i], 0.0F);
    }

  private:
    friend class PreparedBuffer;
    template <typename> friend class BasicAudioBlock;
    BasicAudioBlock() = default;
    std::array<Plane, max_channels> planes_{};
    ChannelCount channels_{};
};

using AudioBlock = BasicAudioBlock<Sample>;
using ReadBlock = BasicAudioBlock<const Sample>;

// In-place processing requires an exact match across all channels.
[[nodiscard]] Status validate_io(ReadBlock input, AudioBlock output) noexcept;
} // namespace sonus
