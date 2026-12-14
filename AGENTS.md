# Working on libsonus

Check Git status before editing. Follow the owner's global instructions. Read the local research index, relevant numbered plan, newest progress notes and any legacy research/progress.md first. The planning workspace exists only in the original checkout. Keep research/ in .git/info/exclude. Never commit its contents.

Each numbered plan describes one implementation phase. Keep the same ID and slug in research/progress/. Copy research/progress-template.md only when work begins. Update that file when the phase ends or pauses. Include dates, commits, commands, measurements, decisions, deferred scope, blockers and a concrete next action. Do not mark planned work as complete. Use the next unused number for a new phase. Keep scratch output under research/scratchpad/.

Keep public C++ headers in include/sonus. Keep private implementation in src. Host and language integrations must stay optional. Protect existing consumer behavior. Document changes and run the full build and CTest sequence in README.md before each commit. For audio changes, record the fixture, seed, sample rate, block schedule, expected result and observed result. Record listening evidence separately from numerical tests.

Commit self-contained changes locally using Conventional Commits. Do not push, publish or deploy without instruction.
