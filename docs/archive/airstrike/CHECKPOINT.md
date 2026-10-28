# Checkpoint — 2026-10-27 (the Android block planned, zips in any layout; formats, entities, the script interpreter, H2, the world, the level's end, H4: the level drawn, the HUD, D3D12MA, the frame rate cap, the dev mode, the render hitches, Vulkan's pipeline cache, the backends' modern paths, the starting upgrades, the menus, AirStrike 3D's start-game menu, its other menus, the game data setup, the pipelines prepared, the live renderer switch, the intros, the tutorial tip, AirStrike 3D's water, the backends' modern paths, the launcher's options)

> **Archived 2026-10-28**: the AirStrike module is done (the user: "all done and good"); waiting for feedback and
> enhancements. The live checkpoint is the repo root's [CHECKPOINT.md](../../../CHECKPOINT.md).

Start here each session. Then [docs/design.md](../../design.md), [TASKS.md](TASKS.md) and
[docs/reverse-engineering.md](../../reverse-engineering.md).

## Standing rules (from the user)

- **Never commit or distribute a game's files** (executables, DLLs, data, assets) or anything generated from them
  (decompiled code, extracted assets, dumps, Ghidra projects). The player's installed copy is the only source.
- **Assets come from the player's own copy, set up once** (user, 2026-10-25, replacing "from the game folder, in place"
  of 2026-10-18): the first start copies the game's data folder (from its installed folder or a zip of it) into
  Hanatoka's user folder (`data/`, `dataexe.bin`, `manifest.json`); the game plays from that copy.
- **Our own code**, written from the reverse engineering; decompiler output is a reading aid only. MIT.
- **Don't commit unless asked**; at the end of each session give the commit message for each changed repo (the user
  commits).
- **Credit the user as "aidisumairu"** in licenses, credits and docs.
- **Record user decisions** here and in docs/design.md's decisions table.
- **The user tests themselves**: say what to test.
- **Build the games in their own repos** (user, 2026-10-23): `E:\Code\hanatoka-airstrike3d*\build\msvc` (configured
  against this checkout and `E:\Code\libhanahanu`), never a scratchpad build, so the user can run what was checked.
- Before reporting back once there is code: Debug build without warnings and the tests passing.

## Decisions (user, 2026-10-18)

- **Hanatoka Engine**, a native engine for Windows XP-era PC games, separate from Hanuka Engine (which stays for Sega
  consoles); Hanuka's game-agnostic base (platform, app, dev mode, GPU backends) is the model and may be shared.
- **First games: three helicopter shoot 'em ups** that share the same or a similar engine (named below).
- **Method: reverse engineering the executables** (Ghidra); the engine is rebuilt from it with game-specific
  enhancements.
