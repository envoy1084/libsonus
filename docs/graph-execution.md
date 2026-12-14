# Render in memory

Compile once on the control thread. Create one instance per playback or export. Each instance keeps the plan alive and owns its processors and aligned arena. The original patch and catalog may go out of scope. Keep any custom factory code loaded.

```cpp
#include <sonus/graph/render_instance.hpp>

int main() {
  auto registry = sonus::builtin_catalog();
  auto loaded = sonus::load_patch("examples/tone.sonus.json", registry);
  if (!loaded)
    return 1;
  auto compiled = sonus::compile_graph(loaded->patch, registry, {.block_size = 257});
  auto instance = sonus::RenderInstance::create(compiled.plan);
  if (!instance)
    return 1;
  auto audio = instance->process(257);
  if (!audio)
    return 1;
  auto left = *audio->channel(0);
  return left[1] > 0 ? 0 : 1;
}
```

Preparation binds full-capacity views and checks factories, input layout, latency, tail, scratch and in-place requirements. A conservative plan may reserve extra scratch or disable aliasing. A failure returns a status and, when available, the operation slot from the [plan](graph-compilation.md). Destruction releases partial preparation. Serialize calls on each instance. Create, reset, move and destroy it outside the audio callback.

Process accepts zero through the configured block capacity. Each processor sees the absolute frame origin. Empty calls return an empty view without dispatch. Oversize or overflowing requests fail before dispatch. A successful call advances position by exactly the requested frame count. The result borrows one planar output bus until the next call, reset or destruction. Consume or copy it before then.

The built-in path uses no allocation, locking, file I/O or registry lookups in process. A custom factory must honor the [processor contract](processing.md). Multiple drivers on a declared sum port accumulate in authored order. An unconnected optional input receives silence. Both cases require an in-place-capable processor to use the fresh output as input staging. The built-in gain requires exactly one driver.

If a processor fails, the instance clears the active final output and returns the processor status. The position stays at the last completed block. Inspect failed_slot to locate the failing operation. Further calls return reset_required until reset restarts every processor at frame zero. Passing true as the second create argument enables debug poisoning of retired storage.
