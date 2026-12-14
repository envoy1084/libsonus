# Render a patch

From the project root, choose a new destination.

~~~sh
./build/sonus render examples/gain.sonus.json --out gain.wav --frames 48001 --block-size 257 --json
~~~

For patches with [macros](modulation.md), pass --macro intensity=0.25 or another declared ID and value. Successful JSON reports include macro_overrides and control_saturations.

The [gain example](../examples/gain.sonus.json) makes a 440 Hz stereo sine at amplitude 0.5 and multiplies it by 0.5. Expect a peak of 0.25 and 187 blocks. The last block holds 199 frames. Edit frequency to 660 and choose a different output name to hear the change. Start at low playback volume. An abrupt cut can click.

The [gain chain](../examples/gain-chain.sonus.json) gives the same result with three gains. The [silence example](../examples/silence.sonus.json) sets gain to zero.

## Options

The patch supplies sample rate and channels. The command compiles once, prepares a fresh [render instance](graph-execution.md) and streams one output bus to a [PCM16 WAV](wav.md). The tone command builds a single oscillator patch in memory and uses the same path.

- Use either `--frames N` for exact length or `--duration SEC` for seconds rounded to the nearest frame, with ties up. The default is one second. The result must contain at least one frame and fit classic RIFF.
- `--block-size N` sets the block capacity (default 512). `--max-scratch BYTES` limits planned working memory (default 64 MiB). `--unique` disables [buffer reuse](graph-memory.md).
- `--strict` rejects warnings before creating a file. Use [validate and inspect](cli.md) for diagnostics without exporting.
- `--out FILE` requires a new path. The [publication and cancellation rules](cli.md) also apply to patches.

## Reports

With `--json`, stdout contains one object. Check `success` and the exit code. Failures include an error code, message and operation slot when available. A graph can be accepted even if writing fails. Input file errors return 4. Invalid patches, lengths, nonfinite output and strict rejection return 3.

- The report identifies engine version, source and destination. Loaded patches include the current schema version, decimal seed string and format.
- `graph` includes validation diagnostics, error and warning counts, operation count, buffer mode and scratch bytes.
- Successful exports include `render` with frames, actual duration in seconds, block capacity, block count and last block length.
- `audio` measures samples before quantization. Peak is the largest absolute value. RMS uses all samples across all channels. Per-channel values follow output order. Peak dBFS is null for silence. Clipped samples count individual values outside the inclusive range from −1 to 1. The writer clamps them. A nonfinite sample aborts publication.

Use the [audio analysis tool](../tools/audio_report.py) to measure the encoded file separately.

See [offline transport](transport.md) for section exports, loop flags and the transport report. The [event guide](events.md) explains the timeline counters.
