# Dependency boundaries

The core builds with the platform C++ standard library, compiler runtime and OS libraries. Public headers include only standard headers and other Sonus headers. The static archive links no third-party target. On the tested Mac the consumer loads libc++ and libSystem.

CMake generates the package metadata. Ninja is optional outside the presets. CTest runs the checks. clang-format, clang-tidy, cmake-format and cmake-lint are development tools. No package download or audio device is required during configuration or playback-independent tests.

Keep host frameworks, device SDKs, language bindings, models and content packs in optional targets. Before adding one, record the feature requiring it, alternatives considered, version, upstream license source, transitive dependencies, generated code and files that ship. Check the actual notices in the selected compiler and SDK distributions. The repository owner has yet to choose a project license.
