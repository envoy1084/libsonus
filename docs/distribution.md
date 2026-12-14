# Local distribution rehearsal

This repository is unreleased. The source and SDK contain the [Apache-2.0 license](../LICENSE) and [copyright notice](../NOTICE). The SDK installs both under share/sonus/licenses alongside the separate nlohmann MIT license. Keep the development artifacts private. The rehearsal does not sign, tag, upload or publish.

Use a clean commit, Git, Python 3.12, CMake, CPack, Ninja and the native C++23 compiler. On Windows use a developer shell configured for the target architecture.

~~~sh
python3 tools/check.py package -j 4
~~~

Use the printed candidate path under build/rehearsals. Only a completed run writes SHA256SUMS. Each run creates a new directory and leaves the two build trees available for investigation. Verify the candidate in its directory with `shasum -a 256 -c SHA256SUMS` on macOS or `sha256sum -c SHA256SUMS` on Linux.

## What the command verifies

1. Git exports an allowlist of tracked source paths at HEAD. The unpacker rejects unexpected files, links, duplicate file names and invalid paths. The script checks the vendored JSON header and license hashes before compiling. CPack's directory-based source generator is disabled because it can pick up local files.
2. Two independent Ninja Release builds use the same source archive. CPack installs a static SDK, exported CMake target, CLI, v0 schema and dependency notice. The script verifies the CPack checksum, removes AppleDouble metadata, normalizes archive ownership, modes and timestamps, then checks the exact SDK inventory and byte agreement of the installed headers and schema with the inputs.
3. The script relocates each SDK and hides its producer source and build trees. A separate application compiles all the installed headers, links the package and runs. The installed CLI renders one second of the seeded example at 48 kHz stereo. The reader checks the format, frame count, nonzero audio and clipping report.
4. The manifest records the commit, compiler, target host, payload hashes, both archive hashes and both WAV hashes. A changed payload or render fails the rehearsal. Check the archive hashes separately. Archive timestamps and tool versions can affect compressed bytes. No cross-machine reproducibility guarantee follows from a local match.

The CycloneDX inventory covers the library and its vendored JSON dependency. It excludes development tools and system runtimes. Inspect the final CLI with otool, readelf or dumpbin on the intended target before distribution. A digest identifies bytes. It does not establish publisher identity.

## Before public distribution

The owner must authorize each delivery action. Qualify the exact compiler, standard library, runtime, architecture and minimum OS with independent native consumers. Preserve the candidate, test results and dependency notices by commit and digest. Verify a restored archive using the same checks. Use the same source artifact for future vcpkg or Conan recipes when a downstream consumer needs them. There is no public registry or binary compatibility commitment today.
