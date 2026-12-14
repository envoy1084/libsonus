#pragma once

#include <cstdint>
#include <limits>

namespace sonus
{
using Sample = float;
static_assert(sizeof(Sample) == 4 && std::numeric_limits<Sample>::is_iec559);

using FrameIndex = std::uint64_t;
using FrameCount = std::uint32_t;
using ChannelCount = std::uint32_t;
} // namespace sonus
