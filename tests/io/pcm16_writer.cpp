#include "io/pcm16_writer.hpp"
#include "check.hpp"
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/types.hpp>

#include <algorithm>
#include <array>
#include <cstdio>
#include <exception>
#include <expected>
#include <ios>
#include <limits>
#include <ostream>
#include <sstream>

namespace
{
using namespace sonus;
using namespace sonus::io;

void writes_interleaved_pcm_and_counts_only_out_of_range_samples()
{
    const std::array<Sample, 4> left{-1, -0.5F, 0, 2};
    const std::array<Sample, 4> right{1, 0.5F, -3, 0};
    auto input = ReadBlock::bind(std::array<ReadBlock::Plane, 2>{left, right});
    std::ostringstream stream;
    Pcm16Writer writer(stream);
    check(writer.begin({48'000, 2, 3}, 4).has_value());
    check(writer.write(*input->subblock(0, 3)).has_value());
    check(writer.write(*input->subblock(3, 1)).has_value());
    auto report = writer.finish();
    check(report && report->frames_written == 4 && report->clipped_samples == 2);
    check(report->channels[0].peak == 2 && report->channels[0].sum_squares == 5.25);
    check(report->channels[1].peak == 3 && report->channels[1].sum_squares == 10.25);
    const auto wav = stream.str();
    check(wav.size() == 60);
    check(wav.substr(0, 4) == "RIFF" && wav[4] == 52 && wav.substr(8, 8) == "WAVEfmt ");
    check(wav.substr(36, 4) == "data" && wav[40] == 16);
    const std::array<unsigned char, 16> expected{0, 128, 255, 127, 0, 192, 0, 64, 0, 0, 0, 128, 255, 127, 0, 0};
    check(std::ranges::equal(wav.substr(44), expected,
                             [](char byte, unsigned char value) { return static_cast<unsigned char>(byte) == value; }));
    check(writer.finish() == std::unexpected(WriteError::inactive));
}

void enforces_sizes_and_rejects_invalid_audio()
{
    constexpr RenderSpec spec{48'000, 2, 2};
    std::ostringstream stream;
    Pcm16Writer writer(stream);
    check(Pcm16Writer::fits(2, 1'073'741'814));
    check(writer.begin(spec, 1'073'741'815) == std::unexpected(WriteError::riff_too_large));
    check(stream.str().empty());
    check(writer.begin(spec, 2).has_value());
    check(writer.finish() == std::unexpected(WriteError::incomplete));

    std::array<Sample, 2> samples{1, std::numeric_limits<Sample>::infinity()};
    auto input = ReadBlock::bind(std::array<ReadBlock::Plane, 1>{samples});
    std::ostringstream invalid;
    Pcm16Writer nonfinite(invalid);
    check(nonfinite.begin({48'000, 1, 2}, 2).has_value());
    check(nonfinite.write(*input) == std::unexpected(WriteError::nonfinite_sample));
    check(nonfinite.finish() == std::unexpected(WriteError::inactive));

    std::ostringstream excess;
    Pcm16Writer overrun(excess);
    check(overrun.begin({48'000, 1, 2}, 1).has_value());
    check(overrun.write(*input) == std::unexpected(WriteError::invalid_block));
}

class FailingBuffer final : public std::stringbuf
{
  public:
    bool short_write{};
    bool fail_flush{};

  private:
    std::streamsize xsputn(const char *bytes, std::streamsize size) override
    {
        return std::stringbuf::xsputn(bytes, short_write ? size - 1 : size);
    }
    int sync() override
    {
        return fail_flush ? -1 : 0;
    }
};

void surfaces_short_writes_and_failed_flushes()
{
    FailingBuffer sink;
    std::ostream stream(&sink);
    Pcm16Writer writer(stream);
    check(writer.begin({48'000, 1, 1}, 1).has_value());
    sink.short_write = true;
    const std::array<Sample, 1> sample{};
    auto input = ReadBlock::bind(std::array<ReadBlock::Plane, 1>{sample});
    check(writer.write(*input) == std::unexpected(WriteError::stream_failure));
    check(writer.finish() == std::unexpected(WriteError::inactive));

    FailingBuffer other;
    std::ostream output(&other);
    Pcm16Writer flush(output);
    check(flush.begin({48'000, 1, 1}, 0).has_value());
    other.fail_flush = true;
    check(flush.finish() == std::unexpected(WriteError::stream_failure));
}
} // namespace

int main()
try
{
    writes_interleaved_pcm_and_counts_only_out_of_range_samples();
    enforces_sizes_and_rejects_invalid_audio();
    surfaces_short_writes_and_failed_flushes();
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "WAV test failed: %s\n", error.what());
    return 1;
}
