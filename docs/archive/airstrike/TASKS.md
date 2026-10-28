# Hanatoka Engine — tasks

> **Archived 2026-10-28**: the AirStrike module's milestones H0 to H7, all done. The live tasks are the repo root's
> [TASKS.md](../../../TASKS.md).

Milestones in order. Decisions and architecture: [docs/design.md](../../design.md); method:
[docs/reverse-engineering.md](../../reverse-engineering.md).

## H0 — Repo and plans (2026-10-18)
- [x] Repo initiated: README, CLAUDE.md, CHECKPOINT.md, TASKS.md, docs/design.md, docs/reverse-engineering.md, MIT
      license (aidisumairu), `.gitignore` keeping game files and reverse engineering outputs out
- [x] The three games (2026-10-18): AirStrike 3D (v1.70), AirStrike 3D II (v2.51), AirStrike 3D II: Gulf Thunder
      (v2.71), DivoGames; local copies in `games/` (ignored by git)
- [x] Open questions in design.md answered (2026-10-19: copy of Hanuka's base, git submodules, dev mode in every build,
      the libraries, no full / trial check)

## H1 — Inventory (per game, then compared)
- [x] Executable facts: size, sections, compiler / runtime, C or C++, packer / copy protection, imports (DirectX
      parts and versions, sound and video libraries, CD audio), data files and their extensions; `docs/games/<title>.md` (2026-10-18)
