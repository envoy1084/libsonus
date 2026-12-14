#include <cmath>
#include <cstddef>
#include <memory>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/processing/builtins.hpp>
#include <sonus/processing/processor.hpp>
#include <span>

namespace sonus
{
Status validate(RenderSpec render, GainSettings settings) noexcept
{
    if (auto status = validate(render); status != Status::ok)
        return status;
    if (!std::isfinite(settings.gain) || settings.gain < 0 || settings.gain > max_linear_gain)
        return Status::invalid_gain;
    return Status::ok;
}
namespace
{
class Gain final : public Processor
{
  public:
    explicit Gain(GainSettings settings) : Processor(gain_info), settings_(settings)
    {
    }

  private:
    Status configure(RenderSpec render) noexcept override
    {
        return validate(render, settings_);
    }
    void restart() noexcept override
    {
        gain_ = settings_.gain;
    }
    Status update(ParameterUpdate parameter) noexcept override
    {
        const auto [index, value] = parameter;
        if (index != 0)
            return Status::invalid_parameter;
        if (!std::isfinite(value) || value < 0 || value > max_linear_gain)
            return Status::invalid_gain;
        gain_ = value;
        return Status::ok;
    }
    Status render_block(ProcessContext context) noexcept override
    {
        std::span<const double> gain;
        if (!context.parameters.empty())
        {
            if (context.parameters.size() != 1 || context.parameters.front().index != 0)
                return Status::invalid_parameter;
            gain = context.parameters.front().values;
            for (double value : gain)
                if (!std::isfinite(value) || value < 0 || value > max_linear_gain)
                    return Status::invalid_gain;
        }
        for (ChannelCount i = 0; i < context.output.channels(); ++i)
        {
            auto input = *context.inputs.front().channel(i);
            auto output = *context.output.channel(i);
            for (std::size_t frame = 0; frame < output.size(); ++frame)
                output[frame] = static_cast<Sample>(input[frame] * (gain.empty() ? gain_ : gain[frame]));
        }
        return Status::ok;
    }
    GainSettings settings_;
    double gain_{};
};
} // namespace
std::unique_ptr<Processor> make_gain(GainSettings settings)
{
    return std::make_unique<Gain>(settings);
}
} // namespace sonus
