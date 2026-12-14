#include "pcm16_writer.hpp"
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <ios>
#include <limits>
#include <ostream>

namespace sonus::io
{
namespace
{
constexpr std::uint32_t header_size = 44;
constexpr auto riff_overhead = header_size - 8;
constexpr auto payload_limit = std::numeric_limits<std::uint32_t>::max() - riff_overhead;

void put16(char *out, std::uint16_t value)
{
    out[0] = static_cast<char>(value & 0xffU);
    out[1] = static_cast<char>(value >> 8U);
}

void put32(char *out, std::uint32_t value)
{
    put16(out, static_cast<std::uint16_t>(value));
    put16(out + 2, static_cast<std::uint16_t>(value >> 16U));
}

void write_header(std::ostream &stream, const RenderSpec &spec, FrameIndex frames)
{
    const auto align = static_cast<std::uint16_t>(spec.channels * 2);
    const auto bytes = static_cast<std::uint32_t>(frames * align);
    char header[header_size]{};
    std::copy_n("RIFF", 4, header);
    put32(header + 4, riff_overhead + bytes);
    std::copy_n("WAVEfmt ", 8, header + 8);
    put32(header + 16, 16);
    put16(header + 20, 1);
    put16(header + 22, static_cast<std::uint16_t>(spec.channels));
    put32(header + 24, spec.sample_rate);
    put32(header + 28, spec.sample_rate * align);
    put16(header + 32, align);
    put16(header + 34, 16);
    std::copy_n("data", 4, header + 36);
    put32(header + 40, bytes);
    stream.write(header, header_size);
}

std::uint16_t quantize(Sample sample)
{
    const auto limited = std::clamp(sample, -1.0F, 1.0F);
    // Positive full scale has no +32768 counterpart in signed PCM.
    const auto value = std::min(32767L, std::lround(limited * 32768.0F));
    return static_cast<std::uint16_t>(value);
}
} // namespace

bool Pcm16Writer::fits(ChannelCount channels, FrameIndex frames) noexcept
{
    return channels > 0 && channels <= max_channels && frames <= payload_limit / (2 * channels);
}

std::expected<void, WriteError> Pcm16Writer::begin(RenderSpec spec, FrameIndex frames)
{
    if (state_ != State::fresh)
        return std::unexpected(WriteError::inactive);
    if (validate(spec) != Status::ok)
        return std::unexpected(WriteError::invalid_format);
    if (!fits(spec.channels, frames))
        return std::unexpected(WriteError::riff_too_large);

    const char reserved[header_size]{};
    if (!stream_.write(reserved, header_size))
    {
        state_ = State::closed;
        return std::unexpected(WriteError::stream_failure);
    }
    spec_ = spec;
    total_ = frames;
    state_ = State::active;
    return {};
}

std::expected<void, WriteError> Pcm16Writer::write(ReadBlock block)
{
    if (state_ != State::active)
        return std::unexpected(WriteError::inactive);
    // A failed chunk can leave a partial payload. Never let it be finalized.
    state_ = State::closed;
    if (block.channels() != spec_.channels || block.frames() > spec_.max_block_size ||
        block.frames() > total_ - report_.frames_written)
        return std::unexpected(WriteError::invalid_block);

    std::array<ReadBlock::Plane, max_channels> planes{};
    for (ChannelCount c = 0; c < block.channels(); ++c)
        planes[c] = *block.channel(c);

    std::array<char, 4096> bytes;
    std::size_t used = 0;
    for (FrameCount i = 0; i < block.frames(); ++i)
    {
        for (ChannelCount c = 0; c < block.channels(); ++c)
        {
            const auto sample = planes[c][i];
            if (!std::isfinite(sample))
                return std::unexpected(WriteError::nonfinite_sample);
            auto &levels = report_.channels[c];
            const double value = sample;
            levels.peak = std::max(levels.peak, std::abs(value));
            levels.sum_squares += value * value;
            if (std::abs(sample) > 1)
                ++report_.clipped_samples;
            put16(bytes.data() + used, quantize(sample));
            used += 2;
        }
        if (used == bytes.size() || i + 1 == block.frames())
        {
            if (!stream_.write(bytes.data(), static_cast<std::streamsize>(used)))
                return std::unexpected(WriteError::stream_failure);
            used = 0;
        }
    }
    report_.frames_written += block.frames();
    state_ = State::active;
    return {};
}

std::expected<WriteReport, WriteError> Pcm16Writer::finish()
{
    if (state_ != State::active)
        return std::unexpected(WriteError::inactive);
    state_ = State::closed;
    if (report_.frames_written != total_)
        return std::unexpected(WriteError::incomplete);
    stream_.seekp(0);
    write_header(stream_, spec_, total_);
    if (!stream_.flush())
        return std::unexpected(WriteError::stream_failure);
    return report_;
}
} // namespace sonus::io
