# Inspect execution order

```sh
build/debug/sonus inspect examples/tone.sonus.json --plan
build/debug/sonus inspect examples/tone.sonus.json --plan --json --block-size 257
```

The [validator](graph-validation.md) and inspector use the same compiler. Include `<sonus/graph/compiler.hpp>` and call `sonus::compile_graph(patch, registry, options)` on the control thread. Failure returns diagnostics and a null plan. Success returns a shared immutable plan that owns its IDs and settings. Factory code must remain loaded. The compiler never invokes factories. The internal layout and debug dump can change between builds.

Each step has a zero-based slot and a [physical buffer](graph-memory.md). Use `--memory` for the allocation breakdown. Bindings identify the producing slot and port indices in declaration order. Parameter values include defaults in descriptor order. The output binding identifies the requested audio signal even when a required side effect runs later. Active processors need a factory, one audio output and zero or one audio input ports.

Nodes become ready when their last dependency is scheduled. A sorted ready set selects the smallest available instance ID. Reordering the nodes array preserves execution order. The incoming connections of each step keep their authored order, so reductions can combine samples in a reproducible sequence. A source shared by several branches runs once.

Cycles fail even on disconnected branches. The compiler walks unresolved predecessors iteratively and reports one closed loop of actual connections. Downstream consumers stay out of the loop. Warnings for unused nodes do not hide a cycle error when diagnostics are capped. Explicit delayed feedback is a future feature.
