#pragma once

#include <cstdint>

namespace sonus
{
enum class Status : std::uint8_t
{
    ok = 0,
    invalid_sample_rate = 1,
    invalid_channel_count = 2,
    invalid_block_size = 3,
    size_overflow = 4,
    frame_overflow = 5,
    out_of_bounds = 6,
    channel_size_mismatch = 7,
    overlapping_samples = 8,
    allocation_failed = 9,
    invalid_frequency = 10,
    invalid_amplitude = 11,
    unprepared = 12,
    invalid_port_count = 13,
    invalid_scratch = 14,
    invalid_gain = 15,
    invalid_parameter = 16,
    factory_failed = 17,
    incompatible_processor = 18,
    reset_required = 19,
    invalid_loop = 20,
    wrap_limit = 21,
    cancelled = 22,
};
} // namespace sonus
