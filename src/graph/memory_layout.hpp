#pragma once
#include <cstddef>
#include <vector>

namespace sonus::graph_detail
{
struct Lifetime
{
    std::size_t buffer{};
    std::size_t last_read{};
    // Physical buffers that stop holding a live value after this operation.
    std::vector<std::size_t> retired{};
};
struct MemoryLayout
{
    std::vector<Lifetime> values;
    std::size_t buffers{};
    std::size_t plane_bytes{};
    std::size_t buffer_bytes{};
    std::size_t alignment{};
    std::size_t control_bytes{};
    std::size_t scratch_offset{};
    std::size_t scratch_bytes{};
    std::size_t total_bytes{};
    std::size_t unique_bytes{};
};
} // namespace sonus::graph_detail