- **Assets from the actual game folder**: nothing of the games ships or is converted into our folders (since
  2026-10-25 copied once into the player's own Hanatoka user folder: the standing rule above).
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
- **Direct3D 11 for the Windows build** (user, 2026-10-19): a third backend, Windows only, beside OpenGL and Vulkan.
  **Windows starts with Direct3D 12**, falling back to Direct3D 11 then OpenGL (user, 2026-10-23; `Settings::mRenderer`,
  the player's choice kept in settings.json; OpenGL elsewhere).
- **Direct3D 12 too** (user, 2026-10-23, during the Direct3D 11 work): a fourth backend, Windows only.
- **The GPU backends follow libhanahanu's docs/GRAPHICS_BACKENDS.md (the must reference) and docs/gpu_backend_design.md**
  (user, 2026-10-23; libhanahanu's CLAUDE.md requires reading both before any graphics work, Hanatoka's CLAUDE.md
  points there): the version matrix (floors and targets; floors not changed without asking), capabilities queried into
  tiers (logged, force-floor), the modern path first and the floor's tested, shaders compiled offline, debug layers in
  Debug builds; prepare and cache, measure, no needless waits; for the backends and the 3D renderer's extensions. Its
  gaps: libhanahanu's README, "Graphics backends: where they stand".
- **The libraries GRAPHICS_BACKENDS.md names are in libhanahanu** (user, 2026-10-23, extracted at its root): the DirectX
  12 Agility SDK 1.619.6 (used: `hanahanu_use_agility` in `hanatoka_add_game`), D3D12MemoryAllocator 3.2.0,
  VulkanMemoryAllocator 3.4.0, volk 1.4.350 (not used yet).
- **The web build dropped entirely** (user, 2026-10-28). Was: **a web build, client side only** (user, 2026-10-20): WebAssembly (Emscripten), WebGL2 on the OpenGL backend's ES
  3.0 path, the player's game folder read in the browser and never uploaded (plan: docs/design.md, "Web build"; H7).
  The game folder is picked again on every visit (no copy in the browser's storage); where it's hosted is discussed
  after the main platforms are done (user, 2026-10-20).
- **The original's behaviour as read is kept, quirks included** (user, 2026-10-23; e.g. the HUD's mirrored power-up
  panels culled): changes only as an option.
- **Frame rate: 60 by default; 120 / 144 / 180 / 240 / unlocked as an option** (user, 2026-10-23: the game looked
  sped up on a high-refresh display); if a higher rate needs too much changing (logic or assets tied to frames), it stays
  locked at 60. **Checking the rates above 60 waits until all the games are done** (user, 2026-10-23).
- **The dev mode first for monitoring and debugging** (user, 2026-10-23): the frame rate above all; then the renderer,
  world and entity panels.
- **Display: windowed and borderless fullscreen only, 32-bit colour only** (no exclusive fullscreen, no mode changes).
- **Widescreen enhancement that doesn't stretch the UI**: the 3D view widens, the HUD / menus / full-screen images
  keep their original proportions (proposal: HUD anchored to the edges, menus and images centred at 4:3).
- **Sharing with Hanuka: libhanahanu** (user, 2026-10-20; replaces "a copy that drifts" of 2026-10-19): a shared base
  repo (`E:\Code\libhanahanu`), a submodule of both engines, with **only what both can use** (core, platform, the dev
  mode's shell); apps, renderers, input mappings and dev viewers stay in each engine. Started from Hanatoka's copy;
  Hanatoka switched first; Hanuka adopts it in its own session (a task and next step in Hanuka's repo).
- **Options in the game's own menus** (user, 2026-10-19): no Hanuka-style Esc pause menu; options and enhancements
  appear in each game's original options screens, drawn as the game draws its menus (a native feel).
- **No full / trial check** (user, 2026-10-19): a trial copy whose data is identical to the full version's runs as the
  full game (abandonware).
- **AirStrike 3D II's Information menu restored** (user, 2026-10-24, replacing "left out" of the same day): its 8 pages
  are read from the player's executable like the radio talk (next); without a readable copy the button stays out.
- **Text that lives only in the executable is read from the player's copy at run time** (user, 2026-10-24): AirStrike
  3D II's levels' radio talk and the information pages; the title names the executable with its SHA-1
  (`AirStrikeTitle::mExecutable`), the engine keeps only addresses and layout; a missing or other copy leaves both out.
- **AirStrike 3D II's Options** (user, 2026-10-24): the display rows remapped to Hanatoka (Resolution = window size
  presets, Refresh rate = the frame-rate cap, Fullscreen = borderless, Color Depth removed); Hanatoka's own options
  (renderer, widescreen, …) as extra rows in the same panel.
- **The progress is Hanatoka's own `progress.json`** in the user data folder (user, 2026-10-24): `game.bin` is never imported (user, 2026-10-25) and neither
  read nor written.
- **Gamepads: SDL only, their own bindings, no WinMM joystick** (user, 2026-10-24, replacing the same day's "as the
  original's joystick"): defaults RT fire, RB switch weapon, LT missile, LB switch missile, A / B use item, X / Y switch
  item, d-pad and left stick to move (360°, speed by the stick's depth); **each player on one device** (Configure
  Controls' Device: Keyboard, Mouse, or a gamepad by name; the mouse and a gamepad for one player only, the keyboard
  shared; user, 2026-10-24, replacing the separate gamepad sets); the button names chosen in Options' Button
  Labels (Xbox default, PlayStation, Nintendo), not detected; Trigger Fire Rate an Options enhancement; the pad
  navigates the menus (A activates the focused item), Start pauses.
- **Options**: Renderer the top row, Refresh rate labelled "FPS Limit" with "… fps"; three tabs on the panel's title tab
  (General, Enhancements, Controls; Left / Right, LB / RB); Mouse Control removed for the Mouse & Keyboard device
  (the mouse steers, the movement rows hidden); the Device a button in Configure Controls' place (user, 2026-10-24).
- **Menus by keys and pad**: Back only by Escape / B; the start-game menu Down into Difficulty / Game mode and Return /
  A Next; Choose Helicopter Left / Right the helicopter and Return / A Start (user, 2026-10-24).
- **AirStrike 3D's start-game menu by keys and pad** (user, 2026-10-25, replacing the same day's Left / Right for the
  grid): three sections, Difficulty / Game mode, the missions, the helicopters, switched by LB / RB or Tab; the grid by
  Up / Down / Left / Right (locked ones skipped); Start on A / Return; in 2 Players player 2's device as set in
  Configure Controls moves only player 2's helicopter; the mouse as the original; the focused section marked by a
  glowing rectangle with "P1" at its bottom left, always shown.
- **The HUD's mirrored panels** (user, 2026-10-25, over the 2026-10-23 "culled as read"): an Enhancements option,
  "Mirrored Panels", **on by default** (the sequels' player 2 HUD and the single player's power-up panels drawn).
- **The game data copied into Hanatoka's user folder** (user, 2026-10-25; built, docs/data-setup.md; replaces "in
  place"): the game's data folder as `data/`, the executable's text as `data/dataexe.bin`, the first setup from the game
  folder or a zip. Its open points (user, 2026-10-25): **zip reading by our own reader on zlib** (not miniz); **always
  copy** (no playing in place as a fallback); **the executable missing (or not the known one): the setup refuses**.
- **AirStrike 3D's gamepad movement**: 8 directions as its script takes them; **Analog Movement** (user, 2026-10-25), an
  Enhancements option, off by default: any angle, the speed by the stick's depth, as the sequels.
- **AirStrike 3D's Options in II's three tabs** (user, 2026-10-25, over its original one page with Configure Controls as
  a picture button): in its look (its headers, its black box with the tabs along the top, its picture buttons).
- **No shader or pipeline compiled in play** (user, 2026-10-25: the first-run stutters at a new model or effect): every
  state the draws can use prepared behind a loading screen, at the start (the menus' setup) and after a renderer switch
  (in a level: its loading picture; the menus' and the level's states both).
- **The display settings change in a level too** (user, 2026-10-25, over the original's greyed rows), the renderer
  switched live (not at the next start), re-prepared behind a loading screen.
- **AirStrike 3D's Options header on every tab** (user, 2026-10-25: consistency; Configure Controls' header unused).
- **"Fix Missing HUD"** is the sequels' Mirrored Panels option's label (user, 2026-10-25).
- **The intros as the originals'** (user, 2026-10-25): Settings.xml's DivoGames page in all three, AirStrike 3D II's
  intro comic after it (docs/game/intro.md).
- **The main menu's version and copyright** (user, 2026-10-25): Settings.xml's as the original's; under the version
  "Hanatoka v<engine>" and "Hanatoka <game name> v<game repo version>", under the copyright "2026 aidisumairu".
  **AirStrike 3D's copyright is "Copyright 2003-2007 DivoGames"** (user, 2026-10-25: GameTonic only repackaged it).
- **No menu music during the intros** (user, 2026-10-25, as the originals): the background level's music from their end.
- **The January AirStrike 3D build stays refused** (user, 2026-10-25: not needed); `pack` takes only the executables the
  setup accepts.
- **Settings.xml's Logotypes not built** (user, 2026-10-26: AirStrike 3D's is GameTonic's logo).
- **libhanahanu's open graphics items done now** (user, 2026-10-26: markers, WARP, Vulkan's synchronization2 and timeline
  semaphores, OpenGL's 4.x paths).
- **The sequels' particle effects as an AirStrike 3D enhancement: planned, the user decides** (user, 2026-10-26: "if the
  later game effects is considered an enhancement, plan to make an enhancement option"; docs/game/particles.md).
- **Render Scale in Options' General** (user, 2026-10-26): 50, 60, 70, 80, 90, 100 %, 100 by default; **Resolution
  greyed while Fullscreen is on**. **The menus' mouse over the 4:3 picture** in a wider (pillarboxed) window (user, the
  same day: it followed the whole ultrawide width).
- **Widescreen: General's Aspect Ratio, under Resolution** (user, 2026-10-26): 4:3 (default), 16:9, Auto (the window's
  whole width); built: the 3D view widens, the menus and pictures stay 4:3 in the middle; **the HUD (and the FPS
  counter) anchored to the image's edges, AirStrike 3D's and Gulf Thunder's menu bars across it** (user, the same day).
- **Android: arm64-v8a only** (user, 2026-10-26): no x86_64 build, no emulator testing; the setup takes a zip only
  there (SDL has no Android folder dialog).
- **The Android block before the web build** (user, 2026-10-27; design.md "Android (H7)"): **zips in any folder
  layout** (each file matched by its SHA-1, copied to its right path); **landscape and reverse landscape only**;
  **libhanahanu's docs/android guides followed, the general parts built in libhanahanu** (Hanuka can use them; the
  earlier arm64-only APK and OpenGL ES first stand over the guides' AAB / x86_64 / Vulkan defaults); **touch controls**
  from the game repos' layouts, only in play without a story dialog, fading in, fading out at a dialog and mission
  success; **Touchscreen a Configure Controls device**: drag each control, Size and Opacity, no remapping; **Mouse &
  Keyboard / Keyboard only when connected**, no cursor without a mouse (System Cursor kept); **menus by touch**: swipe
  scrolls lists, sliders dragged, no highlight from touch; **testing in its own session** with the phone on USB
  debugging.
- **Hanatoka's splash: nanosvg** (user, 2026-10-26) for its layers, rasterised at run time (not pre-rendered PNGs).
- **Game repos use hanatoka-engine as a git submodule**; **dev mode in every build, off by default**; **all the
  proposed third-party libraries allowed** (SDL3, Dear ImGui, Vulkan SDK, libopenmpt, stb_image or libjpeg / libpng,
  zlib) (user, 2026-10-19).

## State

H0 and H1 done; H3 under way: the `.apk` archives, all text definitions, the level maps, models and textures are understood and readable, and the terrain is built as the game builds it. First code: the CMake project
(presets and compiler options as Hanuka's), `hanatoka::core` (types), `hanatoka::airstrike` (`Apk`, `FileSystem`),
`hanatoka-airstrike` (list / mount / extract / objects; was `hanatoka-apk`), 23 unit tests on synthetic data. Debug
build without warnings, tests pass.

**2026-10-19**: the text tokenizer and the object definitions (`ScriptReader`, `ObjectTable`, the game's folder walk
`FileSystem::list`), every rule from AirStrike 3D II's code ([docs/formats/text-definitions.md](../../formats/text-definitions.md)).
Checked on all six installs: **956 objects for Gulf Thunder, as its own `game.log` reports**; 1,533 for AirStrike 3D II,
864 for AirStrike 3D; no unknown keys. The folder walk lists an entry once per archive (the second AirStrike 3D
install parses most object files twice, the patch archives' definitions win).

**2026-10-19, later**: the level list, weapons and particle systems (`LevelList`, `WeaponTable`, `ParticleTable`), each
from its parser in AirStrike 3D II; `EngineVersion` for the one difference found between the branches (AirStrike 3D's
`water` has one texture, from its own level parser). `hanatoka-airstrike defs <game>` loads everything: **all six
installs load completely** (AirStrike 3D: 24 levels, 63 weapons, 80 particle systems; AirStrike 3D II: 20 / 71 / 109;
Gulf Thunder: 26 / 88 / 126). 29 unit tests.

**2026-10-19, HMAP**: the level maps (`LevelMap`, from `G_LoadMap` 0x4113c0; [docs/formats/hmap.md](../../formats/hmap.md)):
header, object type and item tables, terrain (height + colour per cell), placed objects (cell x / y, a 0–15 byte,
item, script, path of 32-byte points scaled to world units: × 40 + 20), the stable sort by y, the star count.
`hanatoka-airstrike maps <game>`: **every map of every install loads**, one format in both branches; four maps name
undefined object types (data bugs the game logs too). Side find: `game.bin` is the save / high-score file
(`G_LoadBin` 0x4069e0, XOR key + checksum). 31 unit tests.

**2026-10-19, models and textures**: `MDL!` models (`Model`, from `R_LoadModel` in both branches, the same function;
[docs/formats/mdl.md](../../formats/mdl.md)) and TGA (`TgaImage`, from AirStrike 3D's `R_LoadTGA`;
[docs/formats/tga.md](../../formats/tga.md)) with each branch's texture lookup (`findTexture`): AirStrike 3D always
`<name without extension>.tga` through its file system, the sequels D3DX on loose files only (as given, `.tga`,
`.jpg`). Load-time steps as the game: smooth normals rebuilt from the faces when the header flag is set (flag 0 =
one normal per face, in every model), identity axes for version 2 tags, the radius from the stored box. `ByteReader`
shared by the binary readers. `hanatoka-airstrike models` / `textures`: **every model and TGA of every install
loads** except 0-byte models (4–6 per game, "File header corrupted." in the game too); two bridge models are damaged
(a wrong count shifts their sections; junk boxes give an infinite radius). Finds: the models' own texture names are
mostly 3ds Max leftovers, **the objects' `skin` is the real texture** (all but 76 / 7 / 7 objects have one); no skin
exists only in an archive, so the sequels' loose-only lookup loses nothing; no JPEG / PNG in the data. 40 unit tests.

**2026-10-19, terrain**: `R_BuildTerrain` in both branches ([docs/formats/terrain.md](../../formats/terrain.md);
`modules/airstrike/world/Terrain.h`). **The HMAP's 3 "colour" bytes per cell are a tile** (set, piece, rotation:
`tiles\tiles<set>.tga`, 64 × 64 pieces, quarter turns 3 / 6 / 9); `LevelMap::mTiles`. The terrain: heights resampled
(16.16 bilinear) to a (w+1) × (l+1) grid 40 apart, z from hmin / hmax, sunlight baked into vertex colours (`sun` =
colour, direction, ambient; darker towards hmin under water), per 32 rows a generated 256 × 256 texture blending the
level's texture1 … 4 by height (h / 86), a repeating detail texture, water alpha in the sequels. **Branch differences**:
AirStrike 3D averages triangle normals by angle (acos / cos), the sequels use slopes; AirStrike 3D gives vertices facing
away from the sun the raw ambient value (black); its tile coordinates lack the sequels' half-texel inset (an integer
division bug). `acos` confirmed (also in the models' normal axes). `hanatoka-airstrike terrain`: **every level of every
install builds, every texture and tile sheet found**; with an output folder it writes a level's generated textures and
sunlight as TGA. `Vector.h` shared. 46 unit tests.

**2026-10-19, scripts**: the `RCSL` compiled scripts ([docs/formats/rcsl.md](../../formats/rcsl.md);
`modules/airstrike/script/`): the file (header with counts and five entry points: spawn, main, damage, touch, callback;
sections CASH precache, DEFS engine variables, FUNC built-ins, DATA slot initialisers, STRG strings, CODE), the virtual
machine (`SL_Execute`: 14-byte instructions, opcode + flags + 3 operands; slots or per-player engine variables,
immediates, pointers; float arithmetic, integer-truncated ==, latent `wait` calls that yield per frame against a
thread timer, a 512-cell stack, 10,000 steps per run), threads and events (main resumes and restarts; handlers save
s0…s15), the built-in calling convention (arguments in s0…, a global return value and done flag). **The same VM in
both branches** (AirStrike 3D's 0x419be0 is AirStrike 3D II's code); built-ins: 101 in the sequels, 85 in AirStrike 3D
(`ScriptBuiltins`). `hanatoka-airstrike script` lists a script (statements, labels, strings for raw-integer immediates);
`scripts` checks them all: **every script of every install reads and checks clean**; AirStrike 3D's objects and maps
name 5 missing scripts. Ghidra skips table-only functions: a scratch-folder capstone reads them. 50 unit tests.

**2026-10-19, entities (reverse engineering, no code yet)**: [docs/game/entities.md](../../game/entities.md): the
1,024-entity pool, the 0x1f4-byte record with the script fields (a survey of every script's `index(e, n)`),
`G_InitObject`, `G_StartLevel` 0x40e1e0, the map-object spawner (a row spawns at viewFar = `g_map_pos` + 1,000,
at y × 40 − 20; map script, random player in multiplayer, yaw = direction × 30°, health / score factors), the frame
order, the three states (waiting / active / leaving) and the activation zone, think, damage, attachments. **Touch is
decided in screen space**: entities are projected to window-pixel rectangles (models: their box corners; bullets: a
segment from last frame's screen point), so height only matters through perspective; the widescreen option keeps
collisions if the vertical field of view stays. Paths: cubic Béziers sampled every 8 units, `MoveToNextWP` /
`RotateToNextWP`, waypoint delays; `LockTarget`; the player record and input (keys, mouse to the window centre, game
over when all lives < 0). **AirStrike 3D: the same entity code with packed structures** (0x1e3 bytes, fields 2 … 9
bytes lower, script field numbers the same; no effect timer). Correction: 0x419cd0 in `G_Frame` is the particle
systems. Scratch tools (outside the repo): `.text` sweep listings of both builds, `fields.py`, `rd.py`, `fstart.py`.

**2026-10-19, the script interpreter** (user: the thin first-level slice, the recommendation): level 1 (mission1,
`level1_tutor.hsc`) reaches 465 objects, 155 scripts and **66 of the 101 built-ins** (a scratch closure survey), so the
slice is built in steps. First step done: `ScriptMachine` (`modules/airstrike/script/`): a memory of 4-byte cells at
32-bit addresses for everything scripts reach (entity blocks, slots, engine variables; a 64 KB null guard), every
opcode, script functions, latent `wait` and the timer, the events (handlers save s0 … s15), engine variables per
player, the faults the original quits on (`ScriptFault`); the maths / vector / axis built-ins exactly as the
originals' (`defineMathBuiltins`, the C runtime's `rand()`); details in docs/formats/rcsl.md. `hanatoka-airstrike vm`
runs every script's events on stub engine built-ins: all installs run clean except where a stub's 0 is used as an
entity. 60 unit tests. Open: the sequels' FPU precision (`CreateDevice`'s flags).

**2026-10-19, H2 (user: H2 first, then the slice)**: Hanuka's base copied (a copy that drifts) as `hanatoka::core`,
`::platform` (window, audio, file / folder dialogs, the opengl and vulkan backends presenting the game's image), `::dev`
(the dev mode); the console parts removed (the frame description and its passes, the software / opengl-software
backends, frame pacing, Mega Drive pad input, the pause menu, OSD, packaging). Hanatoka's own: `platform::Input` (raw
keys, mouse, gamepads; each game maps them) and `hanatoka::app` (variable frame time, no engine menus as decided; the
first start: a folder dialog or a dropped folder, identified by the archives' SHA-1 (`GameFolder`), remembered as
"GameFolder" in settings.json; `-gamefolder`, `-frames`, `-dev`, `-renderer`, `-portable`). An empty test game
(`hanatoka-test-game`, a ctest smoke run). `modules/airstrike/game/AirStrikeGame` (what the game repos run: mounts the
folder, shows the title's logo at 4:3 as a stand-in). **The three game repos** (`E:\Code\hanatoka-airstrike3d`,
`-ii`, `-gulf-thunder`): git init only, nothing committed; the engine as the `hanatoka` submodule or else the sibling
checkout; their version lists from the local installs (all six identified: AirStrike 3D 1.70 and 1.70 with pak3 / pak4,
II 2.51 and its other data release, Gulf Thunder 2.71). 61 unit tests.

**2026-10-19, repos and Ghidra**: the game repos have the engine as the `hanatoka` submodule (`../hanatoka-engine`,
pinned at the H2 commit; staged, the user commits) and a TASKS.md each (G0 – G4 after the engine's H4 – H7). Persistent
Ghidra projects in `E:\RE\hanatoka\` (AirStrike 3D II, Gulf Thunder, AirStrike 3D's January build) with the docs/re/
names and the script built-ins applied by tools/ghidra/ (rerun after new names). The rea sessions stay ephemeral: the
docs remain the record.

**2026-10-19, the world (the slice's second step)**: the camera's scroll (42 units/s × the speed factor scripts set;
the view edges), the terrain height, the tag lookup and the axes' product read; `World` (modules/airstrike/game/): the
entity pool and record with the script blocks in the machine's memory, `G_InitObject` and its attach parts, the
spawner, states and activation zone, think order, attachments, damage, the engine variables; the structural entity
built-ins (create, remove, callbacks, attach, move, rotate, Damage, …), every other one a stub that notes its name.
`hanatoka-airstrike run <game> <level> [frames]`: **every level of the three games runs 40 seconds headless without a
fault**; mission 1 of AirStrike 3D II calls 7 stubs in 20 seconds and stops scrolling at 9,081 (its scripts). 65 tests.

**2026-10-19, players and paths (the slice's third step)**: reverse engineered and built: the paths (`G_InitPath`:
Béziers sampled every 8 units, the sample's parameter taken one step past, yaws 0 … 360 from acos, not ±180 as noted
before; `G_PathPosition`; `modules/airstrike/game/Path.h`), MoveToNextWP (no path: done, not deactivated, a doc fix),
RotateToNextWP (an overshooting step lands but is done the next frame), GetWaypointDelay, LockTarget (the candidate's
own player's helicopter), FreezeHealth, SetModel; the player built-ins (`PlayerBuiltins.cpp`: power-ups 16 / missiles
5 / upgrades 9, the cycling quirk: power-ups skip 6, 7, 9 only before the wrap; G_Get* return the current kind),
`G_PlayerInput` (the requests, game over, the direction bits; the mouse later), `G_SpawnPlayer` (clears both players'
items, ±100 in multiplayer), `G_NewGame` / `G_RestartLevel` (lives 2; the difficulty table, the same in the three
games, default 2: health × 0.75; the first view's enemies never count, the level's counts are zeroed after the first
spawn). The starting upgrades are game data (AirStrike 3D II's table at 0x48b3a8; Gulf Thunder's and AirStrike 3D's
not found yet): `World::newGame` takes them. **The FPU question answered**: the sequels' `CreateDevice` (0x42f971)
has no `FPU_PRESERVE`, so they run at 24 bits, as the interpreter assumed. 21 of 101 built-ins left as stubs; every
level of the three games still runs 40 seconds headless without a fault; level 1 now calls only PlaceLight, Shoot and
RotateTo / RotateToClamp as stubs. 69 unit tests.

**2026-10-19, RotateTo and Shoot**: `RotateTo` / `RotateToClamp` (0x4209b0, 0x420c20: the target's direction in the
caller's own axes, yaw flag 1 / pitch flag 2 stepped at the turn speed, done when every axis asked is within 0.1°;
the clamp takes (max, min)); the axes' inverse (0x417250) **has a slip in element 7 (a0·a8 for a0·a7), kept**
(`invertAxesAsTheOriginal`). `Shoot` (0x420190): the missile at the tag (`World::tagPosition`, G_TagPosition) with
side 4, the velocity × the weapon's speed, a model pushed forward by −min y, its spawn handlers and one think, the
damage × g_damage_factor unless player 1 fired; the flash attached at the tag. `World::setWeapons` (the run tool
loads them). 16 of 101 built-ins left as stubs; every level of the three games runs 40 seconds headless without a
fault and **no level calls a gameplay stub in that time** except RadialDamage(Player) (4 levels); the rest are the
renderer's, sound's and HUD's (PlaceLight, StartSound, CameraQuake, TerraMorph). 71 unit tests.

**2026-10-19, the view and collisions**: `R_SetupScene` (0x430a20) / `R_SetupFrustum` (0x41ca10) reverse engineered
and rebuilt (`modules/airstrike/game/View.h`): the view record (camera + 0x28) from G_UpdateCamera, the projection
**D3DXMatrixPerspectiveFovRH** (near 4, far 2,000 or the fog's), view = translation × RotationYawPitchRoll (the −45°
pitch looks ahead and down), view × projection, six planes (the near one OpenGL's formula); R_ProjectPoint (window
pixels, **y up**), R_ProjectBox (a corner lowers the min **or else** raises the max), the screen and frustum tests,
the terrain tree's visible box (R_InViewBounds); `World`: G_ClipEntity, the leaving removal, G_TouchEntities /
G_TouchAll (`other` set around the handler), the segment test. **The draw runs after the entities**, so a frame's
tests use the last frame's view (as the original). Screen size 640 × 480 (`setScreenSize`; the original's is the
player's display mode; overlaps scale with the height only). Then RadialDamage / RadialDamagePlayer (× distance /
radius, the original's division, kept), PushPlayer. Checked by hand geometry (the 45° point at the window's centre,
the edges 72 and 1,008 ahead). Every level of the three games runs 40 seconds headless without a fault; shots hit,
things die and explode, the idle helicopter is shot down and respawns in several missions, mission 1's tutorial
advances; no gameplay stub is reached except EndLevel (one Gulf Thunder level). 13 of 101 built-ins left as stubs.
74 unit tests. `run` reports player 1's health and lives.

**2026-10-20, the camera and the level's end** (docs/game/entities.md, The camera; The level's end): reverse engineered
in both branches and built: `G_KeepInView` (`keepInView`, View.h: x clamped between the last frame's left / right
planes at the helicopter's y and z, margin 10; multiplayer: only players with lives); the in-play camera each frame
(the mode's height, pitch, field of view; yaw and roll 0; the multiplayer follow); **CameraQuake's shake is yaw, roll
and field of view, not position** (a · e^(−2t) · sin of 24t / 12t / 18t; 3 s; the same in AirStrike 3D); the view
record now filled in the camera update as the original. `EndLevel`: per record lives, the score so far and a rating
(score share × 0.5 + stars share) for the next level, which `newGame(startLevel, …)` carries on when the start level is
the one EndLevel led to (the +0x140 / +0x144 / +0x158 … meanings found); AirStrike 3D's only opens menu levels.
`GameOver`. `G_ScorePopup`: kills add to `p_scores` and spawn the `score_num` digits. The key bindings' bits
(0x410bf0): **fire is `p_action` 0x1**, missile 0x2, power-up 0x4, the switches 0x100 / 0x200 / 0x400 (keys too).
`run <game> <level> [frames] [p_action]` holds input: mission 1 flown left / right stops at x 426.7 / 853.3 (kept in
view), fired for 2 minutes it scores 7,270. Every level of the three games runs 40 s without a fault (Gulf Thunder
mission 11 ends itself at 31 s; missions 20 / 21 reach game over idle). 10 built-ins left as stubs. 76 unit tests.
A level-1 test on the game's data can't be a unit test (no game files in tests): `run` is that check.

**2026-10-20, H4 started: the level drawn** ([docs/game/rendering.md](../../game/rendering.md)): the sequels' Direct3D 8
pass reverse engineered (R_SetupScene's order, the device defaults, blend modes, the terrain's stages, the model draw
record and lighting; addresses in docs/re/airstrike-3d-ii.md, "Renderer"). **The renderer**
(`hanatoka/gpu/Renderer.h`): Direct3D 8's fixed-function pipeline as an interface (Direct3D's conventions and enum
numbers), so the module sets states and draws as the original; `OpenGlRenderer` (one shader: the ambient / one light,
two texture stages with Direct3D's ops, alpha test, vertex / table fog, flat shading with Direct3D's first vertex; the
frame into a texture with depth, presented instead of the uploaded image); `GpuBackend::getRenderer`,
`FrameContext::mRenderer` (null on vulkan: the logo shows). **`LevelRenderer`**: fog, the terrain (generated textures,
detail **add signed** as on every card: the caps' TextureOpCaps), the models (the entity's own draw record: render
flags, the definition's blend with its fog colour swaps, Gouraud only for smooth normals, the record scale, the CPU
ambient-cube lighting (R_LightModel 0x433800 with R_ModelNormalAxes' weights), three sort lists, a parent before its
attachments). **`AirStrikeGame`** plays a level (`-level <id>`, else the first) with the original's default keys
(arrows, Ctrl, Shift, Space, Z / X / C; mouse buttons; `World::keyAction` as the key handler). The app: `-windowshot=FILE`
(with `-frames`, the window as PNG), unknown options warned after the game's startup, `Application::getCommandLine`.
Seen in screenshots of mission 1 (AirStrike 3D II built against this checkout, its repo untouched): terrain, trees,
rocks, pickups, the rotor blurs translucent; the player's camouflage skin matches the ground (the original's glitter
and shadow make it stand out: not yet). 77 unit tests.

**2026-10-20, libhanahanu** (user): the base shared with Hanuka moved to its own repo, `E:\Code\libhanahanu`
(namespace `hanahanu`, macros `HANAHANU_`, targets `hanahanu::core` / `::platform` / `::dev`, the SDL3 / ImGui / Vulkan
CMake; its README and CLAUDE.md), started from Hanatoka's copy. Only what both engines can use: the frame pacer,
Hanuka's frame renderer and software backends, pad mapping and console viewers stay in Hanuka. New in it: **backend
extensions** (`gpu::BackendExtension`, `Window::setExtensionFactory`, `OpenGlBackend::getGl` / `isEs` /
`setGameTexture`): an engine's own drawing on a backend. Hanatoka on it: `source/hanatoka/Hanahanu.h` reads the
library's names as Hanatoka's (a using-directive in namespace hanatoka), the 3D renderer moved to
`source/hanatoka/gpu/` (`hanatoka::gpu`, the opengl backend's extension: `createRenderer`, `getRenderer`), the
app sets the factory. Found as the `libhanahanu` submodule, else `../libhanahanu` (`HANAHANU_DIR`). The library has
no commit yet, so it isn't a submodule yet (next steps). Debug build clean, 77 unit tests and the smoke test pass;
AirStrike 3D II's mission 1 draws as before.

**2026-10-20, on GitHub** (user): every repo pushed to `github.com/aidisumairu/`; submodule URLs are the GitHub ones
(hanatoka-engine's `libhanahanu`, the game repos' `hanatoka`); the game repos' `hanatoka` pinned at the libhanahanu
commit (a8c89c2), cloned with `--recursive`. AirStrike 3D II's repo builds on it without warnings.

**2026-10-22, libhanahanu 68beeb5**: submodule moved to it (backends software and opengl-software, falling back
vulkan -> opengl -> opengl-software -> software; Vulkan accessors for extensions; dev window hooks `mDraw*`,
`isPanelShown`). The 3D renderer stays an extension of `opengl` only (no 3D on the other three: the game draws
nothing there); `OpenGlRenderer::beginFrame` now calls the public `OpenGlBackend::startTiming`, so the 3D pass counts in
the GPU time. Debug build clean, tests pass. A Direct3D backend is planned in libhanahanu (its CLAUDE.md).

**2026-10-22, the tiles** (rea worked this session): `R_DrawTerrainTiles` (0x4377d0) read and built
(`LevelRenderer::makeTiles` with the textures, drawn after each chunk: alpha blend, depth writes off, z-bias 1,
triangles (i2, i3, i0), (i0, i1, i2) with the terrain's colours). Checked with `-windowshot` from a scratch build of
the AirStrike 3D II repo against this checkout (`-DHANATOKA_DIR`): mission 2's road tracks appear, absent before.
First reads of the trails (0x430280 / 0x4300e0), the particle systems (0x435970 / 0x435070) and the 2D layer
(0x4309b0 / 0x430880 / 0x42e1c0) in docs/game/rendering.md and docs/re.

**2026-10-22, the rest of the 3D pass** (user: "continue until the rest of the 3d pass, then check"; rea plus a capstone
helper in the session's scratch folder for the parts Ghidra drops):
- **Particle systems** (docs/game/particles.md): the definition's layout, instances (a pool of 256) made only by
  `attach` naming a particle system (a holder part that places it each frame), the emitter (nine rand() from the
  scripts' sequence), the update after the entities, the draw (`coords`, `draw_mode`, frame grid with the rows slip).
  `game/Particles`, `World` (holders, `runParticleSystems`, `activate` / `deactivate` / `remove` on the emitter),
  `LevelRenderer::drawParticleSystem`; the game loads `particles\*.ps`. Shortcut: the particles' damage not dealt.
- **"Trails" are skid marks** (`skid_mark`, entities.md Skid marks): 0x414850 keeps them (points every 1 / 2.4 s, 23
  and a 24th slot, 10 s), 0x430280 draws them. `game/SkidMarks`, `World::runSkidMarks`, `LevelRenderer::drawSkidMarks`;
  the parser's struct renamed `SkidMarkDef`.
- **Water** (0x438860 / 0x438650 / 0x436440): strips per 8-row block (`Terrain::mWaterStrips`), the shine texture
  (stage 0, × 2) under the water texture (stage 1, × 1.5, blended by its alpha), both drifting with a phase; per chunk.
- **Environment maps** (0x433e60 / 0x435e70): coordinates from the absolute normals through world × view; GLITTER,
  CHROME, QUAD. `World::clock()` for QUAD's turn.
- **Dynamic lights** (0x4305f0 / 0x430670, `R_LightModel`'s second part): points and spots from `light` / `light_dir`
  (radius, colour; direction, cone angle), 32 a frame, added by the thinks; RF_NODLIGHT.
- **The terrain tree's strips**: the same diagonal as our chunks; the flat underwater pairs left out span the same
  surface, so the chunks stay (documented).
Checked: Debug build clean, 87 tests (new: particles, skid marks) and the smoke test pass; screenshots from the scratch
game build of missions 1, 2, 3, 4: pickups' and fires' particles, the river with its shore fade, tank tracks, roads.
The player's helicopter looks orange in mission 4's daylight: its fuselage parts' own skin (the base model with the
glitter is only the pods and wingtips; checked by painting that stage red).

**2026-10-23, the HUD** (user: "continue"; rea plus the capstone helper, read in the assembly where the decompiler
drops x87 and register arguments; docs/game/hud.md, docs/re "HUD"): `HUD_Draw` (0x40ac80) and what it calls. **Built**:
`game/Hud` fills the original's 2D records after `World::runFrame` (none at intermissions, after the level's end or the
game over): the level's name typed at 8 a second from the level clock's first second, shown 3 s, faded (shadow on
font_alpha.tga, text additive on font.tga, the glyph widths 0x49cc50); the panels (0x407d20): lives, the health bar
(it clamps the helicopter's health to its maximum, as the original), the weapon's levels and icon, the missiles, the
score, the power-ups (the icon table from the switch, read case by case). `LevelRenderer::draw2D` (R_Setup2D /
R_Draw2DQuad: 800 × 600 orthographic, v flipped; the original's −0.5 shift dropped (2026-10-26: Direct3D 9's rule,
our backends' pixel centres are at +0.5 already, kept it blurred the 2D layer); the HUD textures with or without mipmaps as the
original loads them). `World::levelTime` (0x49f90c). Read, not built: multiplayer's panels (0x408b00, not read),
the message (0x406f80: only the cheat codes set it), the fade (0x40b1c0: nothing sets its value), the developer
counters (0x40aa40), the typing sound. R_Setup2D keeps clockwise culling, so the mirrored (negative-width) power-up
panels and underlines come out culled; kept as read (user: keep the original's behaviour). Checked: Debug build clean, 90 tests
(new: HUD) and the smoke test pass; a window shot of mission 1 at ~3 s shows the health bar, the weapon panel, the
score frame, two lives and "Mission 1: Tutorial" typed at the bottom.

**2026-10-23, the particles' damage and Lightning** (user: keep the original's behaviour as read, quirks included;
"continue"). **Particles' damage** (0x40bbc0, docs/game/particles.md): every k-th slot (k = trunc(100 / amount), dead
slots counted; amount 0: slot 0 only) hurts at its place before it moves, (b − a) × age / life + a; the point projected
to the window, strictly inside a screen box: TOUCH_PLAYER every helicopter, else the first live entity in view with
health of side 2 (TOUCH_ENEMIES) / 5 (TOUCH_CIVILIAN); no player credited (`runParticleSystem`'s hurt callback,
`World::particleDamage`). The data's amounts are 3 … 25. **The model draw's 0x1000 / 0x4000 paths**: 0x1000 is the
`Lightning` built-in's beam (0x421310: each enemy in view within the radius in x / y gets a beam, damage × frame time ×
g_damage_factor, `wavegun_hit` every 0.2 s of its effect timer), drawn by 0x433260 (two crossed quads, lightning2.tga
scrolled by `time` × 3, additive, no depth test): `World::lightning`, `World::beams`, `LevelRenderer::drawBeam` (after
the sort-3 list: shortcut), `perpendicularVector` (0x416c50). 0x4000 (a white line, 0x4336f0) is set by nothing.
`Lightning` is called by the lightning gun's projectile, the lightning bomb power-up and Gulf Thunder's boss 2 shield
charger. Not reproduced: the original leaks one x87 register per entity struck. A scratch-folder script greps every
compiled script through `hanatoka-airstrike script` (the first try's regex was broken; the checks above are from the
fixed one). Checked: Debug build clean, 92 tests (new: particle damage, lightning) and the smoke test pass. Not seen in
the game yet (the start has neither weapon).

**2026-10-23, the sound effects** (docs/game/sound.md, docs/re "Sound"): the sequels' S_ layer on BASS 2.1 read
(S_Init 22,050 Hz; the samples table, 2D samples one playback, the others four, no override without Sound3D; the 32
slots at entities, a failed play keeping its slot until the teardown (kept); the frame update; the level's teardown
freeing every sample; the volumes × 100 truncated, linear curves; `config.ini` defaults SfxVolume / MusicVolume 0.5,
Sound3D 0; the listener's position never written (the origin: only matters with Sound3D); sounds and music read
**archives first** (0x406440)). **Built**: `hanatoka::audio` (source/hanatoka/audio: WAV decoding, a mixer resampling
voices to the output rate), `game/Sound` (registration, play / playAt, slots, update, volumes, render), `FileSystem`'s
`Lookup::ArchivesFirst`, the built-ins `StartSound` / `StartLoopingSound` / `StopLoopingSound` (the loop at entity +0x7c,
not stopped when the entity is freed), the HUD's typing sound (shortcut: registered in the level's table; the original
plays a start-up index the teardown leaves stale, decided by the menus' order), `AirStrikeGame` rendering each frame's
share into the app's audio. The data: every sound PCM mono WAV (8 / 16 bit). Not built: the music (MO3), the 3D path
(Sound3D 1), F5 … F8, the menus' sounds, pausing. Checked: Debug build clean, 96 tests (new: WAV, mixer, sound layer,
the archives-first lookup) and the smoke test pass; mission 1 runs with no sound missing in the log (not listened to).

**2026-10-23, the music**: libopenmpt 0.7.13 (allowed 2026-10-19) fetched by `cmake/HanatokaOpenMpt.cmake` (release
tarball, SHA-256 pinned; its sources built as `hanatoka::openmpt` with the bundled minimp3 / stb_vorbis, warnings off),
`hanatoka::audio`'s `ModulePlayer` (libopenmpt private to it), `Sound::playMusic` at each level start (G_StartLevel:
the level's `music\trackNN.mo3`, archives first, looped from its start, linear interpolation, the music volume).
`hanatoka-airstrike sounds` decodes every WAV and renders every module: all three games' 40 / 40 / 32 sounds and 5
modules each load and play. Checked: Debug build clean, 97 tests (new: the module player) and the smoke test pass;
missions 1, 2, 3, 5, 8 (all five tracks) start with no warning.

**2026-10-20, the sprites** (docs/game/rendering.md, Sprites; rea didn't connect this session: Ghidra headless with a
scratch decompile script and the capstone helper instead): `R_DrawSprites` / `R_DrawSprite` reverse engineered and
built (`LevelRenderer::drawSprite`, after the sort-3 models): `min` / `max` are the sprite's rectangle and texture
corners (x, y, u, v; the parser stores an unparsed 0 as the third), `frames` the grid (columns, rows; frame 0 top
left); type 1 billboards (RotationZ(angle) × Scaling(s, s, 0) × the view's columns, at the position), types 3 / 4
placed then turned about the world's z (the original's order, kept); depth flags, blend, skin × the record's colour,
a 4-vertex strip. `World` keeps the record's min / max / frames in the entity block (+0x180 … +0x1ac) as the original;
`R_AddEntity`'s lists as `recordList`. View's `multiply` / `toRadians` public. Mission 1 shows the pickups' glows and
the helicopter's navigation lights. 77 unit tests.

**2026-10-20, marks and shadows** (docs/game/rendering.md, Marks, Shadows): reverse engineered and built. **Marks**: the
terrain's cell triangles under a rectangle, clipped (Sutherland–Hodgman, the original's sides and crossings), fanned,
u / v across it (`world/Marks`: `buildMark`, `buildTurnedMark`); `TYPE_MARK` objects get theirs where they spawn;
`R_DrawMarks` (z-bias 2, depth writes off, the record's colour). **Shadows**: `R_RegisterShadow` keyed by model, skin
and angle (the first mode wins), per level; the map: the silhouette along the sun (modes 1 … 3) or straight down
(7 … 9), + 0x99 grey, 2 × 2 filtered; **rasterised on the CPU** (`world/ShadowMap`; no render targets needed);
projected shadows (map objects at their direction, `create`d models) as a mark built once, planar ones (the
helicopters) each frame under the entity turned by its yaw; drawn multiplied (z-bias 4) before the models. Slips kept:
the cell ranges' row-end clamp sets the column end; `create` registers its yaw in degrees as 30° steps. **A fix**:
blend mode 3 is (destination colour, **zero**), a multiply, not (…, one) (Direct3D's blend 1 is ZERO): `blend 3`
models were drawn too bright. `R_AddEntity`'s lists now gathered once per frame. `run` reports the shadows and marks.
The shadows are faint by design (0x99 at most; leaves partly transparent): to compare with the sandbox. 80 unit tests.

**2026-10-23, the mouse** (user: "continue"): G_PlayerInput's cursor part read (0x413c50; `MouseControl` is 0x49f908,
default "1"; 0x416dc0 `VectorSetLength`). Built: `World::setCursorOffset` (player 1, actions not disabled, no direction
held: the offset set to length 2, used once a frame), `setVectorLengthSingle` (the keys' diagonal now uses it too, same
result), `AirStrikeGame` feeding the mouse motion (y up) and holding SDL's relative mouse mode while the game has the
input (not with the dev UI, after the level's end or the game over). Shortcut: MouseControl always on until the
settings are read. Checked: Debug build clean, tests and the smoke test pass. To test: steering with the mouse in
mission 1 (no key held), keys taking over, the cursor freed with the dev UI.

**2026-10-23, the intermission camera** (user: "continue"): G_UpdateCamera's intermission branch read (0x414e90, the
x87 arguments from the assembly; 0x47c990 is the CRT's `sin`). Built: `World::intermissionCamera` (the record's x, y, z,
pitch, yaw, roll; pitch + sin(time / 2) / 2, roll + 1.4 sin(0.75 time), fov 60, no scroll), `updateCamera` split into
the two branches and the shared tail (view edges, quake); no players spawned at an intermission (G_StartLevel); the
mouse not captured there. AirStrike 3D II's `intro1` / `intro2` are the intermissions (150 256 200, −60 0 30).
Checked: Debug build clean, 98 tests (new: the intermission camera) and the smoke test pass; a window shot of
`-level=intro1` from the game build shows the menu background (rain, the plane, no HUD). To test: `-level=intro1`,
the camera's slow sway against the original's main menu.

**2026-10-23, the renderer on Vulkan** (user: "continue"): `hanatoka::gpu`'s `VulkanRenderer`, the vulkan backend's
extension, the same design as `OpenGlRenderer`: the fixed-function shader pair as GLSL 450 (`gpu/shaders/
vulkan_renderer.*`, the per-draw values in `renderer_draw.glsl`'s uniform block; SPIR-V committed in `shaders/spirv/`,
remade with HANAHANU_BUILD_SHADERS), pipelines made once per state combination (viewport, scissor, depth bias dynamic),
the values at dynamic offsets of a streamed uniform buffer, streamed vertices / indices, one texture descriptor set per
pair a frame; two sets of streamed buffers and descriptor pools for alternate frames (the backend's beginRecording waits
for the frame two before); textures freed two frames after destroyTexture; mipmaps made on the CPU (2 × 2 box);
uploads during a frame end the render pass and take it up again (a second, loading pass). Clip y negated (Vulkan's is
down); Direct3D's front faces are Vulkan's clockwise ones; the provoking vertex is the first in both (no rotation for
flat shading). `multiply`, `normalMatrix`, `unpackColor` moved from OpenGlRenderer.cpp to Renderer.cpp (shared).
**libhanahanu** (the sibling checkout `E:\Code\libhanahanu`, which the engine's build uses; the submodule untouched):
VulkanFunctions gains vkGetPhysicalDeviceFormatProperties, vkCmdDrawIndexed, vkCmdBindVertexBuffers,
vkCmdBindIndexBuffer, vkCmdSetDepthBias, vkCmdClearAttachments, vkResetDescriptorPool; VulkanBackend's
`getPhysicalDevice` and `findMemoryType` public for extensions. Checked: Debug build clean, 98 tests and the smoke test
pass; mission 1 on `-renderer=vulkan` against opengl: mean difference 0.5 / 255 (the particles' randomness); `intro1`
and mission 4 under the Khronos validation layer (errors, warnings, performance, logged to a file): nothing reported.
To test: `-renderer=vulkan` in play, the dev mode's backend switch both ways.

**2026-10-23, multiplayer's HUD** (user: "continue"): 0x408b00 read (rea's decompile, then the assembly through a
scratch capstone script for the x87 arguments; docs/game/hud.md "Multiplayer's panels"). Built: `Hud::addPlayerPanels`
(player 1 down the left: the single player's panels 34 lower, the score frame under the health bar, power-ups under the
missiles; player 2 mirrored down the right with negative widths, so its frames, panels and underlines are culled as read,
its icons and counts shown), `addLives` / `addHealthBar` shared with the single player's. Checked: Debug build clean, 99
tests (new: the two columns) and the smoke test pass. Not seen in the game (no two-player start from the command line
yet). To test: a two-player game in the sandbox against ours once the menus can start one.

**2026-10-23, the Direct3D 11 and 12 backends** (user: "continue"; then "make dx12 too", "follow the design" of
libhanahanu's new docs/gpu_backend_design.md; reworked later this session to docs/GRAPHICS_BACKENDS.md, the next entry:
the run-time HLSL compilation, the 10_x levels, the blit model and the opt-in debug layer below are gone). In libhanahanu (the sibling checkout; the submodule untouched):
`d3d11` (`D3d11Backend`: flip-model swap chain, the image as B8G8R8X8, state set in full each drawGame, timestamp
queries) and `d3d12` (`D3d12Backend`: two frames in flight, a frame's allocator / upload buffer / retired objects
reused or freed after its fence, a root signature with root constants and static samplers, one pipeline made at start,
descriptors copied per frame from a CPU heap, ImGui's descriptors from the backend's heap); shared `D3dCommon` (the
presentation shader compiled with D3DCompile at start; `shaders/present_rules.hlsl`, the GLSL rules ported: change
both). Fallbacks d3d12 -> d3d11 -> opengl; the dev mode's renderer list; `GpuBackend::getCpuWaitMs` (d3d12's fence
waits, shown in the Performance window); the presentation's shader compilation (~50 ms at start) and pipeline creation
(2–3 ms) logged; `HANAHANU_D3D_DEBUG` turns on the debug layer and logs its messages. Hanatoka's 3D renderer has no
d3d extension yet (the logo shows there). Checked: Hanatoka and Hanuka build clean, their tests pass (99 / 6); the
test game's window shot on d3d11 and d3d12 matches opengl's (mean difference 0.24 / 255: linear sampling at two sharp
edges) and d3d12 with the dev UI too; Hanuka's `-switchrenderer` between d3d11, d3d12, vulkan and opengl both ways under
the debug layers: no message. To test: `-renderer=d3d11` / `d3d12`, the dev mode's switch, window resizing and
minimising, V-Sync off.

**2026-10-23, the 3D renderer on Direct3D 11 and 12; the backends to GRAPHICS_BACKENDS.md** (user: "continue"; then
"follow" libhanahanu's docs/GRAPHICS_BACKENDS.md, "the must reference"). **Renderers**: `D3d11Renderer`, `D3d12Renderer`
(source/hanatoka/gpu/), the same design as `VulkanRenderer`: one shader pair `shaders/d3d_renderer.hlsl` (the Vulkan
GLSL's port), compiled at build time by libhanahanu's `hanahanu_add_hlsl` (FXC: DXBC 5.0 for d3d11; DXC: DXIL 6.0 for
d3d12); triangle fans drawn as lists (`triangleFanToList`: (i+1, i+2, 0), Vulkan's provoking vertex); the draw values
(`DrawValues` / `makeDrawValues`) and the CPU mipmaps (`makeMipmaps`) now shared with VulkanRenderer from Renderer.cpp.
d3d11: state objects cached per key (counted, timed); the draw values in a ring at constant-buffer offsets where the
device has them (`BackendCaps`), else a buffer discarded per draw (the floor); vertices / indices in no-overwrite rings;
a partial clear as a quad. d3d12: pipelines per key, **prepared at the start from the keys the last run made**
(`d3d12_pipelines.txt` in the user data folder, `gpu::setRendererCacheFolder`); a pipeline still made mid-frame is
reported; per frame slot (the backend's `getFrameSlot` / `getFrameNumber`) an upload ring and descriptor pairs; root
signature 1.1 where supported. **Backends** (libhanahanu): `BackendCaps` / tiers / `HANAHANU_FORCE_FLOOR` (logged at the
start), d3d11 floor FL 11_0 (no 10_x), flip-sequential fallback (no blit model), tearing, frame-latency waitable objects
(their waits in `getCpuWaitMs`), adapters by GPU preference, the presentation shaders compiled at build time (no
D3DCompile), debug layers in Debug builds, object names. **The app**: `-framestep=SECONDS` (a fixed time per pass, for
reproducible checks). Checked: Hanatoka and Hanuka Debug builds clean, tests pass (99 / 6); AirStrike 3D II (scratch
build against these checkouts) with `-framestep=0.016666`: two opengl runs identical; **d3d11 and d3d12 pixel-identical
to vulkan** on missions 1, 2, 4, 8 and intro1 (vulkan to opengl: mean 0.16 / 255), on the modern paths and with
`HANAHANU_FORCE_FLOOR=1`, the debug layers reporting nothing; d3d12 pipelines: 13 on mission 1 (1.6 to 2.3 ms in all, at
most 1.6 ms), none mid-frame from the second run; d3d11: 14 to 15 state objects in under 0.1 ms. Hanuka's
`-switchrenderer` between d3d11, d3d12, vulkan, opengl: clean. Not done (libhanahanu README's table): d3d12's modern paths
(enhanced barriers, bindless), the Agility SDK and D3D12MA / VMA / volk (dependencies to decide), Vulkan's and OpenGL's
caps and target paths, PIX markers, WARP runs. To test: `-renderer=d3d11` / `d3d12` in play, window resizing, V-Sync off
(tearing), `HANAHANU_FORCE_FLOOR=1`.

**2026-10-23, the Agility SDK and Direct3D 12 by default** (user: the dependencies are in libhanahanu, add the Agility
SDK; "dx12 as default then fallback to dx11"). libhanahanu's `cmake/HanahanuAgility.cmake` on the user's extracted
package: its headers ahead of the Windows SDK's (`hanahanu::agility`, public through the platform library and ImGui),
`hanahanu_use_agility(<executable>)` (the exports D3D12SDKVersion 619 / D3D12SDKPath, `D3D12\D3D12Core.dll` copied after
each build, `d3d12SDKLayers.dll` in Debug only), called by `hanatoka_add_game`; the d3d12 caps report the runtime
("Agility SDK 619": shader model 6.9 instead of the inbox runtime's 6.8). `Settings::mRenderer` is d3d12 on Windows.
Found: an executable with the exports but without `D3D12\` fails Direct3D 12 (0x887e0003) and falls back to d3d11 (so
packages must ship the folder). Checked: Hanatoka and Hanuka Debug builds clean, tests pass; a first start picks d3d12
on the Agility runtime; AirStrike 3D II's mission 4 on d3d11 and d3d12 (Agility) pixel-identical to vulkan, modern paths
and forced floor, the debug layers silent. Hanuka's executables don't call `hanahanu_use_agility` yet (its d3d12 runs on
the inbox runtime: one line in its `hanuka_add_game`, its own session).

**2026-10-23, D3D12MA; the frame rate cap** (user: "continue"; the games built in their own repos from now on). **D3D12MA**
(libhanahanu: `cmake/HanahanuD3d12Ma.cmake` builds `deps/D3D12MemoryAllocator-3.2.0` as `hanahanu::d3d12ma`; the
Agility path now `deps/` too, where the user moved the packages; `deps/` is git-ignored, so a fresh clone lacks them):
`D3d12Backend` makes the allocator (single-threaded, default pools not zeroed) and `createResource` (an allocation that
owns its resource; retired through `releaseLater`); every resource of the backend and of `D3d12Renderer` comes from it.
Checked: d3d12 shots with and without it pixel-identical (mission 1, intro1), debug layer silent. **Open**: d3d12 on the
Agility runtime differs from vulkan / d3d11 at edge pixels (intro1's rain: 1,142 pixels; missions: 5 to 9 pixels by
1/255), the same on the forced floor and without D3D12MA; the inbox runtime's d3d12 was identical before.
**The speed-up** (user: the game runs fast; the original is held at 60): measured headless at 60 / 144 / 240 steps a
second: the scroll, the keys' movement, the fire rate and the scores follow time (the same map position, x and score
for the same seconds); enemies' paths and shots diverge without a direction (rand() and timing). The original has no cap
of its own (a variable step, 100 ms at most) but ran at the display's refresh. Built: `Settings::mFrameRate` (default
60; `Window.FrameRate` in settings.json; `-framerate=60|120|144|180|240|unlocked`; ignored with `-framestep`), the app's
`waitForFramePeriod` (a grid of the period, SDL_DelayPrecise; a late frame starts a new grid). Measured in the AirStrike 3D
II repo's build: 60.3 fps capped at 60; unlocked ~122 on this display. Checked: Debug build clean, tests pass.

**2026-10-23, the dev mode's frame-rate monitoring** (user: an ImGui dev mode for monitoring and debugging, the frame
rate first; the plan's steps 1 to 5). **libhanahanu `DevMode`**: `PassParts` (events, update, render, audio, dev UI,
present with its V-Sync wait, the cap's wait; the rest "other") given by `finishPass` after present and the cap, which
also times the loop's turn itself (recordPass's interval straddles two turns; Hanuka, which doesn't call it, keeps
recordPass's); a 4,096-pass history; statistics every 0.5 s over the last 10 s: average fps, 1% / 0.1% lows (the slowest
share's mean), p50 / p95 / p99 / max, jitter, frames over the target by > 10%, spikes (> 1.5 x); the target is the cap's
period, the display's refresh with V-Sync its floor. The Performance window: the summary, the cap (`DevContext::mFrameRates`,
`mGetFrameRate`, `mOnFrameRateRequested`) and V-Sync switches, Reset, "Save frame times (CSV)" (`frametimes-<time>.csv` in
the user data folder), a bar graph of the last 60 … 4,096 passes split into the parts (or coloured by the target) with the
target line and a tooltip per frame, the parts' means, a 1 ms histogram; GPU / CPU-wait / display / audio lines as before.
The overlay (F2): fps and 1% low against the target (white / yellow / red), p50 / p99 / max, game ms, backend, GPU, V-Sync.
A hitch (> 1.5 x the target, after frame 120, not paused) logs its largest part. **Hanatoka**: `Application` times the
parts, `FrameContext::mRenderMs` / `mAudioMs` set by the game (AirStrikeGame: the level's draw; the sound's update and
mixing), `setFrameRate` (the dev mode's choice kept as the player's setting). Checked: Hanatoka and Hanuka Debug builds
clean, tests pass (Hanatoka's, Hanuka's 6); AirStrike 3D II Debug and Release built; a window shot with `-dev
-devopen=Performance`. **Found by it**: mission 1 (Debug) has render hitches of 25 to 81 ms at frames 121, 292, 346, 684
(likely textures / models loaded on first draw), and the render part averages ~8.3 ms a frame in Debug.

**2026-10-23, the dev mode's debugging panels** (user: "continue the dev mode until it's done"; the plan's step 6). The
renderers' counters: `gpu::RendererStats` in the `Renderer` base (the last whole frame's draws, vertices, indices,
texture uploads and their bytes, pipelines made; totals: textures alive, pipelines / state objects made and how many
mid-frame; filled by the four renderers through `beginStatsFrame` / `countDraw` / `countTexture` / `countPipeline`;
OpenGL makes none), `ScriptMachine::stepsRun` / `scriptName`. `game/DevPanels` (the "Game" menu, `-devopen=Renderer,
World,Entities`, registered by AirStrikeGame at start-up; read-only): **Renderer** (the counts, a history of draws and of
upload KB a frame), **World** (level, clocks, map position, flags, entities by state and attach parts, enemies counted,
script steps a pass, particle systems, skid marks, lights, beams, sound slots, each player's record, the warnings),
**Entities** (the list filtered by name and state; the selected one, player 1's helicopter by default: definition,
block, state, script and engine flags, the script fields, health, model / shadow / emitter, screen rectangle, path,
parent and parts, script thread). libhanahanu: new panels cascade on first use. Checked: Debug build clean, tests pass;
window shots of each panel in mission 1 (91 entities, ~2,100 script steps a pass, 207 draws, 82 textures, 21 pipelines
all prepared). Read: the player record's max-health cell is 0 (the panel shows the helicopter's own).

**2026-10-23, the render hitches** (user: dev mode done for now, the speed at 60 good; "proceed to the render
hitches"). Measured with temporary timing logs against the dev mode's hitch lines: the hitches were **shadow maps**
rasterised on the CPU when a map object was first drawn (4 to 23 ms each in Debug; mission 1's frames 121 and 1146 were
`bereza_green`'s and `tree_new_01`'s), plus skins on first draw (2 to 5 ms); scripts and models load in under 0.4 ms.
The original makes them at the level start (`G_StartLevel` registers each map object's model, skin and shadow; our
`World::startLevel` already registered the shadows). Fixed in `LevelRenderer::makeTextures` (before the first frame,
again after a backend switch): every shadow `World::shadows()` holds and each map object type's skin and environment
map. Checked: Debug build clean, tests pass; mission 1 in Debug: no hitch in 20 s (5 before); missions 1, 2, 4, 8 in
**Release: no hitch in 30 s each**; Debug still has some later ones (objects the scripts create mid-play: their models,
skins and shadows on first use, as the original; under 25 ms in Release); window shots pixel-identical to the morning's
on d3d12 and vulkan. All three games built Debug and Release.

**2026-10-23, Vulkan's pipelines prepared** (user: "continue"; next step 1's planned item). `VulkanRenderer` as
`D3d12Renderer`: `pipelineKey` / `makePipeline(key)` (the key read back; depth bias dynamic, so not in it), the keys in
`vulkan_pipelines.txt` and the driver's `VkPipelineCache` in `vulkan_pipeline_cache.bin` (user data folder), used only if
its header names this device (vendor, device, `pipelineCacheUUID`); both saved at the end when a pipeline was met
unprepared or the cache didn't match; an unprepared pipeline is logged. libhanahanu: VulkanFunctions gains
vkCreatePipelineCache / vkGetPipelineCacheData / vkDestroyPipelineCache. Checked: Debug build clean, tests pass;
AirStrike 3D II (its repo's build) mission 1 on vulkan: first run 16 pipelines made in play, then 14 to 16 prepared in
2.0 ms with the cache (10.1 ms with a cache whose header was spoilt: ignored), none in play. **Found**: `-framestep` runs
are no longer reproducible (two opengl runs of mission 1, 300 frames: mean difference 14 / 255, the helicopter elsewhere;
identical when checked before the mouse input): likely the real mouse's motion in relative mode, to look into.

**2026-10-23, reproducible checks; the backends' modern paths** (user: "do all of them in 1 go including the menu and
vulkan/vma"). **`-framestep` runs reproducible again**: the app gives the game no live input with `-framestep` (the real
mouse / keys / a connected pad leaked in); two opengl runs of mission 1 pixel-identical. **libhanahanu**, all to
GRAPHICS_BACKENDS.md: **vulkan**: the instance at 1.3, the version used the lower of it and the device's, features
through vkGetPhysicalDeviceFeatures2 into the caps (tier Mid with dynamic rendering; synchronization2 / timeline / descriptor
indexing logged as available, not used), only dynamic rendering enabled (core 1.3 or the 1.2 extension; optional entry
points by core name or alias), **VMA 3.4.0** for every buffer and image (`cmake/HanahanuVma.cmake`, `getAllocator`;
`findMemoryType` gone); volk not used (`VulkanFunctions` is the "or similar"). **opengl**: the highest core context first
(4.6 down to 3.3; 3.3 when forced), a debug context in Debug builds with the KHR_debug callback logging, the caps (tier Floor:
no 4.x paths written). **d3d12**: **enhanced barriers** (`D3d12Backend::transition`, public: the states' layouts / sync /
access; textures made with their initial layout through D3D12MA's CreateResource3), **bindless** for the renderer (SM 6.6
pixel shader variant `BINDLESS`, `hanahanu_add_hlsl`'s `PS_6_6_DEFINE`; heap-indexed textures and samplers by root
constants at b1); freed texture descriptors wait for their frame slot. **Hanatoka**: `VulkanRenderer` on VMA and on
dynamic rendering (barriers in the render passes' place; render passes at the floor). Checked: Hanatoka, the AirStrike 3D II
repo and Hanuka (6 tests) build clean, tests pass; mission 1 etc. (`-framestep`): vulkan modern and forced floor
pixel-identical to before under the Khronos validation layer with sync validation (nothing reported); opengl 4.6 debug
context and 3.3 floor identical to before; d3d12 (Agility, tier modern: enhanced barriers + bindless) identical to the
forced floor on missions 1, 4, 8 and intro1, the debug layer silent. **Found by GL's debug output** (NVIDIA): "vertex shader
in program 6 is being recompiled based on GL state" at ~3.5 s in mission 1 (a possible hitch on OpenGL).

**2026-10-23, the starting upgrades, the names, the menus started** (same request). **Starting upgrades**: Gulf
Thunder's table found (0x412320, 24 rows at 0x489bc0, the last 19 alike); **AirStrike 3D has none** (its new game
0x408b50 gives the first of 20 weapon slots only: our default; its player record differs: 0x171 bytes, 20 slots, a
helicopter choice, to handle with its game). `AirStrikeTitle::mStartingUpgrades` (a row per start level, the last for
later ones; empty: the first weapon), given by the AirStrike 3D II and Gulf Thunder repos; checked: mission 5 starts
with weapon 2 (row 4). **Names**: the rest of `Sys_Init` (`Sys_CheckCD`, `R_InitSinTable`, `Sys_LoadConfig`,
`COM_CheckParm`, `PS_InitPool`) and `G_Frame` (`G_RunSequence`, `R_BeginFrame`, `R_EndFrame`, `UI_Frame`; the rest were
known) in docs/re; tools/ghidra rerun on both projects (256 / 43 names). **Menus**: the framework reverse engineered
([docs/game/menus.md](../../game/menus.md): the stack, menu and item records, the ten item types, the main menu's six
buttons and handler, the text button's draw, the tooltip); **not built**: the draw calls' x87 arguments (texture, label
position, colours) and the input are still to read, and building on guessed values would break the "original's
behaviour" rule. Not done: AirStrike 3D's object / weapon / particle parsers against the sequels' (all six installs
load with no unknown keys; the semantic comparison is open).

**2026-10-24, the main menu** (user: "continue": next step 2). Read in the assembly (docs/game/menus.md): the text
button's frame and label (`gfx\ui\interface.tga` texels, the colours, the slide), the label flags (centred, right,
markup), the 2D calls (texel rectangle 0x417b60, the two-texture logo 0x417a90; `R_Draw2DQuad`'s angle and second stage
0x435bf0), `UI_Init` (0x42b1f0: textures, menu1 / menu2 sounds; the address list's 0x42b1d0 corrected), the main
menu's frame and logo backdrop, the window procedure's input (0x415d20: mouse, buttons, keys), the default key handler,
the drawn cursor. **Built**: `game/Menus` (stack, focus by mouse and keys, activation, `UI_Frame` with the fade's double
step kept, the text button, the main menu and backdrop, the cursor), `Layer2D` (the HUD's drawing calls shared with the
menus; `addText` flags), `Quad2D`'s texel rectangle / second texture / angle in `LevelRenderer::draw2D`; `AirStrikeGame`:
without `-level` the main menu over intro1 / intro2 (`rand() & 1`, the CRT seeded as `Sys_Init`), the window's mouse
into 800 × 600, presses without key repeat; Start Game starts the first level and Quit quits (**shortcuts**: their
menus 0x42d8b0 / 0x428090 not read), the other four log "not built". `AirStrikeTitle::mMenus` (AirStrike 3D II's repo
sets it): Gulf Thunder's `interface.tga` is laid out differently (its buttons came out as black blocks), so it starts at
the first level until its menus are read. Checked: Debug builds clean (engine, the three games), 102 tests (new: the
menus) and the smoke test pass; a window shot of the main menu (logo with drifting clouds, the swinging "2", six buttons,
the cursor) over intro1; mission 1 with `-level` pixel-identical to before (the HUD's refactor).

**2026-10-24, the quit confirmation** (user: the main menu tested good, "continue"). Read (docs/game/menus.md): the
confirmation 0x428090 (YES / NO labels, frame 0x428000, handler 0x427fb0: YES ends a running level, writes `game.bin`
0x406c70, posts WM_CLOSE; NO pops), the text label (type 0: 0x423e00, `UI_AddItem`'s 10 × length by 16), the dialog
panel 0x426ae0 (snow.tga multiplied in, the frame from interface.tga closing in from the screen's top and bottom with
the fade, the cables, the title's tab; read in the x87 assembly); the start-game menu 0x42d8b0 in part (its items;
types 5, 6, 8 and its handlers to read). **Built**: `Menus::Kind` (main, quit confirmation), the text label, `drawPanel`;
Quit opens the confirmation, YES quits (**shortcut**: no game.bin written), NO / Escape back. Checked: Debug builds clean
(engine, the three games), 103 tests (new: the confirmation) and the smoke test pass; window shots of AirStrike 3D II
(the confirmation with YES focused, NO back to the main menu, YES quits the game).

**2026-10-24, the start flow and the credits** (user: "continue, finish the menus for airstrike 3d 2"). Read
(docs/game/menus.md): the item types 2 (image), 5 (list with a scrollbar), 6 (cycler: it keeps every key while focused,
a quirk kept), 8 (helicopter grid: dead in 2.51), the start-game menu, Choose Helicopter (its 3D preview 0x4079c0 not
read), the credits, `G_LoadBin` / `G_SaveBin` (game.bin's tables and the executable's defaults). **Built**: those item
types, the three menus, Start launching the chosen level / difficulty / helicopters; `game/Progress` (`progress.json`
in the user data folder, the title's defaults from the game repo: AirStrike 3D II's tables in its Main.cpp; written on
quitting; **not updated yet**: the level's end opens levels and helicopters, with the end-of-level menu);
`Layer2D::addFill` / `addOutline`; grid.tga, helicna.tga. The user decided: the progress is Hanatoka's own file only
(`game.bin` neither read nor written), and the Information menu (the game's manual) is left out of our main menu. Checked: Debug builds
clean (engine, the three games), 106 tests and the smoke test pass; window shots: the start-game menu, Choose Helicopter
(open and locked), Mission 1 started from it, the credits.
**2026-10-24, Choose Helicopter's 3D preview** (user: "continue": the engine work). Read: R_SetupScene's view record
(+0x34 = models only), the caller's position and angles. Built: `World::createPreview` / `placePreview`, `Menus::preview()`,
`LevelRenderer::draw` splitting the 2D records around the preview's own view (the depth cleared, viewport (170, 160)
460 × 270 of the layer, fov 60), `mCurrentView` for the environment map. Checked: Debug builds clean (engine, the three
games), 115 tests and the smoke test pass; a window shot of Choose Helicopter with the Green Viper drawn in its grid (the
window automation guarded: input only while the game is the foreground window).

**2026-10-24, the next session's three points** (user: "proceed to the next session that works on the 3 point"). Built:
**Options** with the user's mapping (Renderer in Color Depth's row, for the next start: `Application::setNextRenderer`;
Resolution the window size, Refresh rate the frame-rate cap, Fullscreen borderless; Brightness and 3D Sound kept, not
applied), the slider (type 7) with its drag, **Configure Controls** with the key capture; the bindings (virtual keys,
both players, settings.json "Game" Controls / Controls2; defaults: the installed config.ini's) drive the input; F5 … F9
in play; the camera modes table and MouseControl in World. **The pause menu** (Escape: Resume, Options, Restart, Quit;
P / Pause pause without it). **Mission Complete** at the level's end (the progress updated and written; the stats; Next
in the same World with `World::carryOver`; Restart reuses the World; Choose Helicopter's in-game Accept) and **Game
Over** with its comic. The dev mode's World panel: "End the level". Not built: the level's end portrait dialog, the game's
end after mission 18, the top scores' name entry, **Choose Helicopter's 3D preview** (read in part; it needs a model pass
between two 2D batches in LevelRenderer). Checked: Debug builds clean (engine, the three games), 114 tests and the smoke
test pass; window shots of Options and Configure Controls. **Not checked in the game**: the pause menu, Mission Complete,
Game Over (the window automation went to another window: stopped; for the user to test).

Same day, after the user's decisions (Information left out, own progress file, the Options mapping): **Top Scores**
built (the 15 scores from the progress, ranks by level; Post Scores left out: DivoGames' online service, its flag never
set); the main menu without Information (Credits and Quit a row up); **Options read in part** (layout, values, the items'
handler; docs/game/menus.md "Options"). Checked: Debug builds clean (engine, the three games), 107 tests and the smoke
test pass; a window shot of Top Scores.

**2026-10-24, the radio talk and Information** (user: "continue"; then the decision above). Read: 0x4234b0 (the table
0x49d530: per level its start and end, (speaker, text) pairs; called by G_StartLevel's end and EndLevel), its frame
0x4231b0 and keys 0x423050; Information's eight page draws (a scratch stack / x87 simulation for their string addresses
and 0x4179f0 calls), its keys 0x429820 (Left / Right too); G_Frame's pause (only the two clocks wound back: the camera
and the 3D pass still run). Built: `formats/Executable` (a PE's sections by virtual address), `Menus::readExecutableText`
/ `setExecutableText` / `openTalk` (the talk: fade, portrait, typed text, Return / Space / Escape / the buttons, the
actions Briefing- / DebriefingClosed), Information (the main menu's button only with the pages), `frame()` returning an
action, `HudTexture::Portraits`; `AirStrikeGame`: the executable read before the first level (SHA-1 checked), the talk at
each level start (not the menus' background) and end (then Mission Complete, `missionComplete()`), `World::holdFrame`
(paused: the camera and view kept, so a level paused from its start is drawn). AirStrike 3D II's repo: `mExecutable`.
Checked: Debug builds clean (engine, the three games), the tests pass (new: the executable reader, the talk, the pages)
and the smoke test; window shots of mission 1 at 2.5 s and 12.7 s: Snake's portrait and his first line typed in the
panel over the paused level.

**2026-10-24, the game's end** (user: "continue"). Read: 0x427f40's branch (level 17), 0x4289c0 (six gamedone_* panels,
" Continue "), its frame 0x428430 (2 s to black, the comic fading in to 4 s, then opaque with the button), the text's
tail 0x4281c0 (eleven lines in the executable, typed 8 a second with type.wav, centred from y 160 with a shadow), the
keys 0x428190 and Continue 0x428140 (Game Over's Quit). Built: `Menus::openGameDone` / `drawGameDone`,
`ExecutableText::mGameDone` (read from the player's copy like the talk), `HudTexture::GameDone11` … `32`;
`AirStrikeGame::missionComplete` opens it after the progress' level 17 instead of Mission Complete. Checked: Debug
builds clean (engine, the three games), the tests pass (new: menus_game_done). Not run in the window.

**2026-10-24, gamepads and the name entry** (user: gamepads through SDL only, the defaults, Button Labels and Trigger
Fire Rate as options, the pad in the menus, Start pausing, Options' Renderer first and "FPS Limit"; then "continue").
Read: the original's joystick (`Joy_Init` 0x416540, `Joy_Frame` 0x416a80, `Joy_Pov` 0x416700: the codes, the
thresholds' 0.3) to leave it out; the player's script's firing timers (0.1 s guns, 0.3 s missiles); the name entry
(0x414610, 0x4146c0, 0x42bcd0 and its handlers, item type 3: 0x427630 / 0x427860 / 0x427940, WM_CHAR 0x4110a0). Built:
`Menus::Options::mPadBindings` / `mPadLabels` / `mTriggerFire`, `Menus::padName` / `padDown`, Configure Controls'
Gamepad 1 / 2 sets, `World::setPadMove`, `AirStrikeGame` reading the pads (settings.json "PadControls",
"PadControls2", "ButtonLabels", "TriggerFireRate"); `Menus::openNameEntry` / `charTyped` / `openTopScores`,
`Action::GameEnded` / `NameEntered`, `Progress::scorePlace` / `insertScore`. Checked: Debug builds clean, the tests
pass (new: menus_gamepad, menus_name_entry, progress_top_scores). Not run in the window, no pad tried.

**2026-10-24, devices and Brightness** (user: the pad still didn't steer, one device per player instead of the
gamepad sets; then Brightness). The log showed two gamepads ("PS4 Controller" first, "XInput Guitar #1"): player 1 read
the first. Built: Configure Controls' Device row (`Menus::Options::mDevices`, `setPadNames`, settings.json "Devices"),
`World::setMousePlayer`. Read: the brightness (0x431110 → 0x430eb0). Built: `LevelRenderer::drawBrightness`. Checked:
Debug builds clean, the tests pass (menus_gamepad updated). Not run in the window.

**2026-10-24, Options' tabs, menu keys, 3D sound** (user: Mouse & Keyboard as a device hiding the movement rows, Mouse
Control removed, the Device a button, Options in tabs, Back only by Escape / B, the start-game menu and Choose
Helicopter by keys and pad, tabs by Left / Right and LB / RB; then "the next task") Then: no "Options" title over the tabs; Information by Left / Right only (keys and pad), its hints so. Built: `Menus::openOptions` /
`buildEnhancements` / `addTabs` / `showTab` / `drawTabs` (`Kind::Enhancements`), `updateControlRows`,
`bindMouseButtons(player)`, `NO_KEY_FOCUS` with `nextKeyFocus` / `setFocus` (no endless focus loop), `startKey`;
`drawPanel`'s title text optional. Read: S_Update's entity fields (+0x98 / +0x9c, POSITION). Built: the 3D path
(`Sound::set3D` / `hear3D`, `audio::Mixer::setPan` / `oldestPlaying`). Checked: Debug builds clean, the tests pass
(new: menus_options_tabs, menus_start_keys, sound_3d_hearing, audio_mixer_pan_and_oldest). Not run in the window.

**2026-10-24 (later), Gulf Thunder's menus** (user: "continue"). Read (docs/game/menus.md "Gulf Thunder's menus", the
address list docs/re/airstrike-3d-ii-gulf-thunder.md): Gulf's functions paired with II's (their code with the addresses
masked, then through the calls; 97 of 171 menu functions the same code), the differences: the colours (red, light
grey), the text button, the panel, the backdrop (bars, the lines band, the logo's eased colour), the slider, the list,
the arrows, the labels and rows, the credits, the executable's tables (progress defaults, helicopter names, the talk,
7 pages, the game's end). Method: Gulf's draw functions run under an emulator (Unicorn, in the scratch folder) with
the 2D calls recorded. Built: `MenuLook` (`AirStrikeTitle::mMenuLook`), the look's colours and sheet as `Menus`
members (the static draw helpers now members), Gulf's branches, `HudTexture::InterfaceGulf` / `LogoGulf` /
`LinesGulf`, `readExecutableText(executable, look)`; Gulf Thunder's repo: the menus on, its progress, names and
executable. Checked: Debug builds clean (the engine and both sequels' repos), the tests pass (new: menus_gulf_thunder_look),
a `-windowshot` of Gulf's main menu and of II's (unchanged).

**2026-10-25, AirStrike 3D's start-game menu** (user: "continue"; rea didn't connect: Ghidra headless with a scratch
decompile script, capstone and the Unicorn emulator from the earlier sessions' scratch folders, copied to this session's).
Read (docs/re/airstrike-3d.md, menus.md): 0x428db0 and its frame / handler, the item types 4 (list), 5 (cycler) and 7
(the helicopters' grid: AirStrike 3D chooses the helicopters in the start menu, by mouse), the blended text 0x422e00, the
2D draw's texture −2 (a line-mode outline). Built: `Menus::buildStartGameAirStrike3D`, `drawStartGameAirStrike3D`, the
list's and cycler's AirStrike 3D branches (`drawList`, `listKey`, `drawCycler`), the grid as item type 8 (`drawGrid`,
`gridKey`, `chooseHelicopter`, `helicopterLocked`, `mGridSecond`), Start returning `StartGame` with the choices (the game's
existing path), Hanatoka's Left / Right for the grid; `HudTexture::StartHeader0` … `Icons3`. Checked: Debug builds clean
(the engine; AirStrike 3D's repo), 129 tests pass (new: menus_airstrike3d_start_game); every picture is in the player's
pak archives. Not run in the window (no command line opens the menu). Then (scheduled, the user's decision): its keys
and pad in three sections (`startKeyAirStrike3D`, `setSection`, `moveHelicopter`, `playerTwoKey`, `drawSectionMarks`,
`padDown`'s pad name: `AirStrikeGame` now sends each gamepad's presses with its name); 130 tests (new:
menus_airstrike3d_start_keys), the builds clean.

**2026-10-25, AirStrike 3D's Mission Complete, game's end and Game Over** (the scheduled task's second part; Ghidra
headless and the emulator as before): read 0x424060, 0x423e50 / 0x423a10 / 0x423920, 0x424ba0 / 0x424750 / 0x4244a0 /
0x424520, 0x424f50 / 0x424d20 / 0x424c90, 0x40bda0, AirStrike 3D's blend modes (3 a multiply). Built: the three menus'
AirStrike 3D forms (`openMissionComplete`, `openGameDone(stats)`, `openGameOver`, `drawMissionCompleteAirStrike3D`,
`drawGameOverAirStrike3D`, `drawDoneText` shared with II's, `drawMissionStats`' rows by a top), the game's end's lines
from the player's executable (`readExecutableText`'s AirStrike 3D branch: the October 2007 build's addresses);
`AirStrikeGame`: AirStrike 3D's Game Over and Mission Complete instead of the shortcuts, its game's end after mission20,
its helicopters 0 … 9 opened, no name entry for it yet; `HudTexture::MissionComplete1` … `GameOver3`. **AirStrike 3D's
repo**: its executable named (`AirStrike3D.exe`, SHA-1 2c9da0a6…, the October build with the startup fix), **the
progress' defaults corrected** (the executable's tables open p_comanche and mission2 too, both builds; a progress.json
already written keeps its own). Checked: Debug builds clean (the engine, AirStrike 3D's repo), 131 tests (new:
menus_airstrike3d_end_menus), the game started with its executable read (no warning).

**2026-10-25, AirStrike 3D's other menus** (user: "continue for all of this"; rea reconnected mid-session: Ghidra
through rea, the handlers Ghidra has no functions for by capstone, the draws by the emulator as before): read Top Scores
(0x429d00 / 0x429870 / 0x429820), the top scores' check and insert (0x40bde0, 0x40be90), the name entry (0x427c00 /
0x4279e0 / 0x4279b0 / 0x427980), its text field (0x423840), Options (0x428a30, 0x428520 / 0x428230 / 0x4280e0, 0x427f60),
the slider (0x420e30 / 0x4210d0), Configure Controls (0x420bd0 / 0x4208e0 / 0x4207a0, its rows 0x4205c0), Information
(0x4263b0 / 0x426060 / 0x4250e0, its ten pages; the text mapped to the October build, one line reworded there), the
credits (0x425f90), the loading picture (0x404230). **User decision**: AirStrike 3D's Options in II's three tabs (not its
original one page with the Configure Controls picture). Built: the main menu's Top Scores, Options and Information and the
pause menu's Options (`Action::NotBuilt` gone), each in AirStrike 3D's look (`drawAirStrike3DHeader`, the box, the
picture buttons; the slider, binding rows, text field and Device row's look; `HudTexture::TopScores0` … `SlideButton2`);
the information pages from the player's executable (`PAGE_TEXT_AIRSTRIKE3D`, `readExecutableText` one function for the
three) with the credits as the tenth page; the name entry after a game (`AirStrikeGame`'s exclusion gone). Left: the
loading picture (none of the three games has one yet: one job), AirStrike 3D's player record (with its game). Checked:
Debug builds clean (the engine; the three game repos Debug and Release), 132 tests (new: menus_airstrike3d_more_menus).

**2026-10-25, AirStrike 3D's input, HUD and loading picture** (the user's playtest: the HUD black, the helicopter not
moving by the mouse or the gamepad). Found: its player script moves by `p_action`'s direction bits alone (no
`GetPlayerAccel`), so our gamepad movement (the analog path) and the sequels' mouse (a relative offset) never reached it;
the HUD was the sequels' on `mainbar2.tga`, which AirStrike 3D hasn't. Read: `G_PlayerInput` (0x40b440: Mouse Control by
the cursor against the helicopter's screen rectangle), `HUD_Init` (0x401aa0), the HUD's frame (0x4041b0), the single
player's and co-op panels (0x401ed0, 0x402a90; the layout by the emulator), the scripts' player variables (0x456270), the
loading picture's callers (G_StartLevel). Built: `World::playerInput`'s AirStrike 3D mouse control (a cursor moved by the
mouse's motion, centred at a level's start; `cursor2D`), the gamepad's movement rows setting the direction bits for
AirStrike 3D (8 directions: its script can't take the sequels' 360°), `Hud::addAirStrike3DPanels` and `mc_cur.tga`
(`HudTexture::MainBarAirStrike3D`, `MouseCursor`, `Loading`), `AirStrikeGame::requestLevel` (the loading picture's frame,
then the level). The tool's `run` turns the mouse off and reports y and `p_action`. Checked: Debug builds clean (the
engine; the three game repos Debug and Release), 134 tests (new: world_airstrike3d_mouse_sets_the_direction_bits,
hud_airstrike3d_has_its_own_panels); our AirStrike 3D started from the menus (a window shot: the HUD drawn; the run tool:
the keys move the helicopter).

**2026-10-25, the game data setup** (user: "continue", the plan's open points answered: zlib, always copy, refuse
without the executable; and the READMEs' credits). Built: zlib 1.3.1 (cmake/HanatokaZlib.cmake, its sources only, as
libopenmpt), `hanatoka::zip` (`ZipReader` / `ZipWriter`: stored and deflated, CRC-checked, no ZIP64), the setup in
`app/GameFolder` (`setUpGameData`: the source a folder or zip, the game found at any depth, the version by SHA-1, the
executable checked and read first, the data folder copied into `data.partial/` then renamed; `checkGameData` by the
manifest; `dataexe.bin`'s writer and reader), `Application::prepareGame` (the set-up data, `-setup=`, else the message
box and a dialog; drops), `Game::getExecutable` / `readExecutableData` (AirStrike: `Menus::ExecutableText::toEntries` /
`fromEntries`), `Settings::mGameFolder` dropped (an old "GameFolder" key removed when the settings are written),
`-gamefolder` replaced by `-setup`, `hanatoka-airstrike pack`. Checked: Debug builds clean (the engine, the three game
repos), the tests pass (new: zip_writes_and_reads_stored_and_deflated_entries, game_data_setup_copies_the_data_folder,
game_data_setup_reads_a_zip_with_the_game_nested, game_data_setup_refuses_without_the_known_executable,
menus_executable_text_survives_dataexe_entries); each game set up with `-portable -setup=` from the zips of both its
installs (the January AirStrike 3D refused, as decided) and from a folder, then started from the manifest alone. READMEs
(the engine, libhanahanu, the three games): the state, the setup, the dependencies' credits and licenses, the games'
owners.

**2026-10-25, the pipelines prepared, the live renderer switch, the intros, the menu's version lines** (user: the
hitches are the shader cache's, use the loading screen; display settings in a level, the renderer switch re-preparing
behind a loading screen; AirStrike 3D's Controls header, "Fix Missing HUD"; the DivoGames intro, II's comic; the
version and copyright; the orig exe; then the next task). **Pipelines**: `gpu::Renderer::prepare` (d3d12 / vulkan make
the pipeline, counted "at loading", saved with the keys; opengl / d3d11 a zero-area draw), `LevelRenderer::prepareStates`
(every state its draws make, 61 calls / 55 Vulkan pipelines, once per renderer), `isPrepared`, `drawLoading` (2D on black;
with a world, preparing and making the level's textures), `makeTextures` loading every object type's skins and every
particle system's textures; `AirStrikeGame` shows a loading screen whenever the renderer isn't prepared (the start, a
switch). **Live switch**: `Application::requestRenderer` (after the pass's present, `Window::setBackend`; replaces
`setNextRenderer`), the SDL window re-read each frame, Options' display rows enabled in a level. **Intros** (RE in II,
Gulf Thunder and the October AirStrike 3D build: Settings_Parse 0x41e130, G_StartIntros 0x410530, G_IntroFrame 0x410850,
the five page classes; docs/game/intro.md): `formats/GameSettings` (Info, Intros), `game/Intro` (the DivoGames page, the
four comic pages, the speed × 4 by a key, click or pad press; Story1's track02.mo3, the level's music after),
`HudTexture::DivoGamesLogo` / `IntroComic`, `-nointro`. **Menu text** (0x42b8c0, 0x429ec0, 0x42a180): `Menus::
setInfoText` / `drawInfoText`. AirStrike 3D's Options header on the Controls tab, "Fix Missing HUD". `pack` only the
accepted executables (the AirStrike 3D test zip repacked without AirStrike3D.orig.exe, the January build). libhanahanu:
the submodule already at its pushed d94c3cb. Ghidra names applied again (II 377, Gulf Thunder 67; README: the list
written without a BOM). Checked: Debug build clean, tests pass (143; new game_settings_reads_info_and_intros_without_comments,
intro_runs_its_pages_and_speeds_up; menus_airstrike3d_more_menus for the header); the three game repos Debug and Release;
window shots: II's DivoGames page, Story1, Story2's fade, Story3, Story4, the three main menus with their lines,
AirStrike 3D's DivoGames page; logs: vulkan 55 pipelines prepared at the start, no pipeline made mid-frame; OpenGL's
"program 6 recompiled" warning now at 1.2 s, behind the first loading screen (1b). **Not checked by me**: the live
renderer switch (needs Options' Apply clicked).

**2026-10-26, the tutorial tip, AirStrike 3D's water, its parsers and particles, the backends' modern paths** (user: the
2026-10-25 tests all pass, the sandbox checks good; Gulf Thunder's preview numbers; the Logotypes skipped; the "?" item's
tutorial dialog in all three; AirStrike 3D's water; the next task; libhanahanu's open items now; the particles compared,
an enhancement planned if the sequels' are better). **The tutorial tip** (II 0x42dd20 / 0x42dc10 / 0x42db70, Gulf
Thunder's frame 0x42c470, AirStrike 3D's October 0x42c000 …; menus.md): `World::showHint` / `takeHint` from the
`ShowTutorialHint` built-in, `Menus::openHint` (both looks), `Action::HintClosed`; test menus_tutorial_hint. **AirStrike
3D's water** (January 0x4160d0; rendering.md): `drawWaterAirStrike3D`. **Its parsers** (0x40a240, 0x40c780, 0x412e00;
text-definitions.md): `ObjectTable` / `ParticleTable::setVersion` (no speed, civilian, skid_mark, FL_ONWATER_NORMAL /
_FLAT, TOUCH_CIVILIAN; touch set 1 / 2 / 3); test Objects_AirStrike3D_keys; its data loads without warnings. **Its
particles** (0x413820, 0x414600, 0x413a50; particles.md): the sequels' code; its colour clamped (drawn so); the effects'
difference is the data: "Sequel Effects" considered, dropped (user, 2026-10-25: likely not done). **G_Teardown** read (0x40e660 and
0x417e90; G_RegisterObjectType 0x411c10). Gulf Thunder's Choose Helicopter: II's numbers (closed). **libhanahanu**:
markers on every backend (`GpuBackend::beginMarker` / `endMarker`, `ScopedMarker`: GL debug groups, D3D11 annotations,
D3D12 events, Vulkan debug-utils labels; `Renderer::beginMarker` and LevelRenderer's passes), WARP (`HANAHANU_WARP`),
vulkan's timeline semaphore and synchronization2 (`pipelineBarrier`, vkQueueSubmit2; the fences and legacy calls at the
floor; tier Modern), OpenGL's buffer storage and texture storage queried (tier Mid) with Hanatoka's persistently mapped
ring, immutable textures and sampler objects; README's table. Also: `-framestep` runs seed rand() with 1 (the clock's
seed made checks differ), the level-start preload quiet for skins that never load. Checked: Debug builds clean (Hanatoka,
the three games Debug and Release, Hanuka with its 6 tests), 145 tests pass; window shots: AirStrike 3D's mission 16 water;
mission 1 on every backend (rendering.md: vulkan modern = floor = validation, sync validation silent; d3d11 identical, d3d12
6 pixels; OpenGL's paths identical, 0.14 / 255 from vulkan; WARP 0.2 / 255).

**2026-10-25 (after the 26th's block), the sequels' draw traced against the user's mission 2 shots** (user: the tests
all pass; Ghidra first, then the draw fixes; Sequel Effects dropped; game.bin never imported). **The terrain's dynamic
lights** (`R_LightTerrainLeaf` 0x41a7d0, which the list had as the leaf's textures): each visible leaf's vertex colours
rebuilt every frame from the sunlight + the frame's dynamic lights (rendering.md, Terrain): the light pools around the
player, fires and lamps. Built: `LevelRenderer::lightTerrainChunk` (chunks and their tiles; the sequels only, AirStrike
3D's terrain draw unread). **The invincible helicopter**: the shield (`player1_shield`, smooth, additive, depth writes,
envmode 3 `moln.tga`) was submitted before its helicopter (newer on the list, `AttachEntity`) and hid it by depth; the
original thinks a parent first (`G_RunEntities`), so the submission now walks an entity's parent first. Also read:
`R_DrawModel` applies the environment map only to smooth models (built: flat ones keep their skin). **The water's
waves** (`R_WaterWaves` 0x41d8d0): heights, normals and a colour the stages don't use; read, not built (flat water, as
before). Checked: Debug build clean, tests pass; AirStrike 3D II mission 2 window shots (`-framestep`): the pools show,
the helicopter's texture under the shield.

**2026-10-26 (later), the launcher's options, the wheel, the preview's sprites, the image at the window's size** (user:
"continue", the four planned steps in one go). RE (II, the October AirStrike 3D build): config.ini's TextureFilter
(II 0x49f8c4 in `R_DeviceDefaults`: the mip filter point / linear; AirStrike 3D 0x1fa9254 in `R_UploadTexture`:
GL_LINEAR_MIPMAP_NEAREST / _LINEAR; 0 = Bilinear the default in all three), UseSystemMouse (window set-up and `UI_Frame`
only), ShowFPS (II's `HUD_DrawStats` 0x40aa40 / 0x40a9e0, AirStrike 3D's in `R_RenderView`), `R_SetupScene`'s +0x34
still drawing the sprites (menus.md, rendering.md, docs/re). Built: **Options' General** with VSync, Texture Filter
(+ Anisotropic), Screen Filter, Screen Shader, System Cursor, Show FPS, 15 rows **scrolled** 12 at a time (`Menu::
mScroll`, item type 10 the scroller, `drawScrollbar` shared with the lists; the display rows found by id now);
`Renderer::setTextureFilter` in all four renderers (libhanahanu: Vulkan's samplerAnisotropy enabled, OpenGL's
anisotropy queried, `GL_LINEAR_MIPMAP_NEAREST`); **`Menus::wheel`** (lists and General, 3 rows a notch); the
**preview's sprites** (`drawPreview`, `drawSprite` by the current view); **the image at the window's pixels** (its
largest 4:3, `AirStrikeGame::runFrame`). settings.json's Game: TextureFilter, SystemCursor, ShowFPS (VSync, Filter,
Shader in Window as before). Checked: Debug builds clean (Hanatoka, the three games), 147 tests pass (new
menus_options_general_scrolls); AirStrike 3D II 180 frames on d3d12, vulkan and opengl (the main menu at 1920 × 1440 in
a 3440 × 1440 window, pillarboxed). **Not checked by me**: Options, the wheel and the preview in the game (need input).

- Inventory pages: [docs/games/airstrike-3d.md](../../games/airstrike-3d.md),
  [docs/games/airstrike-3d-ii.md](../../games/airstrike-3d-ii.md),
  [docs/games/airstrike-3d-ii-gulf-thunder.md](../../games/airstrike-3d-ii-gulf-thunder.md); side by side and the
  engine's structure: [docs/engine.md](../../engine.md).
- Findings in short: one engine by one programmer; MSVC 2005, Quake-style C (`MW_`, `F_`, `R_`, `S_`, `G_`, `UI_`,
  `Joy_`, `SL_` = a scripting language) with a thin C++ layer; OpenGL 1.x (AirStrike 3D) / Direct3D 8 (the sequels);
  BASS 2.1 audio with tracker music; no packer, CD check off. Data in `.apk` archives (header: float 1.0, `0x9999`,
  directory offset, count, a 1,024-byte XOR key, the files, 76-byte directory entries at the end; only the directory
  and the gameplay definitions `.obj` / `.wpn` / `.ps` / `levels.txt` are XORed): [docs/formats/apk.md](../../formats/apk.md).
  **Loose files under `data` override the archives**; the sequels ship `pak0` again as loose files, and in Gulf
  Thunder 103 of them differ from the archive copies (the game shows the loose ones).
- Disassembly through the `rea` MCP server (Ghidra 12.1, ephemeral sessions: names don't persist, so the address
  lists in `docs/re/` are the record). AirStrike 3D II: the file system named ([docs/re/airstrike-3d-ii.md](../../re/airstrike-3d-ii.md)).
- The user's copies are **full versions**; all three run in **Windows Sandbox** on Windows 11 (the reference for
  checking; the games are never run on the host). `AirStrike3D.orig.exe` crashes at start there: **found**, its log
  formats the OpenGL extension string into a 4,096-byte stack buffer, which a modern driver's list overruns
  (docs/re/airstrike-3d.md). No effect on Hanatoka; the October build stays the one run. The third-party fix is
  exactly one NOPed call (that log line), proven against the unpatched October build from the second install.
- **Second installs** of all three games in `games/OtherBuilds/` (user, 2026-10-18): the unpatched October
  AirStrike 3D build (`game.exe`), `config.ini` files (the settings format, docs/engine.md), and **other data
  releases under the same version strings** (AirStrike 3D 1.70 with patch archives `pak3` / `pak4`: 30 files differ,
  enemy AI among them; AirStrike 3D II 2.51 with different `pak1` / `pak2`: the player and end-of-level scripts).
  Gulf Thunder's is identical. Details on the docs/games/ pages.
- Gameplay data seen: text definitions (`.obj`, `.wpn`, `.ps`, `levels.txt`), binary levels (`HMAP` v2),
  **compiled scripts (`RCSL` v0x10 bytecode, understood: the module needs an interpreter)**, `MDL!` v2 models, TGA,
  WAV, MO3.
- AirStrike 3D II's start-up and frame loop named (docs/re/airstrike-3d-ii.md): `Sys_Init` order, `G_Init`,
  `G_Frame`; the loop is AirStrike 3D's (variable step, 100 ms cap) plus the trial countdown; `rand()` seeded from
  the clock.
- First names in the January AirStrike 3D build: [docs/re/airstrike-3d.md](../../re/airstrike-3d.md) (`WinMain`, the
  settings loader, the start-up, the log, `GL_Init`; the frame loop is a variable time step capped at 100 ms).

## Next steps

1. **Ghidra**: rerun names.py / HanatokaNames.java after new docs/re names (tools/ghidra/README.md; last run
   2026-10-26, all four projects); AirStrike 3D's rows: tag a build-specific address `(January)` / `(October)`. Ghidra
   needs ~2 GB free virtual memory (it failed once with a small paging file).
2. Settled (user, 2026-10-26): the Video Setup's other keys **left out**: they aren't in the original's dialog either,
   only config.ini's `[Debug]` developer counters (ShowTris 0x49f8dc one number (0x20e4540, likely the triangles
   drawn), ShowTexBinds 0x49f8e0 (0x20e4548, likely the texture binds), ShowCounters 0x49f8e4: the model lists' records
   and three more numbers); the dev mode's Performance and Renderer panels cover them. The originals' window
   procedure is **not checked** for the wheel (Hanatoka's input, user). The settings round-trip test done
   (2026-10-26): the options' settings.json "Game" read and write moved to `Menus::readOptions` / `writeOptions` (with
   the default bindings), `menus_options_survive_settings_round_trip` (defaults, every value through the file's text,
   the clamps).

3. **H3's last item done (2026-10-26, the user to test): the dev mode's Files panel** (`-devopen=Files`, the Game menu;
   user: all formats, images and models too). Every loose file and archive entry (the archives' listing, a path
   filter, where each comes from and its size); the selected one viewed by its magic, then its extension: `MDL!` models
   (the skin of the first object using the model, as the renderer, else the model's own name; textured ImGui triangles
   sorted far to near, no depth buffer: a shortcut; drag to turn, zoom), TGA images (alpha over a checkerboard, zoom),
   `HMAP` maps (the heights as an image, every object with its item, script and path), `RCSL` scripts (disassembled),
   `.wav` (played on the game's mixer), `.mo3` (played as the game's music: the level's music stops), text (the
   definitions, decrypted), else a hex dump of the first 64 KB (the sequels' JPEGs: no decoder). libhanahanu needed
   nothing: its `ImageTexture` / `GpuBackend::createTexture` already worked on all six backends (the earlier note that it
   didn't was wrong). Checked: Debug build clean, the tests pass, the three games built and run with the panel; a model,
   an image, a script, a map, a sound and an object file seen in II (opengl), the textured model on all five GPU and
   software backends (d3d12 and software looked at). **Not checked**: the sound and music heard, dragging the model.

4. **H7 started (2026-10-26): the platforms' first-start defaults** (user; design.md "Platform defaults", the user to
   test). Windows: Fullscreen on (`Settings::mFullscreen`), Aspect Ratio 16:9 (`Menus::DEFAULT_ASPECT_RATIO`), Direct3D
   12 as before. Linux: Fullscreen on, 16:9, Vulkan (falls back to OpenGL), an AppImage only. Android: Auto, OpenGL ES, and no Fullscreen or
   Resolution row (`Menus::DISPLAY_SIZE_ROWS`: Apply keeps both as they are). Only a first start (no settings.json)
   gets them. Checked: Debug build clean, the tests pass, the three games built; Linux and Android not compiled (no
   build yet). **Web hosting for testing: GitHub Pages** (user): it fits the plan (static, single-threaded, HTTPS).
   **The Windows package done** (2026-10-26, the user to test; design.md "Packages"): `hanatoka_package_game(<target>)`
   in each game repo's CMakeLists, `cpack --config build/msvc/CPackConfig.cmake -C Release` →
   `build/msvc/package/<game>-0.1.0-windows-x64.zip` (the exe, `D3D12\D3D12Core.dll`, LICENSE.txt,
   THIRD_PARTY_NOTICES.txt from libhanahanu's new `hanahanu_add_notice()` / `hanahanu_write_notices()`). Checked: Debug
   build clean, the tests pass, the three zips made, II's unzipped exe starts on its own (per-user folder). **Not
   checked**: a clean machine (no Vulkan SDK / dev tools), Direct3D 12 from the zip's `D3D12\` on an older Windows.
   **Linux done (2026-10-26, the user to test; design.md "Packages")**: the first Linux build, in WSL Ubuntu 26.04
   (GCC 15, CMake 4.2; the build tools installed there with apt). Build trees in WSL's own file system
   (`~/hanatoka-build/engine`, `~/hanatoka-build/airstrike3d-ii`, sources from `/mnt/e`): FetchContent's rename fails
   on `/mnt/e` (Permission denied). Fixes: `Menus::openGameDone` without a default argument (GCC rejects a nested
   struct's `= {}` inside its class), libhanahanu: `-Wno-missing-field-initializers` for GCC / Clang (the code's
   partial `{ .sType = ... }` initialization), glslangValidator optional in `find_package(Vulkan)`, two enum / flags
   conditionals cast. Checked: Linux Debug clean, 154 tests pass; II built (Debug, Release) and run in WSLg on Vulkan
   (llvmpipe), the first-start setup into `~/.local/share/Hanatoka/airstrike3d-ii`; the AppDir from `cmake --install
   --component game` (bin, .desktop validated, icon, licenses) runs, the executable needs only libc / libm (glibc 2.43
   floor). Windows unchanged (Debug clean, tests, the three games, II's zip). **The AppImage made** (the user installed
   `appimagetool` as WSL's `~/.local/bin/appimagetool`, a file, not a folder): `~/hanatoka-build/airstrike3d-ii/package/
   airstrike3d-ii-0.1.0-linux-x64.AppImage` (7 MB), started in WSLg (Vulkan, the set-up data mounted).
   **Android done (2026-10-26, the user to test on an arm64 device; design.md "Packages")**: the `android` preset
   (arm64-v8a, API 26+, `ANDROID_NDK_HOME`, Ninja on the PATH: Visual Studio's
   `Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja`) in the engine and the three game repos; Hanatoka's
   `android/` (Gradle template, manifest, `HanatokaActivity`); `hanatoka_package_game()` writes the Gradle project and
   the `apk` target (`cmake --build --preset android-release --target apk` -> `build/android/package/<game>-0.1.0-android-
   arm64-v8a.apk`, ~10 MB, debug-signed unless `HANATOKA_KEYSTORE` is set). The first start's box offers only Zip
   file... there; the picked `content://` zip copied in by `SDL_CopyFile` (`Application::setUpFrom`). Two Clang warnings
   fixed (World.cpp's unused `FAR_PLANE`, ScriptFileTests' braces). Checked: the engine and its tests compiled for
   Android without warnings (SDL's own deprecation aside), the three APKs built, `libmain.so` exports `SDL_main`,
   `JNI_OnLoad` and SDL's natives; Windows Debug clean, the tests pass. **Not checked**: run on a device (the user;
   the emulator is x86_64 and not wanted), the zip picker and setup there, GLES on real drivers, touch input. Gradle
   needs `JAVA_HOME` (JDK 17+; Adoptium 21 here). Game repos' `hanatoka` submodules are stale: configure with
   `-DHANATOKA_DIR=E:/Code/hanatoka-engine -DHANAHANU_DIR=E:/Code/libhanahanu` as the msvc trees. **Tested by the
   user on their phone** (2026-10-27): starts, sets up from a zip, plays with a gamepad (listed as a device in
   Options); **touch doesn't play**, and **an FPS limit above 60 stays at 60** on the 144 Hz screen. **Next: the
   Android block** (item 5), then the web build (Emscripten isn't installed).

5. **The Android block, before the web build** (user, 2026-10-27; planned, nothing built yet: design.md "Android
   (H7)", data-setup.md "Zips in any layout", TASKS H7). In order: (a) the zip setup in any folder layout, files
   matched by SHA-1 (all platforms); (b) libhanahanu's Android parts from its `docs/android/` guides (the user's
   reference: SCREENGUIDE, TOUCHCONTROLSGUIDE, the GPU guides): landscape / reverse landscape only, the safe area, the
   refresh rate for the FPS limit, the input devices present, the touch router / stick / buttons, the GLES path checked
   against the guides; (c) the touch controls in play from the game repos' `source/<game>_touch_ui/` (untracked there
   yet: the user's art, PNGs and SVGs with their generator; the same layout in all three); (d) Touchscreen in
   Configure Controls (drag, Size, Opacity, Reset); (e) the device list and cursor by what is connected; (f) the menus
   by touch (swipe scroll, sliders, no highlight from touch: the user saw a highlighted option change when touching
   elsewhere). **Testing is its own session** (user): the phone on USB debugging then; this block is built and
   checked on Windows (and the Android build compiling) only.
   **(a) done (2026-10-27, the user to test)**: a zip (or folder) in any layout sets up by its files' SHA-1 (data-setup.md
   "Zips in any layout"): `GameVersion::mDataFiles`, `GameFile::mSize`, the game repos' `source/files-<version>.inc` from
   `hanatoka-airstrike files <game folder>`, the executables' sizes in Main.cpp. Fixed: `ZipReader` failed on a deflated
   empty entry (II's empty `.mdl` files). Checked: Debug builds clean (engine, three games), 155 tests; a renamed,
   scattered zip of II set up byte-identical and played. **A limit**: a distributor's other `data/Settings.xml` makes the
   hash match refuse (the structure path still works). To test: a zip with the folders flattened, on Windows and the phone.
   **(b) built (2026-10-27, the user to test)**, all but the GLES check: libhanahanu's `Window` sets
   `SDL_HINT_ORIENTATIONS` "LandscapeLeft LandscapeRight" (default priority: an engine's own wins), `getSafeArea()`
   (SDL's insets; SDL itself already does the immersive mode and draws into the cutouts when fullscreen, Hanatoka's
   Android default), `setFrameRate()` (Android: `ANativeWindow_setFrameRate[WithChangeStrategy]` looked up with dlsym,
   API 30 / 31, "always" switching; re-applied when SDL's surface pointer changes after a resume); Hanatoka's
   `setFrameRate` asks for the cap (unlocked: 240). `Input::hasMouse` / `hasKeyboard` / `hasTouchscreen`, re-read each
   second: Android by JNI (`android.view.InputDevice`'s sources, virtual devices left out, keyboards only alphabetic);
   Windows / Linux a mouse and keyboard taken as present, the touchscreen from SDL's direct touch devices, Windows'
   `SM_DIGITIZER`, or a finger seen. `platform/Touch.h`: `TouchControls` (a finger owns its control till it lifts, the
   nearest hit area, buttons held off the art, the stick clamped with a dead zone rescaled, all released on cancel /
   focus loss / background; SDL's mouse and pen fingers ignored), `touchUnit` (short edge × 0.09, ≥ 48 dp). Works on
   any SDL touchscreen: Windows, Linux (X11 / Wayland; **the user tests on the Steam Deck's screen in its native
   touchscreen mode**), Android. Touch-to-mouse stays on until Hanatoka's menus read fingers ((f)). Checked: Windows
   Debug clean, 157 tests (a touch router test, the 48 dp floor); Linux (WSL, GCC) clean, 157 pass; Android compiled
   clean (a vexing parse fixed). **Not checked**: anything on a device (frame rate switch, device list, touch).
   **The GLES path checked against the GPU guides (2026-10-27)**; libhanahanu README "Android" lists what follows and
   the gaps left on purpose (the ES tier is the floor: per-draw `glBufferData`, no `EXT_buffer_storage` ring; `highp`
   shaders; no program binary cache; no `KHR_no_error`; the alpha test's `discard`). Fixed: on ES, KHR_debug's
   functions by their KHR names below ES 3.2 and timer queries only with `EXT_disjoint_timer_query` (its EXT functions,
   a disjoint frame dropped; before, `glBeginQuery(GL_TIME_ELAPSED)` was invalid on ES 3.0 each frame);
   `GlFunctions::InvalidateFramebuffer` (optional), Hanatoka's GL renderer invalidates its depth at `endFrame` (tile
   GPUs don't store it). Checked: Windows Debug clean, the tests pass, the Android tree compiled clean, II on desktop
   OpenGL 4.6 (debug context) draws the splash and intros, no GL errors. **Not checked**: on a device (the GPU time line
   on the phone, the debug output there).
   **(c) built (2026-10-27, the user to test)**: the touch controls in play (`TouchPlay`, modules/airstrike/game): the
   game repos' **SVGs** (`hanatoka_embed_touch_art` in cmake/HanatokaEmbed.cmake, `AirStrikeTitle::mTouchArt`, one CMake
   line and two in each Main.cpp) at preview_ingame.png's places in the safe area (scaled by its height, the smallest
   button ≥ 48 dp), drawn on the 2D layer (`HudTexture::TouchArt`, rasterised by `LevelRenderer::touchTexture` at their
   size in the image's pixels, again when it changes), pressed art while held, the knob on the stick. The stick and
   buttons feed player 1's rows as a gamepad's (`depths`: AirStrike 3D's 8 directions from half depth), pause opens the
   pause menu (as Start); shown only in play (no menu, dialog, pause, loading, intro, level end, game over) on a
   touchscreen, faded 0.25 s, opacity 0.8. The application routes fingers (`Application::mTouch`, `FrameContext::mTouch`;
   libhanahanu's new `TouchControls::isAnyEnabled`) and leaves out SDL's mouse made from fingers while a control is shown
   (a release still passes); the cursor doesn't steer then. **resvg replaces nanosvg** (user decision, 2026-10-27: the
   SVGs' glows, scratched metal and clipping; librsvg considered and dropped): cmake/HanatokaResvg.cmake (resvg 0.48.1,
   Corrosion 0.6.1, the C API crate as a static library, no default features), hanatoka::svg (`rasterizeSvg`,
   `svgBounds`), the splash's layers each their own SVG; the packages' notices list resvg's 29 crates (their license
   files from cargo's registry at configure time). **Rust is now a build requirement** (installed by the user on Windows,
   by me in WSL Ubuntu with rustup; `aarch64-linux-android` added on Windows). Checked: Windows Debug clean, 160 tests
   (TouchPlay's layout / rows / fade, an SVG rasterised); the three games built Debug; II's mission 1 with the controls
   forced on (a temporary edit, removed) drawn at the preview's places with resvg's full look; the splash drawn by resvg;
   Linux (WSL, GCC) clean and the tests pass; Android compiled clean (Rust target aarch64-linux-android). **Not
   checked**: real fingers (no touchscreen here), the fade, the APK on the phone. **To note for the web build**: resvg
   needs Rust's `wasm32-unknown-emscripten` target there. **Side effect fixed**: an `-renderer=opengl` check run saved
   OpenGL into II's settings.json; set back to d3d12 (the Windows default).
   **Phone test session (2026-10-27, by adb on the user's vivo I2501: Android 16, Adreno 840, 3168 × 1440, 60 / 90 / 120 /
   144 Hz)**: AirStrike 3D II's APK set up from a zip of the original install (the set-up copy has `dataexe.bin`, not the
   exe: refused, correctly), the intros, menus and mission 1 played. **GLES**: OpenGL ES 3.2, tier floor, no GL
   warnings. **FPS limit**: was stuck at 60 because `Window::applyFrameRate` looked `ANativeWindow_setFrameRate*` up with
   `dlsym(RTLD_DEFAULT)`, which never finds libandroid.so's symbols; now from `dlopen("libandroid.so")`: with a 144 cap
   the display went to 120 Hz (vivo chose 120, not 144) and the menu measured 119.9 fps (SurfaceFlinger timestats). One
   later reading in play gave 64 fps, not explained yet (pause menu, heat or load; the phone disconnected before a
   recheck). **Touch controls**: shown after the radio talk at the preview's places with resvg's full look; the stick
   (pressed art, knob at the rim, the helicopter moved), fire (shots, score), missile (pressed), pause (the pause menu,
   controls hidden) all work. **Fixed meanwhile**: options were only written at exit, which an Android app never reaches
   (killed in the background): `OptionsChanged` now writes settings.json too; libhanahanu's log goes to logcat on Android
   (tag `hanahanu`; vivo throttles this app's logcat, so); a debug-key APK is debuggable (`debuggable !keystore`:
   `adb shell run-as org.hanatoka.airstrike3dii cat files/log.txt`). Seen for (e) / (f): the mouse cursor drawn without a
   mouse; a quick adb tap (shorter than a frame) only moves the menus' highlight, a 120 ms press activates (real fingers
   do; the stray Options press was the user's own finger). The phone dropped off USB twice (adb restarted once).
   **The 64 fps explained and fixed (2026-10-28, on the phone)**: OpenGL ES ran at the floor tier, so the GL renderer
   re-uploaded its vertices with `glBufferData` per draw; the dev mode's frame times (Performance, Save frame times) put
   it at render 28 ms of CPU a frame against update 0.1 ms and GPU 12 ms in the heavy intro2 (35 fps; Render Scale 50 %
   and V-Sync off changed nothing; Vulkan drew the same menu at 213 fps). libhanahanu now reads `EXT_buffer_storage`
   on ES (`glBufferStorageEXT`; base-vertex draws core in 3.2 or EXT / OES): the persistent ring, tier mid: intro2
   uncapped 35 → 264 fps (CPU 21.8 → 2.1 ms, GPU 12.3 → 2.3 ms); in mission 1 with Fire held 92 fps, the display's
   full 90 Hz. The phone itself also lowers its refresh rate when hot (thermal status 3 after a long session: 120 →
   90 Hz, not ours). **Found on the way, not fixed**: on Vulkan the image is drawn rotated 90° on the phone (the
   swapchain set up for the panel's portrait orientation: pre-rotation / currentTransform to handle in libhanahanu's
   vulkan backend); the dev mode works on Android (`"DevMode": true` in settings.json) but its windows take the
   touches (fine for testing). `simpleperf` needs `security.perf_harden 0` on the phone (the user's call, not set).
   **The Vulkan rotation fixed (2026-10-28, seen on the phone)**: libhanahanu's vulkan backend does pre-rotation
   (`preTransform = currentTransform` was already set, but nothing was drawn turned): the swapchain the panel's way round
   (`mExtent`), the window's size kept as `mOutput` (the remake check, the game rectangle), `mRotation` from
   currentTransform; the present quad turns its uv (`vulkan_quad.vert` reads the rotation from the present's push
   constants, now VERTEX | FRAGMENT; the CRT mask's column the window's x), ImGui's draw lists turned before its backend
   draws them, `readOutput` turned back. SPIR-V headers regenerated. Checked: Windows Debug clean, 160 tests; II's APK on
   the phone with Vulkan and the dev mode: the splash and the dev windows upright, 112 fps (target 120); the phone's
   settings set back (opengl, DevMode off). **Not checked**: reverse landscape (the 270 / 90 swap at a turn), a
   screenshot (`readOutput`) and the CRT shader on the phone, touching the dev windows under Vulkan; desktop Vulkan
   not rerun (rotation 0 is the old path).
   **(d) built (2026-10-28, the user to test)**: Touchscreen is a Configure Controls device (`Menus::DEVICE_TOUCH`,
   offered after Mouse & Keyboard while the window has a touchscreen and the title its art: `Menus::setTouchscreen`;
   one player's, as a gamepad). Its page hides the binding rows and shows **Size** (50 … 150 %, the whole layout from
   the safe area's edges; the 48 dp floor still holds), **Opacity** (20 … 100 %) and **Edit Layout**: the edit view
   (`Kind::TouchLayout`) shows the controls over the game, not pressed (`TouchPlay::update`'s `live`), a finger (SDL's
   mouse from it) drags one (`TouchPlay::grab` / `dragOffset`, its centre kept in the safe area), saved when let go;
   **Reset** puts places, size and opacity back; Done or Escape returns. settings.json "Game": `TouchSize`,
   `TouchOpacity`, `TouchPlaces` (each control's move in preview_ingame.png's pixels: the same on any screen). **The
   user's rule (2026-10-28)**: the controls play player 1 in one-player games whatever the device (as before); in 2 Players
   only the player whose device is Touchscreen (none: hidden). Checked: Windows Debug clean, 162 tests (the round trip,
   a layout / drag test, the page and edit view by mouse), the three games built; the Android tree compiled clean (a
   nested struct's `= {}` default argument dropped again for Clang). **Not checked**: the page and edit view seen or
   used with a finger (no touchscreen here).
   **(e) built (2026-10-28, the user to test)**: `AirStrikeGame::updateDevices` each frame gives the menus the devices
   present (`Menus::setDevicesPresent`: libhanahanu's `Input::hasMouse` / `hasKeyboard` / `hasTouchscreen`): Device
   offers Keyboard with a physical keyboard, Mouse & Keyboard with a mouse, Touchscreen on one (a player's own kept while
   unplugged, as the gamepads'); no drawn menu cursor without a mouse (System Cursor kept). Each player's device **in
   use** (`Menus::devicesInUse`, `mDevicesNow`): the chosen one, or Touchscreen while it's unplugged and a touchscreen is
   there (one player: the one who chose Touchscreen, else player 1); settings.json keeps the chosen one, so a mouse or
   pad plugged back takes over again. readKeys, the touch controls' player and the mouse's player
   (`World::setMousePlayer`, now set each frame, not in applyOptions) read it. The desktops are unchanged (a mouse and
   keyboard always reported). Checked: Windows Debug clean, 163 tests (the fallback rule, the phone's device list, no
   cursor), the three games built, the Android tree compiled clean. **Not checked**: on the phone (Mouse & Keyboard
   gone from the list there, the cursor gone, a USB / Bluetooth mouse or keyboard plugged in and out).
   **(f) built (2026-10-28, the user to test)**: the menus read fingers. libhanahanu's `TouchControls` keeps the
   fingers that land on no control (or with none enabled) as the frame's **free events** (`getFreeEvents`: down, move,
   up, cancel, in order; cleared at `endFrame`); the application now leaves the mouse SDL makes from fingers out of the
   game's input always (the dev UI before it still reads it: ImGui by touch kept). The game follows one free finger
   (`mMenuFinger`) into `Menus::touchDown` / `touchMoved` / `touchUp` in the 800 × 600 space: a **tap** (lifted on the
   item it landed on, not swiped) is a click there, the item focused only for it, then **no highlight left** on any open
   menu (not while a binding row captures); a **slider follows the finger** from where it lands (no knob to hit); a
   **swipe** up or down past 10 pixels over a list or General's rows scrolls them a row each 20 (`scrollRows`, the
   wheel's too). The menus' mouse feed only with a mouse, and not while a finger is down (a phone's still mouse kept an
   item lit). The edit view's drag takes a finger too; the intros skip on a finger's down (the finger-made mouse did
   that before). Checked: Windows Debug clean, 164 tests (free events; tap, slider, swipe, no highlight), the three games
   built, II run 600 frames on d3d12 (the mouse path), the Android tree compiled clean. **Not checked**: real fingers.
   **The phone test: the user's own** (user, 2026-10-28: no testing session of mine).
   **Release packages of the three games, every platform (2026-10-28, user)**: Windows zips (`build/msvc/package/`,
   ~6.8 MB each), Linux AppImages (WSL: `~/hanatoka-build/<game>/package/`, ~9.3 MB; AirStrike 3D's and Gulf Thunder's
   trees configured there as II's), Android APKs (`build/android/package/`, 12.7–13.5 MB, **debug-key signed**: no
   `HANATOKA_KEYSTORE`). No warnings. Fixed: II's APK came out 27 MB, Gradle's incremental packaging having rewritten
   the old APK in place again and again (its entries 13.5 MB); the `apk` target now removes the last APK first.
   **The user tested everything: all good** (2026-10-28, on the phone themselves). **The web build dropped entirely**
   (user). **Portable mode by the folder** (user, 2026-10-28): no `-portable`; a `user` folder next to the executable,
   when there, is the user folder (`Application::startup`; the log's "User folder:" line says which), and with no data in
   it the first start asks for the game again even when `%APPDATA%` has it set up. Checked: II run with no folder (played
   from `%APPDATA%`) and with an empty `user` folder (asked for the game). The old `-portable` test runs' `user` folders
   next to the Debug / Release executables (engine, three games) renamed `user.portable-test-old` (they'd now take
   over; II's and Gulf Thunder's hold set-up data).
   **The main menu's version and copyright lines anchored** (user, 2026-10-28): at a wider image's bottom left and right
   corners (`Menus::drawInfoText`, `Anchor::Left` / `Right`).
   **1.0.0** (user, 2026-10-28): libhanahanu, Hanatoka Engine and the three games set to version 1.0.0 (their CMake
   `project()`, the games' `mInfo.mVersion`); the engine's `libhanahanu` submodule and the games' `hanatoka` submodules to
   be pinned to the `v1.0.0` tags, then each repo tagged and released (the user runs the commands). The release files,
   rebuilt at 1.0.0 with no warnings, gathered per game in `<game repo>/build/release/`: the Windows zip, the Linux
   AppImage (from WSL), the Android APK (**debug-key signed**). Checked: Debug clean, 164 tests, `-version` of II's Release
   build "AirStrike 3D II 1.0.0 (Hanatoka Engine 1.0.0)". **Not checked**: the anchored lines seen in a wide window.

**Weapon Switching's Press to Switch for all three switches** (user, 2026-10-26, the user to test): Switch Missiles
and Switch Item now one per press too, as Switch Weapon (AirStrikeGame's key rows 1, 3, 5). Checked: Debug build
clean, the tests pass; not seen in the game yet. **Tested pass by the user** (2026-10-26) with the settled item 2 and
H3's Files panel.

**Rates above 60 checked, the timed events adjusted** (2026-10-26, the user to test; user: "make an adjustment for the
timed events"). The logic already runs on the frame time (the scroll the same at 60 and 240), but the scripts' waits
last whole frames (`timer 0.1` 116.7 ms at 60 fps, 100 ms at 240: firing up to ~17 % faster) and Hold to Scroll steps
once a frame. Now a wait ends on the frame nearest its 60 fps length (`scriptTimerAt60`, `ScriptThread::mTimer60`; one
frame or less, over a minute: the original's countdown) and Hold to Scroll steps at 60 a second
(`AirStrikeGame::mSwitchHeld`). `hanatoka-airstrike run` takes an fps and reads a set-up data folder's version from
its manifest. Checked: Debug build clean, 154 tests (a wait-length test), every game's level run headless at 60 and
240 fps (the same scroll, comparable scores). **Tested pass by the user** (2026-10-26): H6 done.

**H3 built-ins done** (2026-10-26): the last five stubs, read in AirStrike 3D II and both AirStrike 3D builds (the same
code addresses): `TraceLine` / `TraceLineDamage` (`World::traceLine`, `traceLineDamage`: the screen segment against
the screen rectangles; AirStrike 3D's no civilians), `PlaceLight` (`World::placeLight`), `TerraMorph` (the sequels:
`World::terraMorph`, the 8-bit morph maps into the terrain's z; World keeps the terrain mutable, the renderer copies the
z into its chunks and tiles each frame), `debug` (empty in every build). docs/formats/wav.md and mo3.md written.
Checked: Debug build clean, 153 tests pass (a trace / light test), every level of the three games run headless 4000
frames with fire held: no stub, no fault. **Not checked**: TerraMorph's craters and the lasers' hits seen in the game;
TerraMorph itself has no test (needs a morph map file).

**The user's own** (user, 2026-10-26): checking against the original (TASKS H4) and H5's play-through of every level
and boss are done by the user and their friends as testers; their reports come back as next steps.

Done since: **Widescreen built** (2026-10-26, the user to test): General's Aspect Ratio (4:3 / 16:9 / Auto, id 24,
settings.json Game.AspectRatio) under Resolution; the image that shape (AirStrikeGame::runFrame), the 3D view's viewport
the whole image (the same vertical field of view: more to the sides, the helicopter kept in the wider view), the 2D
layer's 800 × 600 at 4:3 in its middle (`layer2DRect`, View.h: draw2D's projection reaches past its sides, so mc_cur.tga
and fills past them still draw; the brightness quad over the whole image; the previews, the menus' mouse and the
cursor steering through it). **Tested good by the user**; then (user, the same day) **the HUD anchored to the edges**:
`Quad2D::mAnchor` (Centre / Left / Right / Across, Layer2D::setAnchor; draw2D moves them by the layer's side margins),
the HUD's panels by `anchorToSides` (each to the edge of the half it's in; the title and mc_cur.tga centred), the FPS
counter Left, AirStrike 3D's black bars and lines Across (its corners Left / Right), Gulf Thunder's backdrop bars,
lines and scanline band Across, the game over's and game done's full-screen tints Across. Checked: Debug build clean, the tests pass (a layer rectangle test, the General rows'
tests moved a row, the settings round trip), the three games built Debug; not seen in the game yet.
**The user tested 2026-10-26's report and the branding, all pass** (the sharper 2D layer, the mouse with
Integer scaling, Mouse Movement and Weapon Switching, the splash and the icon). libhanahanu's table **closed** (user, 2026-10-26): HDR not built (old games, SDR images), the dev mode's
GPU memory line on d3d12 and vulkan tested good. The user tested 2026-10-26's work, **all pass** (the "?" help items in all three, AirStrike 3D's water, its
particle colours, every backend). The saves: **no import of a player's game.bin** (user, 2026-10-25); progress.json
only, TASKS H5's `game.bin` item closed. The user tested the sequels' draw fixes (mission 2's lit ground, the
invincibility shield): **all pass** (2026-10-26). **The older open points closed** (user, 2026-10-26, nothing seen
differing): the shadows' faintness is the original's (the ground × 0.6 at darkest, rendering.md); the terrain's texture
orientation is as read (terrain.md); the 14 32-bit TGAs with 0 alpha bits are II's intro comic pieces with real
cut-out masks over black, drawn with their alpha (Story3 overlaps pieces, which only works with it; tga.md).
**AirStrike 3D's OpenGL draws read** (2026-10-26, the October build): `R_RenderView` 0x40e0d0, `R_DrawTerrain` /
`R_DrawTerrainNode` 0x416020 / 0x415730 (the dynamic lights on the terrain per vertex, as the sequels':
`lightTerrainChunk` now in all three, the shortcut gone), `R_DrawModel` 0x410ac0 and `R_SetEnvMode` 0x4127e0 (the
environment map gated on smooth models as the sequels', the same three modes; its coordinates GL_SPHERE_MAP, now
computed per vertex for AirStrike 3D). Checked: Debug build clean, the tests pass; not seen in the game yet.
**The sequels' water waves and what floats** (2026-10-26): `R_WaterWaves` 0x41d8d0 built (`waveHeight`: the water
strips' z each draw, ±16 × alpha at most; 0x2103cb4 is the constant 16, the alpha's depth, not a level value);
`G_WaterHeight` 0x41d530 (FL_ONWATER things ride the waves unless FL_ONWATER_FLAT) and the surface axes `G_TerrainAxes`
/ `G_WaterAxes` 0x41a360 / 0x41d6d0 (FL_ONGROUND_NORMAL / FL_ONWATER_NORMAL things tilt with the ground or the waves;
entities.md, Think), the two physics shortcuts gone for the sequels. AirStrike 3D keeps the level's water height and
the angles (its physics unread). Checked: Debug build clean, the tests pass (a waves / axes test), the three games built
Debug and Release without warnings; not seen in the game yet.
**AirStrike 3D's physics read** (2026-10-26, the user's tests of the lit ground, sphere mapping and the sequels'
water all passed): `G_EntityPhysics` 0x4057c0 (October build): FL_ONWATER the level's water height (no waves),
FL_ONGROUND_NORMAL the sequels' surface axes on the terrain (`G_TerrainAxes` 0x4165f0, the same formula), no water
normal; built (the terrain axes now for all three, the shortcut gone). Checked: Debug build clean, the tests pass.
**The October AirStrike 3D build's Ghidra project** (2026-10-26, the user's tests of its physics passed):
`airstrike-3d-october`. The two builds share their code addresses but for the start-up, the file system, the menus and
the C runtime (every row's function start compared in both executables); docs/re/airstrike-3d.md now tags the rows
that hold in one build only (`(January)` / `(October)`), names.py takes the build's name to skip the other's. All four
projects' names reapplied (October 53, January 74, II 394, Gulf Thunder 67).
**libhanahanu: DRED, GPU-based validation, the memory budget** (2026-10-26, next step 2): d3d12's DRED (breadcrumbs and
page faults with the debug layer, `logDeviceRemoved` once at a lost device), GPU-based validation by `HANAHANU_D3D12_GBV=1`
(`isEnvSet` in D3dCommon); vulkan enables `VK_EXT_memory_budget` where the device has it (VMA's budget flag; the caps
line says "memory budget yes"); `GpuBackend::getGpuMemory` (D3D12MA's / VMA's device-local usage and budget) in the dev
mode's Performance window. Checked: Debug builds clean (Hanatoka, AirStrike 3D II), the tests pass; AirStrike 3D II 300
frames on vulkan (budget yes) and on d3d12 with GPU-based validation (no messages); a forced `RemoveDevice` (a temporary
hook, removed) logs the loss once without a crash (no breadcrumbs then: no list was unfinished). **Not checked by me**: the
dev mode's GPU memory line (to test: `-dev`, Performance window, on d3d12 and vulkan).
**libhanahanu: vulkan's present pass on dynamic rendering** (2026-10-26, next step 2): where the device has dynamic
rendering (`BackendCaps::mDynamicRendering`) the present pass is `vkCmdBeginRendering` on the swapchain image with its
own barriers (`presentBarrier`, `endPresentPass`), the present pipeline made for its format (`createQuadPipeline`'s
null pass and `format`), ImGui's Vulkan backend with `UseDynamicRendering`; no render pass or framebuffers then; the
floor keeps them (`HANAHANU_FORCE_FLOOR=1`). Checked: Debug builds clean (Hanatoka, AirStrike 3D II), the tests pass;
AirStrike 3D II intro1 with `-dev` on vulkan modern and floor under the Khronos validation layer with sync validation:
nothing reported, the two window shots identical but for the overlay's timings; the dev UI drawn on both.
**libhanahanu: the rest of its table** (2026-10-26, next step 2): d3d12's presentation **bindless** where the caps have it
(`d3d_present.hlsl`'s Shader Model 6.6 variant `BINDLESS`: the image and overlay by heap index in `D3dPresentConstants`'
former padding, a root signature without a table, `CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED`); ImGui's DX12 backend keeps its
own table. **The budget**: D3D12MA / VMA refreshed each present (`SetCurrentFrameIndex`, `vmaSetCurrentFrameIndex`: their
budgets went stale before), `GpuBackend::checkBudget` logs going over and back under, `isOverBudget` for an extension, the
dev mode's line says "over it". **OpenGL**: DSA (4.5 / `ARB_direct_state_access`) for the backend's textures (immutable
storage, `writeTexture` / `bindTexture`), SPIR-V (4.6 / `ARB_gl_spirv`: `opengl_quad.vert` / `opengl_present.frag`,
committed, `hanahanu_add_spirv`'s `OPENGL`; GLSL if the driver refuses), tier Modern with both; Hanatoka's GL renderer
keeps bind-to-edit. HDR not written (README: by choice). Checked: Debug builds clean (Hanatoka, AirStrike 3D II), the tests
pass; AirStrike 3D II intro1 with `-dev` on d3d12, opengl, vulkan (each also at the forced floor) and d3d11: right
pictures, no debug-layer messages. **Not checked**: going over the budget (not forced), d3d12 GPU-based validation on the
bindless pass.
