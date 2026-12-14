# Dependency boundaries

The core builds with the platform C++ standard library, compiler runtime and OS libraries. Public headers include only standard headers and other Sonus headers. The static archive links no third-party target. On the tested Mac the consumer loads libc++ and libSystem.

CMake generates the package metadata. Ninja is optional outside the presets. CTest runs the checks. clang-format, clang-tidy, cmake-format and cmake-lint are development tools. No package download or audio device is required during configuration or playback-independent tests.

Keep host frameworks, device SDKs, language bindings, models and content packs in optional targets. Before adding one, record the feature requiring it, alternatives considered, version, upstream license source, transitive dependencies, generated code and files that ship. Check the actual notices in the selected compiler and SDK distributions. libsonus uses [Apache-2.0](../LICENSE). Keep third-party notices separate.

## Patch JSON

The private patch implementation uses the upstream [nlohmann/json 3.12.0 single header](https://github.com/nlohmann/json/blob/v3.12.0/single_include/nlohmann/json.hpp), SHA-256 `aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63`. Its [MIT license](https://github.com/nlohmann/json/blob/v3.12.0/LICENSE.MIT) ships with the installation. Keep the embedded notices when updating the amalgamated header. No external libraries or generated build steps are needed.

The standard library has no JSON reader. A DOM-only load can discard duplicate names before validation. The SAX API preserves decoded keys, exposes numeric tokens and allows early termination. We chose it over yyjson's document-first API and RapidJSON's separate reader and writer adapters. The host enforces its own limits. Public headers expose no JSON implementation types. Python jsonschema and Node.js are optional test tools.

See [local distribution rehearsal](distribution.md) for unsigned SDK and source archive verification.
