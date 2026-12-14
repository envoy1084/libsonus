#include "heap.hpp"
#include "primitives.hpp"
#include <algorithm>
#include <array>
#include <benchmark/benchmark.h>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <ratio>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/modulation/routing.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <string>

namespace
{
using namespace sonus;
Patch fixture(const Registry &registry, const std::string &name)
{
    const bool chain = name == "cascade";
    const bool dense = name == "dense" || chain;
    auto patch = load_patch("examples/" + (dense ? "vibrato" : name) + ".sonus.json", registry).value();
    if (dense)
    {
        for (unsigned i = 1; i < 32; ++i)
        {
            auto control = patch.controls.front();
            auto route = patch.routes.front();
            control.id += std::to_string(i);
            control.rate += i;
            route.id += std::to_string(i);
            route.source = control.id;
            if (chain)
            {
                route.target = patch.controls.back().id + ".rate";
                route.depth = 1;
            }
            patch.controls.push_back(control);
            patch.routes.push_back(route);
        }
    }
    return patch;
}

void report_heap(benchmark::State &state, heap::Counts usage)
{
    state.counters["allocations"] = static_cast<double>(usage.allocations);
    state.counters["allocated_bytes"] = static_cast<double>(usage.bytes);
    state.counters["releases"] = static_cast<double>(usage.releases);
}

void compile(benchmark::State &state, const std::string &name)
{
    auto registry = builtin_catalog();
    auto patch = fixture(registry, name);
    for (auto iteration : state)
    {
        (void)iteration;
        auto result = compile_graph(patch, registry);
        if (!result.plan)
            std::abort();
        benchmark::DoNotOptimize(result.plan);
    }
    heap::begin();
    auto sample = compile_graph(patch, registry);
    report_heap(state, heap::finish());
    if (!sample.plan)
        std::abort();
}

void prepare(benchmark::State &state, const std::string &name)
{
    auto registry = builtin_catalog();
    const auto compiled = compile_graph(fixture(registry, name), registry, {.block_size = 128});
    for (auto iteration : state)
    {
        (void)iteration;
        auto player = RenderInstance::create(compiled.plan);
        if (!player)
            std::abort();
        benchmark::DoNotOptimize(player);
    }
    heap::begin();
    auto sample = RenderInstance::create(compiled.plan);
    report_heap(state, heap::finish());
    if (!sample)
        std::abort();
}

constexpr std::size_t blocks = 1000;
void render(benchmark::State &state, const std::string &name)
{
    using Clock = std::chrono::steady_clock;
    const auto frames = static_cast<FrameCount>(state.range(0));
    auto registry = builtin_catalog();
    auto patch = fixture(registry, name);
    auto compiled = compile_graph(patch, registry, {.block_size = frames});
    auto player = RenderInstance::create(compiled.plan).value();
    for (int i = 0; i < 50; ++i)
        if (!player.process(frames))
            std::abort();
    player.reset();
    std::array<double, blocks> times{};
    std::size_t index = 0;
    for (auto iteration : state)
    {
        (void)iteration;
        if (player.position() + frames > patch.sample_rate)
            player.reset();
        const auto begin = Clock::now();
        auto block = player.process(frames);
        const auto end = Clock::now();
        if (!block)
            std::abort();
        times.at(index++) = std::chrono::duration<double, std::micro>(end - begin).count();
    }
    // Probe a full second separately so instrumentation never enters the timed loop.
    player.reset();
    heap::begin();
    for (FrameCount remaining = patch.sample_rate; remaining;)
    {
        const auto count = std::min(remaining, frames);
        if (!player.process(count))
            std::abort();
        remaining -= count;
    }
    const auto usage = heap::finish();
    report_heap(state, usage);
    if (usage.allocations || usage.releases)
        state.SkipWithError("Heap activity during processing");
    const auto deadline = 1e6 * frames / patch.sample_rate;
    std::ranges::sort(times);
    state.counters["p50_us"] = times[499];
    state.counters["p95_us"] = times[949];
    state.counters["p99_us"] = times[989];
    state.counters["p999_us"] = times[998];
    state.counters["p99_deadline_percent"] = 100 * times[989] / deadline;
    state.counters["rate_hz"] = patch.sample_rate;
    state.counters["channels"] = patch.channels;
    state.counters["worst_us"] = times.back();
    state.counters["deadline_us"] = deadline;
    state.counters["overruns"] =
        static_cast<double>(std::ranges::count_if(times, [deadline](double t) { return t > deadline; }));
    state.counters["scratch_bytes"] = static_cast<double>(compiled.report.scratch_bytes);
}
} // namespace
int main(int argc, char **argv)
try
{
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv))
        return 1;
    benchmark::AddCustomContext("compiler", SONUS_BENCH_CXX);
    benchmark::AddCustomContext("build", SONUS_BENCH_BUILD);
    benchmark::AddCustomContext("platform", SONUS_BENCH_SYSTEM);
    for (const std::string name : {"gain", "gain-chain", "stepped-gain", "pitch-sweep", "macro", "vibrato",
                                   "seeded-modulation", "dense", "cascade"})
    {
        benchmark::RegisterBenchmark(("compile/" + name).c_str(), compile, name)->Iterations(100);
        benchmark::RegisterBenchmark(("prepare/" + name).c_str(), prepare, name)->Iterations(100);
        benchmark::RegisterBenchmark(("render/" + name).c_str(), render, name)
            ->Arg(32)
            ->Arg(64)
            ->Arg(128)
            ->Arg(257)
            ->Arg(512)
            ->Iterations(blocks);
    }
    register_primitives();
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
