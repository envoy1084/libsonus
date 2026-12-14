#include "check.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <expected>
#include <limits>
#include <new>
#include <sonus/audio/audio_block.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/patch/reader.hpp>
#include <thread>
#ifdef _WIN32
#include <malloc.h>

#endif

namespace
{
#ifndef SONUS_INSTRUMENTED
thread_local bool processing = false;
void reject_heap()
{
    if (processing)
        std::abort();
}
#endif
} // namespace

#ifndef SONUS_INSTRUMENTED
// Confine replacement operators to this test executable. The compiler may
// select sized delete even if the corresponding allocation was unsized.
void *operator new(std::size_t bytes)
{
    reject_heap();
    if (auto *memory = std::malloc(bytes ? bytes : 1))
        return memory;
    throw std::bad_alloc();
}

void *operator new(std::size_t bytes, std::align_val_t alignment)
{
    reject_heap();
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
    reject_heap();
    std::free(memory);
}
void operator delete(void *memory, std::align_val_t) noexcept
{
    reject_heap();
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
namespace
{
using namespace sonus;
using Samples = std::array<Sample, 48001>;

bool render(RenderInstance &instance, Samples &samples, FrameCount capacity)
#ifdef SONUS_RTSAN
    [[clang::nonblocking]]
#endif
{
    instance.reset();
    for (std::size_t offset = 0; offset < samples.size();)
    {
        const auto count = static_cast<FrameCount>(std::min<std::size_t>(capacity, samples.size() - offset));
        auto block = instance.process(count);
        if (!block)
            return false;
        const auto plane = block->channel(0);
        if (!plane)
            return false;
        for (auto value : *plane)
            samples[offset++] = value;
    }
    return true;
}
void run(RenderInstance &instance, Samples &samples, FrameCount capacity)
{
#ifndef SONUS_INSTRUMENTED
    processing = true;
#endif
    const bool success = render(instance, samples, capacity);
#ifndef SONUS_INSTRUMENTED
    processing = false;
#endif
    check(success);
}
} // namespace
int main()
try
{
    auto registry = builtin_catalog();
    auto patch = load_patch("examples/seeded-modulation.sonus.json", registry).value();
    auto plan = compile_graph(patch, registry, {.block_size = 257, .trace_frame = 9600}).plan;
    auto first = RenderInstance::create(plan).value();
    auto second = RenderInstance::create(plan).value();
    plan.reset();
    Samples a{}, b{};
    std::thread worker([&] { run(first, a, 17); });
    run(second, b, 257);
    worker.join();
    check(a == b);
    check(std::abs(a[12001]) > 0);
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
