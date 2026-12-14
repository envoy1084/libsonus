# Render contract

A frame holds one sample per channel at the same instant. A stereo frame occupies eight bytes of raw float32 audio. Audio levels use linear amplitude. Keep intermediate values unclipped.

Validate a `sonus::RenderSpec` before preparing storage. The initial offline profile accepts whole sample rates of 8,000 through 384,000 Hz, one or two channels, and block capacities of 1 through 1,048,576 frames. This covers common speech and music rates and bounds one stereo block at 8 MiB. These are library limits, independent of hardware support. Validation returns the first invalid field in declaration order. Use the status code to label the field in the caller's diagnostics.

`RenderSpec::sample_bytes` accepts longer stream lengths and checks for overflow of the raw byte count before multiplication. It excludes padding and file headers. A zero-length stream requires zero sample bytes. The channel count must still be valid.

Use a 64-bit `FrameIndex` for an absolute position and a 32-bit `FrameCount` for a single operation. Advance by the actual processed count. A failed advance leaves the position untouched. Convert nonnegative seconds to the nearest absolute frame with halfway values rounded up after checking range. Avoid accumulating individually rounded durations.

A block covers [start, end). An empty block leaves time unchanged. It does not signal end of stream. A finite render stops at the requested length, processing a short final block when needed. Reset returns position to zero. The timeline does not reset between blocks.

Offline export uses a [streaming PCM16 WAV writer](wav.md).
