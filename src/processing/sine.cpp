#include "../dsp/oscillators/reference_tone.hpp"
#include <sonus/processing/builtins.hpp>

namespace sonus
{
namespace
{
class Sine final : public Processor
{
  public:
    explicit Sine(SineSettings settings) : Processor(sine_info), settings_(settings)
    {
    }

  private:
    Status configure(RenderSpec render) noexcept override
    {
        auto result = dsp::ReferenceTone::create(render, settings_);
        if (!result)
            return result.error();
        initial_ = *result;
        return Status::ok;
    }
    void restart() noexcept override
    {
        tone_ = initial_;
    }
    Status update(ParameterUpdate parameter) noexcept override
    {
        return tone_ ? tone_->update(parameter) : Status::unprepared;
    }
    Status render_block(ProcessContext context) noexcept override
    {
        return tone_ ? tone_->process(context.output, context.parameters) : Status::unprepared;
    }
    SineSettings settings_;
    std::optional<dsp::ReferenceTone> initial_, tone_;
};
} // namespace

std::unique_ptr<Processor> make_sine(SineSettings settings)
{
    return std::make_unique<Sine>(settings);
}
} // namespace sonus
