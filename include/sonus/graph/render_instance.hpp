#pragma once

#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <span>
#include <string_view>

namespace sonus
{
struct ControlTrace
{
    std::string_view target;
    std::string_view route;
    double input{}, contribution{}, effective{};
    bool clamped{};
};
struct EventProgress
{
    std::size_t applied{};
    std::size_t pending{};
    FrameIndex splits{};
    FrameIndex saturations{};
};
struct RenderError
{
    Status status;
    std::optional<std::size_t> slot{};
};

// A plan is shareable. Each instance owns independent processors and audio storage.
class RenderInstance
{
  public:
    [[nodiscard]] static std::expected<RenderInstance, RenderError> create(
        const std::shared_ptr<const RenderPlan> &plan, bool poison_retired = false) noexcept;
    ~RenderInstance();
    RenderInstance(RenderInstance &&) noexcept;
    RenderInstance &operator=(RenderInstance &&) noexcept;
    RenderInstance(const RenderInstance &) = delete;
    RenderInstance &operator=(const RenderInstance &) = delete;

    // The returned planes are borrowed until the next process, reset or destruction.
    [[nodiscard]] std::expected<ReadBlock, Status> process(FrameCount frames) & noexcept;
    [[nodiscard]] EventProgress event_progress() const noexcept;
    // Borrowed until reset or destruction. Empty until the requested frame renders.
    [[nodiscard]] std::span<const ControlTrace> control_trace() const & noexcept;
    void reset() noexcept;
    [[nodiscard]] FrameIndex position() const noexcept;
    [[nodiscard]] RenderSpec format() const noexcept;
    [[nodiscard]] std::optional<std::size_t> failed_slot() const noexcept;

  private:
    struct State;
    explicit RenderInstance(std::unique_ptr<State> state) noexcept;
    std::unique_ptr<State> state_;
};
} // namespace sonus
