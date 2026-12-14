#include "check.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <sonus/audio/audio_block.hpp>
#include <sonus/automation/lane.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/modulation/routing.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <sonus/patch/writer.hpp>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
using namespace sonus;
void macro_mapping_and_trace()
{
    const auto registry = builtin_catalog();
    auto p = load_patch("examples/macro.sonus.json", registry).value();
    p.macros.front().value = 0.75;
    std::swap(p.routes[1].minimum, p.routes[1].maximum);
    p.controls.push_back({"bias", SourceKind::constant, 0.75});
    p.routes.push_back({.id = "detune",
                        .source = "bias",
                        .target = "oscillator.frequency",
                        .depth = 12,
                        .polarity = Polarity::bipolar});
    check(read_patch(write_patch(p, registry).value(), registry).value() == p);
    for (double value : {0.0, 0.5, 1.0})
    {
        GraphOptions options{.macro_values = {{"intensity", value}}};
        auto plain = RenderInstance::create(compile_graph(p, registry, options).plan).value();
        options.trace_frame = 17;
        auto player = RenderInstance::create(compile_graph(p, registry, options).plan).value();
        check(player.process(17).has_value() && player.control_trace().empty());
        auto block = player.process(32).value();
        auto trace = player.control_trace();
        check(trace.size() == 10);
        auto effective = [&](std::string_view name) {
            for (const auto &entry : trace)
                if (entry.target == name && entry.route.empty())
                    return entry.effective;
            throw std::runtime_error("missing control");
        };
        check(std::abs(effective("oscillator.frequency") - (220 * std::pow(4, value) + 6)) < 1e-9);
        check(std::abs(effective("volume1.gain") - (0.9 - 0.8 * value)) < 1e-12);
        check(std::ranges::equal(*block.channel(0), plain.process(49)->channel(0)->subspan(17)));
        player.reset();
        check(player.control_trace().empty());
        options.limits.trace_entries = 9;
        check(!compile_graph(p, registry, options).plan);
    }
    p.routes.front().depth = 2;
    check(!write_patch(p, registry));
}
void tracing_preserves_audio_across_hold_boundaries()
{
    const auto registry = builtin_catalog();
    auto patch = load_patch("examples/seeded-modulation.sonus.json", registry).value();
    patch.controls.front().period = 7;
    patch.controls.back().phase = 0.25;
    check(read_patch(write_patch(patch, registry).value(), registry).value() == patch);
    auto plain = RenderInstance::create(compile_graph(patch, registry).plan).value();
    auto traced = RenderInstance::create(compile_graph(patch, registry, {.trace_frame = 21}).plan).value();
    for (FrameCount frames : {13U, 27U, 19U})
    {
        const auto actual = plain.process(frames).value();
        const auto expected = traced.process(frames).value();
        check(std::ranges::equal(actual.channel(0).value(), expected.channel(0).value()));
    }
    check(!traced.control_trace().empty());
}
void lane_and_routes_preserve_intermediate_values()
{
    const auto registry = builtin_catalog();
    auto patch = load_patch("examples/vibrato.sonus.json", registry).value();
    patch.automation = {{"pitch", "oscillator", "frequency", {{2, 200, Curve::linear}, {6, 400}, {9, 500}}}};
    patch.controls = {{"bias", SourceKind::constant, 0.5}, {"scale", SourceKind::constant, 0.25}};
    patch.routes = {{.id = "factor",
                     .source = "scale",
                     .target = "oscillator.frequency",
                     .mode = Combine::multiply,
                     .depth = 1,
                     .offset = 0.25},
                    {.id = "offset", .source = "bias", .target = "oscillator.frequency", .depth = 20}};
    const auto plan = compile_graph(patch, registry, {.trace_frame = 4}).plan;
    auto player = RenderInstance::create(plan).value();
    check(player.process(1).has_value());
    const auto block = player.process(12).value();
    const auto trace = player.control_trace();
    check(trace.size() == 5);
    check(trace[2].route == "offset" && trace[2].input == 0.5 && trace[2].contribution == 10 &&
          trace[2].effective == 310);
    check(trace[3].route == "factor" && trace[3].contribution == 0.5 && trace[3].effective == 155);
    check(trace[4].target == "oscillator.frequency" && trace[4].input == 440 && trace[4].contribution == 300 &&
          trace[4].effective == 155 && !trace[4].clamped);
    auto split = RenderInstance::create(plan).value();
    check(split.process(1).has_value());
    for (FrameCount i = 0; i < 12; ++i)
        check(split.process(1).value().channel(0).value()[0] == block.channel(0).value()[i]);
}

void dependency_and_range_errors()
{
    const auto registry = builtin_catalog();
    auto p = load_patch("examples/vibrato.sonus.json", registry).value();
    p.routes.front().target = "movement.rate";
    auto result = compile_graph(p, registry);
    check(!result.plan && result.report.diagnostics.front().cycle == std::vector<std::string>{"wobble"});
    p.routes.front().target = "oscillator.frequency";
    p.routes.front().depth = 440;
    check(!compile_graph(p, registry).plan);
    p.routes.front().policy = RangePolicy::clamp;
    check(compile_graph(p, registry).plan != nullptr);
    p.routes.front().source = "missing";
    check(!compile_graph(p, registry).plan);
}
} // namespace
int main()
try
{
    macro_mapping_and_trace();
    tracing_preserves_audio_across_hold_boundaries();
    lane_and_routes_preserve_intermediate_values();
    dependency_and_range_errors();
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
