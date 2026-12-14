#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/processing/builtins.hpp>
#include <span>
#include <stdexcept>

namespace sonus
{
namespace
{
NodeDescriptor sine()
{
    return {"sonus.oscillator.sine",
            0,
            "Sine",
            "Generate a phase-continuous sine wave.",
            {{"out", "Output", Direction::output}},
            {{"frequency",
              "Frequency",
              "Cycles per second, strictly below half the sample rate.",
              ParameterType::real,
              Unit::hertz,
              SineSettings{}.frequency,
              {0, max_sample_rate / 2.0, false, false},
              {20, 20000},
              Scale::logarithmic,
              {},
              UpdateRate::sample,
              Smoothing::none,
              true,
              true},
             {"amplitude",
              "Amplitude",
              "Linear peak amplitude.",
              ParameterType::real,
              Unit::linear_gain,
              SineSettings{}.amplitude,
              {0, 1},
              {0, 1},
              Scale::linear,
              {},
              UpdateRate::sample,
              Smoothing::none,
              true,
              true}},
            [](RenderSpec spec, std::span<const double> values) noexcept {
                if (values.size() != 2)
                    return Status::invalid_parameter;
                return validate(spec, SineSettings{values[0], values[1]});
            },
            {sine_info, [](std::span<const double> values) {
                 return values.size() == 2 ? make_sine({values[0], values[1]}) : nullptr;
             }}};
}
NodeDescriptor gain()
{
    return {"sonus.effect.gain",
            0,
            "Gain",
            "Multiply every input sample without clipping.",
            {{"in", "Input", Direction::input}, {"out", "Output", Direction::output}},
            {{"gain",
              "Gain",
              "Linear multiplier. Unity preserves the input.",
              ParameterType::real,
              Unit::linear_gain,
              GainSettings{}.gain,
              {0, max_linear_gain},
              {0, max_linear_gain},
              Scale::linear,
              {},
              UpdateRate::sample,
              Smoothing::none,
              true,
              true}},
            [](RenderSpec spec, std::span<const double> values) noexcept {
                if (values.size() != 1)
                    return Status::invalid_parameter;
                return validate(spec, GainSettings{values[0]});
            },
            {gain_info,
             [](std::span<const double> values) { return values.size() == 1 ? make_gain({values[0]}) : nullptr; }}};
}
} // namespace
Registry builtin_catalog()
{
    Registry registry;
    for (auto make : {sine, gain})
    {
        if (auto result = registry.add(make()); !result)
            throw std::logic_error(result.error().path + ": " + result.error().reason);
    }
    return registry;
}
} // namespace sonus
