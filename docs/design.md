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
| Graphics backends | **OpenGL and Vulkan** (user, 2026-10-18); **plus Direct3D 11 for the Windows build** (user, 2026-10-19): a third backend on Windows only, beside OpenGL and Vulkan (part of the Windows SDK, no new dependency); **and Direct3D 12** (user, 2026-10-23, with the Direct3D 11 work); both in libhanahanu. **Windows starts with Direct3D 12**, falling back to Direct3D 11 then OpenGL (user, 2026-10-23); Direct3D 12 on the **Agility SDK** (retail 1.619.6, in libhanahanu) |
| GPU backend design | **libhanahanu's docs/GRAPHICS_BACKENDS.md, the must reference** (user, 2026-10-23: version floors and targets, capability tiers, offline shaders, debug layers, per-API practice; its gaps in libhanahanu's README) **and docs/gpu_backend_design.md** (user, 2026-10-23): measure first; shaders and pipelines made before they're needed and cached; no needless CPU-GPU waits; explicit lifetimes; creation and waits observable; the APIs' differences kept. Applies to the backends and to the 3D renderer's extensions on them |
| Platforms | **Windows, Linux and Android** (user, 2026-10-18); **the web build dropped entirely** (user, 2026-10-28; it was planned client side only, user 2026-10-20: the engine compiled to WebAssembly, run in the player's browser on their own game files, which never leave their machine, picked again on every visit: section "Web build", kept as a record) |
| Display | **Windowed and borderless fullscreen only, 32-bit colour only** (user, 2026-10-18): no exclusive fullscreen and no display mode changes (the originals' resolution, refresh rate, `ForceFullscreen` and colour depth choices are not rebuilt); on Android the game always fills the screen |
| Widescreen | **An enhancement that doesn't stretch the UI** (user, 2026-10-18): the 3D view widens to the window's aspect (the same vertical view, more to the sides), while the HUD, menus and full-screen images keep their original proportions (proposal: HUD elements anchored to their screen edges, menus and full-screen images centred at 4:3). Off by default like every enhancement |
| Separate engine | **Hanatoka is its own engine, not part of Hanuka** (user, 2026-10-18, following the recommendation): Hanuka's core is translating console CPU code onto a frame-based hardware model, which doesn't fit compiled x86 Windows programs; what fits is shared (below) |
| Method | **Reverse engineering the games' executables** (user, 2026-10-18): the engine's behaviour, the game logic, the file formats and the Windows / DirectX use come from the executables (Ghidra) |
| Assets | **Copied once from the player's own copy into Hanatoka's user folder** (user, 2026-10-25, replacing "loaded from the player's game folder, in place" of 2026-10-18; built, [data-setup.md](data-setup.md)): the first setup takes the game's installed folder **or a zip of it**, copies its data folder as `<user data>/data/`, the text that lives only in the executable as `data/dataexe.bin`, described by `data/manifest.json`; the game then plays from that copy. **Always copied**, no playing in place (user, 2026-10-25). **The executable missing or not the known one: the setup refuses** (user, 2026-10-25). Still the player's own, never shipped or committed |
| Zip reading | **A small reader of our own on zlib** (user, 2026-10-25, over miniz): `hanatoka::zip` (stored and deflated entries, no ZIP64), zlib 1.3.1 fetched and built by cmake/HanatokaZlib.cmake |
| Sharing with Hanuka | **libhanahanu, a shared base repo as a submodule of both engines** (user, 2026-10-20; replaces "a copy that drifts", 2026-10-19): only what both engines can use (core, platform, the dev mode's shell); each engine keeps its app, renderers, input mappings and dev viewers. Started from Hanatoka's copy; Hanatoka switched first, Hanuka adopts it in its own session |
| Trial data | **No full / trial check** (user, 2026-10-19): if a trial copy's data turns out identical to the full version's, it runs as the full game (the games are abandonware); the data hashes stay the supported list |
| Game repos | **Use hanatoka-engine as a git submodule** (user, 2026-10-19) |
| Dev mode | **In every build, off by default** (user, 2026-10-19) |
| Libraries | **All the proposed third-party libraries are allowed** (user, 2026-10-19): SDL3, Dear ImGui, the Vulkan SDK (as Hanuka), libopenmpt (tracker music and `.mo3`), stb_image or libjpeg / libpng, zlib; **nanosvg** for the splash (user, 2026-10-26), **replaced by resvg** (user, 2026-10-27, below) |
| Options UI | **The game's own menus, no engine menu** (user, 2026-10-19): unlike Hanuka's Esc pause menu, Hanatoka's options and enhancements appear in each game's original options screens, drawn as the game draws its menus, so a port feels native; the engine only keeps the settings behind them (and the dev mode for development) |
| Original behaviour | **What the code does is kept, quirks included** (user, 2026-10-23): when the reading shows a behaviour that looks unintended (e.g. the HUD's mirrored power-up panels culled by the 2D layer's clockwise culling), the engine does the same; changes only as an option (H6). **The mirrored panels** (user, 2026-10-25): Options' Enhancements "Mirrored Panels", **on by default**, draws them (the sequels' player 2 HUD, the single player's power-up panels) |
| Frame rate | **60 frames a second by default; 120 / 144 / 180 / 240 / unlocked as an option** (user, 2026-10-23, after the game ran fast on a high-refresh display): `Settings::mFrameRate` (settings.json `Window.FrameRate`, `-framerate=`), a limiter in the app's loop; the option in the game's options menu once the menus exist. If a higher rate turns out to need much changing (game logic or assets tied to frames), it stays locked at 60. **Checked** (2026-10-26): the logic runs on the frame time, but the scripts' waits last whole frames (a 0.1 s fire delay 116.7 ms at 60 fps, 100 ms at 240) and Hold to Scroll steps once a frame; **the timed events adjusted** (user, 2026-10-26, over a fixed 60 Hz step with interpolation or a lock at 60): a wait ends on the frame nearest its 60 fps length, Hold to Scroll steps at 60 a second (docs/formats/rcsl.md) |
| Information menu | **Restored** (user, 2026-10-24, replacing "left out" of the same day): its 8 pages are read from the player's executable, as the radio talk is (next row); without a readable copy the button stays out (Credits and Quit a row up) |
| Text in the executable | **Read from the player's copy** (user, 2026-10-24): AirStrike 3D II's levels' radio talk (0x49d530) and the information pages live only in its executable; the title names it with its SHA-1 (`AirStrikeTitle::mExecutable`), `formats/Executable` reads the PE sections, the engine keeps only the addresses and the layout. Since the data setup (2026-10-25) it is read **once, at the setup**, into `dataexe.bin`, and a missing or other executable makes the setup refuse (above) |
| Options menu (AirStrike 3D II) | **The original's display rows remapped** (user, 2026-10-24): Resolution = window size presets, Refresh rate = the frame-rate cap (60 / 120 / 144 / 180 / 240 / unlocked), Fullscreen = borderless fullscreen, Color Depth removed; Apply applies them. **Hanatoka's own options (renderer, widescreen, …) as extra rows in the same panel**, drawn the same way |
| Gamepads | **SDL only, their own bindings, no WinMM joystick** (user, 2026-10-24, replacing "as the original's joystick" of the same day): **each player on one device** (Configure Controls' Device: Keyboard, Mouse (keyboard and mouse) or a gamepad by name; the mouse and a gamepad for one player only, the keyboard shared; the rows the device's bindings); defaults RT fire, RB switch weapon, LT missile, LB switch missile, A / B use item, X / Y switch item, d-pad and left stick to move (360°, by the stick's depth); **Button Labels** an Options row (Xbox default, PlayStation, Nintendo), not detected; **Trigger Fire Rate** an Options enhancement (the fire rate by the trigger's pull); the d-pad / stick, A, B navigate the menus, Start pauses. **AirStrike 3D**: its script takes the direction bits only, so the stick gives 8 directions; **Analog Movement** (user, 2026-10-25), an Enhancements option, off by default, gives the sequels' any angle and depth |
| Options layout | **Renderer the top row, Refresh rate shown as "FPS Limit" in fps** (user, 2026-10-24); **three tabs** on the panel's title tab: General (the original's rows and Hanatoka's renderer / FPS limit), Enhancements (Hanatoka's), Controls (Configure Controls, its Device a button); Left / Right or LB / RB switch them; no "Options" title over them (user, 2026-10-24: cleaner); Information paged by Left / Right only, keys and pad (user, 2026-10-24); Mouse Control removed (the Mouse & Keyboard device). **AirStrike 3D's Options: the same three tabs** (user, 2026-10-25, over its original one page with Configure Controls as a picture button), in its own look: its Options / Configure Controls headers, its black box with the tabs along the top, its picture buttons Back and Apply; its information paged by Left / Right as II's |
| Keys and pad in the menus | **Back buttons only by Escape / B** (never focused by keys or pad); the start-game menu Down into Difficulty / Game mode, Return / A Next; Choose Helicopter Left / Right the helicopter, Return / A Start (user, 2026-10-24). **AirStrike 3D's start-game menu** (user, 2026-10-25): three sections (Difficulty / Game mode, the missions, the helicopters' grid) by LB / RB or Tab; the grid by Up / Down / Left / Right, locked helicopters skipped; Start on A / Return; in 2 Players player 2's device (Configure Controls' Device) moves only player 2's helicopter; the mouse as the original; a glowing rectangle round the focused section with "P1" at its bottom left (and the grid's "P2" in co-op) |
| Progress file | **Hanatoka's own `progress.json`** in the user data folder (user, 2026-10-24): the original's `game.bin` is neither read nor written, nor imported once (user, 2026-10-25) |
| Pipelines and shaders | **Nothing compiled in play** (user, 2026-10-25): every draw state prepared behind a loading screen, at the start and after a renderer switch (docs/game/rendering.md) |
| Display settings | **Changeable in a level too, the renderer switched live** (user, 2026-10-25, over the original's greyed rows and Hanatoka's next-start renderer) |
| Intros and the menu's lines | **The originals' intros** (DivoGames, II's comic; docs/game/intro.md); the main menu's version and copyright as Settings.xml's with Hanatoka's lines under them: "Hanatoka v<engine>", "Hanatoka <game> v<repo>", "2026 aidisumairu"; AirStrike 3D's copyright "Copyright 2003-2007 DivoGames" (not GameTonic's repackaging line); no menu music during the intros (user, 2026-10-25) |
| Settings.xml's Logotypes | **Not built** (user, 2026-10-26: AirStrike 3D's is GameTonic's logo) |
| Graphics backends' open items | **Done now** (user, 2026-10-26): debug markers, WARP, Vulkan synchronization2 and timeline semaphores, OpenGL 4.x paths (buffer and texture storage, samplers) |
| HDR output | **Not built** (user, 2026-10-26): the games are old, their images SDR; libhanahanu stays SDR |
| Testing against the originals | **By the user and their friends** (user, 2026-10-26): no recording or capture tooling for it; the levels, bosses and the comparison played by them, their reports become tasks |
| The launcher's options | **In Hanatoka's Options** (user, 2026-10-26): the originals' Video Setup dialog's Wait for VSYNC, Use System Mouse Cursor, Show FPS and Texture Filter (Bilinear / Trilinear), with Hanatoka's screen filter and screen shader; no launcher dialog. Texture Filter gets **Anisotropic** too; General **scrolls** as the mission selection's list (user, 2026-10-26) |
| The text at higher resolutions | **Option (b)** (user, 2026-10-26): the game's own font magnified, the 2D quads snapped to whole image pixels and Screen Filter Nearest sampling the 2D layer nearest; no HD Text (a typeface of our own) |
| Mouse wheel in lists | **Scrolls them** (user, 2026-10-26): the mission selection in all three games and Options' General; the originals' window procedure not checked for it (Hanatoka's input) |
| Hanatoka's splash | **The engine's own, after the original's developer / publisher screen** (user, 2026-10-26): the user's Remotion splash (`../hanatoka-splash`) ported to native drawing (its layers, timeline and jingle), fading in and out; in the AirStrike games after the DivoGames page. **Built** (2026-10-26): `hanatoka::splash` (source/hanatoka/splash), its layers in `assets/splash/logo.svg` rasterised at the image's size by **nanosvg** (zlib licence; allowed by the user, 2026-10-26, over pre-rendered PNGs; **resvg since 2026-10-27**, each layer its own small SVG), the timeline at fractional frames, `jingle.wav` (4.6 s) through the game's mixer, both embedded in the executables (cmake/HanatokaEmbed.cmake); 4.5 s: fade in 0.5 s with the animation from 0, fade out over the last 0.5 s; a press: its fade out from there |
| Icon | **Hanatoka's icon on every engine executable** (user, 2026-10-26: `assets/logo_icon.jpg`); a game repo's own icon wins when it has one. **Built** (2026-10-26): `assets/hanatoka.ico` (16 / 32 / 48 / 256) through `hanatoka_add_icon` (a resource script; `hanatoka_add_game(... ICON <.ico>)` or the game repo's `assets/icon.ico` wins), SDL takes the window's from it on Windows; elsewhere `assets/hanatoka.png` embedded as the window's icon (libhanahanu's `WindowConfig::mIconPng`) |
| READMEs | **Hanatoka's shows `assets/promotional_screen.jpg`; each game repo's is titled "Powered by Hanatoka Engine"** (user, 2026-10-26). Built |
| config.ini's `[Debug]` counters | **Left out** (user, 2026-10-26): ShowTris, ShowTexBinds, ShowCounters were never in the Video Setup dialog, only developer keys; the dev mode covers them. Show FPS is built |
| The mouse in the menus | **Over the picture as presented** (user, 2026-10-26): the 4:3 area in a pillarboxed window (built); Integer scaling too (planned: through libhanahanu's `computeGameRect`) |
| Performance | **Push the frame rate when unlocked** (user, 2026-10-26: ~90 fps in Debug at low CPU / GPU use): planned, the Release build measured first, then the hotspots; the logic rate unchanged |
| Aspect Ratio | **Widescreen as General's Aspect Ratio row, under Resolution** (user, 2026-10-26): 4:3 (the default), 16:9, Auto (the window's whole width); the image that shape (the 3D view wider, the same vertical field of view), the 2D layer (HUD, menus, full-screen pictures) kept 4:3 in its middle, the brightness over the whole image (built: `layer2DRect`). **The HUD anchored to the image's edges** (user, 2026-10-26, all three games, the FPS counter too): each panel to the edge of the half it's in (`Quad2D::mAnchor`, `Layer2D::anchorToSides`), the level's name and the cursor centred; AirStrike 3D's and Gulf Thunder's menu bars, and the full-screen tints (game over, game done), across the whole image |
| Resolution | **The game drawn at it** (user, 2026-10-26, all three games): the image the Resolution's size, not a fixed 1024 × 768 scaled up (built: the largest 4:3 in the window's pixels, a wider window pillarboxed). **Render Scale** in General (user, 2026-10-26): 50, 60, 70, 80, 90, 100 %, 100 by default; Resolution greyed while Fullscreen is on |
| Sequel Effects (AirStrike 3D) | **Dropped** (user, 2026-10-25: considering not doing it; the plan stays in docs/game/particles.md): the particle engine is the same; the sequels' effects would come from a set-up sequel's data |
| Option and header names | AirStrike 3D's Options header on every tab; the sequels' Mirrored Panels labelled **"Fix Missing HUD"** (user, 2026-10-25) |
| Mouse Movement, Weapon Switching | **Enhancements in all three** (user, 2026-10-26): **Mouse Movement** Original / the other games' (AirStrike 3D: the cursor the helicopter follows; the sequels: the mouse's motion moving it), the cursor mode's cursor the game's `mc_cur.tga` or, System Cursor on, the system's; **Weapon Switching** Hold to Scroll (the originals') / Press to Switch (one per press; the weapon, missiles and item switches alike, user 2026-10-26) |
| Dev viewers | **All formats, images and models included** (user, 2026-10-26): one "Files" dev panel (every loose file and archive entry, a viewer by magic then extension); images and models on libhanahanu's existing dev-panel textures (`ImageTexture`, all six backends), the models drawn with ImGui's textured triangles sorted far to near |
| Platform defaults (H7) | At the first start (user, 2026-10-26): **Windows** Direct3D 12 (then 11, then OpenGL), Fullscreen on, Aspect Ratio 16:9; **Linux** an AppImage only, Vulkan (then OpenGL), Fullscreen on, Aspect Ratio 16:9; **Android** no Fullscreen or Resolution row (always the phone's screen at its full resolution), Aspect Ratio Auto, OpenGL ES; the rest as on Windows |
| Android package (H7) | **arm64-v8a only** (user, 2026-10-26: no x86_64 build, no emulator testing); an APK per game repo, the player's copy set up from **a zip only** (SDL has no folder dialog on Android; the picked `content://` file copied into the user folder by `SDL_CopyFile`, then the usual setup) |
| Zip layout | **Any folder structure** (user, 2026-10-27): a zip whose files aren't under the game's own folders (flat, renamed or nested folders) still sets up: each file matched by its SHA-1 against the version's file list and copied to its right path in `data/` (the copy's structure as now); [data-setup.md](data-setup.md), "Zips in any layout" |
| Android before the web build | **An Android block first** (user, 2026-10-27, after the first device test: the game runs and plays with a gamepad; touch doesn't play, the FPS limit stays 60 on a 144 Hz phone): section "Android (H7)"; **its testing a separate session** with the phone on USB debugging, not part of the implementation; then (user, 2026-10-28) **the user tests it themselves**, no testing session |
| Android orientation | **Landscape and reverse landscape only** (user, 2026-10-27) |
| Android practice | **libhanahanu's docs/android guides** (user, 2026-10-27: screens, touch controls, the GPU vendors' and OpenGL ES / Vulkan practice) followed; the general parts (orientation, insets, refresh rate, input-device detection, the touch router, stick and buttons) **built in libhanahanu** (useful to Hanuka too), the games' layouts and drawing in Hanatoka. Earlier user decisions win over the guides' defaults: arm64-v8a APKs only (the guides: an AAB with x86_64), OpenGL ES first (the guides: Vulkan where available) |
| Touch controls | **The game repos' layouts and art** (user, 2026-10-27: `source/<game>_touch_ui/`, the same layout in all three: the stick bottom left; fire, missile, item and their three switches on an arc bottom right; pause top middle); **shown only in play without a story dialog**, fading in, fading out at a dialog and at mission success; **Touchscreen a Configure Controls device** on Android, no remapping: its page moves each control by dragging, with **Size and Opacity** rows (user, 2026-10-27); **their player** (user, 2026-10-28): player 1 in a one-player game, in 2 Players only the player whose device is Touchscreen |
| Android's input devices | **Only what is connected** (user, 2026-10-27): no mouse, no cursor (System Cursor kept as an option); Configure Controls lists Mouse & Keyboard only with a mouse and Keyboard only with a physical keyboard |
| Menus by touch | **Lists scroll by swiping** (the missions, Options), **sliders by dragging**, and **no highlight from touch**: a touch acts only on what is under the finger (user, 2026-10-27: a highlighted option changed when the screen was touched elsewhere) |
| SVG rendering | **resvg** (user, 2026-10-27), **nanosvg removed**: the touch controls are drawn from the game repos' SVGs (not their PNGs) at their size on screen, and their filters (the glows' blurs, the scratched metal's feTurbulence, clipping) need a full renderer; nanosvg skips them. resvg 0.48.1 (Rust: its C API crate built by Corrosion in every preset, Rust needed on Windows, Linux and for Android's target) over librsvg (the same Rust plus the GLib / Cairo / Pango stack, not workable for Android). hanatoka::svg (`rasterizeSvg`, `svgBounds`) is the one path: the splash and the touch art; the packages' notices list resvg's crates (cargo tree at configure time) |
| Portable mode | **A `user` folder next to the executable makes it portable** (user, 2026-10-28), no `-portable` flag: when the folder is there it is the user folder, and with no game data in it the first start asks for the game again, even when the per-user folder has it set up (not on Android; an AppImage's folder is read-only) |
| Web build's test hosting | (dropped with the web build, user 2026-10-28) **GitHub Pages** (user, 2026-10-26): static files only, which the web plan already needs (single-threaded, so no cross-origin isolation headers, which Pages can't send) |
| Name | **hanatoka-engine** (user, 2026-10-18) |
| License | MIT, by aidisumairu (as Hanuka) |
| The AirStrike module | **Done** (user, 2026-10-28); its checkpoint and tasks archived in docs/archive/airstrike/, feedback and enhancements worked from there |
| Next games | **A sequel very different from its predecessor is its own module** (user, 2026-10-28); the next game from the user's Pizza Panic, Diner Dash series, Lemonade Tycoon 1 & 2: analysed (CHECKPOINT.md); **Pizza Panic next** (user, 2026-10-28), its own module `modules/pizzapanic/` and repo `hanatoka-pizza-panic` |
| Commits | **Commit and push after each task, no attribution lines** (user, 2026-10-28; was: the user commits) |
| Pizza Panic | Data: `Maps/`, `Graphics/`, `TileSets/`, `Audio/`, `wordlist.txt`; full version only (`Maps/Trial` never shown); repo `aidisumairu/hanatoka-pizza-panic`, private (user, 2026-10-28) |
| Pizza Panic testing | **The user tests once everything is done** (user, 2026-11-03): the work goes on through the shortcuts left, P6 and P7 without waiting for each test |
| Pizza Panic enhancements | **Widescreen the only one, in place of the Options screen's "Enable joystick" switch; gamepads always on** (user, 2026-11-03: SDL's, plugged in or out any time, with the keys): the switch drawn with the art's own letters; **three ways as AirStrike's: 4:3, 16:9, Auto** (user, 2026-11-03; settings.json's Enhancements.AspectRatio 0 / 1 / 2, the shape shown right of the label; a window switched to 16:9 made 16:9, to 4:3 narrowed); **the menus and the Arcade Lab screen fill the width** (user, 2026-11-03: their edge columns drawn on across the sides); settings.bin's joystick flag read and written, unused |
| Pizza Panic frame rate | **A frame rate cap on the Options screen** (user, 2026-11-06: "modify the option to have that"): the full screen bar's free right end cycles 60, 120, 144, 180, 240, MAX (settings.json's Window.FrameRate, the engine's caps; VSync as settings.json has it), the rate over "FPS"; **smooth motion** (user, 2026-11-06: "continue"): the camera, the subway's scroll and every object drawn between the last two ticks by the leftover time (up to 4 ms late; jumps past 64 px not blended), settings.json's Enhancements.SmoothMotion, **off by default** (P6's rule) |
| Pizza Panic's splash | **Hanatoka's splash after the Arcade Lab screen, coming and going with the game's own tile fade** (user, 2026-11-03: "use that pizza panic transition for consistency"): the `Hanatoka` state (no map file), 4 s or a key / click, then the fade to the title; the splash drawn without its black fades, the fade's cells as quads over it; its jingle in place of a tune |
| Pizza Panic HUD and touch | **Widescreen's HUD at the screen's edges** (user, 2026-11-03): the score and tips left, the pizzas right, the arrow, messages and start panel centred; **touch controls from the user's art** (`source/pizzapanic_touch_ui/`, its preview): the stick bottom left, jump bottom right, **pause under the HUD's pizzas** (user, 2026-11-03) |

