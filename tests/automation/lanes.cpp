#include "check.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <limits>
#include <sonus/automation/lane.hpp>
#include <sonus/automation/smoothing.hpp>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/status.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/modulation/routing.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <sonus/patch/writer.hpp>

namespace
{
using namespace sonus;
Patch example()
{
    Patch p;
    p.nodes = {{{"tone"}, "sonus.oscillator.sine", 0, {{"frequency", 12000}, {"amplitude", 1}}, {}},
               {{"vol"}, "sonus.effect.gain", 0, {}, {}}};
    p.output = {{"vol"}, "out"};
    p.connections = {{{{"tone"}, "out"}, {{"vol"}, "in"}}};
    p.automation = {{"fade", "vol", "gain", {{101, 1}, {1, 0.8}, {1, 0, Curve::linear}}}};
    return p;
}
void lanes_hold_and_override_events()
{
    auto p = example();
    const auto catalog = builtin_catalog();
    p.events = {{45, {"vol"}, "gain", 0.25, {Smoothing::linear, 4}}};
    const auto bytes = write_patch(p, catalog).value();
    check(read_patch(bytes, catalog).value() == p);
    auto plan = compile_graph(p, catalog, {.block_size = 128});
    auto player = RenderInstance::create(plan.plan, true).value();
    auto other = RenderInstance::create(plan.plan).value();
    const auto audio = *player.process(128)->channel(0);
    check(audio[1] == 0 && audio[51] == -0.5F && audio[101] == 1 && audio[103] == -1);
    check(std::ranges::equal(*other.process(17)->channel(0), audio.first(17)));
    check(std::ranges::equal(*other.process(111)->channel(0), audio.subspan(17)));
    other.reset();
    check(std::ranges::equal(*other.process(128)->channel(0), audio));
    check(!compile_graph(p, catalog, {.block_size = 128, .limits = {.scratch_bytes = plan.report.scratch_bytes - 1}})
               .plan);
    p.automation[0].points = {{1, 400, Curve::exponential}, {101, 100}};
    p.automation[0].node = "tone";
    p.automation[0].parameter = "frequency";
    check(compile_graph(p, catalog).plan != nullptr);
    p.automation[0].points[0].value = 24000;
    check(!compile_graph(p, catalog).plan);
    p = example();
    p.automation[0].points = {{0, 0, Curve::exponential}, {100, 1}};
    check(!compile_graph(p, catalog).plan);
    p.automation[0].points = {{1, 0.5}};
    p.automation.push_back(p.automation.front());
    p.automation.back().id = "conflict";
    check(!compile_graph(p, catalog).plan);
}
void enforces_lane_budgets_and_ownership()
{
    const auto catalog = builtin_catalog();
    auto patch = example();
    auto reject = [&](const GraphOptions &options, PatchError code) {
        auto result = compile_graph(patch, catalog, options);
        check(!result.plan && !result.report.diagnostics.empty() &&
              result.report.diagnostics.front().issue.code == code);
    };
    reject({.limits = {.lanes = 0}}, PatchError::limit);
    reject({.limits = {.points = 2}}, PatchError::limit);
    patch.controls.push_back({"notes", SourceKind::sample_hold});
    reject({.limits = {.sources = 0}}, PatchError::limit);
    patch.automation[0].node = "notes";
    patch.automation[0].parameter = "value";
    reject({}, PatchError::unsupported_update);
    patch = example();
    patch.automation[0].parameter = "missing";
    reject({}, PatchError::unsupported_update);
    patch = example();
    patch.automation.push_back(patch.automation.front());
    reject({}, PatchError::invalid_field);
    patch = example();
    patch.controls.push_back({"fade", SourceKind::constant});
    reject({}, PatchError::invalid_field);
}
void smoothing_preserves_position_on_retarget()
{
    Smoother smooth;
    smooth.reset(0);
    check(smoothing_frames(0.01, {48000, 1, 17}) == 480U);
    check(!smoothing_frames(-1, {48000, 1, 17}));
    check(smooth.retarget({1, {Smoothing::linear, 4}}) == Status::ok);
    check(smooth.next() == 0);
    check(smooth.retarget({std::numeric_limits<double>::infinity()}) == Status::invalid_parameter);
    check(smooth.next() == 0.25);
    check(smoothing_frames(1, {0, 1, 17}).error() == Status::invalid_sample_rate);
    check(smoothing_frames(std::numeric_limits<double>::infinity(), {48000, 1, 17}).error() ==
          Status::invalid_parameter);
    check(smoothing_frames(100000, {48000, 1, 17}).error() == Status::invalid_parameter);
    check(smooth.retarget({0, {Smoothing::exponential, 2}}) == Status::ok);
    check(smooth.next() == 0.5);
    check(std::abs(smooth.next() - 0.03792909001) < 1e-8);
    check(smooth.next() == 0);
    check(smooth.retarget({1, {Smoothing::linear, 0}}) == Status::ok && smooth.next() == 1);
    auto p = example();
    p.automation.clear();
    p.events = {{0, {"vol"}, "gain", 0}, {1, {"vol"}, "gain", 1, {Smoothing::linear, 4}}};
    auto player = RenderInstance::create(compile_graph(p, builtin_catalog()).plan).value();
    auto samples = *player.process(6)->channel(0);
    check(samples[1] == 0 && samples[3] == -0.5F && samples[5] == 1);
}
} // namespace
int main()
try
{
    lanes_hold_and_override_events();
    enforces_lane_budgets_and_ownership();
    smoothing_preserves_position_on_retarget();
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
