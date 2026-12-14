# Editable sound patches

The [stereo example](../examples/tone.sonus.json) routes a 440 Hz sine with amplitude 0.5 through a gain of 0.2. Its expected peak is 0.1. The document describes sound. A host decides how many frames to render and how to divide blocks.

## Version 1

Use UTF-8 JSON and the [Draft 2020-12 schema](../schemas/patch-v1.schema.json). CMake installs the schema under share/sonus/schemas. Include `<sonus/patch/patch.hpp>` for the owning C++ records. Each patch declares sample_rate in Hz and channels for all audio ports. Store the seed as an unsigned decimal string from "0" through "18446744073709551615" without leading zeroes. This preserves all bits through JavaScript. Version 2 writes frame positions as decimal strings and also accepts safe unsigned JSON integers.

- The root version describes the document. Each node has a separate [processor version](catalog.md). Neither identifies the renderer build.
- Node IDs are unique and start with a lowercase ASCII letter. Other characters can be lowercase ASCII letters, digits or underscores. Labels can change without changing references.
- Endpoints use node.port. Connect an output to an input. The final output is an explicit audio endpoint. Preserve node order for editing and connection order for routing. Object member order has no meaning.
- Parameter numbers use [catalog units](parameters.md). An absent key inherits the revision default. Explicitly specifying that same value records an edit. An omitted parameters object is equivalent to an empty one.
- Optional metadata and extensions are inert objects. Each extension key has at least two dot-separated ID segments. Unknown optional values survive edits. Keep executable content, external file references and required features out of these objects.

The schema checks structure. Numeric seed overflow, duplicate names, node identity, port lookup and processor constraints need semantic checks. The [invalid connection](../tests/fixtures/patches/invalid-connection.json) should fail at /connections/0/to because volume.out is an output. Graph compilation must still check cycles, required inputs, reachability and budgets.

With Python jsonschema and Node.js available at configure time, CTest runs patch_schema and patch_seed. Neither tool is needed by the library.

## Read a patch

Include `<sonus/patch/reader.hpp>`. Build the registry once on the control thread. Pass it to `read_patch(text, registry)` for memory or `load_patch(path, registry)` for files. Both return an expected result. Success owns a patch and migration log. Failure returns the first error code, field path and message. Allocation failure can throw. Neither function creates processors.

```cpp
auto catalog = sonus::builtin_catalog();
auto loaded = sonus::load_patch("examples/tone.sonus.json", catalog);
if (!loaded) {
  std::cerr << loaded.error().path << " " << loaded.error().message << '\n';
  return 1;
}
const auto& patch = loaded->patch;
std::cout << patch.nodes.size() << " nodes\n";
```

This example also needs `<iostream>`. Run it from the source tree. Parameter validation uses the document rate and channel count with one frame. Block-dependent constraints still need host validation.

Pass a third argument of type PatchLimits to change the defaults.

| Limit | Default |
| --- | ---: |
| Input bytes | 1048576 |
| Nested containers including root | 32 |
| Decoded UTF-8 bytes per key or string | 16384 |
| JSON values including containers | 32768 |
| Nodes | 1024 |
| Connections | 4096 |

The reader caps bytes at 16 MiB and depth at 64 even for larger settings. File reads stop after at most one excess byte. The lexer can buffer a token up to the document byte budget. String limits apply on token delivery before insertion. Duplicate decoded keys fail. JSON integers must fit signed or unsigned 64-bit storage. Decimal numbers and processor controls use finite doubles. Store exact large identifiers as strings.

Error paths start at the empty root and use slash-separated segments with ~0 and ~1 for tilde and slash. For display safety, paths replace nonprintable and non-ASCII bytes with question marks and stop at 192 bytes. Messages omit untrusted source excerpts. Treat paths as diagnostic hints. A successful read does not establish that a complete graph can run.

## Write and migrate

Include `<sonus/patch/writer.hpp>`. After the read example, edit the gain and save a copy.

```cpp
auto edited = patch;
edited.nodes.at(1).parameters["gain"] = 0.4;
auto saved = sonus::save_patch("edited.sonus.json", edited, catalog);
if (!saved) {
  std::cerr << saved.error().path << " " << saved.error().message << '\n';
  return 1;
}
```

Use `write_patch(edited, catalog)` for an in-memory UTF-8 string. Serialization uses sorted object keys, ordered arrays and one trailing newline. Reading then rewriting preserves patch values and produces stable bytes for this build. Whitespace, original number spellings and object order can change. The format makes no cross-language canonicalization guarantee. C++ equality compares stored fields, including the compact metadata and extension strings returned by the reader.

The writer expects a trusted in-memory model. It checks the completed document with the same reader limits before saving. An existing destination is replaced by renaming a closed sibling file. Validation, write, close and rename errors leave the previous file alone. This assumes a filesystem with atomic same-directory replacement. Concurrent writers can replace each other's edits. A process kill can leave a temporary file. The API provides no power-loss durability guarantee.

The reader upgrades the [synthetic version 0 fixture](../tests/fixtures/patches/legacy-v0.json) in memory. Missing gain on a revision 1 gain node becomes an explicit 0.25. Authored gain stays unchanged. Inspect `loaded->migrations` before saving. The writer preserves versions 1, 2 and 3. Use version 2 or later for [events](events.md). Version 3 adds [automation](automation.md) and event smoothing. See the [schema](../schemas/patch-v3.schema.json).

An unsupported schema or processor revision fails without guessing an alternative. Required information must use a supported schema and registered revision. Unknown optional extensions remain inert. Retire a supported revision only after documenting a migration and checking its audible defaults against a reference. The synthetic fixture supplies no compatibility promise for other pre-release documents.
