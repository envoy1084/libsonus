#pragma once
#include <array>
#include <cstdint>
#include <expected>
#include <string_view>

namespace sonus
{
struct RandomKey
{
    std::uint64_t value;
    [[nodiscard]] static RandomKey derive(std::uint64_t seed, std::string_view node_id,
                                          std::string_view stream_tag) noexcept;
};
struct Draw
{
    std::uint64_t index;
    std::uint32_t slot{};
};
enum class RandomError
{
    empty_range,
    retry_limit
};

class RandomStream
{
  public:
    static constexpr unsigned revision = 0;
    explicit RandomStream(RandomKey key) noexcept : key_(key)
    {
    }
    [[nodiscard]] std::uint32_t uint32(Draw draw) const noexcept;
    [[nodiscard]] std::uint64_t uint64(Draw draw) const noexcept;
    [[nodiscard]] float uniform(Draw draw) const noexcept;
    [[nodiscard]] float bipolar(Draw draw) const noexcept;
    [[nodiscard]] float uniform_open(Draw draw) const noexcept;
    [[nodiscard]] std::expected<std::uint32_t, RandomError> bounded(Draw draw,
                                                                    std::uint32_t exclusive_end) const noexcept;

  private:
    [[nodiscard]] std::array<std::uint32_t, 4> block(Draw draw, std::uint32_t attempt) const noexcept;
    RandomKey key_;
};
} // namespace sonus
