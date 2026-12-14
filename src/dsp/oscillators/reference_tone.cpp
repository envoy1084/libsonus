#include "reference_tone.hpp"

#include <cmath>
#include <numbers>

namespace sonus {
Status validate(RenderSpec render, SineSettings tone) noexcept {
  if (const auto status = validate(render); status != Status::ok)
    return status;
  if (!std::isfinite(tone.frequency) || tone.frequency <= 0 ||
      tone.frequency >= render.sample_rate / 2.0)
    return Status::invalid_frequency;
  if (!std::isfinite(tone.amplitude) || tone.amplitude < 0 || tone.amplitude > 1)
    return Status::invalid_amplitude;
  return Status::ok;
}
} // namespace sonus
namespace sonus::dsp {
std::expected<ReferenceTone, Status> ReferenceTone::create(RenderSpec render,
                                                           ToneSpec tone) noexcept {
  if (auto status = validate(render, tone); status != Status::ok)
    return std::unexpected(status);
  return ReferenceTone(render, tone);
}

ReferenceTone::ReferenceTone(RenderSpec render, ToneSpec tone) noexcept
    : render_(render), increment_(tone.frequency / render.sample_rate),
      amplitude_(tone.amplitude) {}

Status ReferenceTone::process(AudioBlock output) noexcept {
  if (output.channels() != render_.channels)
    return Status::invalid_channel_count;
  if (output.frames() > render_.max_block_size)
    return Status::invalid_block_size;

  const auto first = *output.channel(0);
  for (auto &sample : first) {
    sample = static_cast<Sample>(amplitude_ * std::sin(2 * std::numbers::pi * phase_));
    phase_ += increment_;
    if (phase_ >= 1)
      phase_ -= 1;
  }
  if (output.channels() == 2)
    std::ranges::copy(first, output.channel(1)->begin());
  return Status::ok;
}
} // namespace sonus::dsp
