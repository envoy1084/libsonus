#include <cstddef>
#include <expected>
#include <sonus/core/render_spec.hpp>

#include "check.hpp"
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

#include <limits>

namespace
{
using namespace sonus;

void validates_stream_limits()
{
    check(validate({44'100, 1, 1}) == Status::ok);
    check(validate({48'000, 2, 127}) == Status::ok);
    check(validate({96'000, 2, 512}) == Status::ok);
    check(validate({8'000, 1, 1'048'576}) == Status::ok);
    check(validate({384'000, 2, 1}) == Status::ok);

    check(validate({0, 1, 1}) == Status::invalid_sample_rate);
    check(validate({7'999, 1, 1}) == Status::invalid_sample_rate);
    check(validate({384'001, 1, 1}) == Status::invalid_sample_rate);
    check(validate({48'000, 0, 1}) == Status::invalid_channel_count);
    check(validate({48'000, 3, 1}) == Status::invalid_channel_count);
    check(validate({48'000, 2, 0}) == Status::invalid_block_size);
    check(validate({48'000, 2, 1'048'577}) == Status::invalid_block_size);
}

void counts_interleaved_or_planar_samples_without_padding()
{
    const RenderSpec stereo{48'000, 2, 257};
    check(stereo.sample_bytes(0) == 0);
    check(stereo.sample_bytes(257) == 2056);
    check(RenderSpec{48'000, 0, 1}.sample_bytes(5) == std::unexpected(Status::invalid_channel_count));
    constexpr auto largest = std::numeric_limits<std::size_t>::max();
    check(stereo.sample_bytes(largest / 8) == largest - 7);
    check(stereo.sample_bytes(largest / 8 + 1) == std::unexpected(Status::size_overflow));
}

void preserves_frame_precision_and_rejects_wraparound()
{
    FrameIndex position = 4'294'967'295;
    check(advance(position, 1) == Status::ok);
    check(position == 4'294'967'296);
    check(advance(position, 1) == Status::ok);
    check(position == 4'294'967'297);

    constexpr auto end = std::numeric_limits<FrameIndex>::max();
    position = end - 1;
    check(advance(position, 2) == Status::frame_overflow);
    check(position == end - 1);
    check(advance(position, 1) == Status::ok);
    check(advance(position, 0) == Status::ok);
    check(position == end);
}
} // namespace

int main()
{
    validates_stream_limits();
    counts_interleaved_or_planar_samples_without_padding();
    preserves_frame_precision_and_rejects_wraparound();
}
