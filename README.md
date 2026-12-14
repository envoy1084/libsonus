# libsonus

A C++23 library for editable procedural sound. The static target `sonus::core` validates render formats and provides aligned audio buffers with checked views. An internal [reference sine](docs/oscillators.md) exercises the processing contract.

## Build and check

Use CMake 3.23 or newer and a C++23 toolchain. Run these commands at the repository root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The tests cover render arithmetic, audio storage and both installed and embedded consumers. See [its CMake project](tests/consumer/CMakeLists.txt) and [its caller](tests/consumer/main.cpp) for the installed API. When embedding the source with `add_subdirectory`, link the same `sonus::core` target.

## Direction

The planned renderer accepts a versioned sound program. A person, editor or optional AI tool can edit that program. Audio playback should work offline without inference. The local research workspace is excluded from Git. Its entry point is `research/README.md` on the planning machine.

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
