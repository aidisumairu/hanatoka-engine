# Checkpoint — 2026-10-18 (the repo initiated)

Start here each session. Then [docs/design.md](docs/design.md), [TASKS.md](TASKS.md) and
[docs/reverse-engineering.md](docs/reverse-engineering.md).

## Standing rules (from the user)

- **Never commit or distribute a game's files** (executables, DLLs, data, assets) or anything generated from them
  (decompiled code, extracted assets, dumps, Ghidra projects). The player's installed copy is the only source.
- **Assets load from the player's game folder** (user, 2026-10-18), at run time, in place.
- **Our own code**, written from the reverse engineering; decompiler output is a reading aid only. MIT.
- **Don't commit unless asked**; at the end of each session give the commit message for each changed repo (the user
  commits).
- **Credit the user as "aidisumairu"** in licenses, credits and docs.
- **Record user decisions** here and in docs/design.md's decisions table.
- **The user tests themselves**: say what to test.
- Before reporting back once there is code: Debug build without warnings and the tests passing.

## Decisions (user, 2026-10-18)

- **Hanatoka Engine**, a native engine for Windows XP-era PC games, separate from Hanuka Engine (which stays for Sega
  consoles); Hanuka's game-agnostic base (platform, app, dev mode, GPU backends) is the model and may be shared.
- **First games: three helicopter shoot 'em ups** that share the same or a similar engine (titles to name).
- **Method: reverse engineering the executables** (Ghidra); the engine is rebuilt from it with game-specific
  enhancements.
- **Assets from the actual game folder**: nothing of the games ships or is converted into our folders.
- **Name: hanatoka-engine** (`E:\Code\hanatoka-engine`).

## State

The repo is initiated (git, no commits): README, CLAUDE.md, this file, TASKS.md, docs/design.md,
docs/reverse-engineering.md, LICENSE (MIT, aidisumairu), `.editorconfig` (as Hanuka's), `.gitignore`. No code.

## Next steps

1. **The user names the three games** (titles, versions / editions, install folders; whether they still run on
   Windows 10/11 or need an XP virtual machine).
2. **H1 inventory** of each executable (docs/reverse-engineering.md "Order of work" 1), then the decision between
   reimplementation and static recompilation (docs/design.md "Two ways").
3. The open questions in docs/design.md as their tasks start: platforms, how Hanuka's base is shared, dev mode,
   third-party libraries.
