# Build profiles

Use CMake 3.23 or newer with a C++23 compiler and matching standard library. The default static library runs offline. Set both `SONUS_BUILD_CLI=OFF` and `BUILD_TESTING=OFF` for a library-only build. Embedded projects skip the standalone test suite and default to the library alone. The core uses floating-point `std::from_chars` and C++23 exclusive stream creation. Python 3.10 or newer enables the additional command-line test.

| Target | Toolchain | Evidence |
| --- | --- | --- |
| macOS arm64 | Apple Clang 21, libc++, CMake 4.5.1 | Local debug, release, ASan and UBSan |
| macOS x86-64 | Apple Clang 21 | Cross-built on arm64. CLI and relocated SDK consumer linked. No runtime qualification. |
| Linux arm64 and x86-64 | GCC or Clang | Untested |
| Windows x86-64 | MSVC | Untested |

CMake must recognize C++23 for the compiler. C++26 is an optional local probe. No deployment minimum for older operating systems has been qualified.

For a Ninja build, choose `debug`, `release` or `sanitize` in all three commands.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug --output-on-failure
```

For Zed and other clangd editors, run `cmake --preset debug` once after cloning or deleting the build directory. The project’s `.clangd` reads `build/debug/compile_commands.json` for C++23 flags and include paths. Reconfigure after changing build settings. Restart the language server if diagnostics persist.

The sanitizer preset enables AddressSanitizer and UndefinedBehaviorSanitizer. Configuration rejects unsupported compiler families. Use GCC or Clang with Unix-style flags and installed sanitizer runtimes. Executables linking an instrumented static archive need the same sanitizer link flags. Use a regular release build for distribution.

Use the exact installed package version 0.0.1 for versioned requests during development. Use relative GNUInstallDirs destinations to keep installations movable.

The public API uses C++23 `std::expected`. Check library support as well as compiler mode. Contract tests use `std::source_location` to report failures in every build type.

## C++ formatting and lint

The [development tools](../tools/requirements-dev.txt) pin the versions tested with Python 3.12 on macOS. Install them in a virtual environment or put your own LLVM tools on PATH before configuring the Debug preset.

```sh
python3 -m venv build/dev
. build/dev/bin/activate
python3 -m pip install -r tools/requirements-dev.txt
cmake --preset debug
cmake --build --preset debug --target format-check
cmake --build --preset debug --target lint
```

Use `cmake --build --preset debug --target format` to rewrite project C++ files. The other targets only check. Use clang-format's built-in Microsoft preset unchanged. It uses four spaces, a 120-column limit and separate lines for opening braces. The repository's .editorconfig matches the indentation width. The pinned formatter decides the final layout. Clang-Tidy checks the analyzer and bugprone groups with warnings as errors. Lint needs a compilation database. Targets appear only in standalone builds with the corresponding tools. Vendored headers stay untouched.

## Consumer checks

Standalone builds install the SDK by default. Embedded builds leave the host installation alone. Set `SONUS_INSTALL=ON` to include it explicitly. The package tests relocate the SDK, compile each installed header separately and build a client using only the exported target. The embedded test also checks the host install for unexpected files.

Use `-DSONUS_REQUIRE_TESTS=ON` for a complete native run. Missing Python, jsonschema or Node checks then fail configuration. Select `ctest -L package`, `-L integration` or `-L unit` to run one group.

For a foreign target, supply the target toolchain file and use `-DSONUS_LINK_ONLY=ON`. This is the default when CMake reports cross-compilation. Both consumers inherit the toolchain and target settings. The two tests end in `_link` and stop after linking. Apple builds for a different architecture can require the explicit option. Run the full suite on a matching native host to qualify runtime support.
