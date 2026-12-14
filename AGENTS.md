# Working on libsonus

## Pre-release version policy

The first planned release is 0.0.1. Keep the package, library and CLI at 0.0.1 until the owner asks for a release change. Keep every Sonus-owned format and algorithm revision at v0, including patches, processors, the catalog and random streams. Maintain one working patch schema at schemas/patch.schema.json. Change it in place with the implementation, examples, fixtures, tests and docs. Reject other versions. Do not add backward compatibility, migrations, parallel schemas or revision bumps before release. External standards, toolchain and dependency versions are independent.

## Development

Check Git status before editing. Follow the owner's global instructions. Read the local research index, relevant numbered plan, newest progress notes and any legacy research/progress.md first. The planning workspace exists only in the original checkout. Keep research/ in .git/info/exclude. Never commit its contents.

Each numbered plan describes one implementation phase. Keep the same ID and slug in research/progress/. Copy research/progress-template.md only when work begins. Update that file when the phase ends or pauses. Include dates, commits, commands, measurements, decisions, deferred scope, blockers and a concrete next action. Do not mark planned work as complete. Use the next unused number for a new phase. Keep scratch output under research/scratchpad/.

Keep public C++ headers in include/sonus. Keep private implementation in src. Host and language integrations must stay optional. Protect existing consumer behavior. Document changes and run the full build and CTest sequence in README.md before each commit. For audio changes, record the fixture, seed, sample rate, block schedule, expected result and observed result. Record listening evidence separately from numerical tests.

Commit self-contained changes locally using Conventional Commits. Do not push, publish or deploy without instruction.

Use PascalCase for C++ types, snake_case for functions, fields, enum values and filenames, and a trailing underscore for private members. Group headers, sources and tests by domain. Keep public headers self-contained. Use RAII for ownership and explicit borrowing for views. Document lifetimes, edge conditions and numerical units. Keep allocation and deallocation out of processing. Mark fallible results nodiscard and use noexcept only for operations that uphold it.

Run clang-format, clang-tidy, cmake-format and cmake-lint on changed files. Check debug, release and sanitizer profiles when supported. Keep developer diagnostics private to Sonus targets.

## Engineering workflow

- Use C++23 without compiler extensions. Keep C++26 exploratory. Keep the top-level CMake 3.23 floor and the exported static target `sonus::core`. Confirm support for the actual standard library facilities in each SDK. Never infer runtime support from a compiler flag or a successful link.
- The default core must configure offline. Keep vendored code private. Audit origin, version, digest, notices and downstream requirements before adding a dependency. Do not edit third_party with formatting tools. Keep optional developer tools, benchmark libraries and host SDKs off consumer link lines.
- Mirror public domains under include/sonus, private implementations under src and tests under tests. Register sources and public header file sets explicitly. Put CLI work in apps/sonus, developer checks in tools/ci, package tooling in tools/release, measured workloads in benchmarks and fuzz inputs in tests/fuzz. Create new domains only with a concrete implementation. Keep host integrations outside the core.
- Use one build tree per preset, toolchain and architecture. Local SDK paths belong in ignored CMakeUserPresets.json. Keep build/debug as the native clangd database. Reconfigure before diagnosing editor errors. Use the pinned tools in tools/requirements-dev.txt, the unmodified Microsoft clang-format preset, four spaces and a 120-column limit. Follow .clang-tidy. Include headers directly. Fix diagnostics at their source. Explain any narrow suppression next to it.
- Keep CMake options target-local. Preserve standalone and add_subdirectory use. Embedded installs are opt-in. Keep installation movable. Forward target settings to both consumer tests. Use SONUS_LINK_ONLY for foreign executables that cannot run here. Never count link-only evidence as execution.

## DSP and test contracts

- Separate document reading, graph compilation, instance preparation and processing. Validate numerical domains, buffer sizes, overflow, CPU work and scratch budgets before rendering. Share immutable plans. Keep mutable state per instance. Document sample units, ranges, aliasing, latency, tail, reset and view invalidation.
- Do no heap work, blocking, logging, file access, unbounded retries or final shared-owner destruction in processing. Keep expensive seeking and diagnostic replay offline. Preserve the host floating-point environment. Do not enable global fast math or native CPU instructions for distributed builds.
- Extend the closest public behavior test before adding a suite. Prefer independent analytical values, stable seeds, explicit error codes and the state after failure. Cover partial final blocks, irregular partitions, reset and independent instances when relevant. Use exact comparisons for discrete contracts and justify floating-point tolerances. Keep checks active in Release.
- For new regression cases, inject a temporary fault, verify the intended failure, restore the code and repeat the affected tests three times. Keep trial faults, logs and temporary measurements in research/scratchpad. Capture the source revision, fixture hash, seed, rate, channels, compiler, block schedule, expected result and first divergence on failure. Distinguish measurements from listening evidence.

## Commands and evidence

- Start with the [build profiles](docs/platforms.md). Use `python3 tools/check.py quick` for the inner loop. Add `-R pattern` for one group. Use `cmake --build --preset debug --target format` for intentional rewrites. Never silently drop optional tests in a full run. Use `SONUS_REQUIRE_TESTS=ON` for native qualification.
- Run the README Release sequence before each commit. For engineering changes use `python3 tools/check.py full` on a supported native toolchain. It covers Debug, Release, ASan/UBSan, consumers, formatting, lint and type checks. Run `actionlint` for workflow edits. Check the diff and name missing tools, skipped checks and untested platforms.
- Use `python3 tools/check.py coverage` for changed branches and `python3 tools/check.py docs` for public headers. Review profile warnings. Follow [audio quality](docs/audio-quality.md) for independent thread, realtime, fuzz and bench presets. Use the thread preset for shared state, realtime for callback changes, fuzz for parser and graph admission work and bench for performance claims. Keep performance budgets machine-specific and report warm-up, sample count, percentiles, worst time and overruns.
- Follow [distribution](docs/distribution.md) for package changes. After committing, run `python3 tools/check.py package` on a clean native checkout. It rehearses local unsigned archives. Inspect SHA256SUMS, manifest, dependency inventory, installed consumer and audio comparison. Keep research, private settings and build trees out of source packages. Never use directory-based CPack source generation.
- Keep CI jobs read-only and external actions pinned by reviewed commit. Do not sign, tag, publish, push, deploy or upload release artifacts without explicit owner instruction. Keep LICENSE (Apache-2.0) and NOTICE (Copyright 2026 Vedant Chainani) in both archives. Preserve third-party terms separately. Keep candidate identifiers separate by commit and digest.
