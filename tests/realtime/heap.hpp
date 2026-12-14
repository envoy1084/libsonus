#pragma once
#include <cstddef>
namespace heap
{
struct Counts
{
    std::size_t allocations{}, bytes{}, releases{};
};
// One interval per thread. Only replacement C++ allocation functions are visible.
void begin() noexcept;
[[nodiscard]] Counts finish() noexcept;
} // namespace heap
