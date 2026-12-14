#include "check.hpp"
#include "heap.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <expected>
#include <sonus/audio/audio_block.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/patch/reader.hpp>
#include <thread>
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
    heap::begin();
#endif
    const bool success = render(instance, samples, capacity);
#ifndef SONUS_INSTRUMENTED
    const auto usage = heap::finish();
    check(!usage.allocations && !usage.releases);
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
