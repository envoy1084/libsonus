#include "check.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <limits>
#include <memory>
#include <optional>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/patch/reader.hpp>
#include <sonus/timeline/transport.hpp>

namespace
{
using namespace sonus;
std::shared_ptr<const RenderPlan> passage()
{
    auto catalog = builtin_catalog();
    auto patch = load_patch("examples/loop.sonus.json", catalog).value();
    patch.events = {{0, {"volume1"}, "gain", 0.125}, {3, {"volume1"}, "gain", 1}, {10, {"volume1"}, "gain", 0}};
    return compile_graph(patch, catalog, {.block_size = 32}).plan;
}
void wraps_exactly_and_preserves_pending_endpoint()
{
    auto plan = passage();
    auto reference = RenderInstance::create(plan).value();
    const auto continuous = *reference.process(32)->channel(0);
    auto player = Transport::create(plan).value();
    check(player.set_loop(LoopRegion{3, 10}) == Status::ok);
    check(player.seek(3) == Status::ok);
    const auto before = player.position();
    check(player.set_loop(LoopRegion{4, 4}) == Status::invalid_loop);
    check(player.seek(10) == Status::invalid_loop);
    check(player.position() == before && player.loop() == LoopRegion{3, 10});
    player.play();
    check(player.process(0)->frames() == 0 && player.position() == before);
    auto result = player.process(19).value();
    for (auto plane : {*result.channel(0), *result.channel(1)})
        for (std::size_t i = 0; i < plane.size(); ++i)
            check(plane[i] == continuous[3 + i % 7]);
    check(player.position() == TransportPosition{19, 8, before.generation + 2, 2});
    check(player.event_progress().applied == 3 && player.event_progress().pending == 1);
    check(player.process(2).has_value() && player.position().project_frame == 3);
    check(player.event_progress().applied == 3 && player.event_progress().pending == 2);
    check(player.set_loop(std::nullopt) == Status::ok);
    check(std::ranges::equal(*player.process(8)->channel(0), continuous.subspan(3, 8)));
    check(player.event_progress().applied == 5);
}
void pause_seek_and_restart()
{
    auto plan = passage();
    auto reference = RenderInstance::create(plan).value();
    auto continuous = *reference.process(32)->channel(0);
    auto player = Transport::create(plan).value();
    check(player.playback() == Playback::stopped);
    player.play();
    check(player.process(5).has_value());
    player.pause();
    check(player.playback() == Playback::paused);
    auto silence = player.process(4).value();
    check(std::ranges::all_of(*silence.channel(0), [](Sample x) { return x == 0; }));
    check(player.position().rendered_frames == 9 && player.position().project_frame == 5);
    player.play();
    check(std::ranges::equal(*player.process(7)->channel(0), continuous.subspan(5, 7)));
    check(player.seek(7) == Status::ok);
    check(std::ranges::equal(*player.process(9)->channel(0), continuous.subspan(7, 9)));
    check(player.stop() == Status::ok && player.position().project_frame == 0);
    player.play();
    check(std::ranges::equal(*player.process(12)->channel(0), continuous.first(12)));
    player.reset();
    check(player.playback() == Playback::stopped && player.position().rendered_frames == 0);
}
void bounds_work_and_recovers_after_cancellation()
{
    auto player = Transport::create(passage(), {.max_wraps_per_call = 1}).value();
    player.play();
    check(player.set_loop(LoopRegion{0, 7}) == Status::ok);
    auto previous = player.position();
    check(player.process(33).error() == Status::invalid_block_size && player.position() == previous);
    check(player.process(14).error() == Status::wrap_limit && player.position() == previous);
    check(player.process(13).has_value() && player.position().wraps == 1);
    auto interrupted = Transport::create(passage(), {.cancelled = []() noexcept { return true; }}).value();
    check(interrupted.seek(std::numeric_limits<FrameIndex>::max()) == Status::frame_overflow);
    interrupted.play();
    auto start = interrupted.position();
    check(interrupted.process(1).error() == Status::cancelled);
    check(interrupted.position() == start && interrupted.process(1).error() == Status::reset_required);
    interrupted.reset();
    check(interrupted.seek(200) == Status::cancelled);
    check(interrupted.process(1).error() == Status::reset_required);
    interrupted.reset();
    check(interrupted.process(1).has_value());
}
} // namespace
int main()
try
{
    wraps_exactly_and_preserves_pending_endpoint();
    pause_seek_and_restart();
    bounds_work_and_recovers_after_cancellation();
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
