# Planar audio and ownership

Prepare a buffer once on a control thread. Each channel starts on a 64-byte boundary and stores consecutive float32 samples. The owner zeroes storage at creation. Padding between channels is private. A subblock can start at any frame, so never assume that a slice remains aligned.

```cpp
#include <sonus/audio/prepared_buffer.hpp>

int main() {
  const sonus::RenderSpec spec{
      .sample_rate = 48'000, .channels = 2, .max_block_size = 512};
  auto owner = sonus::PreparedBuffer::create(spec);
  if (!owner)
    return 1;

  auto region = owner->block().subblock(128, 127);
  if (!region)
    return 1;

  region->clear();
  auto right = region->channel(1);
  if (!right)
    return 1;

  (*right)[0] = 0.5F;
  const sonus::ReadBlock input = region->read();
  return input.channel(1)->front() == 0.5F ? 0 : 1;
}
```

## Borrowing rules

- `PreparedBuffer` owns storage and can only be moved. Existing views follow the storage to its new owner. Replacing or destroying the owning allocation invalidates all of its views. The moved-from owner has no channels or frames.
- `AudioBlock` borrows writable samples. Use `read()` or take a block from a const owner to get a `ReadBlock`. A const view object alone does not make its writable samples read-only.
- `channel(index)` checks the channel number and returns a span inside a result. Copy the span before the result expires. Check sample indices against the span length before using the subscript operator.
- `subblock(offset, length)` counts frames relative to the current view. A zero-length view at the end is valid. No slices change audio until the caller writes or clears samples.
- Preparing, replacing and destroying owners belong outside the audio callback. Taking views, binding existing spans, checking overlaps and clearing regions require no allocation. Do not read and write shared samples concurrently without coordination.

## External buffers

For planar host audio, pass an array of one or two spans to `AudioBlock::bind` or `ReadBlock::bind`. Each span describes the active contiguous samples of one plane. The planes can live in separate allocations. The caller owns the underlying samples and must keep them alive. Interleaved input requires conversion first.

Binding rejects mismatched plane lengths, overlapping channels and frame counts above the block limit. Between input and output, call `validate_io` before processing. Both blocks must have the same frame and channel counts. Fully disjoint buffers and exact channel-for-channel in-place buffers pass. Shifted, partially shared or swapped overlapping channels fail. An algorithm that needs separate storage must impose that extra restriction itself.
