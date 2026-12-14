#include <algorithm>
#include <cstdint>
#include <expected>
#include <sonus/audio/prepared_buffer.hpp>

#include "check.hpp"
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

#include <utility>

namespace
{
using namespace sonus;

void owns_two_aligned_planes_and_preserves_views_across_a_move()
{
    auto created = PreparedBuffer::create({48'000, 2, 257});
    check(created.has_value());
    auto output = created->block();
    check(output.frames() == 257 && output.channels() == 2);
    auto left = *output.channel(0);
    auto right = *output.channel(1);
    check(reinterpret_cast<std::uintptr_t>(left.data()) % 64 == 0);
    check(reinterpret_cast<std::uintptr_t>(right.data()) % 64 == 0);
    check(std::ranges::all_of(left, [](Sample x) { return x == 0.0F; }));
    check(std::ranges::all_of(right, [](Sample x) { return x == 0.0F; }));

    left.back() = -0.5F;
    right.front() = 0.5F;
    const auto moved = std::move(*created);
    check(created->block().channels() == 0);
    check(created->block().frames() == 0);
    const ReadBlock input = moved.block();
    check(input.channel(0)->back() == -0.5F);
    check(input.channel(1)->front() == 0.5F);
    output.clear();
    check(input.channel(0)->back() == 0.0F);
    check(input.channel(1)->front() == 0.0F);
}

void prepares_only_a_valid_capacity()
{
    check(PreparedBuffer::create({0, 1, 1}) == std::unexpected(Status::invalid_sample_rate));
    check(PreparedBuffer::create({48'000, 1, 0}) == std::unexpected(Status::invalid_block_size));
    auto single = PreparedBuffer::create({44'100, 1, 1});
    check(single.has_value());
    check(single->block().frames() == 1 && single->block().channels() == 1);
    auto large = PreparedBuffer::create({48'000, 2, 1'048'576});
    check(large.has_value());
    check(large->block().channel(1)->size() == 1'048'576);
    large->block().channel(1)->back() = 0.75F;
    check(large->block().read().channel(1)->back() == 0.75F);
}
} // namespace

int main()
{
    owns_two_aligned_planes_and_preserves_views_across_a_move();
    prepares_only_a_valid_capacity();
}