## Goals

- Run the games natively on Windows, Linux and Android (and in a browser) from the player's installed copy, without the original
  executable or the originals' Windows / DirectX 8 code at run time (the Windows build's own Direct3D 11 backend is
  ours, decisions table).
- A game-agnostic core that further games can use: each game (or family of games on one original engine) adds its
  engine module here and its own game repo.
- Behave as the originals: game logic, timing, difficulty, scoring, saves; differences are bugs unless they are an
  enhancement behind an option.
- Display in a window or borderless fullscreen, always 32-bit colour (decisions table).
- Enhancements behind options, off by default, in the game's own options menus (decisions table): widescreen without a stretched
  UI (decisions table; to check per game: a wider view can show enemies earlier than at 4:3), rendering at the
  display's resolution, higher frame rates (frame interpolation or a decoupled renderer), gamepad support and
  rebinding, modern window / fullscreen handling, save data in the user data folder.
- One engine for the three games: the shared engine once, each game's differences as data or game modules.

## Two ways to rebuild an executable

Which one is decided per game once the executables are inventoried (docs/archive/airstrike/TASKS.md H1); both start with the same reverse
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
libhanahanu/                   the base shared with Hanuka (its own repo, a submodule of both engines; its README):
  source/hanahanu/core/        logging, JSON, files, SHA-1, images, the framebuffer, state archives
  source/hanahanu/platform/    SDL3 window and presentation, input (raw keys, mouse, gamepads), audio output, user data
                               paths, file and folder dialogs; gpu/: the opengl and vulkan backends (present an image,
                               the dev UI; d3d11 and d3d12 on Windows), on which an engine adds its own
                               drawing (gpu::BackendExtension)
  source/hanahanu/dev/         the dev mode's shell with Dear ImGui: overlay, log, performance, time control

