# Macros and modulation

A macro gives one name to a change that can affect several parameters. In the [macro patch](../examples/macro.sonus.json), intensity moves pitch from 220 to 880 Hz and gain from 0.1 to 0.9. At 0.5 the pitch is 440 Hz and gain is 0.5. The separate movement macro controls oscillator amplitude.

~~~sh
sonus inspect examples/macro.sonus.json --macro intensity=0.5 --controls --json
sonus render examples/macro.sonus.json --macro intensity=0.2 --out soft.wav
sonus inspect examples/vibrato.sonus.json --controls --frame 2400 --json
~~~

Use one --macro ID=VALUE per override. The CLI leaves the source file unchanged. In C++, set GraphOptions::macro_values before compiling. An override takes priority over the saved value, then the default. Every value must fit the macro's declared range, which defaults to 0 through 1.

## Sources

Each route names a source ID and a target such as oscillator.frequency. Macros and constants expose id.value. The [vibrato](../examples/vibrato.sonus.json) and [tremolo](../examples/tremolo.sonus.json) examples use a 5 Hz sine. A sine starts at 0.5 and a triangle at 0 when phase is zero. Both produce values from 0 to 1. Phase is in cycles in [0, 1). Their id.rate in Hz must stay above zero and below half the sample rate. The rate advances phase after each sample.

The [seeded example](../examples/seeded-modulation.sonus.json) combines a triangle with sample_hold. Each held value comes from the patch seed, source ID and integer frame divided by period. The period is in frames. The output changes without interpolation and cannot itself receive routes or automation.

A lane ID reads its target's resulting signal. Macros, constants and ordinary parameter values are normalized across their declared ranges. For an oscillator control, downstream routes receive its waveform. Control dependencies run before audio. A route cannot read audio or form an instantaneous cycle.

## Evaluation order

1. Apply events and their [smoothing](automation.md) to the base. An automation lane takes over at its first point.
2. Apply at most one replacement. A mapping implies replacement unless mode is explicit. Linear mapping interpolates between minimum and maximum. Logarithmic mapping requires positive endpoints. Swap the endpoints to invert either mapping. A replacement cannot share its target with a lane.
3. Apply additions, then multiplications. Within each group, sort by route ID. The default mode without a mapping is add. Each contribution is offset + depth × input. Bipolar polarity converts input x to 2x − 1 first. Additions use target units. Multiplications use a dimensionless factor.
4. Check the final value before the processor consumes it. All routes to a target must agree on policy. The default rejects potentially unsafe ranges at compile time. This conservative check considers the full source range, even when a particular setting is safe. Explicit clamp limits finite results to legal values and counts each affected target frame in control_saturations. No extra smoothing follows modulation.

## Inspection and cost

Use --plan for dependency order and --memory for storage. A controlled target needs one double per frame of block capacity. Default graph limits allow 1024 sources and 4096 routes. The trace defaults to off. Set GraphOptions::trace_frame or use --controls to capture one frame, with one entry per target and one per route, up to 4096 entries by default. The CLI replays from zero through the requested frame, so distant frames cost more time. It defaults to frame zero.

RenderInstance::control_trace() borrows the capture until reset or destruction. A target row shows base, authored and effective values. A route row shows normalized input, contribution and running result. The JSON report groups these rows by target. For example, at frame 2400 the vibrato adds 6 Hz to 440 Hz.
