#pragma once

#include <sonus/processing/builtins.hpp>

namespace sonus::dsp {
using ToneSpec = SineSettings;

class ReferenceTone {
public:
  [[nodiscard]] static std::expected<ReferenceTone, Status> create(RenderSpec render,
                                                                   ToneSpec tone) noexcept;
  [[nodiscard]] Status process(AudioBlock output,
                               std::span<const ParameterBlock> parameters = {}) noexcept;
  [[nodiscard]] Status update(ParameterUpdate parameter) noexcept;
  void reset() noexcept { phase_ = 0; }

private:
  ReferenceTone(RenderSpec render, ToneSpec tone) noexcept;
  RenderSpec render_;
  double increment_;
  double amplitude_;
  double phase_{};
};
} // namespace sonus::dsp
