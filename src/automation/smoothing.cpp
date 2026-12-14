#include <cmath>
#include <cstdint>
#include <expected>
#include <sonus/automation/smoothing.hpp>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

namespace sonus
{
std::expected<FrameCount, Status> smoothing_frames(double seconds, const RenderSpec &spec) noexcept
{
    if (auto status = validate(spec); status != Status::ok)
        return std::unexpected(status);
    const auto frames = std::round(seconds * spec.sample_rate);
    if (!std::isfinite(seconds) || seconds < 0 || frames > UINT32_MAX)
        return std::unexpected(Status::invalid_parameter);
    return static_cast<FrameCount>(frames);
}
void Smoother::reset(double value) noexcept
{
    start_ = target_ = value;
    transition_ = {};
    elapsed_ = 0;
}
Status Smoother::retarget(Change change) noexcept
{
    if (!std::isfinite(change.value))
        return Status::invalid_parameter;
    if (change.transition.mode == Smoothing::none || !change.transition.frames)
    {
        reset(change.value);
        return Status::ok;
    }
    if (change.transition.mode != Smoothing::linear && change.transition.mode != Smoothing::exponential)
        return Status::invalid_parameter;
    start_ = next();
    target_ = change.value;
    transition_ = change.transition;
    elapsed_ = 0;
    if (transition_.mode == Smoothing::exponential)
        coefficient_ = -5.0 / transition_.frames;
    return Status::ok;
}
double Smoother::next() noexcept
{
    if (elapsed_ == transition_.frames)
        return target_;
    const auto i = elapsed_++;
    const double t = transition_.mode == Smoothing::exponential ? std::expm1(coefficient_ * i) / std::expm1(-5.0)
                                                                : static_cast<double>(i) / transition_.frames;
    return std::lerp(start_, target_, t);
}
} // namespace sonus
