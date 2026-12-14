# Check a graph

Run `build/debug/sonus validate examples/tone.sonus.json --json`. Omit `--json` for text. Use `--strict` to reject warnings. The default block capacity is 512 frames. Override it with `--block-size N` and the scratch budget with `--max-scratch BYTES`.

The file reader reports the first malformed field. In C++ call `sonus::validate_graph(patch, registry, options)` from `<sonus/graph/validation.hpp>` after editing a typed patch. The graph checks use the requested block capacity and borrow the registry only for compilation. No processor factory runs during validation.

Connections require a known source output and destination input of the same kind and compatible channel count. A required input must have a driver. A single-source input rejects competing drivers. Duplicate routes always fail. Conversion and mixing require explicit support. No built-in accepts multiple sources yet.

The compiler walks backward from the audio output and required side effects. A disconnected branch stays in the project and gets a warning. Validation still checks its ports and settings. Only active nodes contribute to operation and event totals.

GraphLimits defaults to 1024 nodes, 4096 routes, 1024 operations, 65536 event slots, 64 MiB of working memory and 64 diagnostics. The compiler checks the exact [aligned memory layout](graph-memory.md) after scheduling. Use `--unique` to budget a separate buffer per operation and per control target. CPU cost and persistent processor state are outside the scratch budget.

The report counts errors and warnings even after the diagnostic cap. Each diagnostic carries a patch error, a suggested fix and applicable endpoint or related route. Paths refer to the original document. JSON valid reflects errors. Accepted also accounts for strict mode. Exit codes are 0 for accepted, 2 for command syntax, 3 for rejection and 4 for file errors.
