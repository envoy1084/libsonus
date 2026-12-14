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
