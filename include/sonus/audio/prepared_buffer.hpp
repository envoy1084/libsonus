#pragma once

#include <cstddef>
#include <expected>
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

#include <memory>

namespace sonus
{
class PreparedBuffer
{
  public:
    static constexpr std::size_t alignment = 64;

    [[nodiscard]] static std::expected<PreparedBuffer, Status> create(const RenderSpec &spec) noexcept;

    [[nodiscard]] AudioBlock block() & noexcept;
    [[nodiscard]] ReadBlock block() const & noexcept;
    ReadBlock block() const && = delete;

  private:
    PreparedBuffer() = default;
    [[nodiscard]] AudioBlock view() const noexcept;

    std::unique_ptr<Sample[]> storage_;
    std::size_t offset_{};
    std::size_t stride_{};
    FrameCount frames_{};
    ChannelCount channels_{};
};
} // namespace sonus
