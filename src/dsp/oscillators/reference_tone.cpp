#include "reference_tone.hpp"
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/processing/builtins.hpp>
#include <sonus/processing/processor.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <numbers>
#include <span>

namespace sonus
{
namespace
{
Status validate_frequency(double frequency, double nyquist) noexcept
{
    return frequency > 0 && frequency < nyquist ? Status::ok : Status::invalid_frequency;
}
Status validate_amplitude(double amplitude) noexcept
{
    return amplitude >= 0 && amplitude <= 1 ? Status::ok : Status::invalid_amplitude;
}
} // namespace

Status validate(RenderSpec render, SineSettings tone) noexcept
{
    if (const auto status = validate(render); status != Status::ok)
        return status;
    if (const auto status = validate_frequency(tone.frequency, render.sample_rate / 2.0); status != Status::ok)
        return status;
    return validate_amplitude(tone.amplitude);
}
} // namespace sonus
namespace sonus::dsp
{
std::expected<ReferenceTone, Status> ReferenceTone::create(RenderSpec render, ToneSpec tone) noexcept
{
    if (auto status = validate(render, tone); status != Status::ok)
        return std::unexpected(status);
    return ReferenceTone(render, tone);
}

ReferenceTone::ReferenceTone(RenderSpec render, ToneSpec tone) noexcept
    : render_(render), increment_(tone.frequency / render.sample_rate), amplitude_(tone.amplitude)
{
}

Status ReferenceTone::update(ParameterUpdate parameter) noexcept
{
    if (parameter.index > 1)
        return Status::invalid_parameter;
    const bool pitch = parameter.index == 0;
    auto status =
        pitch ? validate_frequency(parameter.value, render_.sample_rate / 2.0) : validate_amplitude(parameter.value);
    if (status != Status::ok)
        return status;
    if (pitch)
        increment_ = parameter.value / render_.sample_rate;
    else
        amplitude_ = parameter.value;
    return Status::ok;
}
Status ReferenceTone::process(AudioBlock output, std::span<const ParameterBlock> parameters) noexcept
{
    if (output.channels() != render_.channels)
        return Status::invalid_channel_count;
    if (output.frames() > render_.max_block_size)
        return Status::invalid_block_size;

    std::array<std::span<const double>, 2> controls{};
    for (const auto &p : parameters)
    {
        if (p.index >= controls.size() || !controls[p.index].empty() || p.values.size() != output.frames())
            return Status::invalid_parameter;
        controls[p.index] = p.values;
        for (double value : p.values)
        {
            const auto status =
                p.index == 0 ? validate_frequency(value, render_.sample_rate / 2.0) : validate_amplitude(value);
            if (status != Status::ok)
                return status;
        }
    }
    const auto first = *output.channel(0);
    for (std::size_t i = 0; i < first.size(); ++i)
    {
        const auto amplitude = controls[1].empty() ? amplitude_ : controls[1][i];
        first[i] = static_cast<Sample>(amplitude * std::sin(2 * std::numbers::pi * phase_));
        phase_ += controls[0].empty() ? increment_ : controls[0][i] / render_.sample_rate;
        if (phase_ >= 1)
            phase_ -= 1;
    }
    if (output.channels() == 2)
        std::ranges::copy(first, output.channel(1)->begin());
    return Status::ok;
}
} // namespace sonus::dsp
