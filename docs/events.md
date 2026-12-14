# Sample-accurate steps

Run the [stepped gain patch](../examples/stepped-gain.sonus.json) with the render command. Inspect its compiled slots with the following command.

~~~sh
sonus inspect examples/stepped-gain.sonus.json --plan --json
~~~

The [version 2 schema](../schemas/patch-v2.schema.json) adds an optional events array to version 1. Existing version 1 patches keep their format. To upgrade, set version to 2 before adding events. The writer stores absolute frame numbers as unsigned decimal strings. Input also accepts JSON integer tokens through 9007199254740991. The largest frame is 18446744073709551614 so its end still fits.

Each entry specifies frame, node ID, parameter ID and a finite value in the parameter's native units. The compiler checks the active target, sample update capability, automation flag and domain. Gain accepts 0 through 4. Sine frequency and amplitude accept sample updates. See [automation](automation.md) for smooth changes. Abrupt changes can click.

Frames use [start, end). Events at start run before its sample. At equal frames the document order wins, so the last assignment to a parameter takes effect. The compiler sorts the complete offline list once. No late insertion is possible. Empty calls preserve pending events. Reset restores initial settings and rewinds the list. Each instance has its own cursor. A failed update follows the [processor failure rules](graph-execution.md).

GraphLimits defaults to 65536 slots including reserved processor capacity. At most 256 updates share one frame. Any window of one block capacity admits 4096 events across 1024 distinct event frames. The compiler rejects excess work before rendering. Document byte and value limits also apply. Event metadata lives outside the audio scratch budget.

The JSON render timeline counts scheduled entries, applied updates, pending entries and interior processing splits. Splits depend on host boundaries. Equal-frame changes share a split. A host processor advertising sample-accurate updates must implement update with a descriptor index and value, and restore its initial values on restart.
