#include "check.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/processing/builtins.hpp>
#include <sonus/processing/processor.hpp>
#include <span>

namespace
{
using namespace sonus;
AudioBlock mono(std::span<Sample> samples)
{
    return *AudioBlock::bind(std::array<AudioBlock::Plane, 1>{samples});
}

void instances_keep_independent_phase()
{
    auto a = make_sine({12000, 1});
    auto b = make_sine({12000, 1});
    std::array<Sample, 2> samples{1, 1};
    auto one = *mono(samples).subblock(0, 1);
    check(a->process({0, one}) == Status::unprepared && samples[0] == 0 && samples[1] == 1);
    check(a->prepare({48000, 1, 1}) == Status::ok);
    check(b->prepare({96000, 1, 1}) == Status::ok);
    check(a->process({0, one}) == Status::ok && samples[0] == 0);
    check(b->process({0, one}) == Status::ok && samples[0] == 0);
    check(a->process({1, *one.subblock(0, 0)}) == Status::ok);
    check(a->process({1, mono(samples)}) == Status::invalid_block_size && samples[1] == 0);
    check(a->process({std::numeric_limits<FrameIndex>::max(), one}) == Status::frame_overflow);
    check(a->process({1, one}) == Status::ok && samples[0] == 1);
    a->reset();
    check(b->process({1, one}) == Status::ok && std::abs(samples[0] - 0.707107F) < 0.000001F);
    check(a->process({2, one}) == Status::ok && samples[0] == 0);
    check(a->prepare({24000, 1, 1}) == Status::invalid_frequency);
    a->reset();
    check(!a->prepared() && a->process({0, one}) == Status::unprepared);
    check(a->prepare({96000, 1, 2}) == Status::ok);
    check(a->process({0, mono(samples)}) == Status::ok && samples[0] == 0 &&
          std::abs(samples[1] - 0.707107F) < 0.000001F);
}

void gain_accepts_only_matching_or_separate_storage()
{
    auto gain = make_gain({2});
    check(gain->info().in_place && gain->prepare({48000, 1, 2}) == Status::ok);
    std::array<Sample, 3> samples{0.75F, -0.25F, 1};
    std::array<Sample, 2> out{};
    auto first = *mono(samples).subblock(0, 2);
    std::array inputs{first.read()};
    check(gain->process({0, mono(out), inputs}) == Status::ok);
    check(out[0] == 1.5F && out[1] == -0.5F && samples[0] == 0.75F);
    check(gain->process({0, first, inputs}) == Status::ok && samples[0] == 1.5F && samples[1] == -0.5F);
    check(gain->process({0, *mono(samples).subblock(1, 2), inputs}) == Status::overlapping_samples);
    check(samples[0] == 1.5F && samples[1] == 0 && samples[2] == 0);
    check(gain->process({0, mono(out)}) == Status::invalid_port_count && out[0] == 0);
    check(gain->process({0, *first.subblock(0, 1), inputs}) == Status::channel_size_mismatch);
    check(make_gain({4.01})->prepare({48000, 1, 1}) == Status::invalid_gain);
}

void invalid_gain_updates_do_not_change_the_next_block()
{
    auto gain = make_gain({1});
    check(gain->set_parameter({0, 2}) == Status::unprepared);
    check(gain->prepare({0, 1, 2}) == Status::invalid_sample_rate);
    check(gain->prepare({48000, 1, 2}) == Status::ok);
    check(gain->set_parameter({0, 2}) == Status::ok);
    check(gain->set_parameter({1, 1}) == Status::invalid_parameter);
    check(gain->set_parameter({0, -1}) == Status::invalid_gain);

    std::array<Sample, 2> input{0.25F, -0.5F};
    std::array<Sample, 2> output{};
    const std::array inputs{mono(input).read()};
    const std::array<double, 2> levels{1, std::numeric_limits<double>::quiet_NaN()};
    const auto reject = [&](ParameterBlock parameter, Status status) {
        output.fill(1);
        check(gain->process({0, mono(output), inputs, {}, std::span(&parameter, 1)}) == status);
        check(output[0] == 0 && output[1] == 0);
    };
    reject({0, std::span(levels).first(1)}, Status::invalid_parameter);
    reject({1, levels}, Status::invalid_parameter);
    reject({0, levels}, Status::invalid_gain);
    check(gain->process({0, mono(output), inputs}) == Status::ok);
    check(output[0] == 0.5F && output[1] == -1);
}

void automated_gain_checks_pairs_and_tail_before_writing()
{
    auto gain = make_gain();
    check(gain->prepare({48000, 1, 7}) == Status::ok);
    std::array<Sample, 7> samples{0.7F, -0.5F, 0.3F, 1.0F, -0.2F, 0.75F, -0.75F};
    const auto original = samples;
    alignas(16) std::array<double, 8> storage{0, 0, 4, 1.00000007, 0.125, 0.3, 3.9999999, 1};
    auto levels = std::span(storage).subspan(1);
    const ParameterBlock block{0, levels};
    const std::array input{mono(samples).read()};
    const ProcessContext context{0, mono(samples), input, {}, std::span(&block, 1)};
    check(gain->process(context) == Status::ok);
    for (std::size_t i = 0; i < samples.size(); ++i)
        check(samples[i] == static_cast<Sample>(original[i] * levels[i]));

    for (auto &level : levels)
    {
        const auto saved = level;
        for (double invalid : {-0.001, std::nextafter(max_linear_gain, 5.0), std::numeric_limits<double>::infinity(),
                               std::numeric_limits<double>::quiet_NaN()})
        {
            samples = original;
            level = invalid;
            check(gain->process(context) == Status::invalid_gain);
            check(std::ranges::all_of(samples, [](Sample value) { return value == 0; }));
        }
        level = saved;
    }
}

class ScratchProbe final : public Processor
{
  public:
    ScratchProbe() : Processor({.scratch = {4, 4}})
    {
    }

  private:
    Status configure(RenderSpec) noexcept override
    {
        return Status::ok;
    }
    void restart() noexcept override
    {
    }
    Status render_block(ProcessContext context) noexcept override
    {
        context.scratch[0] = std::byte{1};
        (*context.output.channel(0))[0] = 1;
        return Status::out_of_bounds;
    }
};

void checks_scratch_before_dispatch_and_clears_partial_work()
{
    ScratchProbe probe;
    check(probe.prepare({48000, 1, 1}) == Status::ok);
    std::array<Sample, 1> out{1};
    alignas(4) std::array<std::byte, 5> scratch{};
    auto bytes = std::span(scratch);
    check(probe.process({0, mono(out), {}, bytes.first(3)}) == Status::invalid_scratch && out[0] == 0);
    check(probe.process({0, mono(out), {}, bytes.subspan(1)}) == Status::invalid_scratch);
    check(probe.process({0, mono(out), {}, bytes}) == Status::out_of_bounds);
    check(scratch[0] == std::byte{1} && out[0] == 0);
}
} // namespace
int main()
{
    instances_keep_independent_phase();
    gain_accepts_only_matching_or_separate_storage();
    invalid_gain_updates_do_not_change_the_next_block();
    automated_gain_checks_pairs_and_tail_before_writing();
    checks_scratch_before_dispatch_and_clears_partial_work();
}
