# Build profiles

Use CMake 3.23 or newer with a C++23 compiler and matching standard library. The default static library runs offline. Set both `SONUS_BUILD_CLI=OFF` and `BUILD_TESTING=OFF` for a library-only build. Embedded projects skip the standalone test suite and default to the library alone. The core uses floating-point `std::from_chars` and C++23 exclusive stream creation. Python 3.10 or newer enables the additional command-line test.

| Target | Toolchain | Evidence |
| --- | --- | --- |
| macOS arm64 | Apple Clang 21, libc++, CMake 4.5.1 | Local Debug, Release, ASan, UBSan and TSan. LLVM 23 also passed the realtime and fuzz probes. |
| macOS x86-64 | Apple Clang 21 | [Intel macOS 26](https://github.com/envoy1084/libsonus/actions/runs/49328616244/job/151791263282) passed all 28 Release tests, installed CLI and standalone library build. |
| Linux arm64 | GCC 14.2, libstdc++, CMake 3.23.3 | Ubuntu 24.04 container, Release and both consumers |
| Linux x86-64 | GCC 14.2 and Clang 21.1.8 | [Native CI](https://github.com/envoy1084/libsonus/actions/runs/49328616244) passed all 28 tests on Ubuntu 24.04 Release and Ubuntu 26.04 Debug with ASan/UBSan. Clang 20.1.2 also passed under Docker emulation. |
| Windows x86-64 | MSVC 19.52, Visual Studio 2026 | [Windows Server 2025](https://github.com/envoy1084/libsonus/actions/runs/49328616244/job/151791262974) passed all 28 Release tests, installed CLI and standalone library build. |

Clang 18 with Ubuntu 24.04 libstdc++ 14 failed to expose std::expected. Use the tested Clang 20 combination. CMake must recognize C++23 for the compiler. C++26 is an optional local probe. No deployment minimum for older operating systems has been qualified.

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

Use `cmake --build --preset debug --target format` to rewrite project C++ files. The other targets only check. Use clang-format's built-in Microsoft preset unchanged. It uses four spaces, a 120-column limit and separate lines for opening braces. The repository's .editorconfig matches the indentation width. The pinned formatter decides the final layout. Clang-tidy treats the configured diagnostics as errors. Lint needs a compilation database. Targets appear only in standalone builds with the corresponding tools. Vendored headers stay untouched.

## Consumer checks

Standalone builds install the SDK by default. Embedded builds leave the host installation alone. Set `SONUS_INSTALL=ON` to include it explicitly. The package tests relocate the SDK, compile each installed header separately and build a client using only the exported target. The embedded test also checks the host install for unexpected files.

Use `-DSONUS_REQUIRE_TESTS=ON` for a complete native run. Missing Python, jsonschema or Node checks then fail configuration. Select `ctest -L package`, `-L integration` or `-L unit` to run one group.

For a foreign target, supply the target toolchain file and use `-DSONUS_LINK_ONLY=ON`. This is the default when CMake reports cross-compilation. Both consumers inherit the toolchain and target settings. The two tests end in `_link` and stop after linking. Apple builds for a different architecture can require the explicit option. Run the full suite on a matching native host to qualify runtime support.

## Developer commands

Install the pinned tools above and Node.js for the seed check. Run these commands at the repository root.

| Command | Scope |
| --- | --- |
| `python3 tools/check.py quick` | Debug build, tests except package checks, format check. Add `-R modulation` for a focused run. |
| `python3 tools/check.py quality` | Debug build and compilation database, CMake lint, Ruff, strict mypy, formatting and clang-tidy. |
| `python3 tools/check.py full` | Debug, Release and ASan/UBSan, including consumers and quality checks. Use a GCC or Clang toolchain with Unix-style flags. |
| `python3 tools/check.py coverage` | Native Clang build with LLVM profiles. Open build/coverage/html/index.html. Use matching llvm-profdata and llvm-cov on PATH or the active Apple toolchain. |
| `python3 tools/check.py package` | [Rehearse unsigned local packages](distribution.md) from a clean commit. |
| `python3 tools/check.py docs` | With Doxygen installed, generate build/debug/api/html/index.html from public headers. |

Use `-j 4` to set build and test parallelism. The native test presets store JUnit reports in each build directory when invoked through the driver. The optional cached preset requires ccache on PATH. Machine-specific SDK settings belong in CMakeUserPresets.json.

The linter also checks direct includes, identifier naming, missing overrides and unnecessary copies. Include what each file uses. Keep third-party headers unchanged. Coverage excludes package builds and reports on source, public headers and the CLI. The coverage preset emits unused inline definitions to keep profile hashes consistent across executables. The check rejects LLVM export diagnostics, empty totals, line coverage below 93% or branch coverage below 82%. These floors use the Apple Clang 21 baseline. Inspect build/coverage/summary.json and the HTML report before changing them.

## Hosted checks

The [native workflow](../.github/workflows/native.yml) requests GCC, Clang with sanitizers, Apple Clang on ARM64 and Intel, and MSVC builds, an independent minimum-CMake job, formatting, lint and coverage. Scheduled and manual jobs add Linux arm64 and the exploratory C++26 build. Each native matrix job builds a standalone library, installs the CLI and retains test inventory and logs. Windows uses the Visual Studio 18 2026 generator with UTF-8 source and execution character sets. Runner selection describes requested checks. The support table above records actual evidence. Run `actionlint` after editing workflows. Keep actions pinned by full commit and grant read-only repository access.

See [audio quality checks](audio-quality.md) for runtime instrumentation, fuzzing and benchmark comparisons.