hanatoka-engine/               this repo
  source/hanatoka/             Hanatoka's own core on libhanahanu (Hanahanu.h reads its names as Hanatoka's own)
    gpu/         the 3D renderer the games draw with (Renderer.h: Direct3D 8's fixed-function pipeline as an
                 interface), each backend's extension: on opengl and vulkan (docs/game/rendering.md)
    app/         application framework (Hanatoka's own: variable frame time, no engine menus): first start (the game
                 data setup, GameFolder.h), settings, command line, the main loop
    zip/         zip files read and written on zlib (fetched and built by cmake/HanatokaZlib.cmake)
    audio/       WAV sounds and their mixer, tracker modules (MO3) through libopenmpt (fetched and built by
                 cmake/HanatokaOpenMpt.cmake, its bundled minimp3 and stb_vorbis for MO3's compressed samples)
  modules/airstrike/           the AirStrike engine (DivoGames), shared by the three games
    formats/     `.apk` archives, MDL models, TGA, levels, object definitions; docs/formats/
    script/      the scripting language (SL): the compiled scripts, the interpreter, the built-in functions
    game/        AirStrikeGame (what the game repos run); then the objects, collision, weapons, enemies, levels, HUD,
                 menus, saves
  tools/         our own offline tools (format inspectors, a checker against the original)
  docs/

hanatoka-airstrike3d/, hanatoka-airstrike3d-ii/, hanatoka-airstrike3d-gulf-thunder/   one repo per game
  the game's supported versions (data-file SHA-1s), its differences and quirks, its enhancements, its app (name,
  icon, packaging for Windows, Linux, Android and the web), its docs; uses hanatoka-engine as a git submodule
