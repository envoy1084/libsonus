# PCM16 delivery

The offline writer accepts mono or stereo planar float32 blocks and streams a canonical 44-byte RIFF/WAVE header and interleaved little-endian signed 16-bit frames. Stereo stores left before right. The conversion uses a fixed 4096-byte scratch buffer regardless of duration.

Clamp finite samples to [-1, 1], multiply by 32768, round halfway values away from zero and cap at 32767. This maps negative and positive full scale to -32768 and 32767. The report counts individual samples outside [-1, 1] before conversion. Nonfinite samples fail the export. There is no dither, normalization or automatic fade.

Preflight the declared count before opening a destination. The RIFF size is 36 plus payload bytes and must fit an unsigned 32-bit field. A stereo render therefore supports up to 1,073,741,814 frames. Float32 storage sizes from the render specification do not describe encoded sizes.

The writer borrows a new seekable binary stream. It reserves the header and finalizes it only after receiving the declared frame count. Any failed payload write invalidates the writer. Check both finalization and closing the owning stream before publishing a file. Keep all of this work outside audio callbacks.
