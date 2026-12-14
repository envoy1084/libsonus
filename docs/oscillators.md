# Reference sine

The internal reference tone starts at phase zero. It emits the current sample, then advances by frequency divided by sample rate in cycles. Phase wraps once per cycle and persists across blocks. Reset returns to phase zero. A zero-length call consumes no time.

Frequency must be finite and strictly between zero and half the sample rate. Linear peak amplitude must be finite and in [0, 1]. Mono and stereo share one phase accumulator. Stereo duplicates the mono signal. A mismatched channel count or oversized block leaves the samples and oscillator state unchanged.

At 48 kHz, 12 kHz advances by one quarter cycle per frame. At half amplitude the expected sequence is 0, 0.5, 0, -0.5 within 0.000001. On a fixed build, changing how the caller partitions a render preserves the sequence. Different math libraries may round differently.
