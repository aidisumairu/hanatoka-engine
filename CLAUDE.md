# Hanatoka Engine

Start every session by reading [CHECKPOINT.md](CHECKPOINT.md): the current state, the user's standing rules and
decisions, and the next steps. When the user says "continue", resume from its **Next steps**. Then
[docs/design.md](docs/design.md) (decisions, architecture, open questions), [TASKS.md](TASKS.md) (milestones) and,
for reverse engineering work, [docs/reverse-engineering.md](docs/reverse-engineering.md).

Keep CHECKPOINT.md and TASKS.md up to date when pausing or finishing a block of work.

Hanatoka is a native engine for Windows XP-era PC games (first: DivoGames' three AirStrike 3D helicopter shoot 'em
ups, which share one engine; this repo is the engine core and the AirStrike engine module, each game has its own
repo `hanatoka-airstrike3d*`),
rebuilt from reverse engineering their executables. It is a sibling of **hanuka-engine** (`E:\Code\hanuka-engine`,
Sega console games): both build on **libhanahanu** (`E:\Code\libhanahanu`, a submodule of both: core, platform, the
dev mode's shell; only what both engines can use goes there, its own CLAUDE.md); Hanuka's console-specific parts
(translators, VM, hardware models) don't apply here. Don't confuse the repos.

Short form of the standing rules (details in CHECKPOINT.md):

- Never commit or distribute a game's files (executables, DLLs, data, assets) or anything generated from them
  (decompiled code, extracted assets, dumps, Ghidra projects). The player's own installed copy is the only source:
  the first start copies its data into Hanatoka's user folder on their machine (docs/data-setup.md), and every asset
  is loaded from that copy.
- Our engine code is our own, written from the reverse engineering (names, behaviour, formats documented in docs/);
  decompiler output is a reading aid only and is never pasted into the source.
- **Commit and push after each task** (user, 2026-10-28), in every changed repo; no attribution lines (no
  Co-Authored-By). Commit messages cover only that task's changes.
- MIT; credit the user as "aidisumairu" in licenses, credits and docs.
- Record user decisions in CHECKPOINT.md and the decisions table in docs/design.md.
- Before reporting back (once there is code): Debug build without warnings and the tests passing.
- Graphics work (libhanahanu's backends, our renderers on them): read and follow libhanahanu's
  `docs/GRAPHICS_BACKENDS.md` (the must reference) and `docs/gpu_backend_design.md` first (user, 2026-10-23).
