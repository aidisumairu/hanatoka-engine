# Checkpoint — 2026-10-18 (archives readable)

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
  October 2007 build with the third-party startup fix. It crashes at start in Windows Sandbox, so the October build
  is the one run for checking (the agreed fallback); the January build stays the clean one for reading.
- **Repos: hanatoka-engine is the engine core; each game has its own repo** (so other games can follow):
  `hanatoka-airstrike3d`, `hanatoka-airstrike3d-ii`, `hanatoka-airstrike3d-gulf-thunder`. The AirStrike engine shared
  by the three is a **module in hanatoka-engine** (`modules/airstrike/`), next to the game-agnostic core.
- **Graphics backends: OpenGL and Vulkan. Platforms: Windows, Linux and Android.**
- **Display: windowed and borderless fullscreen only, 32-bit colour only** (no exclusive fullscreen, no mode changes).
- **Widescreen enhancement that doesn't stretch the UI**: the 3D view widens, the HUD / menus / full-screen images
  keep their original proportions (proposal: HUD anchored to the edges, menus and images centred at 4:3).

## State

H0 and H1 done; H3 started: the `.apk` archives are understood and readable. First code: the CMake project
(presets and compiler options as Hanuka's), `hanatoka::core` (types), `hanatoka::airstrike` (`Apk`, `FileSystem`),
`hanatoka-apk` (list / mount / extract), 8 unit tests on synthetic archives. Debug build without warnings, tests pass.

- Inventory pages: [docs/games/airstrike-3d.md](docs/games/airstrike-3d.md),
  [docs/games/airstrike-3d-ii.md](docs/games/airstrike-3d-ii.md),
  [docs/games/airstrike-3d-ii-gulf-thunder.md](docs/games/airstrike-3d-ii-gulf-thunder.md); side by side and the
  engine's structure: [docs/engine.md](docs/engine.md).
- Findings in short: one engine by one programmer; MSVC 2005, Quake-style C (`MW_`, `F_`, `R_`, `S_`, `G_`, `UI_`,
  `Joy_`, `SL_` = a scripting language) with a thin C++ layer; OpenGL 1.x (AirStrike 3D) / Direct3D 8 (the sequels);
  BASS 2.1 audio with tracker music; no packer, CD check off. Data in `.apk` archives (header: float 1.0, `0x9999`,
  directory offset, count, a 1,024-byte XOR key, the files, 76-byte directory entries at the end; only the directory
  and the gameplay definitions `.obj` / `.wpn` / `.ps` / `levels.txt` are XORed): [docs/formats/apk.md](docs/formats/apk.md).
  **Loose files under `data` override the archives**; the sequels ship `pak0` again as loose files, and in Gulf
  Thunder 103 of them differ from the archive copies (the game shows the loose ones).
- Disassembly through the `rea` MCP server (Ghidra 12.1, ephemeral sessions: names don't persist, so the address
  lists in `docs/re/` are the record). AirStrike 3D II: the file system named ([docs/re/airstrike-3d-ii.md](docs/re/airstrike-3d-ii.md)).
- The user's copies are **full versions**; all three run in **Windows Sandbox** on Windows 11 (the reference for
  checking; the games are never run on the host). `AirStrike3D.orig.exe` crashes at start there: **found**, its log
  formats the OpenGL extension string into a 4,096-byte stack buffer, which a modern driver's list overruns
  (docs/re/airstrike-3d.md). No effect on Hanatoka; the October build stays the one run.
- First names in the January AirStrike 3D build: [docs/re/airstrike-3d.md](docs/re/airstrike-3d.md) (`WinMain`, the
  settings loader, the start-up, the log, `GL_Init`; the frame loop is a variable time step capped at 100 ms).

## Next steps

1. **AirStrike 3D II's start-up and frame loop**: WinMain, the init order (`MW_`, D3D, `S_Init`, `Joy_Init`,
   `G_LoadObjects`), the game states, the timing (AirStrike 3D's loop: variable step capped at 100 ms; check II's).
2. **The gameplay data formats**, from the loaders and the files (`hanatoka-apk extract <game> <path> extracted/...`;
   `extracted/` is ignored by git): `maps\levels.txt`, `.obj` (object definitions, `G_LoadObjects`), `.wpn`, `.ps`,
   the scripts `.scr` / `.hsc` / `.sc` (the SL language), then `MDL!` models and TGA. One `docs/formats/` page each.
3. Before H2: the open questions in docs/design.md (how the game repos use hanatoka-engine, how Hanuka's base is
   shared, dev mode, libraries: libopenmpt for the tracker music and `.mo3`, JPEG / PNG decoders).
