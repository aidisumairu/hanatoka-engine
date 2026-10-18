# Checkpoint — 2026-10-18 (H1 inventory done)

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
- **First games: three helicopter shoot 'em ups** that share the same or a similar engine (named below).
- **Method: reverse engineering the executables** (Ghidra); the engine is rebuilt from it with game-specific
  enhancements.
- **Assets from the actual game folder**: nothing of the games ships or is converted into our folders.
- **Name: hanatoka-engine** (`E:\Code\hanatoka-engine`).
- **The three games: AirStrike 3D (v1.70), AirStrike 3D II (v2.51), AirStrike 3D II: Gulf Thunder (v2.71)**
  (DivoGames); local copies in `games/` (ignored by git).
- **Reimplementation**, not static recompilation (after the H1 inventory, following the recommendation).
- **AirStrike 3D II first** for the first playable level; Gulf Thunder (same executable) next, AirStrike 3D after.
- **Full versions only**: versions identified by the SHA-1 of their data files (the executable isn't needed at run
  time); no trial / registration logic, nothing that unlocks a demo.
- **AirStrike 3D reference executable: the unmodified January 2007 build** (`AirStrike3D.orig.exe`), not the
  October 2007 build with the third-party startup fix.

## State

H0 done, H1 nearly done (Ghidra projects remain). No code yet.

- Inventory pages: [docs/games/airstrike-3d.md](docs/games/airstrike-3d.md),
  [docs/games/airstrike-3d-ii.md](docs/games/airstrike-3d-ii.md),
  [docs/games/airstrike-3d-ii-gulf-thunder.md](docs/games/airstrike-3d-ii-gulf-thunder.md); side by side and the
  engine's structure: [docs/engine.md](docs/engine.md).
- Findings in short: one engine by one programmer; MSVC 2005, Quake-style C (`MW_`, `F_`, `R_`, `S_`, `G_`, `UI_`,
  `Joy_`, `SL_` = a scripting language) with a thin C++ layer; OpenGL 1.x (AirStrike 3D) / Direct3D 8 (the sequels);
  BASS 2.1 audio with tracker music; no packer, CD check off. Data in `.apk` archives (header: float 1.0, `0x9999`,
  directory offset, count; 76-byte directory entries at the end, obfuscated with a keystream that varies per entry);
  the sequels also have loose `.mdl` (`MDL!` v2) and `.tga` files, role unknown.
- The `rea` MCP server failed to connect this session; no Ghidra work done yet.

## Next steps

1. **Ghidra project for AirStrike 3D II** (`E:\RE\hanatoka\airstrike-3d-ii\`, outside the repo): auto-analysis, then
   the first names from the log strings: WinMain, `MW_*`, `F_Init` / `F_LoadPackFile`, `G_LoadObjects`, `SL_*`;
   `docs/re/airstrike-3d-ii.md` for the address list.
2. **The `.apk` archive** (H3, first because everything is inside): the directory and data obfuscation from
   `F_LoadPackFile`, `docs/formats/apk.md`, a lister in `tools/`; whether loose files override the paks.
3. **The user**: whether the three copies are full versions; whether they run on Windows 11 (the reference for
   checking later).
4. Before H2: the open questions in docs/design.md (platforms, how Hanuka's base is shared, dev mode, libraries:
   libopenmpt for the tracker music and `.mo3`, JPEG / PNG decoders).
