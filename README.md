# libsonus

A C++23 library for editable procedural sound. The static target `sonus::core` validates render formats and provides aligned audio buffers with checked views. The native `sonus` command renders editable patches and a [reference sine](docs/oscillators.md) to a [PCM16 WAV file](docs/wav.md).

## Build and check

Use CMake 3.23 or newer and a C++23 toolchain. Run these commands at the repository root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The tests cover render arithmetic, buffers, synthesis, encoding and both installed and embedded consumers. Python 3.10 or newer enables independent CLI verification. See the [consumer project](tests/consumer/CMakeLists.txt) and [example caller](tests/consumer/main.cpp) for the installed API. When embedding the source with `add_subdirectory`, link the same `sonus::core` target.

For development, use the [toolchain setup and check commands](docs/platforms.md#developer-commands). Run `python3 tools/check.py quick` locally or `python3 tools/check.py full` for the native matrix.

## Render a tone

With a single-configuration build, run the following command in a directory where `tone.wav` does not exist.

```sh
./build/sonus tone --frequency 440 --rate 48000 --frames 48000 --gain 0.1 --out tone.wav
```

The result is one second of stereo audio. The command writes a file without starting playback. See the [CLI guide](docs/cli.md) for presets, duration, file behavior and exit codes.

## Render an editable patch

Run `./build/sonus render examples/gain.sonus.json --out gain.wav --json` from the project root. Edit the frequency in the [patch](examples/gain.sonus.json) and choose another filename to hear the change. See [render options and reports](docs/rendering-cli.md).

Rendering runs offline. The local research workspace is excluded from Git. Its entry point is `research/README.md` on the planning machine.

The public target requests C++23. Check each new standard library facility against the supported compiler and runtime matrix. C++26 builds are optional compatibility probes.

## Use an installed package

```sh
cmake --install build --config Release --prefix "$PWD/build/stage"
```

Set `CMAKE_PREFIX_PATH` to that prefix when configuring your application.

```cmake
find_package(sonus 0.1 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE sonus::core)
```

See [build profiles](docs/platforms.md) for presets, sanitizers and version compatibility. See [dependency boundaries](docs/dependencies.md) for the offline build.

See [render formats and frame arithmetic](docs/rendering.md) for the supported offline profile. The [buffer guide](docs/memory.md) includes a complete C++ example.

See [audio measurements](docs/analysis.md) and the [listening sheet](docs/listening.md).

Use the [processor API](docs/processing.md) to render a sine and apply gain in place.

List available processors with `./build/sonus catalog --json`. See the [catalog guide](docs/catalog.md).

Explore the [editable patch format](docs/patch.md) and the [stereo tone example](examples/tone.sonus.json).

Check a patch with `./build/sonus validate examples/tone.sonus.json --json`. See [graph validation](docs/graph-validation.md).

Inspect execution order with `./build/sonus inspect examples/tone.sonus.json --plan`. See [graph compilation](docs/graph-compilation.md).

Compare [working memory](docs/graph-memory.md) with `./build/sonus inspect examples/tone.sonus.json --memory` and the same command with `--unique`.

Use the [render instance](docs/graph-execution.md) to process an editable patch in memory.

Use [independent random streams](docs/randomness.md) for reproducible variation.

Render [sample-accurate gain changes](docs/events.md) with the [stepped patch](examples/stepped-gain.sonus.json).

Use [offline transport](docs/transport.md) to seek or loop a [seeded pattern](examples/seeded-pattern.sonus.json).

Explore [macros and modulation](docs/modulation.md) with [vibrato](examples/vibrato.sonus.json) or [seeded notes](examples/seeded-modulation.sonus.json).

Try [automation](docs/automation.md) with a [pitch sweep](examples/pitch-sweep.sonus.json).

## License

Copyright 2026 Vedant Chainani. Licensed under the [Apache License, Version 2.0](LICENSE). See [NOTICE](NOTICE). The vendored [nlohmann/json](third_party/nlohmann/LICENSE.MIT) retains its MIT license.
