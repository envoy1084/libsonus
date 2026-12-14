#pragma once

#include <sonus/audio/audio_block.hpp>

namespace sonus::dsp {
struct ToneSpec {
  double frequency;
  double amplitude;
};

class ReferenceTone {
public:
  [[nodiscard]] static std::expected<ReferenceTone, Status> create(RenderSpec render,
                                                                   ToneSpec tone) noexcept;
  [[nodiscard]] Status process(AudioBlock output) noexcept;
  void reset() noexcept { phase_ = 0; }

private:
  ReferenceTone(RenderSpec render, ToneSpec tone) noexcept;
  RenderSpec render_;
  double increment_;
  double amplitude_;
  double phase_{};
};
} // namespace sonus::dsp
