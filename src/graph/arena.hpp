#pragma once
#include "render_plan.hpp"
#include <cstddef>
#include <expected>
#include <memory>
#include <new>
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <span>

namespace sonus::graph_detail
{
struct ActiveBlock
{
    std::size_t slot;
    FrameCount frames;
};
class Arena
{
  public:
    [[nodiscard]] static std::expected<Arena, Status> create(std::shared_ptr<const RenderPlan> plan,
                                                             bool poison = false) noexcept;
    [[nodiscard]] std::expected<AudioBlock, Status> block(ActiveBlock active) & noexcept;
    [[nodiscard]] std::span<std::byte> scratch(std::size_t slot) & noexcept;
    [[nodiscard]] std::span<double> controls() & noexcept;
    void retire(ActiveBlock active, FrameCount offset) noexcept;

  private:
    struct Release
    {
        std::align_val_t alignment;
        void operator()(std::byte *ptr) const noexcept
        {
            ::operator delete(ptr, alignment);
        }
    };
    Arena(std::shared_ptr<const RenderPlan> plan, std::byte *storage, bool poison) noexcept;
    std::shared_ptr<const RenderPlan> plan_;
    std::unique_ptr<std::byte, Release> storage_;
    bool poison_;
};
} // namespace sonus::graph_detail
