# Offline playback and exact loops

Export a section or repeat the first two pulses of the [loop example](../examples/loop.sonus.json).

~~~sh
sonus render examples/seeded-pattern.sonus.json --start-frame 6000 --frames 12000 --out section.wav
sonus render examples/loop.sonus.json --loop-start 0 --loop-end 12000 --duration 2 --out loop.wav --json
~~~

Both loop flags are required together. Start defaults to the loop start or zero. An explicit start before the loop plays an introduction once. Start and loop start must both precede loop end. Length counts delivered audio only.

## C++ host

Include `<sonus/timeline/transport.hpp>` and pass a compiled plan.

~~~cpp
auto player = sonus::Transport::create(plan);
if (!player)
  return 1;
if (player->set_loop(sonus::LoopRegion{3, 10}) != sonus::Status::ok ||
    player->seek(3) != sonus::Status::ok)
  return 1;
player->play();
auto audio = player->process(19);
if (!audio)
  return 1;
~~~

Choose a block capacity of at least 19 for this example. The [frame trace](../tests/fixtures/timeline/transport-trace.json) shows two wraps and a next project position of 8. Each transport owns an independent instance and one prepared output block outside the graph scratch budget. Serialize calls. Read the borrowed audio before processing again or destroying the transport.

| Action | Result |
| --- | --- |
| Create | Stopped at zero |
| Play | Start or resume at the current project frame |
| Pause | Preserve processor state and the project clock |
| Stop | Reconstruct the loop start or zero and stop |
| Reset | Stop at zero, remove the loop and clear session counters |
| Seek | Reconstruct the state before the requested frame, preserving playback mode |
| Set loop | Keep the current position. Reject empty, reversed or already ended regions |
| Set loop to std::nullopt | Continue without further wraps |

Successful process calls advance rendered_frames, including silence delivered while paused or stopped. Only playback advances project_frame. Zero frames leave both clocks unchanged. Each successful seek, stop, reset, loop edit or wrap changes generation. Hosts should discard queued commands whose generation is stale.

Loops use [start, end). A wrap restores the exact state before start, even when end coincides with the end of a request. Start events run on the next sample of each traversal. End events stay outside the loop. The JSON transport report gives the next project frame as decimal text, rendered frames, generation and wrap count. Applied [events](events.md) and splits count delivered playback across traversals. Pending counts entries remaining at the current project cursor, including entries outside the loop.

## Costs and recovery

Each seek or wrap resets processors and replays the prefix from zero, discarding the audio. The cost grows with the start frame. Keep this off a real-time thread. TransportOptions limits wraps per call to 4096 by default. Exceeding that limit leaves state intact. Reduce the block size to continue. A cancellation predicate runs between replay blocks and output spans. After interrupted or failed processing, reset or successfully seek before resuming.

Exact replay can click at mismatched waveform boundaries. Continuous effect tails, crossfades, cached checkpoints and live command delivery are outside this offline API.
