# Process one audio block

Include `<sonus/processing/builtins.hpp>`. Create processors on the host control thread. The factories return unique ownership and may throw on allocation failure. The host owns the buffers and any aligned scratch storage. Destroy processors on the control thread when processing has stopped.

```cpp
auto sine = sonus::make_sine({440, 0.1});
auto gain = sonus::make_gain({0.5});
sonus::RenderSpec spec{48000, 2, 512};
if (sine->prepare(spec) != sonus::Status::ok ||
    gain->prepare(spec) != sonus::Status::ok)
  return 1;
auto buffer = sonus::PreparedBuffer::create(spec);
if (!buffer)
  return 1;
auto block = buffer->block();
if (sine->process({0, block}) != sonus::Status::ok)
  return 1;
std::array inputs{block.read()};
if (gain->process({0, block, inputs}) != sonus::Status::ok)
  return 1;
```

The example also needs `<array>` and `<sonus/audio/prepared_buffer.hpp>`. Sine takes Hz strictly between zero and half the rate and peak amplitude from 0 to 1. Gain takes a linear factor from 0 to 4. Gain leaves headroom above unity intact. Keep inputs finite and within the representable range after scaling.

## Lifetime and errors

- Constructed instances start unprepared. Each successful prepare starts fresh. Any failed prepare leaves the instance unprepared. Change immutable settings by constructing a new instance.
- Reset is a control-thread operation. It restarts prepared state without changing configuration. It does nothing before preparation. Both built-ins reset in constant time.
- Serialize all calls on each instance. Independent instances have independent state. Only process belongs in the audio callback. Built-ins perform one virtual render call per nonempty block and no allocation, locking or I/O there.
- Origin is the absolute first frame. Its exclusive end must fit FrameIndex. Origin does not seek the oscillator. Only successfully rendered frames advance it.
- Supply one output and the advertised number of inputs, zero or one. Slice every block to the same active length with subblock. Empty calls check format and ports but skip scratch and rendering. Each view expires at return. Keep scratch separate from audio and pass the byte count and power-of-two alignment from info.
- Use disjoint storage or, when allowed, exactly matching planes. On error the host wrapper clears the full output, including aliased samples. Validation errors skip dispatch. A custom renderer that fails after changing internal state must document recovery. The private reference oscillator retains its own unchanged-output guarantee.

Latency and finite tails are measured in frames. Tail describes residual sound after excitation stops. The free-running sine is a source with no residual tail. Both built-ins report zero latency, no tail and zero scratch. Other tail kinds are finite, infinite and unknown.
