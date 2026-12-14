#pragma once
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <sonus/audio/audio_block.hpp>
#include <sonus/audio/prepared_buffer.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>

namespace sonus
{
struct LoopRegion
{
    FrameIndex start;
    FrameIndex end;
    bool operator==(const LoopRegion &) const = default;
};
enum class Playback
{
    stopped,
    playing,
    paused
};
struct TransportPosition
{
    FrameIndex rendered_frames{};
    FrameIndex project_frame{};
    std::uint64_t generation{};
    FrameIndex wraps{};
    bool operator==(const TransportPosition &) const = default;
};
struct TransportOptions
{
    FrameCount max_wraps_per_call{4096};
    bool (*cancelled)() noexcept {};
};

// Offline only. A seek or loop wrap can replay the entire project prefix.
class Transport
{
  public:
    [[nodiscard]] static std::expected<Transport, RenderError> create(const std::shared_ptr<const RenderPlan> &plan,
                                                                      TransportOptions options = {}) noexcept;
    [[nodiscard]] Playback playback() const noexcept
    {
        return playback_;
    }
    [[nodiscard]] TransportPosition position() const noexcept
    {
        return position_;
    }
    [[nodiscard]] RenderSpec format() const noexcept
    {
        return instance_.format();
    }
    [[nodiscard]] std::optional<LoopRegion> loop() const noexcept
    {
        return loop_;
    }
    [[nodiscard]] std::optional<std::size_t> failed_slot() const noexcept
    {
        return instance_.failed_slot();
    }
    [[nodiscard]] EventProgress event_progress() const noexcept
    {
        return events_;
    }

    void play() noexcept
    {
        playback_ = Playback::playing;
    }
    void pause() noexcept
    {
        if (playback_ == Playback::playing)
            playback_ = Playback::paused;
    }
    [[nodiscard]] Status stop() noexcept;
    void reset() noexcept;
    [[nodiscard]] Status seek(FrameIndex frame) noexcept;
    [[nodiscard]] Status set_loop(std::optional<LoopRegion> region) noexcept;
    [[nodiscard]] std::expected<ReadBlock, Status> process(FrameCount frames) & noexcept;

  private:
    Transport(RenderInstance instance, PreparedBuffer output, TransportOptions options) noexcept;
    [[nodiscard]] Status replay(FrameIndex frame) noexcept;
    [[nodiscard]] Status render(AudioBlock output) noexcept;
    RenderInstance instance_;
    PreparedBuffer output_;
    TransportOptions options_;
    std::optional<LoopRegion> loop_;
    TransportPosition position_{};
    Playback playback_{Playback::stopped};
    EventProgress events_{};
    bool failed_{};
};
} // namespace sonus
