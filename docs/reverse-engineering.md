# Hanatoka Engine — reverse engineering

How the games' executables are reverse engineered, and what may and may not end up in this repo.

## Rules

- **Nothing of a game is committed**: no executables, DLLs, data files, extracted assets, decompiled code, Ghidra
  projects or memory dumps. They stay in the player's game folder or in local folders the `.gitignore` excludes
  (`re/`, `ghidra/`, `decompiled/`, `dumps/`, `extracted/`).
- **What is committed**: our own notes and our own code. Notes describe behaviour, structures, formats and addresses
  in our words (an address list with our names is fine; listings of the game's code are not). The engine's code is
  written from those notes; decompiler output is a reading aid and is never pasted into the source.
- Each finding names its evidence: the function address in which executable version, a test in the original game, a
  file sample's hash.

## Setup

- **Ghidra** (with the ghidra-mcp bridge used for Hanuka): one project per executable version, outside the repo
  (e.g. `E:\RE\hanatoka\<title>\`). x86 32-bit PE, the Windows type libraries loaded, the analysis with the
  "Windows x86 PE" options; MSVC RTTI recovery if the games are C++.
- **The original running**: in Windows Sandbox on Windows 11 (the AirStrike games run there; they are not run on the
  host), else an XP virtual machine; a debugger (x64dbg's 32-bit
  build) for watching values and confirming behaviour.
- **File samples**: the player's own installation; tools in `tools/` read them in place.
- **In practice so far**: Ghidra through the `rea` MCP server (ephemeral sessions, so the names live in `docs/re/`);
  persistent projects for the GUI in `E:\RE\hanatoka\` (one per executable version), the docs' names applied by
  `tools/ghidra/` (README there: create, update).
  Ghidra doesn't create functions that are only reached through data tables (the script built-ins); for those, and to
  dump tables and long functions to read, small Python scripts outside the repo with pefile and capstone (installed
  into the session's scratch folder, not the system). Their output is a reading aid like the decompiler's.

## Order of work (per game, then the shared engine)

1. **Inventory** (docs/archive/airstrike/TASKS.md H1): executable size and sections, compiler and runtime (MSVC version, Delphi, ...), C or
   C++ (RTTI, vtables), packer or copy protection, the imported DLLs and functions (DirectDraw / Direct3D version,
   DirectInput, DirectSound, DirectMusic, WinMM, MCI CD audio, BASS / FMOD / Miles, video codecs), the data files and
   their extensions. The three games' inventories side by side show how much engine they share.
2. **Entry and main loop**: WinMain, the window, the init order, the frame loop and its timing (fixed timestep, VSync,
   `timeGetTime` / `QueryPerformanceCounter`), the game states (title, menus, gameplay, results).
3. **File formats**: archives first (they hold everything else), then images, palettes, sprites, models, levels /
   waves, sounds, music, text. Each format gets a page in `docs/formats/` and a reader in `tools/` that lists or shows
   a sample from the player's folder.
4. **Rendering**: what is drawn and how (DirectDraw blits, Direct3D 6/7/8/9 pipelines, palettes, blending), the
   resolution and aspect assumptions (for widescreen later).
5. **Game logic**: objects and their update order, the player's helicopter (movement, weapons, power-ups), enemies
   and their patterns, bullets, collision, scoring, lives, difficulty, the RNG (algorithm and seed: behaviour
   equality depends on it).
6. **Audio**: sound effects, music, their triggers.
7. **Saves and settings**: formats and locations (registry keys, INI files, save files).

## Naming and documenting

- Functions and globals in Ghidra get descriptive names as they are understood; `docs/re/<title>.md` keeps the
  address list per executable version (address, our name, one line on what it does).
- Shared findings (the common engine) go to `docs/engine.md`; per-game differences to `docs/games/<title>.md`.
- Structures (object records, level headers) are written as C++ structs in our notes with field meanings and offsets.

## Checking

What the reimplementation does is compared with the original: input recordings played on both, the game state
(score, positions, the RNG) captured from the original with the debugger at fixed frames, and screenshots. The
method is settled with the first playable level (design.md "Checking against the original").
