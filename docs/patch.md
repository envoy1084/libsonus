# Editable sound patches

The [stereo example](../examples/tone.sonus.json) routes a 440 Hz sine with amplitude 0.5 through a gain of 0.2. Its expected peak is 0.1. The document describes sound. A host decides how many frames to render and how to divide blocks.

## Version 1

Use UTF-8 JSON and the [Draft 2020-12 schema](../schemas/patch-v1.schema.json). CMake installs the schema under share/sonus/schemas. Include `<sonus/patch/patch.hpp>` for the owning C++ records. Each patch declares sample_rate in Hz and channels for all audio ports. Store the seed as an unsigned decimal string from "0" through "18446744073709551615" without leading zeroes. This preserves all bits through JavaScript. Future 64-bit frame positions follow the same rule.

- The root version describes the document. Each node has a separate [processor version](catalog.md). Neither identifies the renderer build.
- Node IDs are unique and start with a lowercase ASCII letter. Other characters can be lowercase ASCII letters, digits or underscores. Labels can change without changing references.
- Endpoints use node.port. Connect an output to an input. The final output is an explicit audio endpoint. Preserve node order for editing and connection order for routing. Object member order has no meaning.
- Parameter numbers use [catalog units](parameters.md). An absent key inherits the revision default. Explicitly specifying that same value records an edit. An omitted parameters object is equivalent to an empty one.
- Optional metadata and extensions are inert objects. Each extension key has at least two dot-separated ID segments. Unknown optional values survive edits. Keep executable content, external file references and required features out of these objects.

The schema checks structure. Numeric seed overflow, duplicate names, node identity, port lookup and processor constraints need semantic checks. The [invalid connection](../tests/fixtures/patches/invalid-connection.json) should fail at /connections/0/to because volume.out is an output. Graph compilation must still check cycles, required inputs, reachability and budgets.

With Python jsonschema and Node.js available at configure time, CTest runs patch_schema and patch_seed. Neither tool is needed by the library.
