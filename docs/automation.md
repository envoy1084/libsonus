# Automation and smoothing

Run a [fade](../examples/fade.sonus.json), a [pitch sweep](../examples/pitch-sweep.sonus.json) or a [synthetic chirp](../examples/synthetic-chirp.sonus.json).

~~~sh
sonus render examples/pitch-sweep.sonus.json --out sweep.wav
sonus render examples/synthetic-chirp.sonus.json --frames 10561 --out chirp.wav
~~~

Set patch version to 0 and add an automation array. Each lane names an id, node and parameter. Use the parameter's native units. Points require a frame and value. A point's optional curve describes its outgoing segment.

| Curve | Value between points |
| --- | --- |
| step, the default | Hold the left value |
| linear | Interpolate in physical units |
| exponential | Interpolate logarithms of strictly positive endpoints |

The compiler sorts points by frame. At ties the last authored point wins. Every point must lie in the target domain. A lane needs at least one point. One lane owns each target. The defaults allow 1024 lanes and 65536 points in total, subject to document limits. Long frame positions use the same decimal string rules as [events](events.md).

Events change the base value. Before the first point, the base is audible. The first point takes ownership at its exact frame. Each endpoint uses its stored value. The last point holds indefinitely. Seek and loop replay restore oscillator phase and control state. A frequency value sets the phase increment after producing that sample.

## Smoothing a step

Add an optional smoothing object to a version 0 event.

~~~json
{"frame":"1200","node":"volume1","parameter":"gain","value":0.2,"smoothing":{"mode":"linear","frames":480}}
~~~

Without smoothing or with zero frames the change is immediate. A ramp of N frames starts at the current value and reaches the new value at frame start + N. Retargeting begins at the value due on that frame. Exponential smoothing uses a normalized five-time-constant response, so it can reach zero. Explicit automation bypasses smoothing.

## C++ processing

Use the installed automation headers for AutomationLane, Smoother and smoothing_frames. Seconds round to the nearest frame with ties up. ProcessContext borrows parameter blocks for one call. Each identifies a descriptor index and one double per active frame. Missing parameters use the processor's current scalar settings. A custom processor advertising continuous automation must consume those blocks.

The plan stores sorted segments. Each instance owns its cursors and smoothing state. The graph scratch budget includes one double plane per controlled target. Static settings use no control plane. Inspect memory with the CLI to see control bytes and the separate persistent state estimate.
