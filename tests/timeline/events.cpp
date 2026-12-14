#include "check.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <limits>
#include <sonus/catalog/registry.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <sonus/patch/writer.hpp>

namespace
{
using namespace sonus;
Patch sequence()
{
    Patch patch;
    patch.nodes = {{{"tone"}, "sonus.oscillator.sine", 0, {{"frequency", 6000}, {"amplitude", 0.5}}, {}},
                   {{"level"}, "sonus.effect.gain", 0, {}, {}}};
    patch.connections = {{{{"tone"}, "out"}, {{"level"}, "in"}}};
    patch.output = {{"level"}, "out"};
    patch.events = {{65, {"level"}, "gain", 0.25}, {0, {"level"}, "gain", 0},  {63, {"level"}, "gain", 0.5},
                    {64, {"level"}, "gain", 1},    {65, {"level"}, "gain", 2}, {129, {"level"}, "gain", 0}};
    return patch;
}

void boundaries_and_replay()
{
    auto patch = sequence();
    const auto registry = builtin_catalog();
    auto encoded = write_patch(patch, registry).value();
    check(read_patch(encoded, registry).value() == patch);
    check(read_patch(encoded, registry, {.events = 5}).error().code == PatchError::event_limit);
    auto compiled = compile_graph(patch, registry, {.block_size = 129});
    auto whole = RenderInstance::create(compiled.plan, true).value();
    auto sliced = RenderInstance::create(compiled.plan).value();
    auto audio = whole.process(129).value();
    const auto expected = *audio.channel(0);
    check(expected[62] == 0 && expected[63] < -0.176F && expected[63] > -0.177F);
    check(expected[65] > 0.707F && expected[66] == 1);
    check(whole.event_progress().applied == 5 && whole.event_progress().pending == 1 &&
          whole.event_progress().splits == 3);
    for (auto n : {0U, 63U, 0U, 1U, 1U, 64U, 0U})
    {
        const auto origin = sliced.position();
        auto block = sliced.process(n).value();
        check(std::ranges::equal(*block.channel(0), expected.subspan(origin, n)));
    }
    check(sliced.event_progress().pending == 1);
    check((*sliced.process(1)->channel(0))[0] == 0 && sliced.event_progress().applied == 6);
    sliced.reset();
    check(sliced.event_progress().pending == 6 && sliced.event_progress().applied == 0);
    check(std::ranges::equal(*sliced.process(129)->channel(0), expected));
}

void rejects_invalid_schedules()
{
    auto patch = sequence();
    const auto registry = builtin_catalog();
    auto reject = [&](PatchError code, GraphLimits limits = {}) {
        auto result = compile_graph(patch, registry, {.limits = limits});
        check(!result.plan && result.report.diagnostics.front().issue.code == code);
    };
    reject(PatchError::event_limit, {.events = 5});
    reject(PatchError::event_density, {.simultaneous_events = 1});
    reject(PatchError::event_density, {.events_per_block = 5});
    reject(PatchError::event_density, {.event_frames_per_block = 4});
    patch.events = {{1, {"tone"}, "frequency", 440}};
    check(compile_graph(patch, registry).plan != nullptr);
    patch.events.front().value = 24000;
    reject(PatchError::invalid_parameter);
    patch.events = {{1, {"missing"}, "gain", 1}};
    reject(PatchError::unknown_event_target);
    patch.events = {{1, {"level"}, "bad", 1}};
    reject(PatchError::unknown_parameter);
    patch.events = {{1, {"level"}, "gain", std::numeric_limits<double>::infinity()}};
    reject(PatchError::invalid_parameter);
    patch.events = {{UINT64_MAX, {"level"}, "gain", 0}};
    reject(PatchError::event_frame);
}
} // namespace
int main()
try
{
    boundaries_and_replay();
    rejects_invalid_schedules();
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
