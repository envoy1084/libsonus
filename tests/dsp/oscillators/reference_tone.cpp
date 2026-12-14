#include "dsp/oscillators/reference_tone.hpp"
#include "check.hpp"
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/processing/processor.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <expected>
#include <limits>

namespace
{
using namespace sonus;
using dsp::ReferenceTone;

void matches_quarter_cycles_and_preserves_guards()
{
    std::array<Sample, 6> left{2, 2, 2, 2, 2, 2};
    auto right = left;
    auto block = AudioBlock::bind(std::array<AudioBlock::Plane, 2>{left, right});
    auto tone = ReferenceTone::create({48'000, 2, 4}, {12'000, 0.5});
    check(block && tone);
    check(tone->process(*block->subblock(1, 4)) == Status::ok);
    const std::array<Sample, 6> expected{2, 0, 0.5F, 0, -0.5F, 2};
    check(std::ranges::equal(left, expected,
                             [](Sample actual, Sample target) { return std::abs(actual - target) <= 1e-6F; }));
    check(left == right);
}

void phase_depends_only_on_processed_frames()
{
    std::array<Sample, 97> samples{};
    auto block = AudioBlock::bind(std::array<AudioBlock::Plane, 1>{samples});
    auto tone = ReferenceTone::create({48'000, 1, 97}, {440, 0.1});
    check(block && tone);
    check(tone->process(*block) == Status::ok);
    const auto reference = samples;
    tone->reset();
    block->clear();
    check(tone->process(*block->subblock(0, 31)) == Status::ok);
    check(tone->process(*block->subblock(31, 0)) == Status::ok);
    check(tone->process(*block->subblock(31, 66)) == Status::ok);
    check(samples == reference);
}

void invalid_blocks_leave_samples_and_phase_unchanged()
{
    std::array<Sample, 2> samples{2, 3};
    auto mono = AudioBlock::bind(std::array<AudioBlock::Plane, 1>{samples});
    auto tone = ReferenceTone::create({48'000, 1, 1}, {12'000, 1});
    check(mono && tone);
    check(tone->process(*mono) == Status::invalid_block_size);
    check(samples[0] == 2 && samples[1] == 3);
    auto stereo =
        AudioBlock::bind(std::array<AudioBlock::Plane, 2>{std::span{samples}.first(1), std::span{samples}.last(1)});
    check(tone->process(*stereo) == Status::invalid_channel_count);
    check(samples[0] == 2 && samples[1] == 3);
    check(tone->process(*mono->subblock(0, 1)) == Status::ok);
    check(tone->process(*mono->subblock(1, 1)) == Status::ok);
    check(samples[0] == 0 && samples[1] == 1);
    auto silent = ReferenceTone::create({48'000, 1, 2}, {440, 0});
    check(silent && silent->process(*mono) == Status::ok);
    check(samples[0] == 0 && samples[1] == 0);
}

void invalid_controls_leave_output_and_tuning_intact()
{
    std::array<Sample, 2> samples{2, 3};
    auto mono = AudioBlock::bind(std::array<AudioBlock::Plane, 1>{samples});
    auto tone = ReferenceTone::create({48'000, 1, 2}, {440, 1});
    check(mono && tone);
    check(tone->update({0, 12'000}) == Status::ok);
    check(tone->update({1, 0.25}) == Status::ok);
    check(tone->update({0, 24'000}) == Status::invalid_frequency);
    check(tone->update({1, -0.1}) == Status::invalid_amplitude);
    check(tone->update({2, 0}) == Status::invalid_parameter);

    const std::array<double, 2> hz{440, 0};
    const std::array<double, 2> gain{0.5, std::numeric_limits<double>::quiet_NaN()};
    const std::array<double, 2> valid{0, 1};
    check(tone->process(*mono, std::array{ParameterBlock{0, hz}}) == Status::invalid_frequency);
    check(tone->process(*mono, std::array{ParameterBlock{1, gain}}) == Status::invalid_amplitude);
    check(tone->process(*mono, std::array{ParameterBlock{1, valid}, ParameterBlock{1, valid}}) ==
          Status::invalid_parameter);
    check(samples[0] == 2 && samples[1] == 3);
    check(tone->process(*mono) == Status::ok);
    check(samples[0] == 0 && samples[1] == 0.25F);
}

void rejects_invalid_parameters_before_processing()
{
    constexpr RenderSpec spec{48'000, 1, 1};
    constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
    constexpr auto inf = std::numeric_limits<double>::infinity();
    check(ReferenceTone::create({0, 1, 1}, {440, 1}) == std::unexpected(Status::invalid_sample_rate));
    for (const auto hz : {-1.0, 0.0, 24'000.0, 25'000.0, inf, nan})
        check(ReferenceTone::create(spec, {hz, 1}) == std::unexpected(Status::invalid_frequency));
    for (const auto gain : {-0.1, 1.1, inf, nan})
        check(ReferenceTone::create(spec, {440, gain}) == std::unexpected(Status::invalid_amplitude));
}
} // namespace

int main()
{
    matches_quarter_cycles_and_preserves_guards();
    phase_depends_only_on_processed_frames();
    invalid_blocks_leave_samples_and_phase_unchanged();
    invalid_controls_leave_output_and_tuning_intact();
    rejects_invalid_parameters_before_processing();
}