```

The `games/` folder of this repo is ignored by git and holds local copies of the games for the reverse engineering;
it is not part of the layout.

**Sharing with Hanuka** (decided 2026-10-20, decisions table): libhanahanu (`E:\Code\libhanahanu`) holds what both
engines use; Hanatoka finds it as its `libhanahanu` submodule, else the sibling checkout `../libhanahanu`
(`HANAHANU_DIR`). Something moves there only when both engines can use it.

## First start (bring your own game)

1. The player picks the game's installation folder **or a zip of it** (a message box asks which, then the folder or
   file dialog; or drag and drop; `-setup=<path>` on the command line). Details: [data-setup.md](data-setup.md).
2. The engine finds the game in it (at any depth) and identifies the version by the SHA-1 of key data files (the `.apk`
   archives) against the game's list of supported versions (kept in the game's repo: the only game-derived values the
   repos carry, as Hanuka's ROM checksums). The executable must be there and be the known one, or the setup refuses.
3. The game's data folder is copied into the user data folder as `data/` (with `dataexe.bin`, the executable's text,
   and `manifest.json`); every later start checks the manifest and plays from there, never from the game's folder.
   Save data, settings and logs go to the user data folder too (as Hanuka: `%APPDATA%\Hanatoka\<game>`; portable
   mode when a `user` folder is next to the executable, user 2026-10-28).
4. Copy-protected or CD-based installs: what the game reads from the disc (CD audio, data files left on the disc)
   comes from a folder the player provides (a copy of the disc's files, CD audio as files); to decide per game. The
   AirStrike games need none of this: everything is in the install folder, and their CD check is off.

## Packages (H7)

Each game repo packages its own game: `hanatoka_package_game(<target>)` (cmake/HanatokaAddGame.cmake) after
`hanatoka_add_game()`, then `cpack --config build/msvc/CPackConfig.cmake -C Release` makes
`build/msvc/package/<game>-<version>-windows-x64.zip`: the executable (the static runtime, SDL3 built in), the Agility
SDK's `D3D12\D3D12Core.dll`, the game repo's LICENSE as `LICENSE.txt` and `THIRD_PARTY_NOTICES.txt`. Nothing of the
game: the first start sets up the player's copy. The notices file is written at configure time from every library's
own license (libhanahanu's `hanahanu_add_notice()` beside each library it fetches or carries, Hanatoka's beside its
own: SDL3, the Vulkan headers' copyright comment, the Agility SDK, D3D12MA, VMA, Dear ImGui, libopenmpt, minimp3,
stb_vorbis's closing comment, zlib, NanoSVG, and libhanahanu's and Hanatoka's own MIT). Only the `game` install
component goes in, so the fetched libraries' own install rules stay out.

**Linux: an AppImage** (2026-10-26): the same function with CPack's AppImage generator (CMake 4.2+; `appimagetool`
and `patchelf` on the PATH), `cpack --config build/linux/CPackConfig.cmake -C Release` →
`build/linux/package/<game>-<version>-linux-x64.AppImage`: `bin/<game>`, `share/applications/<game>.desktop`, the
icon in `share/icons/hicolor/256x256/apps/` (the game repo's `assets/icon.png`, else Hanatoka's), LICENSE.txt and
THIRD_PARTY_NOTICES.txt. SDL3 is built in and opens X11 / Wayland, the GL and Vulkan loaders and the audio servers at
run time, and the C++ runtime is linked statically (`-static-libstdc++ -static-libgcc`), so the executable needs only
glibc; its floor is the build machine's (Ubuntu 26.04: glibc 2.43). Shortcut: an older distribution's build (a
container) lowers it when players need that. The user folder is SDL's pref path (`~/.local/share/Hanatoka/<game>`), as
the AppImage is read-only.

**Android: an APK** (2026-10-26; arm64-v8a only, user): the `android` preset (the NDK at `ANDROID_NDK_HOME`, Ninja on
the PATH, API 26 and up) builds the game as `libmain.so` with SDL built in; `hanatoka_package_game()` there writes a
Gradle project into `build/android/android-package` (Hanatoka's `android/`: `build.gradle.in`, `AndroidManifest.xml`,
`HanatokaActivity`, an `SDLActivity` loading only `main`; SDL's Java from the fetched SDL source, its Gradle wrapper and
AGP 8.7.3; compileSdk / targetSdk 35; landscape; OpenGL ES 3.0 required) and `cmake --build --preset android-release
--target apk` makes `build/android/package/<game>-<version>-android-arm64-v8a.apk`: the library, the icon, LICENSE.txt
and THIRD_PARTY_NOTICES.txt as assets. Signed with the keystore in `HANATOKA_KEYSTORE` (`HANATOKA_KEYSTORE_PASSWORD`,
`HANATOKA_KEY_ALIAS`, `HANATOKA_KEY_PASSWORD`), else the debug key (for testing only). The app id is
`org.hanatoka.<game without dashes>`. The first start asks for a zip of the game (no folder dialog on Android), copied
in from the picked `content://` file, then set up as on the desktop. Then the Android block (next section; done 2026-10-28).

