#include "check.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <expected>
#include <sonus/random/stream.hpp>
#include <vector>

namespace
{
using namespace sonus;

void matches_known_answers()
{
    // Random123 tests/kat_vectors, Philox4x32, ten rounds, zero counter and key.
    check(RandomStream({0}).uint64({0}) == 0xe169c58d6627e8d5ULL);
    const auto key = RandomKey::derive(42, "ocean", "height");
    check(key.value == 15652325987847889269ULL);
    const RandomStream stream(key);
    check(stream.uint32({0}) == 3699092386U);
    check(stream.uint32({10000, 2}) == 532554038U);
    check(stream.uint32({UINT64_MAX, UINT32_MAX}) == 3453703355U);
    check(stream.bounded({0}, 0) == std::unexpected(RandomError::empty_range));
    check(stream.bounded({0}, 7) == 3699092386U % 7);
    check(RandomKey::derive(42, "oce", "anheight").value != key.value);
}

std::vector<std::uint32_t> probe(std::uint64_t seed, bool extra, std::size_t capacity)
{
    const RandomStream wave(RandomKey::derive(seed, "ocean", "height"));
    const RandomStream bird(RandomKey::derive(seed, "bird", "pitch"));
    std::vector<std::uint32_t> samples(10001);
    for (std::size_t start = 0; start < samples.size(); start += capacity)
    {
        for (auto i = start; i < std::min(samples.size(), start + capacity); ++i)
        {
            if (extra)
                check(bird.uniform_open({i}) > 0 && bird.uniform_open({i}) < 1);
            samples[i] = wave.uint32({i, 2});
            check(wave.uniform({i}) >= 0 && wave.uniform({i}) < 1);
            check(wave.bipolar({i}) >= -1 && wave.bipolar({i}) < 1);
            check(wave.bounded({i}, 2147483649U).value() < 2147483649U);
        }
    }
    return samples;
}
} // namespace
int main()
try
{
    matches_known_answers();
    const auto expected = probe(42, false, 1);
    check(expected.back() == 532554038U);
    for (auto size : {64U, 257U, 512U})
        check(probe(42, true, size) == expected);
    check(probe(43, true, 257) != expected);
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
