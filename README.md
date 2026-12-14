# libsonus

A C++23 library for editable procedural sound. The first build exports a static library, the CMake target `sonus::core` and `sonus::version()`. Audio rendering is planned.

## Build and check

Use CMake 3.23 or newer and a C++23 toolchain. Run these commands at the repository root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The test installs into the build tree and builds a separate consumer. See [its CMake project](tests/consumer/CMakeLists.txt) and [its caller](tests/consumer/main.cpp) for the installed API. When embedding the source with `add_subdirectory`, link the same `sonus::core` target.

## Direction

The planned renderer accepts a versioned sound program. A person, editor or optional AI tool can edit that program. Audio playback should work offline without inference. The local research workspace is excluded from Git. Its entry point is `research/README.md` on the planning machine.

The public target requests C++23. Check each new standard library facility against the supported compiler and runtime matrix. C++26 builds are optional compatibility probes.