## Android (H7, plan, user 2026-10-27)

Before the web build. The first device test (user, 2026-10-27): the APK starts, the zip setup works, the game plays
with a gamepad (listed as a device in Options); **touch doesn't play** (no touch controls yet) and **an FPS limit above
60 stays at 60** on a 144 Hz phone. References: libhanahanu's `docs/android/` (SCREENGUIDE.md, TOUCHCONTROLSGUIDE.md,
OPENGLESGUIDES*.md, ADRENOGPUGUIDE.md, MALIGPUGUIDE.md, VULKANGUIDESSAMSUNG.md). Implemented without a device; the
user's test session follows with the phone on USB debugging.

**libhanahanu (general, Hanuka can use it)**: items 1–5 built 2026-10-27 (README.md "Android: where it stands"; the
touch router on every SDL touchscreen, Windows and Linux too, user: tested on the Steam Deck's screen), item 6 next.

1. **Orientation**: landscape and reverse landscape (`SDL_HINT_ORIENTATIONS` `LandscapeLeft LandscapeRight` before the
   window, beside the manifest's `sensorLandscape`: SDL's activity sets its own orientation from the hint).
2. **Screen**: the safe area (`SDL_GetWindowSafeArea`: cutouts, gesture bars) for the touch layout, re-read on every
   resize; immersive fullscreen and `LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES` checked in the activity; the
   manifest's `configChanges` already keep the activity (and the GL context) through rotations and keyboards.
3. **Refresh rate**: asking the display for the rate the FPS limit wants (the panel's modes from SDL; on Android the
   surface's frame rate / preferred display mode, else the vsynced swap holds 60). The cause confirmed on the device.
4. **Input devices present**: mouse, physical keyboard (not the on-screen one), touchscreen, gamepads, kept current
   on hot-plug (SDL's added / removed events), for the engines' device lists and cursor.
5. **Touch input**: SDL's touch-to-mouse events off (`SDL_HINT_TOUCH_MOUSE_EVENTS`), fingers read by id; a touch router
   (a finger owns the control it landed on until it lifts; everything released on cancel, pause and focus loss), a
   fixed virtual stick (clamped to its radius, a dead zone with the output rescaled, reset on release, tracking past
   the rim), buttons (hit area larger than the art, held while the thumb drifts off), a layout unit from the short edge
   (never under 48 dp) inside the safe area; the result an action state the engine maps. Drawing stays in the engines.
6. **GPU guides against the OpenGL ES path**: the gaps listed in README.md's "where they stand" and closed where small
   (e.g. `glInvalidateFramebuffer`, the program binary cache, `KHR_debug` in Debug builds).

**Hanatoka (the AirStrike module, the game repos)**

1. **The zip setup in any layout** (all platforms): [data-setup.md](data-setup.md). **Built 2026-10-27.**
2. **Touch controls in play** (**built 2026-10-27**): each game repo's `source/<game>_touch_ui/svg/` art (normal and
   pressed; the SVGs, rendered by resvg at their size on screen) embedded in its executable (cmake/HanatokaEmbed.cmake:
   `hanatoka_embed_touch_art`), drawn on the 2D layer at the preview's places (`preview_ingame.png`): stick →
   movement as the gamepad's left stick (AirStrike 3D: 8 directions unless Analog Movement), fire held, missile, item,
   the three switches, pause → the pause menu. Shown only in play with no story dialog; a fade in at the start of play
   and after a dialog, a fade out at a dialog and at mission success; not shown in 2 Players for the player on another
   device.
3. **Touchscreen in Configure Controls** (**built 2026-10-28**; on any touchscreen with the art): a device beside the gamepads; its page has no binding rows but an
   edit view of the controls over the game (drag each one; Reset), **Size** and **Opacity**; settings.json keeps them.
4. **Devices by what is connected** (**built 2026-10-28**; any platform, the desktops always reporting a mouse and keyboard): Mouse & Keyboard only with a mouse, Keyboard only with a physical
   keyboard, the cursor hidden without a mouse (System Cursor kept); a device unplugged falls back to Touchscreen.
5. **Menus by touch** (**built 2026-10-28**): swipe scrolls the mission list and Options' General, a slider follows the finger, a tap
   activates what it lands on only; touch never sets or uses the keys' / pad's highlight.
6. **The FPS limit above 60** on Android (libhanahanu item 3).

## Web build (dropped, user 2026-10-28; the plan kept as a record)

Possible with what is already chosen; client side only, no server beyond static files (user, 2026-10-20).

- **Toolchain**: Emscripten. SDL3 (window, input, gamepads through the Gamepad API, audio through Web Audio), Dear
  ImGui, libopenmpt, zlib and stb_image all build for it; the dev mode comes along.
- **Graphics**: WebGL2 through the OpenGL backend's existing OpenGL ES 3.0 path (`#version 300 es`), so the H4
  renderer must stay inside ES 3.0 (it already must, for Android). No Vulkan or Direct3D 11 on the web; no WebGPU
  backend.
- **Main loop**: browsers don't allow a blocking loop. `Application::run`'s `while (!mQuit)` becomes one frame per
  call (SDL3's main callbacks, `SDL_AppIterate`, on every platform rather than a web-only branch). Single-threaded,
  so no `SharedArrayBuffer` / cross-origin isolation headers are needed.
- **The game folder**: picked in the browser (`<input webkitdirectory>`, or the zip as one file: the data setup's
  reader) **on every visit** (user, 2026-10-20: no copy kept in the browser's storage) and mounted into Emscripten's
  file system; `FileSystem` and `Apk` read it as on the desktop, and the SHA-1 identification is unchanged. (To
  square with the 2026-10-25 setup when the web build starts: the setup's copy then lives in memory for the visit.) The files are read on the player's machine and never
  uploaded; the page ships only our code (the asset rules hold).
- **Settings, saves, logs**: the browser's persistent storage (IDBFS or OPFS) instead of `%APPDATA%`.
- **Display**: the canvas fills the page; borderless fullscreen is the Fullscreen API, mouse capture is pointer lock,
  sound starts after the first click (browser rules).
- **Not on the web**: the native folder dialog (`SDL_ShowOpenFolderDialog`), drag and drop of a folder onto the
  window (to check per browser), command-line options (from the page's URL instead, if needed).
- **Hosting**: static files (`.html`, `.js`, `.wasm`), on **GitHub Pages** for testing (user, 2026-10-26). Pages fits:
  HTTPS (the folder picker and the Fullscreen API want a secure context), `.wasm` served as `application/wasm`, no
  custom headers needed (single-threaded). Its limits: 100 MB a file, ~1 GB a site, ~100 GB a month of traffic (soft).

## Checking against the original

The reference is the original game running in **Windows Sandbox** on Windows 11, where all three run (user,
2026-10-18; the games are never run on the host itself), or an XP virtual machine if needed: recordings of input and of the
game's state (score, positions, RNG) from the original, compared with Hanatoka's run, as Hanuka checks against its
oracle. How the original's state is captured (a debugger script, a memory reader) is decided with the first game.

## Open questions

- **Where the web build is hosted**: GitHub Pages for testing (user, 2026-10-26); each game repo's own Pages or one
  page for the three games still open.
