# Hanatoka Engine — tasks

Milestones in order. Decisions and architecture: [docs/design.md](docs/design.md); method:
[docs/reverse-engineering.md](docs/reverse-engineering.md).

**The AirStrike module (H0 to H7): done**, archived in [docs/archive/airstrike/TASKS.md](docs/archive/airstrike/TASKS.md)
(user, 2026-10-28). Feedback and enhancements are added there.

## N0 — The next game
- [x] First look at the user's candidates (2026-10-28; CHECKPOINT.md "The candidates"): Pizza Panic, the Diner Dash
      series, Lemonade Tycoon 1 and 2
- [x] **Decision** (user, 2026-10-28): **Pizza Panic** (Arcade Lab, v1.02), one game, one module

## P0 — Repo and plans
- [x] The game repo `hanatoka-pizza-panic` (2026-10-28, private: `aidisumairu/hanatoka-pizza-panic`; as the AirStrike repos:
      the `hanatoka` submodule, `hanatoka_add_game`, `hanatoka_package_game`, README, LICENSE by aidisumairu, `.gitignore`
      keeping game files out; 1.02 by its 232 data files' SHA-1, `files-1.02.inc`). Checked: Debug build clean, 165 tests
      pass, the first start sets up from the game folder (232 files, no executable) and a later start plays from the copy
- [x] The module `modules/pizzapanic/` in hanatoka-engine (2026-10-28): `PizzaPanicGame` (the data set up, a stand-in
      picture), the tool `hanatoka-pizzapanic files`; the setup copies a version's listed files when the game has no
      `data/` folder (a test), beside `modules/airstrike/`
- [x] Open questions answered (user, 2026-10-28; design.md): the data is `Maps/`, `Graphics/`, `TileSets/`, `Audio/`,
      `wordlist.txt`; full version only (`Maps/Trial` never shown); the repo private

## P1 — Inventory
- [x] Executable facts: `docs/games/pizza-panic.md` (2026-10-28: MSVC 6, C, not packed; DirectDraw, FMOD 3, GDI text;
      **640×480 at 16 bits**; the user folder `%PROGRAMDATA%\Arcade Lab\Pizza Panic\`, `settings.bin`, `log.txt`)
- [x] Ghidra project `E:\RE\hanatoka\pizza-panic` (2026-10-28); first names in `docs/re/pizza-panic.md` (`WinMain`
      and the frame loop, the start-up, the clock, the object type registry)
- [x] More names (2026-10-28, 72 in all): the time step (4 ms ticks), the map switch and `Map_Load`, the views, the
      DirectDraw set-up and present, input, FMOD's calls and the music's tunes
- [x] The `.gfx` and map loaders' insides (with P2, 2026-10-28; 116 names in all: the file readers and writers, the
      image loaders, the map's layers and objects, the word list, the settings; applied to the Ghidra project)

## P2 — Formats (each in `docs/formats/`, read by the module, a test on synthetic data)
- [x] `.gfx` images and tile sets (2026-10-28, `docs/formats/gfx.md`, `GfxImage`: chunks, 8-bit palettes (one per frame
      in two sheets) or RGB565, the frame table, magenta keyed; all 51 files load; `hanatoka-pizzapanic gfx`)
- [x] Maps (2026-10-28, `docs/formats/maps.md`, `MapFile`: the layers on their tile sets, 16-bit tiles, the objects by
      type with paths and optional values, the start; all 72 maps, menus included, read to the last byte; `hanatoka-pizzapanic
      maps` / `map`)
- [x] `wordlist.txt` (2026-10-28, `docs/formats/wordlist.md`, `parseWordList`: the second of each quoted pair, by
      number; 165 texts in 1.02; `hanatoka-pizzapanic words`)
- [x] Sound (2026-10-28, `docs/formats/sound.md`): the 106 `.ogg` effects (hanatoka::audio's `decodeOggVorbis`, all
      mono), `PP-RetroBlast.oxm` (XM with Ogg samples: libopenmpt, `ModulePlayer::setOrder` for the 15 tunes' start
      orders); `hanatoka-pizzapanic sounds`
- [x] Saves and settings (2026-10-28, `docs/formats/settings-bin.md`, `SettingsFile`: `settings.bin` in the user folder,
      the volumes, the display mode, six profiles with 255 level slots; read and written as the game does, the
      defaults; `hanatoka-pizzapanic settings`; the values' meanings with the profiles screen, P5)
- [x] The tool: list / dump every format (2026-10-28: `hanatoka-pizzapanic gfx`, `maps`, `map`, `words`, `sounds`,
      `settings`); the dev mode's Files panel for them (`-devopen=Files`: images, maps drawn from their tile sets, effects
      and the music's tunes played, the word list)

## P3 — Engine skeleton for the game
- [x] The game's executable on the engine core (window, the GPU backends' 2D path, audio, input, settings.json, the
      first-start data setup), the original's resolution scaled to the window (2026-10-29: hanatoka::app's, 640 × 480)
- [x] The main loop with the original's time step (2026-10-29: `TimeStep`, 4 ms ticks as `Sys_TimeStep`, a test; the
      map switch from `Loading` or `-map=<name>`; the map's layers drawn at their saved scroll (`drawLayer`, shared with
      the Files panel, a test); the volumes from settings.bin or its defaults)

## P4 — First playable level
- [x] The views (2026-10-29): one full-screen view, `Game_ViewDraw` runs the ticks (`Obj_UpdateAll`, `Game_Tick`,
      `Camera_Set`) and draws the layers, objects and HUD; `Fade_Update` sets the pending map; 34 names (150 in all)
- [ ] Level01 drawn: the layers by the camera, wrapping, tiles by their frame flags (2026-10-29, `clampScroll`,
      `drawLayer`, a test; the camera on the skater as placed until the player runs); the objects' sprites (2026-10-29:
      the 175 types, the draw list, the decors' cells, `Obj_DrawFrame` with mirroring, two tests, the tool's `render`);
      the objects run (2026-10-29: `ObjectWorld` as `Obj_Create` / `Obj_UpdateAll` / `Obj_DrawAll`, the ambient types
      of Level01: hamster, fish, parrot, eyes, chili, fire post with its path and water drops; three tests); the
      player-dependent types (Exit, DropOffPoint) with the player; the chili taken (2026-11-02: `findOverlap`,
      `_EnemySmoke`, `_WaterSplash`, a test)
- [ ] The player (2026-11-01: `Skater_Func`'s movement: lean, push, coast, jump, duck, frames; the tile and platform
      sweeps by the tiles' sides; the camera following; the keys as buttons; a test; 2026-11-01 the coins: Main's working copy, `Skater_TakeCoins`, `_Particles`, `_ScorePopup` in the System font, a test), customers and pizzas (2026-11-02: `DropOffPoint`, `_DeliveredPizza`, `_Reciept`, `_BonusCoins`, `_FlyingCoin`, the tips, the delivery hold, the camera's look; two tests), being
      hurt (2026-11-02: the list-4 check, `Skater_Hurt`, `_LostCoin`, landing on enemies; a test), the subway and races
      (2026-11-02: the fall and return; the running start, a hit, the end panel with `_StarParticles`; a test), the enemies of the first levels (2026-11-02: Cat, Bird, Fish; a test; Level02's lifts, boat, ducks; a test), the original's rules as read
- [ ] The HUD, the level's end (score, coins, retry) (2026-11-02: `Level_DrawHud`: the overlays, score, tips, pizzas left, the arrow; the exit opening and reached; the level texts, the text over the skater, the hit flash; leaving: `Game_LeaveMap`, the fade, the music; the race's end panel. the results kept in the profile (2026-11-02); the start panel, the pause and its retry (2026-11-03))
- [ ] Sound effects and music (2026-11-02: every level object's effects, the loops by distance, `GameSounds` on the mixer; the menus', end panel's with their parts; the music by state; 2026-11-03 the train's)

## P5 — The whole game
- [ ] Every level (01-47) and race (51-69), every enemy and item (2026-11-02: every object type the levels and races
      place, from the game's functions; the world map's, the shop's and the end panel's objects with their screens)
- [ ] The menus: title, map, shop, options, profiles, help, loading, end (from their maps, as the original) (2026-11-02:
      the world map: SkaterMini's walk by the keys, the markers shown, chosen, their stars and names, the star total, a
      test; its obstacles, gates, presents, cats' cages and cats, star puffs, the mouse (clicks, names), a test; the loading,
      title, profiles (name typing, clearing), options, help and end screens, a test; the shop, a test; 2026-11-03: the
      level's start panel and the pause (a level's and the world map's), a test; the end screen shown once, a test; the subway's train and the water's animation, a test)
- [ ] Saves, profiles, high scores (2026-11-02: the profile in use kept and written at exit, a level's and race's results in it as the game, a test; the profiles screen; the shop's results; 2026-11-03 the input: the joystick switch, the mouse in a level, the cheats, the game's random numbers, the lists' order, full screen and its cursor; 2026-11-06 the last shortcuts: the fade-over flag, the cats' dead ends, every key for the cheats, the shop's state in the world)
- [ ] Compared against the original running (the user's copy) level by level

## P6 — Enhancements (each an option, off by default unless the user says otherwise)
- [ ] Widescreen / any window size, controllers, the dev mode's panels for the game (2026-11-03: the Play panel; widescreen, the game's view
      unchanged and the drawing wider, on the Options screen in place of the joystick switch (user); gamepads always on;
      4:3 / 16:9 / Auto, the menus filling the width, Hanatoka's splash with the game's fade; 2026-11-06 the frame rate cap on the Options screen, smooth motion between the ticks)

## P7 — Platforms and releases
- [x] Windows zip, Linux AppImage, Android APK (as AirStrike's: `hanatoka_package_game`), touch controls (2026-11-03: all three built)
- [ ] Tested by the user
