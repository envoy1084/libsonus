#include "arena.hpp"
#include "render_plan.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <limits>
#include <memory>
#include <new>
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <span>
#include <utility>

namespace sonus::graph_detail
{
Arena::Arena(std::shared_ptr<const RenderPlan> plan, std::byte *storage, bool poison) noexcept
    : plan_(std::move(plan)), storage_(storage, Release{std::align_val_t{plan_->memory.alignment}}), poison_(poison)
{
}

std::expected<Arena, Status> Arena::create(std::shared_ptr<const RenderPlan> plan, bool poison) noexcept
{
    if (!plan || !plan->memory.total_bytes)
        return std::unexpected(Status::unprepared);
    const auto &layout = plan->memory;
    auto *bytes =
        static_cast<std::byte *>(::operator new(layout.total_bytes, std::align_val_t{layout.alignment}, std::nothrow));
    if (!bytes)
        return std::unexpected(Status::allocation_failed);
    // Establish one contiguous sample array for the aligned channel planes.
    const auto audio = layout.buffers * layout.buffer_bytes;
    std::uninitialized_value_construct_n(reinterpret_cast<Sample *>(bytes), audio / sizeof(Sample));
    std::uninitialized_value_construct_n(reinterpret_cast<double *>(bytes + audio),
                                         layout.control_bytes / sizeof(double));
    std::fill_n(bytes + layout.scratch_offset, layout.scratch_bytes, std::byte{});
    return Arena(std::move(plan), bytes, poison);
}

std::expected<AudioBlock, Status> Arena::block(ActiveBlock active) & noexcept
{
    const auto [slot, frames] = active;
    if (!plan_ || slot >= plan_->memory.values.size())
        return std::unexpected(Status::out_of_bounds);
    if (frames > plan_->format.max_block_size)
        return std::unexpected(Status::invalid_block_size);
    const auto &layout = plan_->memory;
    const auto base = layout.values[slot].buffer * layout.buffer_bytes;
    std::array<AudioBlock::Plane, max_channels> planes{};
    for (ChannelCount i = 0; i < plan_->format.channels; ++i)
        planes[i] = {reinterpret_cast<Sample *>(storage_.get() + base + i * layout.plane_bytes), frames};
    return AudioBlock::bind(std::span(planes).first(plan_->format.channels));
}

std::span<std::byte> Arena::scratch(std::size_t slot) & noexcept
{
    if (!plan_ || slot >= plan_->operations.size())
        return {};
    return {storage_.get() + plan_->memory.scratch_offset, plan_->operations[slot].execution.processor.scratch.bytes};
}
std::span<double> Arena::controls() & noexcept
{
    const auto &m = plan_->memory;
    return {reinterpret_cast<double *>(storage_.get() + m.buffers * m.buffer_bytes), m.control_bytes / sizeof(double)};
}
void Arena::retire(ActiveBlock active, FrameCount offset) noexcept
{
    const auto [slot, frames] = active;
    if (!poison_ || !plan_ || slot >= plan_->memory.values.size())
        return;
    const auto &layout = plan_->memory;
    for (auto index : layout.values[slot].retired)
    {
        auto *samples = reinterpret_cast<Sample *>(storage_.get() + index * layout.buffer_bytes);
        for (ChannelCount ch = 0; ch < plan_->format.channels; ++ch)
            std::fill_n(samples + ch * (layout.plane_bytes / sizeof(Sample)) + offset, frames,
                        std::numeric_limits<Sample>::quiet_NaN());
    }
}
} // namespace sonus::graph_detail
