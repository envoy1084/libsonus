#pragma once

#include <cstdint>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

#include <cstddef>
#include <expected>

namespace sonus
{
struct RenderSpec
{
    std::uint32_t sample_rate{};
    ChannelCount channels{};
    FrameCount max_block_size{};

    // Counts raw samples only. A prepared buffer can add alignment padding.
    [[nodiscard]] std::expected<std::size_t, Status> sample_bytes(FrameIndex frames) const noexcept;
};

inline constexpr std::uint32_t min_sample_rate = 8'000;
inline constexpr std::uint32_t max_sample_rate = 384'000;
inline constexpr ChannelCount max_channels = 2;
inline constexpr FrameCount max_block_frames = 1'048'576;

[[nodiscard]] Status validate(const RenderSpec &spec) noexcept;

[[nodiscard]] Status advance(FrameIndex &position, FrameCount frames) noexcept;
} // namespace sonus
