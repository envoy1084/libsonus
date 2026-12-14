# Reproducible draws

Prepare a key once for each persistent node ID and stream tag.

~~~cpp
const sonus::RandomStream height(sonus::RandomKey::derive(42, "ocean", "height"));
auto level = height.uniform({10000, 2});
~~~

Revision 1 uses Philox4x32 with ten rounds. The key is FNV-1a 64 over the little-endian seed and two length-prefixed UTF-8 byte strings, node ID then stream tag. Each length is an unsigned 64-bit little-endian byte count. The offset is 14695981039346656037 and the multiplier is 1099511628211. Arithmetic wraps modulo 2^64. Keys can collide. Use this for sound, never for secrets.

Use the project frame or persistent event index as the unsigned 64-bit draw index. Give timing, intensity and direction distinct slots or tags. Node order, label changes and unrelated draws have no effect. A new ID, seed or tag selects another key. The stream has no cursor. The last index is valid. Callers must reject overflow before advancing it.

The key words are low then high. Counter words are index low, index high, unsigned 32-bit slot and retry number starting at zero. The first result word supplies uint32. The second supplies the upper half of uint64. These conversions share a draw. Uniform takes the top 24 bits divided by 2^24. Bipolar doubles that value and subtracts one. Uniform open adds half a step to the top 23 bits before dividing by 2^23. Bounded rejects zero bounds and values below 2^32 modulo the bound, then takes the remainder. After 64 failed attempts it returns retry_limit.

Keep revision 1 stable for existing sounds. A processor that changes this mapping must use a new processor revision. See the [reference fixture](../tests/fixtures/random/reference-v1.json), [Random123 known answers](https://github.com/DEShawResearch/random123/blob/main/tests/kat_vectors) and [upstream terms](https://github.com/DEShawResearch/random123/blob/main/LICENSE). Sonus implements the arithmetic locally.

## Generate a pattern

The [seeded example](../examples/seeded-pattern.sonus.json) stores eight generated pulses as editable events. Start with the stepped gain patch and use the following code before saving. Each beat lasts 6000 frames at 48 kHz. Changing a saved seed alone leaves the baked event values intact. Run the generator again to choose new levels.

~~~cpp
patch.seed = 42;
const sonus::RandomStream level(
    sonus::RandomKey::derive(patch.seed, "volume1", "pulse_level"));
patch.events.clear();
for (sonus::FrameIndex beat = 0; beat < 8; ++beat) {
  patch.events.push_back({beat * 6000, {"volume1"}, "gain",
                          0.1 + 0.6 * level.uniform({beat})});
  patch.events.push_back({beat * 6000 + 3600, {"volume1"}, "gain", 0});
}
~~~
