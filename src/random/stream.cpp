#include <array>
#include <cstdint>
#include <expected>
#include <sonus/random/stream.hpp>
#include <string_view>

namespace sonus
{
namespace
{
constexpr std::uint32_t low(std::uint64_t x) noexcept
{
    return static_cast<std::uint32_t>(x);
}
constexpr std::uint32_t high(std::uint64_t x) noexcept
{
    return low(x >> 32U);
}
} // namespace
RandomKey RandomKey::derive(std::uint64_t seed, std::string_view node_id, std::string_view stream_tag) noexcept
{
    std::uint64_t hash = 14695981039346656037ULL;
    auto append = [&](std::uint8_t byte) { hash = (hash ^ byte) * 1099511628211ULL; };
    auto integer = [&](std::uint64_t value) {
        for (unsigned shift = 0; shift < 64; shift += 8)
            append(static_cast<std::uint8_t>(value >> shift));
    };
    integer(seed);
    for (auto name : {node_id, stream_tag})
    {
        integer(name.size());
        for (char c : name)
            append(static_cast<std::uint8_t>(c));
    }
    return {hash};
}

std::array<std::uint32_t, 4> RandomStream::block(Draw draw, std::uint32_t attempt) const noexcept
{
    std::array<std::uint32_t, 4> words{low(draw.index), high(draw.index), draw.slot, attempt};
    auto a = low(key_.value);
    auto b = high(key_.value);
    for (unsigned round = 0; round < 10; ++round)
    {
        const auto left = 0xd2511f53ULL * words[0];
        const auto right = 0xcd9e8d57ULL * words[2];
        words = {high(right) ^ words[1] ^ a, low(right), high(left) ^ words[3] ^ b, low(left)};
        a += 0x9e3779b9U;
        b += 0xbb67ae85U;
    }
    return words;
}

std::uint32_t RandomStream::uint32(Draw draw) const noexcept
{
    return block(draw, 0)[0];
}
std::uint64_t RandomStream::uint64(Draw draw) const noexcept
{
    const auto words = block(draw, 0);
    return (std::uint64_t{words[1]} << 32U) | words[0];
}
float RandomStream::uniform(Draw draw) const noexcept
{
    return static_cast<float>(uint32(draw) >> 8U) * 0x1p-24F;
}
float RandomStream::bipolar(Draw draw) const noexcept
{
    return 2 * uniform(draw) - 1;
}
float RandomStream::uniform_open(Draw draw) const noexcept
{
    // Half steps on a 23-bit grid keep both endpoints out after float rounding.
    return (static_cast<float>(uint32(draw) >> 9U) + 0.5F) * 0x1p-23F;
}

std::expected<std::uint32_t, RandomError> RandomStream::bounded(Draw draw, std::uint32_t exclusive_end) const noexcept
{
    if (!exclusive_end)
        return std::unexpected(RandomError::empty_range);
    // Reject the incomplete residue group without consuming another draw's slot.
    const auto threshold = (0U - exclusive_end) % exclusive_end;
    for (std::uint32_t attempt = 0; attempt < 64; ++attempt)
    {
        const auto value = block(draw, attempt)[0];
        if (value >= threshold)
            return value % exclusive_end;
    }
    return std::unexpected(RandomError::retry_limit);
}
} // namespace sonus
