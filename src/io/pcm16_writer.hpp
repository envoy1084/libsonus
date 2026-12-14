#pragma once

#include <cstdint>
#include <expected>
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/types.hpp>

#include <array>
#include <iosfwd>

namespace sonus::io
{
enum class WriteError
{
    invalid_format,
    riff_too_large,
    invalid_block,
    nonfinite_sample,
    incomplete,
    stream_failure,
    inactive,
};

struct ChannelLevels
{
    double peak{};
    double sum_squares{};
};
struct WriteReport
{
    std::array<ChannelLevels, max_channels> channels{};
    FrameIndex frames_written{};
    std::uint64_t clipped_samples{};
};

class Pcm16Writer
{
  public:
    // Use a fresh, seekable binary stream with the default exception mask.
    explicit Pcm16Writer(std::ostream &stream) noexcept : stream_(stream)
    {
    }
    Pcm16Writer(const Pcm16Writer &) = delete;
    Pcm16Writer &operator=(const Pcm16Writer &) = delete;

    [[nodiscard]] static bool fits(ChannelCount channels, FrameIndex frames) noexcept;
    [[nodiscard]] std::expected<void, WriteError> begin(RenderSpec spec, FrameIndex frames);
    [[nodiscard]] std::expected<void, WriteError> write(ReadBlock block);
    [[nodiscard]] std::expected<WriteReport, WriteError> finish();

  private:
    enum class State
    {
        fresh,
        active,
        closed
    };
    std::ostream &stream_;
    State state_{State::fresh};
    RenderSpec spec_{};
    FrameIndex total_{};
    WriteReport report_{};
};
} // namespace sonus::io
