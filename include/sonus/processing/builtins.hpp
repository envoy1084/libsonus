#pragma once
#include <memory>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/processing/processor.hpp>

namespace sonus
{
struct SineSettings
{
    double frequency{440};
    double amplitude{0.1};
};
struct GainSettings
{
    double gain{1};
};
inline constexpr ProcessorInfo sine_info{};
inline constexpr ProcessorInfo gain_info{.has_input = true, .in_place = true};
inline constexpr double max_linear_gain = 4;

[[nodiscard]] Status validate(RenderSpec render, SineSettings settings) noexcept;
[[nodiscard]] Status validate(RenderSpec render, GainSettings settings) noexcept;

// Construction allocates on the control thread. Settings are checked on prepare.
[[nodiscard]] std::unique_ptr<Processor> make_sine(SineSettings settings = {});
[[nodiscard]] std::unique_ptr<Processor> make_gain(GainSettings settings = {});
} // namespace sonus