- [x] The three inventories side by side: the shared engine, the differences; `docs/engine.md` (2026-10-18: one engine)
- [x] **Decision**: reimplementation (user, 2026-10-18); AirStrike 3D II first; full versions only
- [x] Ghidra projects per executable version (2026-10-19, `E:\RE\hanatoka\`, outside the repo): AirStrike 3D II, Gulf
      Thunder, AirStrike 3D's unmodified January 2007 build, its October build (2026-10-26); the docs/re/ names and the
      script built-ins applied by tools/ghidra/ (HanatokaNames.java, names.py; AirStrike 3D's rows tagged per build)

## H2 — Engine skeleton
- [x] CMake project (2026-10-18: presets, compiler options as Hanuka's, core / modules / tools / tests), Hanuka's base
      copied in (a copy that drifts, 2026-10-19): core, platform (window, audio output, file / folder dialogs), dev mode;
      the OpenGL and Vulkan backends presenting the game's image (console parts removed: the frame description, the
      software backends, frame pacing, pad input); Hanatoka's own input (raw keys, mouse, gamepads) and app (variable
      frame time, no engine menus); the core / `modules/airstrike/` split; windowed and borderless fullscreen; an empty
      test game with a smoke test (2026-10-19)
- [x] libhanahanu (user, 2026-10-20): the shared base in its own repo (`E:\Code\libhanahanu`: core, platform, the
      dev mode's shell; backend extensions for the engines' own drawing), Hanatoka on it (the 3D renderer moved to
      `source/hanatoka/gpu/` as the opengl backend's extension). Hanuka adopts it in its own session
- [x] The game repos (`hanatoka-airstrike3d`, `-ii`, `-gulf-thunder`) set up on the engine (2026-10-19: `E:\Code\`,
      git init, nothing committed; the engine through the `hanatoka` submodule or the sibling checkout; `AirStrikeGame`
      in `modules/airstrike/game/`). 2026-10-20: all repos on GitHub (`github.com/aidisumairu/`), the submodule URLs
      the GitHub ones, cloned with `--recursive` (the engine's `libhanahanu`). Open: per-game docs move there when the
      game work starts in them
- [x] First start: pick the game folder (folder dialog or drop), identify the version by the archives' SHA-1,
      remember it (2026-10-19; all six local installs identified)
- [x] `tools/`: the archive reader, listing the player's files (hanatoka-airstrike, 2026-10-18)

## H3 — Formats
- [x] The `.apk` archive and the game's file lookup (2026-10-18): docs/formats/apk.md, `hanatoka::airstrike`
      (`Apk`, `FileSystem`), `hanatoka-airstrike` (list, mount, extract), unit tests; loose files override the paks
- [x] The tokenizer and the object definitions (2026-10-18): docs/formats/text-definitions.md, `ScriptReader`,
      `ObjectTable`, the folder walk (`FileSystem::list`); 956 objects for Gulf Thunder as its own log reports
- [x] The weapons (`.wpn`), particle systems (`.ps`) and the level list (`levels.txt`) (2026-10-19): `WeaponTable`,
      `ParticleTable`, `LevelList`, `EngineVersion`; all six installs load (`hanatoka-airstrike defs`)
- [x] `HMAP` level maps (2026-10-19): docs/formats/hmap.md, `LevelMap`; every map of every install loads
- [x] `MDL!` models and TGA textures with each branch's texture lookup (2026-10-19): docs/formats/mdl.md, tga.md,
      `Model`, `TgaImage`, `findTexture`; every model and texture of every install loads (`hanatoka-airstrike models`,
      `textures`)
- [x] The terrain build (2026-10-19): docs/formats/terrain.md, `buildTerrain`, `buildTerrainTexture`,
      `computeTileTexCoords`; both branches; every level of every install builds (`hanatoka-airstrike terrain`)
- [x] Sounds, music; each with a `docs/formats/` page (2026-10-26: wav.md, mo3.md); viewers for all formats in the dev
      mode (2026-10-26: the Files panel, `game/DevPanels`: models, TGA images, level maps, scripts, sounds, music, text,
      else hex)
- [x] `game.bin` (saves / high scores, `G_LoadBin`): not read or written, Hanatoka keeps `progress.json`, no import of a
      player's game.bin (user, 2026-10-24 / 2026-10-25)
- [x] `RCSL` compiled scripts: the file, the instruction set, threads and events, a disassembler (2026-10-19):
      docs/formats/rcsl.md, `ScriptFile`, `disassembleScript`, `checkScript`; every script of every install reads and
      checks clean (`hanatoka-airstrike script` / `scripts`)
- [x] The script interpreter (2026-10-19): `ScriptMachine`, its memory, every opcode, events, latent calls; the maths built-ins;
      `hanatoka-airstrike vm` runs every script on stub built-ins
- [x] The entity system in code (2026-10-19): `World` (pool, record, spawner, states, think, attachments, damage,
      the camera's scroll), `hanatoka-airstrike run`; every level of the three games runs headless without a fault
- [x] The engine built-ins: all 101 (2026-10-19: the paths, LockTarget, the player built-ins (items, input, respawn,
      FreezeHealth, SetModel), RotateTo / RotateToClamp, Shoot, RadialDamage(Player), PushPlayer; 2026-10-20: EndLevel,
      GameOver, CameraQuake; 2026-10-23: the sounds, Lightning; 2026-10-26: ShowTutorialHint, TraceLine(Damage),
      PlaceLight, TerraMorph, debug); every level of the three games runs headless without a stub
- [x] The camera and the level's end (2026-10-20): G_KeepInView, the shake (yaw, roll, field of view), the in-play
      camera each frame, the multiplayer follow; EndLevel's record values and G_NewGame carrying on; G_ScorePopup;
      the `p_action` bits named (fire 0x1); `run` with held input (mission 1 flown and fired: kills score)
- [x] The players (2026-10-19): G_PlayerInput (requests, game over, the direction bits; the mouse: 2026-10-23),
      G_SpawnPlayer, the new game and the difficulty's factors (G_NewGame, G_RestartLevel), the paths (G_InitPath,
      `Path`); the sequels' FPU at 24 bits confirmed (CreateDevice without FPU_PRESERVE)
- [x] The view and collisions (2026-10-19): R_SetupScene's matrices (FovRH, view = translation × rotation), the
      projection to window pixels, the frustum, G_ClipEntity, R_InViewBounds (the terrain tree's visible box),
      G_TouchEntities / G_TouchAll, the segment test (`View.h`); the view as the frame before left it
- [x] The entity system (2026-10-19, docs/game/entities.md: record, spawn, states, think, screen-space touch, damage,
      paths, players; AirStrike 3D's packed layout reverse engineered, its code still the sequels')

## H4 — First playable level (the first game)
- [ ] Main loop and timing as the original; the player's helicopter, weapons, enemies, bullets, collision, scoring
      (2026-10-20: `AirStrikeGame` plays one level, `-level <id>`, with the original's default keys)
- [ ] Rendering of the level as the original; sound effects and music. 2026-10-20: the renderer
      (`hanatoka/gpu/Renderer.h`, Direct3D 8's fixed-function pipeline; `OpenGlRenderer`), `LevelRenderer`: the
      device defaults, fog, the terrain (detail add signed), the models (render flags, blend modes, the CPU ambient
      cube lighting, parent before attachments), the sprites (billboards, horizontal / vertical, frame grids), marks
      and shadows (shadow maps rasterised on the CPU); 2026-10-22: the terrain's tiles, particle systems, skid marks, water,
      environment maps, dynamic lights (the 3D pass complete); 2026-10-23: the HUD (`game/Hud`, the 2D layer;
      multiplayer's panels too), the particles' damage, `Lightning`'s beams, the sound effects and the music (`hanatoka::audio`, `game/Sound`, libopenmpt).
      2026-10-23: the renderer on vulkan (`VulkanRenderer`), on d3d11 and d3d12 (`D3d11Renderer`, `D3d12Renderer`);
      VulkanRenderer's pipelines prepared at the start with a persisted `VkPipelineCache` (2026-10-23); 2026-10-25:
      every draw state prepared behind a loading screen (`Renderer::prepare`, `LevelRenderer::prepareStates`: at the
      start and after a renderer switch), every object type's and particle system's textures at a level's start; the
      renderer switched live from Options, in a level too; 2026-10-26: AirStrike 3D's water, its particles' colour clamp;
      debug markers per pass; the renderers on the backends' modern paths (vulkan's synchronization2 barriers, OpenGL's
      persistently mapped ring, immutable textures, sampler objects); 2026-10-25 (from the user's mission 2 shots): the
      sequels' terrain lit by the dynamic lights each frame (0x41a7d0), an `AttachEntity` entity submitted after its
      parent (the invincibility shield over the helicopter), the environment map for smooth models only; 2026-10-26:
      AirStrike 3D's OpenGL draws read (its terrain lit, sphere-mapped environment), the sequels' water waves and what
      floats on them (0x41d8d0, 0x41d530), the terrain's and the waves' axes (FL_ONGROUND_NORMAL, FL_ONWATER_NORMAL).
      Left: what the user's next shots show
- [x] Direct3D 11 and 12 backends for the Windows build (user, 2026-10-19; 12: 2026-10-23), beside OpenGL and Vulkan,
      following libhanahanu's docs/GRAPHICS_BACKENDS.md and docs/gpu_backend_design.md: presenting the image and the dev
      UI (2026-10-23: done in libhanahanu, `d3d11` / `d3d12`: caps and tiers, floors, offline shaders, debug layers), the
      3D renderer on each (2026-10-23: `D3d11Renderer`, `D3d12Renderer`, pixel-identical to vulkan); chosen with
      `-renderer`; d3d12 the Windows default on the Agility SDK (2026-10-23); 2026-10-26: markers on every backend, WARP
      (`HANAHANU_WARP`), vulkan's timeline semaphore and synchronization2, OpenGL's buffer and texture storage. DRED,
      GPU-based validation (`HANAHANU_D3D12_GBV`), `VK_EXT_memory_budget` and the GPU memory in the dev mode; vulkan's present pass and ImGui on dynamic rendering.
      The rest of libhanahanu README's table (2026-10-26): d3d12's presentation bindless, the budget refreshed each present
      and its crossings logged (`isOverBudget`), OpenGL's DSA and SPIR-V (tier Modern). HDR not built (user,
      2026-10-26: old games, SDR images); the dev mode's GPU memory line tested good by the user
- [ ] Checking against the original: by the user and their friends as testers (user, 2026-10-26); their reports
      become tasks. Built and tested good (user, 2026-10-26): the launcher's options in Options' General (VSync,
      Texture Filter with Anisotropic, Screen Filter, Screen Shader, System Cursor, Show FPS; General scrolls), the
      mouse wheel in lists and General, Choose Helicopter's preview (its sprites, unlit), the 3D drawn at the window's
      resolution (its largest 4:3), Render Scale, Resolution greyed in fullscreen, the mouse in a pillarboxed window.
      Tested good too (user, 2026-10-26): the 2D layer sharper (the original's −0.5 dropped; quads snapped to image pixels,
      Screen Filter Nearest samples it nearest), the mouse with Integer scaling, Mouse Movement, Weapon Switching; performance measured (held at the
      display's refresh by the system, Release's CPU 1 … 3 ms a frame: nothing to optimise; docs/game/rendering.md)
- [x] Hanatoka's branding (user, 2026-10-26): the animated splash drawn natively (ported from
      `../hanatoka-splash`: layers by nanosvg, springs, jingle) after the original's developer screen in every game
      (AirStrike: after DivoGames), fading in and out; Hanatoka's icon on every engine executable (a game's own wins);
      the README with the promotional screen, the game repos' READMEs "Powered by Hanatoka Engine". Tested good (user, 2026-10-26)

- [x] The dev mode for monitoring and debugging (user, 2026-10-23): frame times (parts, percentiles, 1% lows, spikes,
      the cap, CSV, hitch log, overlay; libhanahanu's DevMode), the Renderer, World and Entities panels (`game/DevPanels`)

## H5 — The whole first game, then the other two
- [ ] All levels, bosses, menus, saves; the second and third game on the shared engine (2026-10-23: the starting
      upgrades per game; the menus' framework reverse engineered, docs/game/menus.md; 2026-10-24: AirStrike 3D II's main
      menu built, `game/Menus`; the quit confirmation and the dialog panel;
      the start-game menu, Choose Helicopter, the credits, the progress file; top scores, Options and Configure
      Controls, the pause menu, Mission Complete, Game Over; the helicopter preview; the levels' radio talk and the
      information pages, from the player's executable; the game's end; Gulf Thunder's menus in its own look; left:
      AirStrike 3D's menus; 2026-10-25: AirStrike 3D's started: its main menu with the banner, the quit confirmation, the
      pause menu, `MenuLook::AirStrike3D`; its start-game menu with the helicopters' grid and its keys' and pad's
      sections, Mission Complete, the game's end, Game Over; its Top Scores, the name entry, Options with Configure
      Controls (II's tabs in its look, user decision), the information pages from the player's executable and the
      credits; its input (Mouse Control by the cursor, the pad by the direction bits), its own HUD and its loading
      picture; II's and Gulf Thunder's loading comics; AirStrike 3D's 20 weapon slots; Options' Mirrored Panels ("Fix
      Missing HUD") and Analog Movement; the menus tested good by the user; the intros (Settings.xml's DivoGames page,
      II's comic, docs/game/intro.md) and the main menu's version and copyright lines; 2026-10-26: the "?" items'
      tutorial tip in all three; AirStrike 3D's parsers to its own keys; Gulf Thunder's Choose Helicopter checked (II's
      numbers); Settings.xml's Logotypes skipped (user: GameTonic's). The saves' `game.bin` closed (progress.json, no import);
      the "Sequel Effects" enhancement dropped (user 2026-10-25; the plan in docs/game/particles.md))
- [x] The game data setup (docs/data-setup.md, 2026-10-25): the game folder or a zip of it, copied into the user folder
      as `data/` with `dataexe.bin` and `manifest.json` (always copied; the setup refuses without the known executable);
      `hanatoka::zip` on zlib; `hanatoka-airstrike pack`; set up from zips of all six copies (the January AirStrike 3D
      build refused: its text addresses aren't read yet)

## H6 — Enhancements (each an option, off by default)
- [x] Widescreen without a stretched UI: General's Aspect Ratio (4:3 default, 16:9, Auto), the 3D view widens, the 2D
      layer kept 4:3 in the middle, the HUD and the FPS counter at the image's edges, AirStrike 3D's and Gulf Thunder's
      menu bars across it (2026-10-26)
- [x] The display's resolution, higher frame rates, gamepads and rebinding (2026-10-26: higher rates checked, the
      scripts' waits and Hold to Scroll held to their 60 fps lengths; tested good by the user at 120 … 240)

## H7 — Platforms and releases
- [x] The platforms' first-start defaults (user, 2026-10-26; design.md "Platform defaults"): Windows Fullscreen on and
      16:9, Linux the same with Vulkan, Android Auto and OpenGL ES without the Fullscreen and Resolution rows
- [x] Windows package (2026-10-26; design.md "Packages"): `hanatoka_package_game()`, a CPack zip per game repo with
      the executable, `D3D12\D3D12Core.dll`, LICENSE.txt and THIRD_PARTY_NOTICES.txt
- [x] Linux builds (2026-10-26; GCC 15 in WSL Ubuntu 26.04: clean, 154 tests pass, the games run) and the AppImage
      (design.md "Packages": CPack's AppImage generator in `hanatoka_package_game()`; II's AppImage made and run)
- [x] Android packages (2026-10-26; arm64-v8a only, user; design.md "Packages"): the `android` preset and the `apk`
      target, an APK per game repo with the notices as assets; the player picks a zip of their copy (not run on a
      device yet: the user to test). **Tested by the user** (2026-10-27): starts, sets up from a zip, plays with a
      gamepad; touch doesn't play, the FPS limit stays 60 on a 144 Hz phone (the Android block below)
- [x] The Android block (user, 2026-10-27; design.md "Android (H7)"):
  - [x] The zip setup in any folder layout, files matched by SHA-1 (all platforms; data-setup.md): the versions' file
        lists, the tool command that prints them, the hash match, a test (2026-10-27)
  - [x] libhanahanu (2026-10-27): landscape and reverse landscape only; the safe area; the refresh rate the FPS limit
        asks for (the surface's frame rate); the input devices present (mouse, physical keyboard, touch, hot-plug); the
        touch router, stick and buttons (`platform/Touch.h`, Windows / Linux / Android, a test)
  - [x] libhanahanu: the OpenGL ES path against the GPU guides (the gaps listed in its README; 2026-10-27: ES's
        KHR_debug and timer queries by extension, the renderer's depth invalidated at the frame's end)
  - [x] Touch controls in play: the game repos' `source/<game>_touch_ui/` art at the preview's places, only in play
        without a story dialog, fading in, fading out at a dialog and at mission success (2026-10-27: from the SVGs by
        resvg, which replaced nanosvg; a test)
  - [x] libhanahanu: Vulkan pre-rotation (the present quad, ImGui and screenshots turned by currentTransform; 2026-10-28)
  - [x] Touchscreen a Configure Controls device: drag each control, Size, Opacity, Reset; no remapping (2026-10-28;
        tests)
  - [x] Mouse & Keyboard / Keyboard listed only when connected, no cursor without a mouse (System Cursor kept)
        (2026-10-28; an unplugged device falls back to Touchscreen; tests)
  - [x] Menus by touch: swipe scrolls (missions, Options), sliders dragged, no highlight from touch (2026-10-28; tests)
  - [x] Tested on the user's phone: **by the user themselves** (2026-10-28), no testing session of mine: **all good**
- [x] Portable mode by a `user` folder next to the executable, no `-portable` (user, 2026-10-28)
- ~~Web build~~ **dropped entirely** (user, 2026-10-28). Was: client side only (user, 2026-10-20; design.md, "Web build"): Emscripten, WebGL2 on the OpenGL
      backend's ES 3.0 path, the main loop as a per-frame callback, the player's game folder picked in the browser on
      every visit and read there (nothing uploaded or kept, nothing of the game served), settings and saves in the
      browser's storage; static files, tested on GitHub Pages (user, 2026-10-26)
