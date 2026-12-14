# Audio working memory

```sh
build/debug/sonus inspect examples/tone.sonus.json --memory
build/debug/sonus inspect examples/tone.sonus.json --memory --unique --json
build/debug/sonus validate examples/tone.sonus.json --block-size 257 --max-scratch 2176
```

Each scheduled operation produces one logical buffer. Every channel has a separate float plane. Round each plane up to a multiple of 64 bytes at maximum block capacity. For 257 frames a plane occupies 1088 bytes. Stereo needs 2176 bytes, even for a short final call.

The compiler tracks the last reader of each output. A processor can overwrite its only input when its descriptor permits exact in-place processing and it is the last reader. All other outputs take a free buffer or a fresh one. Buffers retire after the operation finishes. The final output stays live until the host consumes it. In the JSON report a last read equal to the operation count means the output is pinned.

Use `--unique` or `BufferMode::unique` for a separate buffer per operation. The default reuses buffers. At 512 frames the stereo example uses 4096 audio bytes with reuse and 8192 with unique buffers. The reported savings compare aligned storage for these two modes.

Each playback instance needs its own arena. The internal arena allocates once before processing and supplies borrowed blocks. Their samples are valid until reuse or arena destruction. Optional debug poisoning writes quiet NaNs to each retired region. No buffer clearing or allocation is needed to bind a shorter block. The serial schedule shares a scratch region sized for the largest processor request and aligned for the strictest one. Supported scratch alignments are powers of two through 4096 bytes.

The budget includes audio, alignment padding and processor scratch. It excludes plan metadata, allocation overhead and persistent processor state. A failure returns no plan. A successful compile computes sizes without reserving audio memory. Allocation can still fail during preparation. Event slots have a separate limit.

The tests run real sine and gain blocks with a test-only summing operation. Use the [render command](rendering-cli.md) to compare WAV exports with and without reuse.
