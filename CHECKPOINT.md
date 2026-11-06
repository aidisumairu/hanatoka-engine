# Checkpoint — 2026-11-03 (Pizza Panic: P0 to P3 done; P4 nearly done; P5: the profile, the world map, the menus, the shop, the start panel, the pause, the end screen, the subway; the user tests at the end; next the shortcuts left, P6, P7)

Start here each session. Then [docs/design.md](docs/design.md), [TASKS.md](TASKS.md) and
[docs/reverse-engineering.md](docs/reverse-engineering.md).

**The AirStrike module is done** (user, 2026-10-28: "all done and good"; waiting for feedback and enhancements). Its
checkpoint and tasks are archived in [docs/archive/airstrike/](docs/archive/airstrike/CHECKPOINT.md): the engine-wide
decisions made during it (backends, platforms, packages, the data setup, the dev mode, portable mode) still stand and
are in docs/design.md's decisions table. Feedback on the AirStrike games is worked from that archive.

## Standing rules (from the user)

- **Never commit or distribute a game's files** (executables, DLLs, data, assets) or anything generated from them
  (decompiled code, extracted assets, dumps, Ghidra projects). The player's installed copy is the only source.
- **Assets come from the player's own copy, set up once** (user, 2026-10-25, replacing "from the game folder, in place"
  of 2026-10-18): the first start copies the game's data folder (from its installed folder or a zip of it) into
  Hanatoka's user folder (`data/`, `dataexe.bin`, `manifest.json`); the game plays from that copy.
- **Our own code**, written from the reverse engineering; decompiler output is a reading aid only. MIT.
- **Commit and push after each task** (user, 2026-10-28, replacing "don't commit unless asked"), in every changed
  repo; no attribution lines (no Co-Authored-By).
- **Credit the user as "aidisumairu"** in licenses, credits and docs.
- **Record user decisions** here and in docs/design.md's decisions table.
- **The user tests themselves**: say what to test.
- **Build the games in their own repos** (user, 2026-10-23): `E:\Code\hanatoka-<game>\build\msvc` (configured
  against this checkout and `E:\Code\libhanahanu`), never a scratchpad build, so the user can run what was checked.
- Before reporting back once there is code: Debug build without warnings and the tests passing.
- **A sequel very different from its predecessor is its own module** (user, 2026-10-28).
- **Pizza Panic's one enhancement: widescreen, on the Options screen in place of "Enable joystick"; gamepads always on**
  (user, 2026-11-03).
- **Pizza Panic: data = `Maps/`, `Graphics/`, `TileSets/`, `Audio/`, `wordlist.txt`** (not the executable, `fmod.dll`
  or the ReadMe); **full version only** (no trial screen or logic, `Maps/Trial` never shown); **its repo private**
  (`aidisumairu/hanatoka-pizza-panic`) (user, 2026-10-28).

## The candidates

