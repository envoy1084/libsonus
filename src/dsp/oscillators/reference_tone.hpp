#pragma once

#include <expected>
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/processing/builtins.hpp>
#include <sonus/processing/processor.hpp>
#include <span>

namespace sonus::dsp
{
using ToneSpec = SineSettings;

class ReferenceTone
{
  public:
    [[nodiscard]] static std::expected<ReferenceTone, Status> create(RenderSpec render, ToneSpec tone) noexcept;
    [[nodiscard]] Status process(AudioBlock output, std::span<const ParameterBlock> parameters = {}) noexcept;
    [[nodiscard]] Status update(ParameterUpdate parameter) noexcept;
    void reset() noexcept
    {
        phase_ = 0;
    }

  private:
    ReferenceTone(RenderSpec render, ToneSpec tone) noexcept;
    RenderSpec render_;
    double increment_;
    double amplitude_;
    double phase_{};
};
} // namespace sonus::dsp
