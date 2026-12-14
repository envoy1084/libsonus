# Render a sine wave

Build with the [release preset](platforms.md). The executable lives at `build/release/sonus` with Ninja. An installation puts it in the configured binary directory. Use `--help` or `--version` alone, or after `tone`.

```sh
build/release/sonus tone --frequency 440 --rate 48000 --frames 48000 --gain 0.1 --out tone.wav
build/release/sonus tone --frequency 220 --duration 3 --channels 1 --out low.wav
```

| Option | Default | Accepted input |
| --- | --- | --- |
| `--out` | Required | New file in an existing directory |
| `--frequency` | 440 | Positive finite Hz below half the rate |
| `--rate` | 48000 | Integer Hz between 8000 and 384000 |
| `--channels` | 2 | 1 or 2 |
| `--gain` | 0.1 | Linear peak amplitude between 0 and 1 |
| `--block-size` | 512 | 1 through 1048576 frames |
| `--frames` | Derived | Positive integer fitting the [RIFF limit](wav.md) |
| `--duration` | 1 | Positive seconds rounding to at least one frame |

Choose either frames or duration. Duration rounds to the nearest frame with halfway cases rounded up. Use frames to request an exact length. Each flag takes a separate value and can appear only once.

The first example produces 48000 frames and 192000 bytes of PCM plus the 44-byte header. Use `afinfo tone.wav` on macOS or `python3 -c 'import wave; print(wave.open("tone.wav").getparams())'` with Python 3.12 to inspect it. Start playback at a comfortable volume. A reference tone has no fade, so a cut partway through a cycle can click.

## Completion and errors

The CLI checks the requested size before creating a temporary sibling. After finalization and close, it creates a hard link at the requested name and removes the temporary name. This protects an existing destination even if another process created it during the render. Use a directory on a filesystem supporting hard links. The command reports an output error if publication fails. It does not promise durability after a power loss.

An interrupt or termination request is checked between blocks and before publication. Ordinary failures and handled cancellations clean up the temporary file. A forced kill or failed cleanup can leave a hidden `.sonus-*.tmp` sibling.

Successful summaries go to standard output. Errors go to standard error.

| Exit | Meaning |
| --- | --- |
| 0 | Success |
| 1 | Internal error |
| 2 | Invalid syntax, missing option or conflicting options |
| 3 | Unsupported format, parameter or length |
| 4 | File creation, write, close or publication failure |
| 130 | Render cancelled |

## Inspect built-in processors

Run `sonus catalog` to list IDs and `sonus catalog describe sonus.effect.gain` for details. Append `--json` to either command for [structured metadata](catalog.md). Invalid syntax returns 2 and an unknown node returns 3.

## Render a patch

Run `sonus render examples/tone.sonus.json --out patch.wav --json`. See [render options and reports](rendering-cli.md).

## Check a patch before playback

Run `sonus validate FILE` for diagnostics. Use `sonus inspect FILE --plan --memory` to see the active schedule and aligned buffer offsets. Both accept `--strict`, `--json`, `--unique`, `--block-size N` and `--max-scratch BYTES`. See [graph validation](graph-validation.md) for the reporting contract.
