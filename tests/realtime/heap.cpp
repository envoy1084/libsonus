#include "heap.hpp"
#ifndef SONUS_INSTRUMENTED
#include <cstdlib>
#include <limits>
#include <new>
#ifdef _WIN32
#include <malloc.h>
#endif
namespace
{
thread_local bool active{};
thread_local heap::Counts counts{};
void record(std::size_t bytes) noexcept
{
    if (active)
    {
        ++counts.allocations;
        counts.bytes += bytes;
    }
}
} // namespace
void heap::begin() noexcept
{
    counts = {};
    active = true;
}
heap::Counts heap::finish() noexcept
{
    active = false;
    return counts;
}
// Confine replacement operators to developer executables. The compiler may
// select sized delete even if the corresponding allocation was unsized.
void *operator new(std::size_t bytes)
{
    record(bytes);
    if (auto *memory = std::malloc(bytes ? bytes : 1))
        return memory;
    throw std::bad_alloc();
}

void *operator new(std::size_t bytes, std::align_val_t alignment)
{
    record(bytes);
    const auto width = static_cast<std::size_t>(alignment);
#ifdef _WIN32
    if (auto *memory = _aligned_malloc(bytes ? bytes : 1, width))
#else
    if (bytes > std::numeric_limits<std::size_t>::max() - (width - 1))
        throw std::bad_alloc();
    const auto rounded = bytes ? (bytes + width - 1) / width * width : width;
    if (auto *memory = std::aligned_alloc(width, rounded))
#endif
        return memory;
    throw std::bad_alloc();
}

void operator delete(void *memory) noexcept
{
    if (active)
        ++counts.releases;
    std::free(memory);
}
void operator delete(void *memory, std::align_val_t) noexcept
{
    if (active)
        ++counts.releases;
#ifdef _WIN32
    _aligned_free(memory);
#else
    std::free(memory);
#endif
}
void operator delete(void *memory, std::size_t) noexcept
{
    ::operator delete(memory);
}
void operator delete(void *memory, std::size_t, std::align_val_t align) noexcept
{
    ::operator delete(memory, align);
}
void *operator new[](std::size_t bytes)
{
    return ::operator new(bytes);
}
void *operator new[](std::size_t bytes, std::align_val_t align)
{
    return ::operator new(bytes, align);
}
void operator delete[](void *p) noexcept
{
    ::operator delete(p);
}
void operator delete[](void *p, std::size_t) noexcept
{
    ::operator delete(p);
}
void operator delete[](void *p, std::align_val_t a) noexcept
{
    ::operator delete(p, a);
}
void operator delete[](void *p, std::size_t, std::align_val_t a) noexcept
{
    ::operator delete(p, a);
}

#endif
