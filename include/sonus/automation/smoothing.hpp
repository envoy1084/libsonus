#pragma once
#include <expected>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

namespace sonus
{
struct Transition
{
    Smoothing mode{Smoothing::none};
    FrameCount frames{};
    bool operator==(const Transition &) const = default;
};
struct Change
{
    double value;
    Transition transition{};
};
class Smoother
{
  public:
    void reset(double value) noexcept;
    [[nodiscard]] Status retarget(Change change) noexcept;
    [[nodiscard]] double next() noexcept;

  private:
    double start_{}, target_{}, coefficient_{};
    Transition transition_{};
    FrameCount elapsed_{};
};
[[nodiscard]] std::expected<FrameCount, Status> smoothing_frames(double seconds, const RenderSpec &spec) noexcept;
} // namespace sonus
