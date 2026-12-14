#include <algorithm>
#include <array>
#include <expected>
#include <sonus/audio/audio_block.hpp>

#include "check.hpp"
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

#include <limits>
#include <numeric>
#include <span>

namespace
{
using namespace sonus;

void clears_only_the_selected_right_channel_region()
{
    std::array<Sample, 259> left{};
    std::array<Sample, 259> right{};
    std::iota(left.begin(), left.end(), 1.0F);
    std::iota(right.begin(), right.end(), 501.0F);
    const auto original_left = left;
    auto expected_right = right;
    // The leading guard shifts the first selected sample from index 3 to 4.
    std::fill_n(expected_right.begin() + 4, 127, 0.0F);

    const std::array<AudioBlock::Plane, 2> planes{std::span{left}.subspan(1, 257), std::span{right}.subspan(1, 257)};
    auto block = AudioBlock::bind(planes);
    check(block.has_value());
    auto region = block->subblock(3, 127);
    check(region.has_value());
    const auto selected = region->channel(1);
    check(selected.has_value());
    std::ranges::fill(*selected, 0.0F);
    check(left == original_left);
    check(right == expected_right);

    auto last = region->subblock(126, 1);
    check(last.has_value());
    last->clear();
    check(left[129] == 130.0F);
    check(left[130] == 0.0F);
    check(left[131] == 132.0F);
    check(right == expected_right);
}

void checks_ranges_before_pointer_arithmetic()
{
    std::array<Sample, 3> samples{1, 2, 3};
    const std::array<AudioBlock::Plane, 1> mono{samples};
    auto view = AudioBlock::bind(mono);
    check(view.has_value());
    const auto end = view->subblock(3, 0);
    check(end.has_value() && end->frames() == 0 && end->channels() == 1);
    end->clear();
    check(view->subblock(4, 0) == std::unexpected(Status::out_of_bounds));
    check(view->subblock(2, 2) == std::unexpected(Status::out_of_bounds));
    check(view->subblock(2, std::numeric_limits<FrameCount>::max()) == std::unexpected(Status::out_of_bounds));
    check(view->channel(1) == std::unexpected(Status::out_of_bounds));
    check((*view->read().channel(0))[2] == 3.0F);
}

void rejects_invalid_planes_and_partial_aliases()
{
    std::array<Sample, 8> samples{};
    const auto left = std::span{samples}.first(4);
    const auto right = std::span{samples}.last(4);
    using Stereo = std::array<AudioBlock::Plane, 2>;
    check(AudioBlock::bind({}) == std::unexpected(Status::invalid_channel_count));
    check(AudioBlock::bind(std::array<AudioBlock::Plane, 3>{}) == std::unexpected(Status::invalid_channel_count));
    check(AudioBlock::bind(Stereo{left, right.first(3)}) == std::unexpected(Status::channel_size_mismatch));
    check(AudioBlock::bind(Stereo{left, std::span{samples}.subspan(3, 4)}) ==
          std::unexpected(Status::overlapping_samples));

    const auto output = AudioBlock::bind(Stereo{left, right});
    check(output.has_value());
    const auto input = output->read();
    check(validate_io(input, *output) == Status::ok);
    const auto swapped = AudioBlock::bind(Stereo{right, left});
    check(swapped.has_value());
    check(validate_io(input, *swapped) == Status::overlapping_samples);
    const auto first = input.subblock(0, 2);
    check(first.has_value());
    check(validate_io(*first, *output->subblock(1, 2)) == Status::overlapping_samples);
    check(validate_io(*first, *output->subblock(2, 2)) == Status::ok);
    check(validate_io(*first, *output) == Status::channel_size_mismatch);
    const std::array<ReadBlock::Plane, 1> mono{left};
    check(validate_io(*ReadBlock::bind(mono), *output) == Status::invalid_channel_count);
}
} // namespace

int main()
{
    clears_only_the_selected_right_channel_region();
    checks_ranges_before_pointer_arithmetic();
    rejects_invalid_planes_and_partial_aliases();
}
