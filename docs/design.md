# Hanatoka Engine — design

## Decisions

| Topic | Decision |
|---|---|
| Purpose | **A native engine for Windows XP-era PC games** (user, 2026-10-18): the games are reverse engineered and rebuilt as our own engine, multi-platform, with game-specific enhancements, as Hanuka does for Sega games |
| First games | **Three helicopter shoot 'em ups** that share the same or a similar engine (user, 2026-10-18): **AirStrike 3D** (v1.70), **AirStrike 3D II** (v2.51) and **AirStrike 3D II: Gulf Thunder** (v2.71), DivoGames; the H1 inventory confirms one engine ([engine.md](engine.md)) |
| Rebuild way | **Reimplementation** (user, 2026-10-18, following the recommendation after the H1 inventory): small C programs, data-driven with a scripting language, fixed-function OpenGL 1.x / Direct3D 8, BASS; our own C++ engine written from the reverse engineering |
| First playable | **AirStrike 3D II first** (user, 2026-10-18): the richest build; Gulf Thunder is the same executable with other data, AirStrike 3D (the older OpenGL branch) follows |
| Versions supported | **Full versions only** (user, 2026-10-18): supported versions listed by the SHA-1 of their data files (the executable isn't needed at run time, and players' executables may be patched); no trial / registration logic in the engine, nothing that unlocks a demo |
| Reference executable | **AirStrike 3D: the unmodified January 2007 build** (`AirStrike3D.orig.exe`, user, 2026-10-18), not the October 2007 build with the third-party startup fix. It crashes at start in Windows Sandbox (user, 2026-10-18), so the **running** reference is the October build (the agreed fallback); the January build stays the clean one for reading. The crash: the log's 4,096-byte buffer overrun by a modern driver's OpenGL extension string ([re/airstrike-3d.md](re/airstrike-3d.md)) |
| Repos | **hanatoka-engine is the engine core, each game has its own repo** (user, 2026-10-18), so other games can follow: the core is game-agnostic; the AirStrike engine (what the three games share) is a **module in hanatoka-engine** next to the core (user, 2026-10-18); the game repos are **hanatoka-airstrike3d**, **hanatoka-airstrike3d-ii** and **hanatoka-airstrike3d-gulf-thunder** (user, 2026-10-18): per-game version lists, differences, enhancements and packaging, on the engine |
| Graphics backends | **OpenGL and Vulkan** (user, 2026-10-18) |
| Platforms | **Windows, Linux and Android** (user, 2026-10-18) |
| Display | **Windowed and borderless fullscreen only, 32-bit colour only** (user, 2026-10-18): no exclusive fullscreen and no display mode changes (the originals' resolution, refresh rate, `ForceFullscreen` and colour depth choices are not rebuilt); on Android the game always fills the screen |
| Widescreen | **An enhancement that doesn't stretch the UI** (user, 2026-10-18): the 3D view widens to the window's aspect (the same vertical view, more to the sides), while the HUD, menus and full-screen images keep their original proportions (proposal: HUD elements anchored to their screen edges, menus and full-screen images centred at 4:3). Off by default like every enhancement |
| Separate engine | **Hanatoka is its own engine, not part of Hanuka** (user, 2026-10-18, following the recommendation): Hanuka's core is translating console CPU code onto a frame-based hardware model, which doesn't fit compiled x86 Windows programs; what fits is shared (below) |
| Method | **Reverse engineering the games' executables** (user, 2026-10-18): the engine's behaviour, the game logic, the file formats and the Windows / DirectX use come from the executables (Ghidra) |
| Assets | **Loaded from the player's own game folder** (user, 2026-10-18): the engine reads the original files where the game installed them; nothing of a game ships, no conversion step that writes game data elsewhere |
| Name | **hanatoka-engine** (user, 2026-10-18) |
| License | MIT, by aidisumairu (as Hanuka) |

## Goals

- Run the games natively on Windows, Linux and Android from the player's installed copy, without the original
  executable, Windows APIs or DirectX at run time.
- A game-agnostic core that further games can use: each game (or family of games on one original engine) adds its
  engine module here and its own game repo.
- Behave as the originals: game logic, timing, difficulty, scoring, saves; differences are bugs unless they are an
  enhancement behind an option.
- Display in a window or borderless fullscreen, always 32-bit colour (decisions table).
- Enhancements behind options, off by default (as Hanuka's Options > Enhancements): widescreen without a stretched
  UI (decisions table; to check per game: a wider view can show enemies earlier than at 4:3), rendering at the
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

Three layers: the game-agnostic core, engine modules (one per original engine), game repos.

```
hanatoka-engine/               this repo
  source/hanatoka/             the core, game-agnostic
    core/        (from Hanuka) logging, settings, files, hashing, serialization
    platform/    (from Hanuka) SDL3 window, presentation, input, audio output, frame pacing, user data paths
    app/         (from Hanuka) application framework: first start (find the game folder), settings, menus, pause menu,
                 Options > Enhancements
    dev/         (from Hanuka) dev mode with Dear ImGui: overlay, log, time control, viewers for the game's state
    gpu/         the renderer interface and its OpenGL and Vulkan backends (3D meshes, sprites, the fixed-function
                 features the games used: blending, fog, environment maps, multitexture)
    audio/       mixer, 3D positioned samples, music players (tracker modules for the AirStrike games)
  modules/airstrike/           the AirStrike engine (DivoGames), shared by the three games
    formats/     `.apk` archives, MDL models, TGA, levels, object definitions; docs/formats/
    script/      the scripting language (SL) and its built-in functions
    game/        main loop, objects, collision, weapons, enemies, levels, HUD, menus, saves
  tools/         our own offline tools (format inspectors, a checker against the original)
  docs/

hanatoka-airstrike3d/, hanatoka-airstrike3d-ii/, hanatoka-airstrike3d-gulf-thunder/   one repo per game
  the game's supported versions (data-file SHA-1s), its differences and quirks, its enhancements, its app (name,
  icon, packaging for Windows, Linux and Android), its docs; uses hanatoka-engine (how: an open question)
```

The `games/` folder of this repo is ignored by git and holds local copies of the games for the reverse engineering;
it is not part of the layout.

**Sharing with Hanuka** (open: how): Hanuka's `core`, `platform`, `app` and `dev` are game-agnostic and are what
Hanatoka needs. Options: (a) extract them into a shared library repo both engines use; (b) Hanatoka uses
hanuka-engine as a submodule and links only those libraries; (c) a copy that drifts. Recommendation: (b) first (no
change to Hanuka), (a) when both evolve them.

## First start (bring your own game)

1. The player picks the game's installation folder (file dialog or drag and drop; remembered in the settings).
2. The engine identifies the version by the SHA-1 of key data files (the `.apk` archives) against the game's list of
   supported versions (kept in the game's repo: the only game-derived values the repos carry, as Hanuka's ROM
   checksums).
3. Assets are read from that folder whenever needed; nothing is copied or converted into our folders. Save data,
   settings and logs go to the user data folder (as Hanuka: `%APPDATA%\HanatokaEngine\<game>`, portable mode with a
   `user` folder).
4. Copy-protected or CD-based installs: what the game reads from the disc (CD audio, data files left on the disc)
   comes from a folder the player provides (a copy of the disc's files, CD audio as files); to decide per game. The
   AirStrike games need none of this: everything is in the install folder, and their CD check is off.

## Checking against the original

The reference is the original game running in **Windows Sandbox** on Windows 11, where all three run (user,
2026-10-18; the games are never run on the host itself), or an XP virtual machine if needed: recordings of input and of the
game's state (score, positions, RNG) from the original, compared with Hanatoka's run, as Hanuka checks against its
oracle. How the original's state is captured (a debugger script, a memory reader) is decided with the first game.

## Open questions

- Full versus trial copies: aidisumairu's three copies are full versions (2026-10-18), so their data hashes are the
  supported list. Open: whether a trial copy's data is identical (then data hashes can't tell them apart, and the
  engine needs another sign of a full version; see the "Versions supported" decision). The reverse engineering of
  the trial check in AirStrike 3D II answers it.
- How the game repos use hanatoka-engine: a git submodule, CMake FetchContent, or an installed package.
- Sharing Hanuka's base: submodule, extracted library or copy.
- Dev mode in every build, off by default (as Hanuka)?
- Third-party libraries: as Hanuka (SDL3, Dear ImGui, the Vulkan SDK), plus decoders the games' formats need, each a
  user decision. From the inventory: tracker music (MOD / XM / S3M / IT and BASS's `.mo3`; libopenmpt plays all of
  them), JPEG and PNG for the sequels (stb_image or libjpeg / libpng), zlib if the archives turn out compressed.
  Found since (2026-10-19): the archives aren't compressed and the data has no JPEG or PNG (every texture is TGA, read
  by our own reader), so no image decoder is needed for the shipped data; the sequels' loader would accept a `.jpg`
  dropped into the folder (a mod), which a decoder would cover.