**The next game: analysed** (2026-10-28), **Pizza Panic chosen** (user, same day). The user's copies in `games/` (ignored by git): Lemonade Tycoon
1 & 2, Pizza Panic, the Diner Dash series (Parking Dash added to check the engine). First look only (PE headers,
strings, data files' magic; no Ghidra yet):

| Game(s) | Engine | Executable | Data | Verdict |
|---|---|---|---|---|
| **Pizza Panic** (Arcade Lab, 2007) | Arcade Lab's own, 2D: DirectDraw, FMOD 3 (Ogg) | 311 KB, **not packed**, 2007-01-30 | loose: `Maps/` (72, `MRDTLVEL` levels; the menus are maps too), `Graphics/` + `TileSets/` (`.gfx`, `1XFGCSED`), `Audio/` (106 `.ogg`, one `.oxm`) | **One game, one module, the smallest: recommended** |
| Diner Dash 1, 2, Flo on the Go, SpongeBob DD 2, Parking Dash (PlayFirst, 2004-2008) | PlayFirst's **Playground SDK** (DirectDraw 7 / Direct3D 7, Lua 5.0.2, libpng, libjpeg, Ogg) | installed copies **Armadillo-wrapped** (`.text1/.adata/.data1/.pdata`); the rips of 2 and Flo, SpongeBob DD 2, Parking Dash (SDK 4.0) are not | `assets.pfp` (`PFPK`, DD1, Parking Dash) or loose (2, Flo, SBDD2: `.lua` scripts, `config/*.bin`, layouts) | One SDK across 2004-2008 (versions differ), each game's play in its own C++: a big module, several games |
| SpongeBob Diner Dash (2004) | **Macromedia Director** (`Dirapi.dll`, `.dcr`, Xtras) | — | Director movies | Not this engine family; out |
| Lemonade Tycoon (Hexacto, 2002-2003) | own | **every copy wrapped**: Armadillo (v1.1.5, v1.1.9, `ArmAccess.dll`), Reflexive Arcade (v1.1.4: a stub, the code encrypted in `RAW_00x.dat`), the pre-install's packer | `Lemonade.RB` (3.5 MB) | Needs unwrapping the copy protection first |
| Lemonade Tycoon 2: New York City (2004) | own, different from 1 (`.rb` 27 MB, another header) | Armadillo-wrapped | `Lemonade2.rb` | Its own module; same blocker |

## Next steps

**The next game: Pizza Panic** (user, 2026-10-28; Arcade Lab, v1.02, `games/Pizza Panic/`). Plan: TASKS.md P0 to P7.

**P0 done (2026-10-28, the user to test)**: the private repo `E:\Code\hanatoka-pizza-panic`
(`aidisumairu/hanatoka-pizza-panic`, built in its `build\msvc` against this checkout and libhanahanu), the module
`modules/pizzapanic/` (`PizzaPanicGame`: the data set up, a stand-in tomato-red picture at 800×600, a guess until P1),
the tool `hanatoka-pizzapanic files`; the setup now also copies a version's listed files (a game without `data/`).
To test: `pizzapanic.exe` asks for the game folder or a zip, sets up 232 files, shows the red picture; next start goes
straight to it.

**P1 (2026-10-28)**: the inventory [docs/games/pizza-panic.md](docs/games/pizza-panic.md) (MSVC 6, C, not packed;
DirectDraw, FMOD 3, GDI text; **640×480 at 16 bits**, so the game repo's picture is now 640×480; the user folder
`%PROGRAMDATA%\Arcade Lab\Pizza Panic\` with `settings.bin` and `log.txt`), the Ghidra project
`E:\RE\hanatoka\pizza-panic`, the first 22 names in [docs/re/pizza-panic.md](docs/re/pizza-panic.md) (`WinMain`
and its loop: at least 4 ms per frame, the clock, the start-up, the object type registry).

**P1, more names (2026-10-28)**: 72 names now (+50): the time step (**4 ms ticks**, at most 32 per frame), the map
switch (`Map_ApplyPending`, `Map_Load`: a map change is the state switch), the views (`View_DrawAll`: 32 clipped
rectangles with draw functions), DirectDraw (full screen flip / windowed blit, restore), input, FMOD (`Snd_*`, the 15
tunes as start orders of the one `.oxm`). Applied to the Ghidra project. Open: who sets the pending map (0x915204),
where the game's update runs (from a view's function?), `Sys_TimeStep`'s float path.

**P2 done (2026-10-28)**: every format read by the module `hanatoka::pizzapanic` (target `hanatoka_pizzapanic_core`),
documented in `docs/formats/`, checked on all of 1.02's files with the tool, a test each on synthetic data (174 tests):

- `.gfx` ([gfx.md](docs/formats/gfx.md), `GfxImage`): chunks `INFO` `IMGE` `CMAP` `CTBL`; 8-bit palette (one per frame in
  `MapSprites`, `Sprites`) or RGB565; frames (rectangle, offset in a full box, flags, a value); magenta keyed. 51 files.
- Maps ([maps.md](docs/formats/maps.md), `MapFile`): layers on tile sets (32 × 32 tiles, 16-bit), objects by type name
  (143 types) with paths and optional values, the start. 72 maps read to the last byte.
- `wordlist.txt` ([wordlist.md](docs/formats/wordlist.md)): the second of each quoted pair, by number (165 texts).
- Sound ([sound.md](docs/formats/sound.md)): 106 mono Ogg effects (hanatoka::audio's new `decodeOggVorbis`), the
  `.oxm` music through libopenmpt, its 15 tunes as start orders (`ModulePlayer::setOrder`).
- `settings.bin` ([settings-bin.md](docs/formats/settings-bin.md), `SettingsFile`): volumes, display mode, six profiles
  with 255 level slots each; read, written and defaulted as the game does (no original file to check yet).
- The tool `hanatoka-pizzapanic`: `gfx [out]` (PNGs), `maps`, `map <name>`, `words`, `sounds`, `settings <file>`.
- The dev mode's Files panel (`pizzapanic.exe -dev -devopen=Files`): images, maps drawn from their tile sets, effects
  and tunes played (the game now mixes audio), the word list.
- `ByteReader` moved to the engine core (`hanatoka/ByteReader.h`), shared by both modules.

**To test (the user)**: `pizzapanic.exe -dev -devopen=Files`: pick a `.gfx` (Title, Dog, Tiles), a map (Level01, Map),
an effect and the music (tune slider, Play), `wordlist.txt`. A `settings.bin` from the original (in
`%PROGRAMDATA%\Arcade Lab\Pizza Panic\` after playing it) would let `hanatoka-pizzapanic settings` check the reader on a
real file.

Open (P4/P5): the maps' header value (the tune?), the objects'
values, the tile sets' frame value (collision?), the settings' profile and level values, tune 0 (silent).

**P3 done (2026-10-29)**: the game's frame as `Game_Frame`: `TimeStep` (4 ms ticks, at most 32, the rest carried, a
stall or a clock going back repeats the last step; a test), the map switch (`applyPendingMap`: starts at `Loading`, or
`-map=<name>`; a map that doesn't load leaves the last one), the map's layers drawn at their saved scroll (`drawLayer`
in `game/MapView.h`, shared with the Files panel; a test), the effects' and music's volumes from settings.bin in the user
folder or the defaults (× 12 / 255, × 7 / 256 as FMOD's). The layers' four floats are their saved scroll (x, y) and
scroll factors (x, y): each layer's saved scroll is Main's times its factors (Level01 BG1: 29 × 1, 192 × 0.25). `Loading` has no layers, so the default start is black.

**To test (the user)**: `pizzapanic.exe -map=Level01` (the street, its parallax backgrounds as saved), `-map=Map` (the
world map), no option (black: `Loading`), `-dev -devopen=Files` still draws maps; log.txt says "Map … layers".

**P4, the views (2026-10-29)**: the game has one full-screen view (`g_gameView`) whose function `Game_ViewDraw`
(0x425c80) is the game: the input, then per tick `Obj_UpdateAll`, `Game_Tick` (by `g_gameState`: 0 a level, 1 the
world map, 2-9 the menus; the level's camera follows `g_player` at x − 160, y − 240) and `Camera_Set`; then the
drawing: each layer scrolled to the camera × its factors (kept inside, unless it wraps: the layer's two dwords are
wrap x / y), tiles by their frame's CTBL flags (2 opaque, 1 keyed, 0 none), the objects after the last layer,
`Game_DrawHud`. The pending map is set by `Fade_Update` when a fade out ends (`Game_LeaveMap` starts it, keeping a
level's result); the fade in picks the tune. 34 names in docs/re (150 in all, applied to the Ghidra project).

In the game: `clampScroll`, `drawLayer` (scroll, wrap, frame flags), `findMainLayer` (MapView.h, a test); the camera
centred on the map's `Skater` as placed (a shortcut until the player runs).

**To test (the user)**: `pizzapanic.exe -map=Level01`: the street round the skater's start, the backgrounds scrolled by
their factors (not the saved scroll any more); `-map=Map`; `-dev -devopen=Files` maps (empty tiles of flags 0 now
left out).

**P4, the objects drawn (2026-10-29)**: the game's 175 types (`Game_RegisterTypes`: sheet, first frame, origin as
fractions of the frame's box, draw order, kind; repeated names numbered, MapObject1 …) in `game/ObjectTypes.cpp`, every
type in the data registered; the map's objects made as `Map_Begin` does (second link −1; the draw list by order, the
last made first among equals), a level's decors from screen-sized cells round the camera at `_DrawDecors`' place;
each frame drawn as `Obj_DrawFrame` (origin rounded in the full box, the trimmed rectangle at its offset, mirrored from
the sheet's mirrored copy by the map object's value) in `MapView.h` (two tests, 179 in all). The objects show their
type's first frame (no update yet: what each type's function does on creation, e.g. hiding itself, is not read). A
level is told by its name (`Level*`, `Race*`) until `Fade_Update`'s states are read. 10 names (160 in all, applied).
The tool's `render <folder> <map> <out.png> [x y]` draws a map as the game does (checked: Level01, Map).

**To test (the user)**: `pizzapanic.exe -map=Level01`: the skater, the shop fronts' decors, the pickups on the roofs;
`-map=Map`: the world map's buildings and markers; compare with the original's first screen of each.

**P4, the objects run (2026-10-29)**: `game/Objects.h` (`ObjectWorld`): the objects in one list in drawing order
(`Obj_Insert`), made from the map (`_DrawDecors` first in a level, which now draws the decors), each tick run in that
order (`Obj_UpdateAll`: what a tick makes before the current one waits a tick; the dead removed), drawn
(`Obj_DrawAll`: the frame when visible, then the type's own drawing); the game runs its 4 ms ticks. The types'
functions in `game/ObjectBehaviours.cpp`: Level01's ambient ones as read (docs/re "Objects"): `AnimDecor_Hamster`
(the wheel cage), `_Fish`, `_Parrot`, `LookingEyes` (the bin's eyes follow the player), `Chili` (bobbing, its ring of
stars; taking it waits for the player), `FirePost` (the hydrant on the ground below, its jet's top along the map
object's path as a Catmull-Rom spline (`buildPath`, `catmullRom`), the jet clipped above it, `_WaterDrop`s near the
player). The tile sets' frame value is the solid flag (`Map_TileSolid`). Read but not yet written: `Exit` (it opens
once every drop-off is done), `DropOffPoint` (the customers). Shortcuts (marked in the code): `g_player` is the map's
Skater as placed, our own random numbers, the collision lists not kept. `drawSprite` has a bottom clip; the tool's
`render` runs the objects for a second. 20 functions and 3 globals named (183 in all, applied). Three tests (182).

**To test (the user)**: `pizzapanic.exe -map=Level01`: the hamster running in its wheel, the three fish in the bowl
(same screen); further right (no scrolling yet, so `hanatoka-pizzapanic render <data folder> Level01 out.png 1300 300`
and `2650 0`, `4200 300`): the fire hydrant's jet rising and falling, the chili's turning ring, the eyes in the bin
looking left. Compare with the original.

**P4, the skater (2026-11-01)**: `Skater_Func` (0x403e80) read whole and its movement written (`Skater` in
`ObjectBehaviours.cpp`): the lean from the cursor keys (±25 a tick, ±256; past 128, or 64 from a stop, it pushes off
towards lean / 256 a tick, else coasts 0.008 a tick), friction 0.988, gravity 0.02 to 2, the jump (up / shift / control /
space: −1.2, held 80 ticks higher), ducking (down), its frames; the four sweeps against Main's tiles by their sides
(the tile sets' CTBL value is bits: 1 walls, 2 floor, 4 ceiling; `Obj_HitLeft` … `Obj_HitFloor`) and the platforms
(list 16: every object is made with sides 4, landed on from above, so the skater rides the fire posts' jets); walls and
the view's edges bounce it back. `Game_Tick`'s camera follows the player (x − 320, y − 240; `Camera_Set` keeps it in
Main), the buttons from the keyboard (`Game_ViewDraw`'s 7: held, pressed). The level's updates read and named
(messages, the end panel, pause, cheats, the looping sounds). Shortcuts (in the code): coins in the tiles, being hurt,
the subway's fall, races, the level's end, speed-ups, the mouse, the settings' keys, the sounds; the eased looks of the
camera. 29 names (212, applied). A test (183 in all).

**To test (the user)**: `pizzapanic.exe -map=Level01`: the cursor keys skate left and right (pushing off, coasting to a
stop), up / space jump (higher while held), down ducks; the camera follows; the skater lands on the pavement and the
shop roofs, bounces off walls, and rides a fire hydrant's jet up and down. Compare the feel with the original.

**P4, the coins (2026-11-01)**: `ObjectWorld` keeps Main's working copy (drawn instead of the map's; `getTileAt` /
`setTileAt` as `Map_TileAt` / `Map_SetTile`); the skater takes the coins at six points of its box each tick
(`Skater_TakeCoins`: x ∓ 16, y − 8 / 40 / 72; tiles 300-311 worth 10 10 10 10 50 25 25 25 50 50 50 25): the tile
cleared, a coin counted (`getCoins`), `_Particles` (five sparks flying out, 113 ticks) and a `_ScorePopup` (the points
in `System.gfx`'s font, rising 200 ticks, then sparks; added to the score, `getScore`) at the tile's centre. Text as
`Text_Width` / `Text_Draw` (glyph = code − 31). Shortcuts: the coin sounds, the popup's hidden flag (0x908194). 6 names
(218, applied). A test (184 in all).

**To test (the user)**: `pizzapanic.exe -map=Level01`: skate through the coins: each vanishes in a burst of sparks, its
points rise from it and burst again. Compare with the original (the popup's font and place).

**P4, the chili taken (2026-11-02)**: `Chili` touched by the player (`ObjectWorld::findOverlap`, `Obj_FindOverlap` over
list 1) is taken (`isChiliTaken`, 0x90817c: the end panel counts it), blinks 700 ticks, its ring spinning faster, closing
in and opening out, then `_EnemySmoke` (frames 130-145; its points, here none, scored and shown rising in System.gfx's
font from 225) and `_WaterSplash` (25 droplets in one of the world's 32 slots, 501 ticks). Text takes its font's first
frame (`Text_Draw`: code − 32 + first). Shortcuts: the first touch's sound and text 50. 7 names (225, applied). A test
(185 in all).

**To test (the user)**: `pizzapanic.exe -map=Level01`: skate right to the chili (about x 2650, on the roofs): touched, it
blinks with its ring spinning in and out, then bursts into smoke and a splash of drops. Compare with the original.

**P4, the deliveries (2026-11-02)**: the customers (`DropOffPoint_Func`, all eight looks): served one after another by
their map object's first int, the current one shown with its speech bubble over the map and the arrow on it; touched,
`_DeliveredPizza` blinks in the HUD's pizzas 250 ticks and flies to it, the skater held 1450 ticks (no steering nor
jumps, slowing to a stop: 0x8fea10), the camera's y eased to look at it (`Game_Tick`'s look); 450 ticks later
`_Reciept` unrolls its lines (clipped at its line: `drawSprite`'s new clip top), throws 5 `_BonusCoins` at 900 (taken:
`_FlyingCoin` to the HUD, `Level_AddTips`, counted in one every 25 ticks), rolls up at 1000 and makes the next customer
current. `Exit` opens when none is left (level 1: 6 tips too) and ends the level (only logged for now). The level's
HUD (`Level_DrawHud`, `drawLevelHud`): the message-1024 overlays, the score, the tips taken and needed, a pizza a
customer left, the arrow (`Arrow.gfx`). Correction: 0x911de0 is the tips taken, not pizzas carried (`Skater_Hurt` loses
one as `_LostCoin`). The level's state in `LevelState` (`ObjectWorld::getLevel`); the level's number from the map's
name. Shortcuts (in the code): the sounds, the texts (5, 51), the receipt's Enter / mouse skip, the start panel, the
profile's per-level count, the level's end. 23 names (248, applied). Two tests (187 in all).

**To test (the user)**: `pizzapanic.exe -map=Level01`: the HUD (score, $1 × 0, NEED: 6, two pizzas top right, the arrow
pointing right); skate right to the first customer (the door at x 2464): touch them, the pizza blinks in the HUD and
flies to them, the camera looks, the skater stops; the receipt unrolls line by line (space skips to the coins), five
coins bounce out, take them (they fly to the tips counter); the receipt rolls up, the arrow points on to the second
customer (x 4160), then to the exit (x 4656); touching it logs "the exit reached" in log.txt. Compare with the original
(the receipt's place and timing, the coins' bounces, the camera's look).

**P4, being hurt and the first enemies (2026-11-02)**: the skater's list-4 check (`Skater_Func`): an enemy above its
own ground whose top is more than 10 pixels above the skater's feet hurts it (`Skater_Hurt`: a tip lost as `_LostCoin`,
500 ticks blinking, 16 flashing, 250 safe: 0x9032ec, also safe while a pizza is delivered); else the skater lands on it
(the enemy's +0x1c set, the skater bouncing off at once; hedgehogs and crabs hurt all the same, smoke doesn't bounce).
The enemies of Level02: `Cat` (walks between its place and its point: `Obj_WalkPath`), `Bird` (along its path),
`Fish` (leaps out of the water, splashes); each has 1 hit point (0x411c60), so landing on one leaves `_EnemySmoke`
with its points (cat and fish 50, bird 75). `ObjectWorld::findOverlap` goes on after a given object; the objects'
flash (+0x2c) counted down (drawn plain: a shortcut). 9 names (257, applied). Two tests (189 in all).

**To test (the user)**: `pizzapanic.exe -map=Level02`: jump onto a cat, a bird, a leaping fish: each goes up in smoke
with its points and the skater bounces off (higher with the jump held); run into one from the side: the skater blinks
and a tip coin (if any taken) flies off and falls away; for a while nothing hurts it. Compare with the original.

**P4, Level02's water (2026-11-02)**: `Lift1` / `Lift2` / `BuoyLift` (platforms along their path by their first int:
always, while ridden, from the first ride, switched: the switch not read), `Boat` (a rocking platform that sinks under the
skater and springs back; the swing-look customer rides it through its link), `Duck` (paddles along its path near the
player), `Duckling` (follows its duck). A platform keeps what landed on it (+0x70, `GameObject::mRider`). 4 names (261,
applied). A test (190 in all).

**To test (the user)**: `pizzapanic.exe -map=Level02`: the ducks paddling with their ducklings behind, the boat rocking
with the fisherman customer on it (land on it: it sinks, splashes and springs back), the lift above (x 3120) moving only
while the skater stands on it.

**P4, every level object (2026-11-02)**: all 50 types the levels and races place now run as the game's functions read
(the names and what they do in docs/re "Objects"): Cone, Drill (_StoneParticle), Saw1/2, Tire; Cart (_Vegetable,
_CartParticle), DoubleLift1/2, Scissors, Tool, Hand, Smoke (the vent), Suitcase, Umbrella (_Sparkle), Crab; Dog,
Hedgehog, Swirl, SwirlNodes, Bumblebee (`Obj_Chase`), Fountain, Leaves, Rope (the bridge), Ball, Bubble (_Bubble),
Car, Lawnmower (_Grass); Biplane, Snake, Swing, Swing2, SwingMoving, DoubleSwing, BuoyWater; SpeedUp (not placed in
1.02: the skater's lean three times as far). A beaten enemy's smoke leaves _EnemyStars (0x9081a4 is its type, not
_WaterSplash's: corrected). The new types are in `game/LevelObjects.cpp`, the shared helpers in `game/Behaviours.h`;
the objects' start delay (+0x20), `Obj_AnimateBack` / `Obj_AnimateOnceBack`. Read with a scratch Ghidra script
(DumpDecomp: the table-only functions made and decompiled in the persistent project, a reading aid only). Every map
runs and draws in the tool without a fault (a clip-top bound in `drawSprite` fixed; a test). 308 names (applied).

**To test (the user)**: `pizzapanic.exe -map=LevelNN` for any level 03-47 (and `RaceNN`): the enemies move, can be
landed on for their points (hedgehogs, crabs and smoke hurt), tires and balls bounce, cones get kicked, the swings,
lifts, rope bridges and buoys carry the skater, carts burst into vegetables to pick up, umbrellas jump, bubbles rise.
Compare with the original level by level.

**Not yet (the screens they belong to)**: the level's start panel (`Level_StartPanel`), the world map's objects (`SkaterMini` 0x405280: the tile-path walking, the
mouse target; `Level` / `Home` / `Race` 0x40ef40; `MapObject` 0x40ff50; `MapPresentBox`, `MapStarPuff`, the `MapCat`s;
they need the world map's state: the profile's progress, its popups 0x911e7c / 0x911e80), the shop's (`_Shop`
0x413c90, `_ShopCoin`, `_SkaterShop`), the end panel's `_StarParticles` (0x403910).

**P4, the hit flash (2026-11-02)**: an object's +0x2c draws its frame as a silhouette of 240, 240, 240
(`Obj_DrawFrameFlash`, `Gfx_DrawFlash`), counted down to 1 by its ticks and cleared after its draw (`drawSprite`'s
flash, a test). 3 names (311). **To test (the user)**: `-map=Level02`, run into a cat: the skater flashes white, then
blinks.

**P4, the swing's clip checked (2026-11-02)**: `Swing_Func`'s clip (`Obj_SetClipRect`: x, y + 16 × trunc((y − pivot) ×
−1/16), x + 100, y + 100) and its rope count match the code read; only the top ever cuts.

**P4, the sounds (2026-11-02)**: the objects' sound calls (`SoundOut` in Objects.h, `ObjectWorld::playSound` /
`playSingle` as `Snd_PlayFree` / `Snd_PlayEx` and `Snd_Play` / `Snd_PlayTuned`, FMOD's frequency, volume 0-255, pan
0-255), played by `GameSounds` through the mixer (the samples from the copy on first play; single samples' groups keep
one channel; the mixer's new per-voice rate, a test); the 106 samples named (`Sound.h`, docs/re "Sound samples"); every
level object's sounds as read (stomps, cries now and then by `Snd_VolumeAt` / `Snd_RandomFrequency`, bounces, the
skater's jump, land, roll loop, hurt, coins by tile, the customers' thanks, the receipt, the pizza); the nine loops kept by
their nearest maker (`Snd_KeepNearest`, `Snd_UpdateLoops` one a tick). Shortcuts: the subway train's, the menus', the end
panel's, the pause and cheats' sounds (with their screens). 4 names + 106 samples (419 rows). A test (192 in all).
**To test (the user)**: any level: jump, land, roll, take coins, land on enemies (each its own stomp), the cats' and
gulls' cries quieter further off, a saw's or drill's loop fading in as the skater nears; Level01's customers and receipt.

**P4, the level texts (2026-11-02)**: `Level_Messages` (the level's name at tick 150 from level 2, the hint on levels 2-3,
"all coins" with a chime), `Level_ShowMessage` / `Level_DrawMessage` (sliding up from the bottom, held, down), the chili's
(50) and the last pizza's (51) with their chimes 400 ticks later; the text over the skater (`Game_DrawHud`: hurt 2, the
exit open 5, blinking with a blip; sped up 4). `ObjectWorld::setWords`; the tool's `render` shows them. Shortcut: the hint
also on levels already done (no profiles yet). 3 names. A test (193 in all). **To test (the user)**: `-map=Level05`: its
name slides up at the bottom after a moment; run into an enemy: "PLAYER HIT" (text 2) blinks over the skater; Level01's
chili and last customer show their texts.

**P4, leaving a level (2026-11-02)**: the game's state by the map's name (`Game_StateFromMap`: Map, Loading, Trial,
Title, Options, Profiles, Shop, Help, End; any other map a level: replaces the "Level*/Race*" shortcut); `Game_LeaveMap`
and `Fade_Update` / `Fade_Draw` (the 20 × 15 grid of System.gfx 459-483, cells lagging by their place; the map switched
when black, then the fade in; at once in the shop); the music (`Music_Play`: the module loaded at the start, a map's tune
on its begin and the state's when faded in). The exit reached, the skater leans right all the way and, off the view's
right side, the level fades to `Shop` (as the original: the shop between levels). Shortcuts: the level's result in the
profile (no profiles yet), the shop's own tunes (14, 8). 2 names. A test (194 in all). **To test (the user)**:
`-map=Level01`: serve both customers, touch the exit: the skater skates off right, the screen fades out in a sweep of
tiles and in on the shop (still only its map); the music: a level's tune after the fade in, the shop's.

**P4, races, the subway, the end panel (2026-11-02)**: a race (a `Race*` map) waits 751 ticks, then the skater skates right
by itself at full speed (sped up: "SUPER SPEED!" blinks); the camera a quarter of the view from the left; an enemy's hit
throws it up, it falls through everything smoking and 450 ticks later it's back on the world map; reaching the view's
right side (the map's end) ends it: `Level_SetDone`, the end panel (`Race_EndPanel` / `Race_DrawEndPanel`: opening from
the middle, the parts easing in, the pickups counted up with clicks, a `_StarParticles` ring and a chime at each of the
three thresholds, the rank's stars lit, the best or "new record!"; a button, Enter or Escape after 100 ticks closes it
and fades to the world map). The thresholds are the world map's Race marker's ints 1-3 (read from `Maps/Map` by the
race's number, a shortcut until the world map sets them). The subway (`Tiles2.gfx` maps): falling below the view
splashes (a race is over), and the skater is back 250 ticks later at the last floor landed on. `blitFrame`, `drawBox`
(System.gfx's 9-slice panels), text spacing, `formatWord`. 0x411580 is the level's *start* panel (renamed
`Level_StartPanel`). Shortcuts: the best coins (0, no profiles), the mouse's click. 5 names. A test (195 in all).
**To test (the user)**: `-map=Race51`: three seconds still, then the skater runs by itself: jump the gaps and walls,
take the coins; run into an enemy: thrown up, falling through, back to the world map; reach the end: the panel opens,
counts the pickups, stars burst at 100 / 250 / 300; space closes it. A subway level (Race51 has the water): fall in.

**P5, the profile (2026-11-02)**: settings.bin's profiles kept in `ObjectWorld` (`getSettings`, `setProfile`,
`getProfile`, `levelValue` by the level's slot; the values and tables named: `SettingsValue`, `SettingsLevelTable`),
written whole at exit as the game (`Game_Exit` 0x4178e0 is `Settings_Write`'s only caller; `PizzaPanicGame::shutdown`).
Written as the game does: `Level_Begin` (the level's coins, its possible tips 0, a race's slot), the customers' + 5, the
score (the profile's), the race's end (the best before for the panel, the best coins, done, once: `isRaceDone` replaces
`mRaceDone`), `Game_LeaveMap` (a race's stars, its tune 0; a level done when served with the tips needed, its best
coins; to the world map with no level open, more than one done and a score: `End`, tune 11). The level's hint only while
open. The level chosen (slot, race, thresholds) is set before `begin` and kept by it. Read for later: the shop's writes
(money, tips, chili, served, the result's stars kept), the world map's star total, the profiles screen (`Profiles_Draw`
0x412b80). Read with a scratch headless Ghidra script decompiling everything (rea didn't connect). 2 names (437). A test
(196 in all).

**To test (the user)**: `-map=Level01`, serve both customers, leave by the exit; quit: `settings.bin` appears in the user
folder; `hanatoka-pizzapanic settings <it>` shows PLAYER 1's score and level 1 done, best coins. Note: a level started
with `-map=` is still "locked" in the profile (the world map opens it), so levels 2-3's hint no longer shows that way.

**P5, the world map (2026-11-02)**: `game/WorldMap.cpp`: `SkaterMini` (0x405280) walks Main's open tiles a tile at a
time towards its target by the target's angle, never back; a cursor key sets the target at the next turning, marker or
dead end; its place kept in the profile (values 3, 4: renamed `VALUE_MAP_X` / `VALUE_MAP_Y`). The markers (`Level`,
`Home`, `Race`, 0x40ef40): their slots opened, shown once the marker they link to is done (newly shown ones blink 768
ticks with `Mark`, then are seen: `ObjectWorld::seenState`, copied when a profile is picked), bobbing, the dot / flag /
stars / Home's sign, Enter / shift / control / space on one: `Shop`, `RaceNN` (its thresholds) or `LevelNN` with its
slot set; the name (text 95 + n) in a yellow box when the skater stands on it 50 ticks after a key's walk; a new
profile's hint (text 20) on marker 2. The star total at the top left (`drawMapHud`) once slot 2 is done. On the world
map `g_spritesSheet` is `TitleSprites.gfx` (its font from 321). The tool's `render` draws the world map with its HUD.
Shortcuts: the first profile (no profiles screen), no mouse, MapObject's obstacles not stopping the skater yet, no
MapStarPuff at a reveal, the stars' twinkle phase. 9 names (446, applied). A test (197 in all).

**To test (the user)**: `pizzapanic.exe -map=Map` (a fresh user folder, or a profile with no score: the hint "Click a red
dot …" blinks under the first level): walk with the cursor keys (the skater rolls to the next turning or marker), stand
on a marker (its name shows after a moment), press Enter or space: the level fades in; finish it and come back (via the
shop's map exit, not written yet: use `-map=Map` again after quitting): level 2 done shows its stars, the next markers
blink in. Compare the walk's turns and speed, the markers' look with the original.

**P5, the world map's objects and the mouse (2026-11-02)**: the mouse (the window's position in the image's pixels,
the left button) as the game's (`ObjectWorld::setMouse`, `isMouseIn` as `View_MouseInRect`). `SkaterMini`: a click on a
path tile (20, 24, 31, 44, 4-7, 61-64) walks there (a click's walk: the marker it stops on is chosen); the mouse moved 4
pixels off after a key's walk names things again; the obstacles stop it. The markers: lit and named by the mouse,
chosen by a click on the skater's tile; a `MapStarPuff` when a new one is seen; the four stars' twinkle phase read
(ticks − trunc(phase × −8)). `MapObject` (0x40ff50): cones and rocks (removed once ints[1] levels are done; they stop the
skater), gates (43-64, drawn closed: ints[0] stars on the linked level once done, or in all) and cats' cages (72, 88,
104, 120): open ones show a bobbing sign and go when the skater walks into them (50 ticks; kept in the profile's 128
table, now `mObstacles`, so they are gone at once next visit); named by the mouse or the skater (texts 43-47), a stars
one blinks the HUD's star. `MapPresentBox` (the gate's look rising out of a box, the lid flying off), `MapCat` (four
looks: wandering the paths, named 52 +), `MapStarPuff` (two rings of stars; its angles from the assembly). A repeated
type name (MapObject1 …) takes its first's behaviour. `drawSprite` gained a right clip. 12 names (458, applied). A test
(198 in all).

**To test (the user)**: `pizzapanic.exe -map=Map`: move the mouse over markers (lit, named), cones, the cage and cats;
click a path tile far off: the skater walks there; click a marker: it walks there and enters it (or click it while
standing on it). With slot 2 done (play Level02 … from the map) the cone near the start gets its sign: walk into it, it
puffs away (sound), and stays gone next time. Compare the obstacle texts and the present opening with the original.

**P5, the menus (2026-11-02)**: `game/Menus.cpp` (`menuTick` from `ObjectWorld::tick` once the fade is over,
`drawMenu` as `Game_DrawHud`'s): the loading screen (Arcade Lab's logo on 56, 56, 96; to the title at tick 1250), the
title (Start, Options, Help, Exit by the mouse, lit by its nearness; a first run, no settings.bin, names the first
profile, then its help leads to the shop), the profiles (six players' names, stars, money and score; the pizza plays
(a new profile through the help to the shop, else the world map), the cross asks to clear (Enter / Escape or the
buttons), the name renames; the hints after the mouse stays put 80 ticks; back by the corner or Escape), the name
typing (the keys typed as the layout gives them, Enter keeps, Escape leaves, backspace; a character without a glyph or
past 116 pixels taken back), the options (the music and sound volumes dragged, live; full screen and joystick
switches kept in settings.bin; OK or Escape), help and end (any key or click on). The backgrounds are sheets without
frames (`blitImage`); the pieces `blitFrame` (0x424b00) or `Obj_DrawFrame` as the game. The game quits from the title's
Exit. The tool's `render` draws the menus. Shortcuts (in the code): the full screen switch doesn't switch our window,
the game's own cursor in full screen not drawn. 29 names (487, applied). A test (199 in all).

**To test (the user)**: `pizzapanic.exe` with no `settings.bin` in the user folder: the loading screen for 5 seconds,
the title; Start: the name panel, type a name, Enter: the help screen, a click: the shop (the chef's first hint), a
click: Level01. Start again (`settings.bin` now written): the profiles: hover parts and wait (the hints), rename one, clear
one (the cross, then yes / no), play one with a score (the world map). Options: drag the volumes (the music changes at
once), OK. Exit quits. Compare with the original's screens.

**P5, the shop (2026-11-02)**: `game/Shop.cpp`: `_Shop` (made on the Shop map) keeps the level's result at its best
(stored as the star count: 2 all tips, 3 all coins, 4 the chili), sums the money, steps a new profile's hint; the screen
black, then a shutter opening from the middle at tick 380; `_SkaterShop` rolls in eased, throws the tips onto the counter
as `_ShopCoin`s (each bursting into sparks); the chef idles and babbles, then cheers (or tries again) with tune 8; the
summary scrolls up in its window: delivered (a star), the tips counted with their coin row (all: a star), the pickups
counted with theirs (all: a star), the chili, the verdict, the four stars blinking and bursting as won; a click skips
to the end, then wipes the screen to the world map (a new profile's first visit: Level01). Failed: "Level failed!" and
the tips needed; a new profile: the chef's hint (text 68 +, wrapped). Other maps now keep the last level's counts (the
shop shows them); the shop's fade-in tune (14 / 8 / 13). The tool's `render` takes a tick count. Shortcut: the shop's
globals in Shop.cpp (one shop at a time). 9 names (496, applied). A test (200 in all).

**To test (the user)**: play Level01 to the exit: the shop: black, the shutter opens, the skater rolls in and throws
the tips, the chef cheers, the summary counts up with its stars; click: the screen wipes to the world map. Fail a level
(too few tips): "Level failed!". A new profile: the help, then the shop's first hint, then Level01. Compare the timing
and sounds with the original.

**P5, the start panel and the pause (2026-11-03)**: `Level_StartPanel` (once the fade is over, until a race's end):
"GET READY!" in two halves sliding together at 200 over 75 ticks, the line rising from below ("COLLECT AT LEAST n
COINS": Sprites.gfx 209, the tips needed, 210; a race 208), held, out over the last 75, gone at 750 (`LevelState`'s
`mStart*`, `drawLevelHud`). The pause (`Pause_Update`, `Pause_Draw`; `pauseTick` / `drawPause` in Menus.cpp): Escape,
space or P in a level or on the world map shows the menu (System.gfx's box 220 wide at 192, "PAUSED", the items: a
level's continue, restart, the world map, the main menu; the world map's continue, the main menu), the ticks stopped
(`Game_PausedTick`: only the pause and the fade), the loops muted, the music × 3 of 7; the items by the mouse (lit when
it moves) or up / down (round), chosen by a click, Enter or a button; a click outside hides it (the music left quieter,
as the game); restart goes to the same map (`ObjectWorld::setMapName`), the world map with tune 11, the main menu with
the music stopped; the world stays frozen through the fade out. Note: space pauses in the original too (`Key_Pressed`
0x20), although it is also the default seventh button (a jump). Shortcut: the game's mouse capture in a level (the
cursor hidden and held) not done. 24 names (520, applied). A test (201 in all).

**To test (the user)**: `pizzapanic.exe -map=Level01`: "GET READY!" slides in from both sides with "COLLECT AT LEAST 6
COINS" rising below, then out after 3 seconds; Escape: the pause box, the music quieter, everything still; hover and
up / down light the items; Escape again continues; "RESTART LEVEL" starts it over, "RETURN TO MAP" fades to the world
map, "EXIT TO MAIN MENU" to the title; click outside the box: it closes. `-map=Map`: Escape: continue, exit to main
menu. `-map=Race51`: the race's start panel (no tips line). Compare with the original (places, timing, sounds).

**P5, the end screen's way in (2026-11-03)**: checked against `Game_LeaveMap`: to the world map with no level open,
more than one done, a score and the end not yet seen goes to `End` (tune 11), as ours did. What was missing:
`End_Begin` (0x413580, from `Level_Begin` on `End`) marks the profile's end seen (value 4) and plays tune 10, so the
end shows once; ours never set it (the end came back at every return to the world map). 1 name (521, applied). The
test extended (201 in all).

**To test (the user)**: with a profile that has every level done (none open), finish a level: the End screen (its
tune); a click: the world map; play another level and return: the world map, not the End screen again.

**The subway, the water, the help's tune (2026-11-03)**: the user tests once everything is done (user, 2026-11-03:
"I will skip all my tests before all completed"), so the remaining shortcuts and P6 / P7 go on meanwhile. `Game_Tick`'s
level part read whole: a `Subway` layer (Level06, 14, 21, 30, Race53, 62, 66) is scrolled by the train, not by the
camera (the layer's +0x1c): its x moves with the camera's motion plus the train's speed (still for 2500 ticks, speeding
up 0.0025 a tick to 4 until 5000, round at 6000; never reset by a map, as the game's); `snd_TrainLoop` louder and higher
with the speed, `snd_TrainWagon1` every 200 pixels. `Tiles2.gfx`'s tile 1 (the water's surface) cycles frames 1-16 every
16 ticks (`Img_StepRemap`, the tile set's frame remap: `drawLayer`'s new `remap`). The help's tune is 5 when it leads
to the shop (`g_helpToShop`), else 6. 8 names (529, applied). A test (202 in all).

**To test (the user)**: `-map=Level06`: the train in the subway behind stands, then rolls off faster and faster with
its sound (wagons clattering), slows and stops; `-map=Level02`: the water's surface ripples. A first run's help screen:
tune 5.

**The joystick (2026-11-03)**: the keys were right (the game has no key settings: `Sys_SetDefaults` fixes them); the
options' joystick switch now takes the seven buttons from the first gamepad instead of the keys (`Joy_Buttons`: the
left stick past 14000 / 50000 of 0 … 65535, here also the d-pad; A, B, X as buttons 1-3), its down pressed the game's
way (every frame while held). Enter and Escape stay on the keyboard. 2 names (531, applied).

**To test (the user)**: Options: the joystick switch on, then a gamepad's stick or d-pad skates, A jumps; off: the keys.

**The mouse in a level (2026-11-03)**: `Mouse_Capture` as the game: held in a level and the shop (`Level_Begin`), let
go while paused (`switchPause`) and elsewhere: the cursor hidden and the motion relative (SDL's relative mouse mode,
not while the dev UI has the input); its motion (in the image's pixels, `Input_MouseDelta`) is added to the skater's
lean, the left button jumps (held: higher), the right button ducks; a click or Enter also skips the receipt to its
coins. A test extended (202).

**To test (the user)**: `-map=Level01`: the cursor gone; moving the mouse right / left skates, a click jumps, the right
button ducks; Escape: the cursor back for the pause menu; continue: hidden again.

**The hidden popup (2026-11-03)**: a tip coin taken sets the popup's value 1 and its hidden flag (0x908194), so the
next `_ScorePopup` made (a vegetable's: coins clear the flag first) is hidden and not scored, as in the game. Checked:
the bee's buzz was already played; lift mode 3's switch is never set in 1.02 (no lift uses it). A test (203).

**The cheats (2026-11-03)**: `Cheats_Update` in a level and on the world map (not paused): the typed letters kept
(64); SKATE toggles every world map marker and obstacle shown and open (and reloads the world map), SLIPPERY never
hurt, SPEEDUP always sped up, SKIP a level's tips met and off to the shop; any of them opens every obstacle. As the
game's, P pauses (the input cleared) before the cheats read it, so SLIPPERY, SPEEDUP and SKIP never get through by
the keyboard (a quirk kept; the test records it). Shortcut: only character keys are kept (the game keeps every key).
5 names (536, applied). A test (204).

**To test (the user)**: on the world map type `skate`: the map fades and comes back with every marker shown and every
gate open; again: back to normal markers (the gates stay open: cheated). In a level, `slip` pauses at the P.

**The game's random numbers (2026-11-03)**: `GameRandom` is `Sys_Random` (0x41e090, the lagged Fibonacci generator)
and its seeding (`Sys_SeedRandom` 0x41dfd0: the doubles stored a dword apart, only their low halves kept), seeded by
the clock's milliseconds at the start as the game; replaces our stand-in generator. 1 name (537, applied). A test (205:
the first numbers from 0.7, worked out apart in Python).

**The collision lists' order (2026-11-03)**: `Obj_SetBox` read whole: each of the five lists keeps the order objects
joined it (`findOverlap` and the platforms of `hitFloor` now scan in that order, not the drawing order); joining other
lists leaves the old ones (0x421bd0), which also clears the box just set (a quirk kept; no type of 1.02 meets it). A
test (206).

**The options' full screen switch (2026-11-03)**: clicking it switches the window at once (`Options_SwitchScreen`);
at the start the window keeps the engine's own setting (settings.json, F11), since settings.bin's default is full
screen (my choice; say if the game's switch should rule at the start too). Stale shortcut notes corrected.

In full screen the system's cursor is hidden and the game draws its own (System.gfx's first frame, after the
pause, under the fade; not while the mouse is held nor on the loading screen), as `Game_DrawHud`.

**To test (the user)**: Options: the full screen switch: the window goes full screen and back; in full screen the
game's own pointer.

**P6, widescreen (2026-11-03; off by default)**: settings.json's `"Enhancements": { "AspectRatio": 0 | 1 | 2 }` (the
game's 4:3, 16:9, the window's; AirStrike's numbering). The game's rules keep their 640 × 480 view and camera (the
original reads its screen width everywhere, so only the drawing widens): the image 480 high and wider, the drawn view
round the game's view and kept in Main (the menus' 640-wide maps centred), the HUD, menus, pause, end panel and cursor
drawn where the game's view lies (a copy of that part: no HUD code changed), the mouse mapped back to it, the fade's
edge columns over the sides, the decors' cells round both ends. At 16:9 the sides (107 pixels) stay inside the game's
update range (−128 … +768), so nothing there stands still; wider windows (Auto) can show still objects at the far
sides. (Superseded below: the switch is on the Options screen, settings.json's Enhancements.Widescreen.)

**To test (the user)**: settings.json (the user folder) `"Enhancements": { "AspectRatio": 1 }`: levels and the world
map wider, the HUD in the middle part (at a level's ends it sits where the game's view is); menus pillarboxed; the fade
over all; clicks on world map markers and the pause items still hit.

**P6, the dev mode's Play panel (2026-11-03)**: `pizzapanic.exe -dev -devopen=Play`: a button per map (started as
`-map=`), the three cheats as switches (so SLIPPERY and SPEEDUP work despite the P key), the map's state (ticks, camera,
the player's place, speed and frame, score, coins, tips, customers left) and the objects (type, place, frame, shown,
lists). For the level-by-level comparison.

**To test (the user)**: `-dev -devopen=Play`: start Level05 from the panel, switch SLIPPERY on and run into enemies.

**P7, first packages (2026-11-03)**: the Windows zip made (`hanatoka-pizza-panic/build/msvc/package/
pizzapanic-0.1.0-windows-x64.zip`, 5 MB, Release clean); Linux (WSL GCC) Debug clean, 206 tests pass (a missing
`<cmath>` fixed). Not yet: Pizza Panic's AppImage and APK, the touch controls (need the user's art and layout, as
AirStrike's `source/<game>_touch_ui/`).

**The menus' black screen fixed (2026-11-03, the user: "still blackscreen on menu")**: the menu maps (Loading, Title,
Profiles, Options, Help, Shop) have no layers, and `drawView` returned before the HUD on a map without layers; now it
draws the objects and the HUD there, as `Game_ViewDraw` ("without layers the objects"). Also: the options' full screen
sync started from 0 and switched the window full screen on the first frame (settings.bin's −1); it now starts from
settings.bin. Checked by the game's own window shots (`-map=<name> -frames=400 -windowshot=…`): Loading, Title,
Options, Profiles, Help, Shop, the world map and End all drawn, windowed.

**The widescreen switch, gamepads always on (2026-11-03, user: "replace the enable joystick with it ... the joystick
itself it's always turned on and hotplug because we use sdl")**: the Options screen's second switch is now WIDESCREEN:
"ENABLE JOYSTICK" painted over with its bar's colour, the word built from the labels' own letters in Options.gfx
(S C R E N from SCREEN, I from JOYSTICK, D from SOUND, W MUSIC's M turned round; each letter's piece blended by its
coverage), checked in a window shot against FULL SCREEN above it. Kept in settings.json `"Enhancements": { "Widescreen":
true }` (replaces AspectRatio); on, the image takes the window's shape; switching it in a window widens it to 16:9 (or
narrows it to 4:3) at its height. A narrower non-wrapping layer (Level01's 640-wide sky) repeats across a wider view.
Every gamepad always adds to the keys (stick or d-pad, A B X the jump buttons, Start the pause); settings.bin's joystick
flag is read and written but unused. Checked by window shots: Options, Level01, Level05, the world map, the title
(pillarboxed). A test (207).

**To test (the user)**: Options: click WIDESCREEN: the window widens to 16:9 and the levels and world map fill it;
again: back to 4:3. In full screen on your 3440 × 1440 display: the whole width. A gamepad, plugged in any time: the
stick skates, A jumps, Start pauses.

**The HUD at the edges, the touch controls (2026-11-03, user: "anchor the hud to the edges, also i've added the touch
controls button"; "for the pause button put it under the pizza icon")**: in widescreen a level's HUD is drawn over the
whole image: score and tips at the left edge, the pizzas at the right, the arrow, the bottom message and the start panel
centred; the text over the skater and the customers' bubbles and receipt with the drawn camera; the delivered pizza and
the tip coins fly to the moved spots (`ObjectWorld::setHudShift`); the world map's star total at the left edge. The pause,
the end panel and the cursor stay in the game's view (where the mouse maps). The touch controls (`game/TouchPlay`): the
user's SVGs embedded (`hanatoka_embed_touch_art` gained NAMES: analog_base, analog_knob, btn_jump, btn_pause), placed
as preview_ingame.png from the usable area (the safe area within the game's rectangle): the stick bottom left (the
cursor keys: skate, duck, the world map's walk), jump bottom right (shift: a jump, a marker chosen), pause under the
pizzas' right end; on a touchscreen, in a level (not at a race's end) or on the world map, not paused; drawn into the
window's overlay at the game rectangle's pixels (sharp); a finger on no control is the mouse (menus, receipt, pause
items). On Android widescreen defaults on; the mouse is captured only with a mouse. Checked by window shots (forced on
for one shot, not committed). A test (208); Linux clean.

**To test (the user)**: widescreen: the score at the left edge, the pizzas at the right, a delivered pizza flying to its
place there. On a touchscreen (or the APK): the controls in a level, the stick skates and ducks, jump jumps, pause
pauses; taps work the menus and the pause's items.

**Widescreen three ways, the splash, the menus filled (2026-11-03, user: "support auto like airstrike not only 16:9";
"apply the hanatoka splash too … use that pizza panic transition"; "adjust the menu and arcade lab screen")**: the
Options' WIDESCREEN switch cycles 4:3 → 16:9 → Auto (settings.json's `Enhancements.AspectRatio` 0 / 1 / 2, replacing
`Widescreen`; the shape written right of the label; Android Auto); the HUD at the image's edges at any width. After the
Arcade Lab screen the game's tile fade sweeps to Hanatoka's splash (`GameState::Hanatoka`, no map file; its jingle),
4 s or a key / click, then sweeps to the title (only with a renderer: the software backend goes straight to the title).
The menu screens (Loading, Title, Profiles, Options, Help, End, the shop) draw in the game's view and their edge
columns are drawn on across the sides; fixed on the way: the shop was drawn at the image's left in widescreen. Checked
by window shots (16:9: the splash, both sweeps, Loading, Title, Options, Profiles, Shop). A test (209).

**To test (the user)**: start the game: the Arcade Lab screen fills the window, sweeps to the splash with its jingle,
sweeps to the title (a key skips the splash). Options: WIDESCREEN cycles 16:9, AUTO, off; the menus without black bars.

**The title black after the splash, fixed (2026-11-03, user: "crashed after the hanatoka splash, blackscreen title")**:
the backends keep presenting the renderer's last frame once it drew one (setGameTexture is sticky), so the title's
image was never shown; `Renderer::presentImage()` (all four renderers) hands the window back to the uploaded image when
the splash is over. Checked by window shots on D3D12, Vulkan, D3D11 and OpenGL (the title after the splash).

**The pause centred in widescreen (2026-11-03, user: "fix the pause menu anchoring on widescreen")**: the pause, a
race's end panel, the game's cursor and the mouse's mapping are centred in the image while the pause menu or the end
panel shows (they were where the game's view lies, off to a side at a map's ends). Checked by a window shot (Level02 at
its left end, paused).

**The shop's skater placed (2026-11-03, user: "on the end screen/pizza store, the player position is incorrect")**:
our camera followed the player in every state, so in the shop it centred on `_SkaterShop` (floating mid-screen);
`Game_Tick` follows it only in a level and on the world map. Checked by a window shot (the skater rolls in on the
floor to the counter); the shop test extended.

**The shop's clipping in widescreen (2026-11-03, user: "fix the clipping issue on the pizza shop for widescreen")**:
the shop was drawn whole in the game's 640 view and its edge columns drawn on, so the skater and the tip coins were cut
at the view's edges (and smeared across the sides at an edge); now only its picture (`_Shop`) is drawn there, the coins
and the skater over the whole image after the sides (`ObjectWorld::draw`'s order range), the shutter and the wipe
across the whole width. Checked by window shots (black, the shutter opening, open).

**P7, the AppImage and the APK (2026-11-03)**: `~/hanatoka-build/pizza-panic/package/pizzapanic-0.1.0-linux-x64.AppImage`
(WSL, 9 MB, Release clean, `-version` runs) and `hanatoka-pizza-panic/build/android/package/pizzapanic-0.1.0-android-
arm64-v8a.apk` (12 MB, **debug-key signed**; only SDL's own deprecation warning). The game repo's `hanatoka` submodule
is stale: configure the android preset with `-DHANATOKA_DIR=E:/Code/hanatoka-engine -DHANAHANU_DIR=E:/Code/libhanahanu`
(`ANDROID_NDK_HOME` = the SDK's `ndk/30.0.16248370`, VS's Ninja on the PATH).

**To test (the user)**: the APK on the phone: the zip setup, the splash, the touch controls in a level and on the world
map, taps on the menus; the AppImage on Linux.

**Pizza Panic's last shortcuts (2026-11-06, user: "finish them all")**: read again in Ghidra (headless, the rea MCP
was down). The race's cheats were done already (a race's hit throws the skater out even with SLIPPERY, as the game's:
outside the safe check; the stale note fixed). `g_fadeOver` (0x8fc6b8) kept as the game's (`ObjectWorld::mFadeOver`:
cleared by a fade's start and its switch, set when every cell is at its end, at once in the shop before the fade's
switch; starts set, since our `-map=` reaches a map without a fade). The world map's cats at a dead end: the game reads
stack garbage, ours turn back (my choice; the random number still drawn). The cheats keep every key (`KEY_OTHER` for a
key with no character: a cursor key or shift between letters breaks a word, as the game's). The shop's state in
`ObjectWorld` (`ShopState`, `getShop`), no global. The Files panel draws a map whole (300-tile levels were cut at 8192
px: shrunk by a whole factor, the zoom set to it). Tests extended (209 in all). Checked by window shots (Level01's
start panel, the world map).

**P6, the frame rate cap (2026-11-06, user: "modify the option to have that then proceed to implement")**: the
Options screen's full screen bar's right end (past its label, x 262-333) cycles the cap 60, 120, 144, 180, 240, MAX
(`MenuState::mFrameRate`, applied as `Application::setFrameRate` and kept in settings.json's Window.FrameRate, as
AirStrike's); the rate drawn over "FPS" (one line overlapped the label); the rest of the bar still switches full screen.
VSync stays as settings.json has it (on: MAX is the display's rate). The widescreen test extended. Checked by window shots
(60, 144). The game still steps in whole 4 ms ticks: smooth motion between them is next.

**P6, smooth motion (2026-11-06, user: "continue")**: at 144 Hz the frames step 1 or 2 ticks in turn (jitter); now
`ObjectWorld::blend(alpha)` draws the camera, the subway's scroll and every object between their places at the last
tick's start (kept by `tick`; new objects and a jump past 64 px drawn where they are) and now, alpha the time step's
leftover (`TimeStep::fraction`); `unblend` puts them back after the frame's drawing (and before a tick or a map's
begin). settings.json's `Enhancements.SmoothMotion` (off by default; no Options entry: say if it should have one). A
test (210 in all). Checked by a window shot (Race51 at 144 with it on: drawn right); the smoothness itself is the
user's to see.

1. **Next**: the user's tests of the packages (the touch controls on a device).
   **P5's last task: every level compared with the original** (the user, at the end): the user's list of differences, level by
   level.

Known so far (first look, 2026-10-28): `PizzaPanic.exe` 311 KB, not packed, linked 2007-01-30, imports DirectDraw,
FMOD 3 (`fmod.dll` beside it), winmm; data loose: `Maps/` (72: Level01-47 without 38-40, Race51-69, the menus),
`Graphics/` (41 `.gfx`, `logo.gif`), `TileSets/` (10 `.gfx`), `Audio/` (106 `.ogg`, `PP-RetroBlast.oxm`),
`wordlist.txt` (the text, English).
