# Hanatoka Engine — design

## Decisions

| Topic | Decision |
|---|---|
| Purpose | **A native engine for Windows XP-era PC games** (user, 2026-10-18): the games are reverse engineered and rebuilt as our own engine, multi-platform, with game-specific enhancements, as Hanuka does for Sega games |
| First games | **Three helicopter shoot 'em ups** that share the same or a similar engine (user, 2026-10-18): **AirStrike 3D** (v1.70), **AirStrike 3D II** (v2.51) and **AirStrike 3D II: Gulf Thunder** (v2.71), DivoGames; the H1 inventory confirms one engine ([engine.md](engine.md)) |
| Rebuild way | **Reimplementation** (user, 2026-10-18, following the recommendation after the H1 inventory): small C programs, data-driven with a scripting language, fixed-function OpenGL 1.x / Direct3D 8, BASS; our own C++ engine written from the reverse engineering |
| First playable | **AirStrike 3D II first** (user, 2026-10-18): the richest build; Gulf Thunder is the same executable with other data, AirStrike 3D (the older OpenGL branch) follows |
| Versions supported | **Full versions only** (user, 2026-10-18): supported versions listed by the SHA-1 of their data files (the executable isn't needed at run time, and players' executables may be patched); no trial / registration logic in the engine, nothing that unlocks a demo |
| Reference executable | **AirStrike 3D: the unmodified January 2007 build** (`AirStrike3D.orig.exe`, user, 2026-10-18), not the October 2007 build with the third-party startup fix |
| Separate engine | **Hanatoka is its own engine, not part of Hanuka** (user, 2026-10-18, following the recommendation): Hanuka's core is translating console CPU code onto a frame-based hardware model, which doesn't fit compiled x86 Windows programs; what fits is shared (below) |
| Method | **Reverse engineering the games' executables** (user, 2026-10-18): the engine's behaviour, the game logic, the file formats and the Windows / DirectX use come from the executables (Ghidra) |
| Assets | **Loaded from the player's own game folder** (user, 2026-10-18): the engine reads the original files where the game installed them; nothing of a game ships, no conversion step that writes game data elsewhere |
| Name | **hanatoka-engine** (user, 2026-10-18) |
| License | MIT, by aidisumairu (as Hanuka) |

## Goals

- Run the three games natively on Windows, Linux and Android (to confirm: the same platform set as Hanuka) from the
  player's installed copy, without the original executable, Windows APIs or DirectX at run time.
- Behave as the originals: game logic, timing, difficulty, scoring, saves; differences are bugs unless they are an
  enhancement behind an option.
- Enhancements behind options, off by default (as Hanuka's Options > Enhancements): widescreen, rendering at the
  display's resolution, higher frame rates (frame interpolation or a decoupled renderer), gamepad support and
  rebinding, modern window / fullscreen handling, save data in the user data folder.
- One engine for the three games: the shared engine once, each game's differences as data or game modules.

## Two ways to rebuild an executable

Which one is decided per game once the executables are inventoried (TASKS.md H1); both start with the same reverse
engineering.

1. **Reimplementation** (the usual route for PC games: OpenRCT2, OpenMW, Julius, the RSDK decompilations): the engine
   is written as readable C++ from what the reverse engineering found: the main loop, objects, enemies and their
   patterns, weapons, collision, the level and wave formats, the renderer and the sound player. Large effort per
   subsystem, but the result is clean, portable and easy to enhance; the three games share most of it.
2. **Static recompilation** (the route Hanuka takes for consoles, applied to x86): the executable's code is translated
   to C++ or an IR by a tool, and the Windows / DirectX / DirectSound functions it imports are implemented by us on
   SDL3. Faster to get running for large programs, but x86 Windows code (indirect calls, C++ vtables, compiler
   idioms, the import surface) makes the translator and the API layer large, and enhancements need patches into
   translated code.

Decided after the inventory (2026-10-18): **reimplementation** (decisions table; evidence in [engine.md](engine.md)).

## Architecture (proposal)

```
hanatoka-engine/
  source/hanatoka/
    core/        (from Hanuka) logging, settings, files, hashing, serialization
    platform/    (from Hanuka) SDL3 window, presentation, input, audio output, frame pacing, user data paths
    app/         (from Hanuka) application framework: first start (find the game folder), settings, menus, pause menu,
                 Options > Enhancements, packaging
    dev/         (from Hanuka) dev mode with Dear ImGui: overlay, log, time control, viewers for the game's state
    gpu/         the renderer the games draw with: 2D sprites and tiles and/or 3D meshes as the games need (from the
                 inventory), on OpenGL / Vulkan / software as Hanuka's backends
    audio/       mixer, the games' sound formats (WAV, ADPCM, ...), music (CD audio replaced by files, MIDI, tracker
                 modules, MP3 / Ogg) as the games use them
    formats/     readers for the games' files (archives, images, models, levels, scripts), each documented in docs/formats/
    game/        the shared engine of the three games: main loop, objects, collision, weapons, enemies, levels, HUD,
                 menus, saves
  titles/<game>/ per-game data and differences (supported versions by data-file SHA-1, which files, quirks);
                 not `games/`, which the .gitignore keeps for local copies of the games
  tools/         our own offline tools (ROM-free equivalents: format inspectors, a checker against the original)
  docs/
```

**Sharing with Hanuka** (open: how): Hanuka's `core`, `platform`, `app` and `dev` are game-agnostic and are what
Hanatoka needs. Options: (a) extract them into a shared library repo both engines use; (b) Hanatoka uses
hanuka-engine as a submodule and links only those libraries; (c) a copy that drifts. Recommendation: (b) first (no
change to Hanuka), (a) when both evolve them.

## First start (bring your own game)

1. The player picks the game's installation folder (file dialog or drag and drop; remembered in the settings).
2. The engine identifies the version by the SHA-1 of key data files (the `.apk` archives) against the game's list of
   supported versions (the only game-derived values this repo carries, as Hanuka's ROM checksums).
3. Assets are read from that folder whenever needed; nothing is copied or converted into our folders. Save data,
   settings and logs go to the user data folder (as Hanuka: `%APPDATA%\HanatokaEngine\<game>`, portable mode with a
   `user` folder).
4. Copy-protected or CD-based installs: what the game reads from the disc (CD audio, data files left on the disc)
   comes from a folder the player provides (a copy of the disc's files, CD audio as files); to decide per game. The
   AirStrike games need none of this: everything is in the install folder, and their CD check is off.

## Checking against the original

The reference is the original game running on Windows (or an XP virtual machine): recordings of input and of the
game's state (score, positions, RNG) from the original, compared with Hanatoka's run, as Hanuka checks against its
oracle. How the original's state is captured (a debugger script, a memory reader) is decided with the first game.

## Open questions

- Full versus trial copies: whether the AirStrike trial builds differ from the full ones in their data or only in the
  executable / registry (if only the latter, data hashes can't tell them apart; see the "Versions supported"
  decision). Whether aidisumairu's copies are full versions.
- Platforms: the same as Hanuka (Windows, Linux, Android; no macOS)?
- Sharing Hanuka's base: submodule, extracted library or copy.
- Dev mode in every build, off by default (as Hanuka)?
- Third-party libraries: as Hanuka (SDL3, Dear ImGui, the Vulkan SDK), plus decoders the games' formats need, each a
  user decision. From the inventory: tracker music (MOD / XM / S3M / IT and BASS's `.mo3`; libopenmpt plays all of
  them), JPEG and PNG for the sequels (stb_image or libjpeg / libpng), zlib if the archives turn out compressed.
