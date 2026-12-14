#pragma once

#include <cstdint>

namespace sonus {
enum class Status : std::uint8_t {
  ok = 0,
  invalid_sample_rate = 1,
  invalid_channel_count = 2,
  invalid_block_size = 3,
  size_overflow = 4,
  frame_overflow = 5,
};
} // namespace sonus
