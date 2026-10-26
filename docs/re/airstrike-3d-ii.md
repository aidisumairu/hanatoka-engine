# AirStrike 3D II — address list

Our names for functions and globals. Behaviour in our words; see [../reverse-engineering.md](../reverse-engineering.md)
for the rules. Gulf Thunder's executable is the same build; its addresses differ and get their own list when needed.

## v2.51 (`AirStrike3D II.exe`, SHA-1 `2a079c4a07b0265cf4e4823d937fe17cde9eb8dd`)

### Start-up and frame loop

| Address | Our name | What it does |
|---|---|---|
| 0x405ca0 | `WinMain` | As AirStrike 3D's: working directory, command line, settings (0x41e000), `Sys_Init`, `G_Init(0)`, then the frame loop |
| 0x405a80 | `Sys_Init` | In order: `Sys_CheckCD` (0x405930), **`srand(timeGetTime() & 0xFFFF)`**, `R_InitSinTable` (0x417330), `G_LoadBin` (0x4069e0), truncates `game.log`, `F_Init`, `Sys_LoadConfig` (0x402ab0), `MW_Init`, `S_Init`, `COM_CheckParm` (0x405800), `R_Init`, clears a 0x46000-byte table, `PS_InitPool` (0x4196a0), `timeBeginPeriod(1)` |
| 0x405930 | `Sys_CheckCD` | Only with the flag 0x22191f0 (off in the shipped builds): every CD-ROM drive's volume label against the expected one (length 0x2219208, 0x4056c0 compares); none: a Retry / Cancel box (caption 0x2219214, text 0x2219230), Cancel exits |
| 0x417330 | `R_InitSinTable` | 450 floats at 0x20e1d70 from the CRT's `sin` (0x47c990; the argument on the x87 stack: to read in the assembly when needed) |
| 0x402ab0 | `Sys_LoadConfig` | `<cwd>\config.ini` (0x49f470); clears the settings (0x49f870, 0x9c bytes), loads them (0x401b90), enumerates the display modes ("--- Enumerating display modes ---", 0x4012b0; 24-byte records at 0x22191c8 … 0x22191cc), the saved mode index or else the last up to 800 × 600; no file: the defaults saved (0x402510) and loaded; with a command-line switch (`COM_CheckParm`) the settings dialog (resource 0x78, procedure 0x4030f0), saved, exit; else the dialog when the setting 0x49f8f8 asks for it |
| 0x405800 | `COM_CheckParm` | The index of the argument equal to the string in EDI among argv[1 …] (count 0x49f914, table 0x49f928), 0 if absent (Quake's) |
| 0x4196a0 | `PS_InitPool` | The particle instance pool (256 × 0x60 bytes at 0x20f8db0) cleared and chained as the free list (0x20e454c); the running list (0x20e5550) emptied |
| 0x415a80 | `MW_Init` | The main window ("Initializing main window"); calls `Joy_Init` |
| 0x416540 | `Joy_Init` | The joystick through WinMM (the first that answers `joyGetPosEx`; its buttons and POV from `joyGetDevCapsA`); off with config.ini's `JoystickDisabled` (0x49f8e8) |
| 0x416a80 | `Joy_Frame` | The joystick as keys: button i pressed / released as the key 0xcb + i (from the fifth, 0xd3 + i − 4), the X / Y axes ((pos − 32768) ÷ 32768) past `[Joystick] ThresholdX` / `ThresholdY` (0x49f8ec / 0x49f8f0, default "0.3") as 0xf1 / 0xf2 / 0xf3 / 0xf4 (left, right, up, down); presses through 0x4110f0, releases clear the bindings' bits |
| 0x4110a0 | `MW_CharTyped` | WM_CHAR: the top menu's focused text field (0x427860); outside a level 0x407110 |
| 0x414610 | `G_CheckTopScore` | Not co-op, player 1's saved score with a place among the 15: the name entry (0x42bcd0) pushed, its field focused |
| 0x4146c0 | `G_InsertTopScore` | The name, the score, the rank (0 with the cheat flag) inserted at the place; Top Scores pushed |
| 0x42bcd0 | `M_BuildNameEntry` | "Enter Your Name" (0x2112cf0): the field (type 3, id 2) and Ok; handler 0x42bc10, keys 0x42bc40, frame 0x42bc70 |
| 0x427630 / 0x427860 / 0x427940 | `UI_TextFieldKey` / `UI_TextFieldChar` / `UI_DrawTextField` | Item type 3 (docs/game/menus.md) |
| 0x416700 | `Joy_Pov` | The POV's four directions only (0, 9000, 18000, 27000) as 0xeb … 0xee (up, right, down, left) |
| 0x4225a0 | `S_Init` | The sound system (BASS 2.1, 22,050 Hz; [../game/sound.md](../game/sound.md)) |
| 0x42f9d0 | `R_Init` | Direct3D 8 ("Direct3D Initializing") |
| 0x410eb0 | `G_Init` | Picks the menu background map, `intro1` or `intro2`, by `rand() & 1`; a loading sequence (0x410bf0, 0x42b1f0 … 0x42b2c0); `G_LoadObjects`; looks up the object types `score_num` and `wavegun_hit` (0x411ba0, `G_FindObjectType`); loads the background map (0x40d410); then the main menu (0x410530), or 0x410cd0 when called with true |
| 0x413570 | `G_LoadObjects` | Parses the object definitions ("%4i objects parsed") |
| 0x410fd0 | `G_Frame` | Per frame, while the game runs: an alternative mode first if a flag is set (0x410850); when paused, the frame's time is taken back off both clocks; then the updates in order (0x430e50, 0x414e90, 0x40e7e0, 0x413c50 unless two flags are set, 0x40cdc0, 0x414850), each particle system instance (0x419cd0, not when paused; first taken for the entities), then 0x40ac80, 0x40b1c0, 0x40aa40, 0x430a20, 0x42b3c0, 0x431110. Named: `G_RunSequence` (0x410850), `R_BeginFrame` (0x430e50), `G_UpdateCamera` (0x414e90), `G_SpawnMapObjects` (0x40e7e0), `G_PlayerInput` (0x413c50), `G_RunEntities` (0x40cdc0), `G_RunSkidMarks` (0x414850), `PS_Run` (0x419cd0), `HUD_Draw` (0x40ac80), the fade (0x40b1c0), the developer counters (0x40aa40), `R_SetupScene` (0x430a20: the 3D pass), `UI_Frame` (0x42b3c0), `R_EndFrame` (0x431110) |
| 0x410850 | `G_RunSequence` | The pre-level sequence (flag 0x4c2022): a list of objects (0x22191d4, current 0x22191e4) with virtual begin (+4, true once running), update (+8, true when done; its clock +0x20 advanced by the frame time) and draw (+0xc, between `R_BeginFrame`, `R_Setup2D` and `R_EndFrame`); the list done: 0x4104b0, the sound stopped (`BASS_Stop`, the slots cleared), `G_RestartLevel` |
| 0x430eb0 | `R_DrawBrightness` | Blend mode 4 (DESTCOLOR / SRCCOLOR), a screen quad in grey (int)(gamma 0x49cb98 × 255): every pixel × 2c / 255 (docs/game/rendering.md) |
| 0x430e50 | `R_BeginFrame` | The 2D lists' counts zeroed; `Clear(0, 0, TARGET \| ZBUFFER, colour 0x22191bc, 1.0, 0)`; `BeginScene` |
| 0x431110 | `R_EndFrame` | 0x430eb0 (the 2D lists drawn), `EndScene`, `Present`; D3DERR_DEVICELOST: 0x42f750 (the device reset); the frame counter 0x2219198 + 1; three per-frame counters zeroed |
| 0x42b3c0 | `UI_Frame` | With a menu open (0x2111e5c): the menu clock 0x2111ef4; its fade (+0x11c) up or down at 4 a second (closing: +0x118); the system cursor shown while it's open (setting 0x49f904), else a drawn cursor (0x417c60 twice, at the mouse 0x5432a4 / 0x5432a8 − (4, 2)); the hover timer (+0x10c, reset when the mouse moves off +0x110 / +0x114); the menu's own frame (+0x120) or the default (0x426570); the 2D layer flushed |

The frame loop in `WinMain` is AirStrike 3D's: the time since the last frame from `timeGetTime`, **capped at 100 ms**,
in seconds added to two clocks, then four calls: 0x415c20 (window messages / input), `G_Frame`, 0x416a80 (input),
0x422790 (sound). One addition: the **trial timer**: when the trial flag is set, a millisecond countdown runs, and
every 60 seconds 0x405880 is called with the seconds left. Not rebuilt (full versions only).

`rand()` is the C runtime's, seeded from the clock at start: game logic that uses it differs between runs, which
matters for checking against the original (seed it the same, or record the values).

### File system ([../formats/apk.md](../formats/apk.md))

| Address | Our name | What it does |
|---|---|---|
| 0x406050 | `F_Init` | Logs "Initializing file system", mounts every `data\*.apk` through `F_LoadPackFile` (logging each file count, or "corrupted"), then sorts the pak table by file name, descending |
| 0x405f30 | `F_LoadPackFile` | Opens an archive (path in ECX), reads the 16-byte header and the 1,024-byte key, reads the directory and decrypts it with `F_Xor` from key index 0; at most 128 paks ("Too many paks"); returns the entry count, 0 on failure |
| 0x405ef0 | `F_Xor` | XORs a buffer (ECX) of ESI bytes with the key (argument), key index starting at EDI, modulo 1,024 |
| 0x406200 | `F_Shutdown` | Frees every pak's directory and closes its file |
| 0x406240 | `F_FOpen` | Opens a game file (path in ECX): the loose `data\<path>` first, else the first matching entry in pak order (path lower-cased, `/` → `\`, exact compare); returns a 16-byte handle (pak index or −1 for loose, entry index, position, FILE*); logs "File '%s' not found." |
| 0x406440 | `F_Locate` | For BASS: fills a record with the file to open, the offset and the size of a game file (paks first, else the loose path with offset and size 0) |
| 0x406600 | `F_Read` | Reads from a handle (count in EAX, handle in EBX): loose files straight; pak entries clamped to the entry's size and decrypted with `F_Xor` at the current position if flagged |

| 0x406780 | `F_FindFirst` | Starts a folder walk (folder argument, extension in ECX, a state record): archive entries whose path starts with the folder, in pak and directory order; if none, `FindFirstFile("data\<folder>\*.<ext>")` |
| 0x4068e0 | `F_FindNext` | The next match: the rest of the archives (no deduplication), or `FindNextFile` |
| 0x406690 | `F_Size` | The size of an open handle's file (used by `SC_Open`) |

### Text definitions ([../formats/text-definitions.md](../formats/text-definitions.md))

| Address | Our name | What it does |
|---|---|---|
| 0x417570 | `SC_Open` | Pushes a reader state (at most 8: path 1,024 bytes, text pointer, line number), reads the whole file through `F_FOpen` / `F_Read` |
| 0x4173a0 | `SC_GetToken` | The tokenizer; BL = may continue on a later line; the token in a 64-byte buffer (0x20e2480) |
| 0x417370 | `SC_Error` | Prints `'%s' Error (line %i): %s` (message in EAX) to the console and calls `exit(-1)` |
| 0x413570 | `G_LoadObjects` | Clears the object table, walks `objects`, parses every file, logs "%4i objects parsed" |
| 0x4125a0 | `G_ParseObject` | One `name { … }` block into the next record (0x3604 bytes each, at 0x5c32d0 + index × 0x3604, index from 1, at most 0x800); returns false at the end of the text |
| 0x411ba0 | `G_FindObjectType` | The first record with this name (1-based), 0 and "ERROR: Unknown object '%s'." if none |
| 0x40d9f0 | `G_LoadLevelList` | Opens `maps\levels.txt` (fatal if missing) and parses it with `G_ParseLevel` |
| 0x40d490 | `G_ParseLevel` | One level block into the next record (0x200 bytes at 0x53f278, at most 32 records including the empty last one): +0x00 id, +0x10 name, +0x50 map, +0x90 music, +0xd0 textures, +0x110 enableHelic, +0x114 hmin, +0x118 hmax, +0x11c sun (9 floats), +0x140 water texture, +0x180 shine, +0x1c0 water height, +0x1c4 water value, +0x1c8 night, +0x1c9 fog, +0x1cc fog colour, +0x1dc / +0x1e0 fog near / far, +0x1e4 intermission, +0x1e8 its 6 values |
| 0x415570 | `G_LoadWeapons` | Walks `weapons`, parses every file with `G_ParseWeapon` |
| 0x415410 | `G_ParseWeapon` | One weapon block (0x2c bytes at 0x20df110, at most 256); `missile` / `flash` through `G_FindObjectType` |
| 0x40e0d0 | `G_LoadParticles` | Walks `particles` twice (counts, then parses with `G_ParseParticleSystem`), advancing the loading bar by 0.2 / file count per file (0x40adf0 redraws it) |
| 0x418c50 | `G_ParseParticleSystem` | One particle system block (0x138 bytes at 0x20e55b0, at most 256) |
| 0x4113c0 | `G_LoadMap` | Loads a level's HMAP map (the level record in ECX, the map path at +0x50): tables, terrain, objects, the sort by y, then the terrain build ([../formats/hmap.md](../formats/hmap.md)) |
| 0x40d410 | `G_FindLevel` (to confirm) | A level record by id (called with `intro1` / `intro2` in `G_Init`) |
| 0x41bd90 | `R_BuildTerrain` | Builds the terrain (width, length, heights, the per-cell tile bytes; the level record in EDI): reads `sun` (direction normalised), `water`, registers `<textures>\detail.tga`, resamples the heights to the (w+1) × (l+1) vertex grid, positions and two texture coordinate sets, then the helpers below and the culling tree ([../formats/terrain.md](../formats/terrain.md)) |
| 0x41c5d0 | `R_ResampleHeights` | Bilinear byte resampling in 16.16 fixed point (source w × l to w′ × l′), edges clamped, each step rounded |
| 0x41b2e0 | `R_TerrainNormals` | Vertex normals from central-difference slopes |
| 0x41b580 | `R_TerrainLight` | Vertex colours: sun colour × clamp(n · dir) + ambient, darkened below the water height |
| 0x41b780 | `R_BuildTerrainBlocks` | 8-row blocks (record of 0x1c bytes at 0x2102e80: generated texture block / 4, 8 strips, tiles): strips leave out flat stretches under water; a tile record (0x34 bytes: texture, 4 vertex indices, 4 texture coordinates) per cell with a tile, sorted by texture |
| 0x41b020 | `R_TerrainTile` | One cell's tile (bytes in EDI, record in ESI): registers `tiles\tiles%i.tga` (set signed), the piece's texture coordinates with a half-texel inset, rotation 3 / 6 / 9 |
| 0x41ab30 | `R_BuildTerrainTextures` | Reads `<textures>\texture1…4.tga` (through `R_LoadTGA`), per 32 map rows a 256 × 256 blend by height (`mapTexture%i`, `R_CreateTexture`); handles at 0x2102dd4 |
| 0x41ba70 | `R_InitWater` | With water: registers the water and shine textures, the water vertex grid at the water height, alphas −1 |
| 0x41bb60 | `R_BuildWaterStrips` | Water alpha per vertex ((water height − z) / 16, capped at 1) and strips per 8-row block where a cell reaches the water |
| 0x41af00 | `R_BuildTerrainTree` | A binary tree over the length, split until 8 rows (for culling) |
| 0x41c3d0 | `R_LoadTGA` | The engine's own TGA reader through `F_FOpen` (as AirStrike 3D's 0x4187e0; "Illegal image format in '%s'.") |
| 0x438310 | `R_CreateTexture` | A Direct3D texture from an image record (8 bits → A8, 24 → R8G8B8, 32 → A8R8G8B8) through `D3DXLoadSurfaceFromMemory` (0x44f0b3) |
| 0x405750 | `Sys_Error` | A fatal error with a message (format + arguments); used for map errors |
| 0x4069e0 | `G_LoadBin` | Reads `game.bin` (the saves / high scores): float 1.0, a 256-byte key, 0x574 bytes XORed with the key and checked against a checksum (0x405680), 0x20 more bytes; default high-score names ("Divo Master") otherwise |
| 0x4384b0 | `R_RegisterTexture` | Name in ECX: empty → 0; registered (`R_FindTexture` 0x438070) → its handle; else, below 0x7ff textures, `R_LoadTextureFile` into the next 0x8c-byte record ([../formats/tga.md](../formats/tga.md)) |
| 0x4380e0 | `R_LoadTextureFile` | `fopen("data\<name>")` (loose files only), else with the extension cut (0x422c60) and `.tga`, else `.jpg`; then `D3DXCreateTextureFromFileExA` (0x450177; default size and format, mip levels 0 = all with mipmaps or 1, managed pool); keeps the image's width and height |
| 0x422c60 | `COM_StripExtension` | As AirStrike 3D's (0x41f7d0) |
| 0x418270 | `R_LoadModel` | As AirStrike 3D's (0x4116f0; [../formats/mdl.md](../formats/mdl.md)), with D3D's flip of the texture coordinates (v → 1 − v when a global is set); 0x4180a0 is `R_ModelNormalAxes`, 0x418930 `R_ModelRadius`; the version 2 tag axes come from 0x49da94 |
| 0x421f60 | `SL_Load` | Loads a compiled script by path (ECX) once (by name, list at 0x2106340, count 0x2106338): a 0x90-byte record (name, the 0x38-byte header at +0x40, CASH +0x78, DEFS +0x7c, FUNC +0x80, DATA +0x84, STRG +0x88, CODE +0x8c), sections until the end ([../formats/rcsl.md](../formats/rcsl.md)); returns its handle (−1 = none) |
| 0x421c30 | `SL_GetExternFunc` | A built-in by name in the table at 0x49d5d0 (name, function pairs; 101), else "Built-in function '%s' not supported." and null |
| 0x421c90 | `SL_GetExternVar` | An engine variable by name in the table at 0x49d908 (name, address for player 1, address for player 2; 28), else null |
| 0x421db0 | `SL_CreateThread` | A thread (0x824 bytes) for a script handle (EAX): +0 script, +4 DEFS, +8 FUNC, +0xc instruction pointer (the main entry), +0x10 stack count, +0x14 stack (512 cells), +0x814 strings, +0x818 data slots (zeroed, then DATA types 2 / 3), +0x81c code, +0x820 timer |
| 0x421ed0 | `SL_Precache` | Looks up a script's CASH entries: 0 `G_FindObjectType`, 1 0x418a90 (model), 2 `R_RegisterTexture`, 3 0x422af0 (sound); the handle at entry +0x44 |
| 0x421ce0 | `SL_FreeAll` | Frees every loaded script |
| 0x41eb10 | `SL_Execute` | The virtual machine: runs the current thread (0x2106310) from its pointer until `end`, `ret` or a yielding `wait`; 10,000 steps, then "Script stall detected." (fatal) |
| 0x41eac0 | `SL_Error` | Formats a script error with the script's name, logs it, `exit(-1)` |
| 0x41f130 | `SL_RunEntity` | Runs an entity's thread (EAX) for an event (EDX: 0 main, 1 spawn, 2 damage, 3 touch, 4 callback), saving s0…s15 and the pointer around the handlers; main restarts when it stopped on `end` / `ret` |
| 0x40cb30 | `G_RunEntity` | The entity think: timers, then main (`SL_RunEntity` event 0) while active |
| 0x40bee0 | `G_ActivateEntity` | Activates an entity and its attached children, running the spawn handler |
| 0x40b9e0 | `G_Damage` | Takes health off an entity, runs the damage handler; at 0 health, the kill (score popup 0x414350) |
| 0x40c120 | `G_TouchEntities` | Collision of an entity with the players and other entities; runs the touch handler with `other` |
| 0x414350 | `G_ScorePopup` | (EDX position; score, player): nothing for 0; `p_scores` += score (at most 10⁹); per digit a `score_num` entity (0x20c5d98) 12 apart, centred, 8 above; its spawn handler, then the digit in its `frame` (+0x108) |

### Entities ([../game/entities.md](../game/entities.md))

| Address | Our name | What it does |
|---|---|---|
| 0x40b4b0 | `G_AllocEntity` | Takes a zeroed 0x1f4-byte entity from the free list (0x4c2078) to the front of the live list (sentinel 0x4c2080); count 0x221913c |
| 0x40b300 | `G_FreeEntity` | Frees an entity's thread, skid marks, path, emitter, shadow, mark and children (and itself when asked) |
| 0x40b510 | `G_FreeAllEntities` | Frees every live entity back to the pool |
| 0x411e90 | `G_InitObject` | An entity from an object definition (type, tag, position, with shadow): fields, script thread, model / skin / envmap, the `attach` list ("Unknown attach") |
| 0x4124c0 | `G_SpawnEntity` | `G_InitObject` (tag 0, position in EDI, shadow flag in AL, type in ECX), then ground / water height, a mark's record |
| 0x40e1e0 | `G_StartLevel` | The level record: particles, `G_LoadMap`, fog, per map object precache / model / skin / shadow, the pools, camera reset (0x415290), the players, `l_*` variables, one spawn and think, music |
| 0x413b20 | `G_SpawnPlayer` | Player EDI's helicopter (its choice at player +0x88 → name table 0x49ddf9, 33 bytes each), the `player1` / `player2` variables, the spawn handler |
| 0x40db10 | `G_InitPath` | A map object's path (argument) sampled every 8 units along its Béziers: per sample the parameter, yaw and turn ([../game/entities.md](../game/entities.md), Paths) |
| 0x40e7e0 | `G_SpawnMapObjects` | Spawns the map objects whose row comes within the view's far edge; script, player, shadow, yaw, path, item, state, factors |
| 0x40cdc0 | `G_RunEntities` | Frees removed entities, moves each through its states (waiting / active / leaving), thinks each, then `G_TouchAll` |
| 0x40cd70 | `G_SetEntityState` | +0x1c for an entity and its children |
| 0x40c000 | `G_InActivationZone` | x within the map, back edge between viewNear + 80 and viewFar − 200, top above hmin |
| 0x40c090 | `R_InViewBounds` | The entity's sphere against the rendered bounds (0x2113794 … 0x2113960) |
| 0x40c560 | `G_TouchAll` | `G_TouchEntities` per unattached entity; multiplayer push-apart of the players |
| 0x40b730 | `G_AttachToParent` | An attached entity's world position and axes from the parent's tag (parent ECX, tag EAX, relative EBX) |
| 0x40b580 | `G_TagPosition` | A model tag's world position (scaled by +0x104 when > 0.01) |
| 0x40c750 | `G_EntityPhysics` | Ground / water height and normals, axes, world / old position; colour, scale, frame copies |
| 0x40ca00 | `G_ClipEntity` | The "in view" flag 0x8 (entity in EBX) |
| 0x40bd70 | `G_DrawHealthBar` | An enemy's health bar (max health > 150) |
| 0x40b280 | `G_RemoveEntity` | Flags an entity (and children) removed; stops its emitter |
| 0x40b940 / 0x40b990 | `G_Activate` / `G_Deactivate` | The active flag down the tree (`activate` / `deactivate`) |
| 0x41cee0 | `R_ProjectPoint` | A world point to window pixels (view-projection 0x2106278, viewport 0x21062f8 x / y / width / height from `GetViewport`) |
| 0x41cfd0 | `R_ProjectBox` | An entity's model box (× `bbox_scale`, through its axes) to a screen rectangle |
| 0x41d270 / 0x41d2c0 | `R_PointOnScreen` / `R_RectOnScreen` | The "in view" tests for points and rectangles |
| 0x417650 | `G_SegmentInRect` | A screen segment (last → this frame's point) against a rectangle; ≤ √0.5 px: its midpoint |
| 0x40d130 | `G_MoveAlongPath` | `MoveToNextWP`: distance along the path, position and yaw from the curve, waypoints and delays |
| 0x40cf20 | `G_PathPosition` | The position (x, y), yaw (EAX) and turn at a distance along a sampled path (entity ECX); returns the segment |
| 0x40d260 | `G_TurnToNextWaypoint` | `RotateToNextWP`: yaw towards the next point at the turn speed |
| 0x414c50 | `G_FindTarget` | `LockTarget`: the nearest living in-view enemy ahead of the entity's player |
| 0x413c50 | `G_PlayerInput` | The players' one-shot action bits, game over, the movement input (keys, mouse) |
| 0x413680 / 0x413780 / 0x413870 | `G_NextPowerUp` / `G_NextMissile` / `G_NextWeapon` | Cycle the player's current item to the next owned one |
| 0x413710 / 0x413800 | `G_UsePowerUp` / `G_UseMissile` | One of the player's current kind (EDX / ECX the player): at 0 left, on to the next kind; 1, or 0 if none |
| 0x4138f0 | `G_StartingUpgrades` | Both players' 9 upgrades from the row of the table at 0x48b3a8 for the start level (0x2219140, clamped 0 … 17); `p_weapon` = the last non-zero. Gulf Thunder: 0x412320, the table at 0x489bc0, start level 0x2216f88 clamped 0 … 23 (rows 5 … 23 alike). The tables are in the game repos (`AirStrikeTitle::mStartingUpgrades`) |
| 0x410dc0 | `G_NewGame` | Unless the start level (not 0) is the one the last `EndLevel` led to (0x49ddf4): both players' +0x158 / +0x15c / +0x160 = 2, 0, 0 and 0x49ddf4 = −1; then +0x158 → +0x98, +0x15c / +0x160 → +0x140 / +0x144; `G_StartingUpgrades`; then `G_RestartLevel` |
| 0x40e730 | `SL_EndLevel` | 0x49ddf4 = start level + 1; per player record: +0x158 lives, +0x15c score so far, +0x160 rating so far (score share × 0.5 + stars share); 0x54329b; the level's closing radio talk (0x4234b0); pause |
| 0x410e70 | `SL_GameOver` | The game-over flag 0x543299, 0x54329b, pause, the sound stopped (0x422880), the game-over menu (0x2111ac0) |
| 0x420e20 | `SL_CameraQuake` | Amplitude (0x20c5da4) = the argument, timer (0x2219148) 3, the shake's clock (0x20df108, camera + 0x60) 0 |
| 0x410bf0 | (in `G_Init`'s path) | The key bindings' bits in the player records (+0x04, 12 bytes each): 1, 0x400, 2, 0x100, 4, 0x200, 0x10, 0x20, 0x40, 0x80 for bindings 1 … 10 |
| 0x410cd0 | `G_RestartLevel` | Each level start: the difficulty's factors (0x49ded4 → the table at 0x49dee8), pause off, `p_action` 0, the players' level values, `G_StartLevel`, then the level's enemy count and total score 0 |
| 0x40da80 | `G_PathYaw` | The yaw from one point (EAX) towards another (ECX): acos of the normalised direction's x, mirrored for y < 0, − 90, into 0 … 360 |
| 0x416e40 | `AngleMod` | An angle into 0 … 360 by whole turns |
| 0x416dc0 | `VectorSetLength` | A vec3 (ESI) scaled to a length (argument) unless it is 0 |
| 0x417010 | `VectorToAngles` | A direction (ESI) to angles (EDI): (−pitch, 0, yaw − 90), each 0 … 360 before |
| 0x414d80 | `G_CameraQuake` | While `CameraQuake`'s timer (0x2219148) runs: yaw 2a·e^(−2t)·sin 24t, roll a·e^(−2t)·sin 12t, field of view + a·e^(−2t)·sin 18t (a 0x20c5da4, t 0x20df108); the timer down and the clock up by the frame time |
| 0x42f7c0 | `R_CreateDevice` (to confirm) | Direct3D 8's `CreateDevice` (0x42f971): software / hardware vertex processing, **no `FPU_PRESERVE`** (the FPU runs at 24 bits after it) |
| 0x4209b0 / 0x420c20 | `SL_RotateTo` / `SL_RotateToClamp` | The built-ins: yaw / pitch towards an entity in the caller's own axes; the clamped variant ([../game/entities.md](../game/entities.md)) |
| 0x420190 | `SL_Shoot` | The built-in: a weapon's missile from a tag, its flash attached there |
| 0x417250 | `AxisInverse` | A 3 × 3 inverse by cofactors (EAX into ECX), with a wrong element 7 (a6·a1 − a0·a8) |
| 0x415630 | `G_FindWeapon` | A weapon record by name, else "ERROR: Unknown weapon '%s'." and null |
| 0x4189e0 | `R_ModelBounds` | A model handle's (EAX) box: min into EDX, max into ECX; nothing for a handle out of range |
| 0x40b260 | `G_CountAttached` | The root of an entity (EAX) gets one more attached child (+0x14) |
| 0x430a20 | `R_SetupScene` | A view record (ESI; the camera + 0x28): viewport, projection (FovRH, near 4, far 2,000 or the fog's), view = translation × rotation, the world identity, then `R_SetupFrustum` and the scene |
| 0x41ca10 | `R_SetupFrustum` | GetTransform (0x431170: view, projection, viewport), view × projection into 0x2106278, the six planes (0x21061d8) |
| 0x431170 | `R_GetTransforms` | The device's view (0x21062b8) and projection (0x2106238) matrices and viewport (0x21062f8) |
| 0x41c800 | `MatrixMultiply4` | 4 × 4 product (EAX × ECX into EDX) |
| 0x41d310 / 0x41d360 | `R_SphereInFrustum` / `R_BoxInFrustum` | A sphere (EDX, radius argument) / a box (ESI min, EDX max) against the planes |
| 0x437c60 | `R_DrawTerrainNode` | The terrain tree walked against the frustum; visible leaves widen the bounds (0x2113794 …) and are drawn |
| 0x437f80 | `R_DrawTerrain` | Resets the bounds to ±99,999, then the tree from its root (0x2102e78) |
| 0x42fd30 | `R_SetFog` | The fog on (0x211289c), its near / far (0x2112fdc, 0x2113494) |
| 0x44d258 | `D3DXMatrixPerspectiveFovRH` | (statically linked D3DX) |
| 0x44ccc2 / 0x44c365 | `D3DXMatrixTranslation` / `D3DXMatrixMultiply` | (statically linked D3DX; by their arguments) |
| 0x44d134 | `D3DXMatrixRotationYawPitchRoll` | A jump through D3DX's processor dispatch (0x4995a0); named by its arguments |
| 0x4206b0 / 0x420840 | `SL_RadialDamage` / `SL_RadialDamagePlayer` | Area damage per second, × distance / radius |
| 0x4214a0 | `SL_PushPlayer` | The caller's player's helicopter pushed away from it |
| 0x421310 | `SL_Lightning` | (radius): a beam record (flags 0x1000, sort 3) and damage to each enemy in view within the radius in x / y; `wavegun_hit` (0x2106334) every 0.2 s of its effect timer |
| 0x401040 | `SL_Debug` | The `debug` built-in: an empty function (`ret`) |
| 0x420db0 | `SL_PlaceLight` | (position, colour, radius): `R_AddLight` (0x4305f0) |
| 0x420fd0 | `SL_TraceLine` | (from, to, touch bits): both points projected (0x41cee0); bits 0 → 0; TOUCH_PLAYER: each player's helicopter not dead whose screen rectangle the segment meets (0x417650) → its script block; exactly TOUCH_PLAYER → 0; else the live entities (newest first) not removed, in view, of side 2 (TOUCH_ENEMIES) or 5 (TOUCH_CIVILIAN), with health → the first hit's block; else 0 |
| 0x421180 | `SL_TraceLineDamage` | (from, to, damage): as SL_TraceLine by the caller's touch bits (+0x60), every hit damaged (`G_Damage`, no player); the entities: type 0, not FL_POINT_COLLISION, not dead (health not tested) |
| 0x421a90 | `SL_TerraMorph` | (position, map name): 0x41a670 |
| 0x41a560 | `R_FindMorphMap` | A morph map by name (64 records of 0x94 at 0x2103cd8, count 0x2103cd4): the extension cut (0x422c60), `.tga`, `R_LoadTGA`; kept only when 8 bits per pixel |
| 0x41a670 | `R_TerraMorph` | The map centred on the position's cell (x / 40 − width / 2, y / 40 − height / 2, truncated), rows as stored; each vertex inside the grid (with water 0x2103ca4: not below the water height 0x2103cb0) z += (pixel − 128) × (hmax 0x2102dc8 − hmin 0x2102dc4) / 255; only the z, nothing rebuilt |
| 0x41a1e0 | `G_TerrainHeight` | The terrain's z at (x, y): bilinear on the vertex grid (0x2102e5c, 12-byte vertices; columns 0x2102db8, rows 0x2102dbc, spacing 0x2102dc0) |
| 0x415290 | `G_ResetCamera` | The level start's camera: `g_map_pos` 32 or a checkpoint's row × 40, the camera mode's values (0x49db28, mode 0x49db68), speed factor 1 |
| 0x417ef0 | `R_ModelTag` | A model tag's origin and axes by name (`origin`: the zero vector 0x221914c, identity); "Tag '%s' not found in model '%s'" |
| 0x417170 | `MatrixMultiply` | 3 × 3 product (ECX × EAX into EDX) |
| 0x416eb0 | `AnglesToAxis` | Axes from angles in degrees (EDI angles, ESI axes) |
| 0x41a360 | `G_TerrainAxes` | (x, y, yaw; axes in EBX): up the normal of the terrain heights at (x ∓ 10, y + 15), (x, y − 25); forward the yaw + 90° along it; side forward × up (docs/game/entities.md, Think) |
| 0x41d530 | `G_WaterHeight` | Without water (0x2103ca4) `G_TerrainHeight`; else bilinear on the wave grid's z (0x2102e6c), 0 outside the map |
| 0x41d6d0 | `G_WaterAxes` | As `G_TerrainAxes` on `G_WaterHeight` |
| 0x41d4b0 | `G_KeepInView` | (ECX position, margin): x clamped between the left (0x21061e8) and right (0x21061d8) frustum planes at its y and z, by the margin |
 The camera (0x20df0a8); viewNear (0x20df0fc) = `g_map_pos` − 64, viewFar (0x20df100) = `g_map_pos` + 1,000 |

Entity globals: 0x4c2278 the pool (1,024), 0x5432c8 the map objects (0x20 bytes), 0x5c32c8 their count, 0x543278 /
0x4c2274 the next to spawn, 0x54329a intermission level, 0x543298 paused, 0x2219145 multiplayer, 0x5432c0 the level's
enemy count, 0x5432c4 its total score, 0x49dee0 `g_score_factor`, 0x20c5ad0 the player records (0x164 bytes each),
0x49ded0 the player count.

Script globals: 0x2106310 the current thread, 0x2106314 `other`, 0x2106318 / 0x210631c / 0x2106328 `cb_parm1` /
`cb_msg` / `cb_parm2`, 0x2106320 `self` (the entity's script block, entity + 0x84), 0x2106324 the built-ins' argument
pointer (the thread's slots), 0x210632c the return value, 0x2106330 the latent done flag. The built-ins are the table's
functions (0x41f290 … 0x421ba0), not named one by one here.
| 0x416d40 | `VectorNormalize` | Normalises a vec3 (ESI); returns the length |
| 0x416c50 | `PerpendicularVector` | A unit vector perpendicular to ECX into EAX |

### Renderer ([../game/rendering.md](../game/rendering.md))

| Address | Our name | What it does |
|---|---|---|
| 0x42f620 | `R_DeviceDefaults` | Lighting off, solid fill, cull clockwise, per stage linear min / mag and the mip filter by config.ini's TextureFilter (0x49f8c4: 0 point, else linear); with fog (0x211289c): table linear fog, colour 0x22191bc, start 0x2112fdc, end 0x2113494 |
| 0x430e00 | `R_BeginFrame` | Empties the eight draw lists; clears the depth only |
| 0x430740 | `R_AddEntity` | A 0xa8-byte record (EAX) into its list by type and sort: models sort 2 → 0x2168420 (128), sort 3 → 0x219d388 (256), else 0x2182820 (512); sprites → 0x216d820 (512); marks → 0x2197ea0 (128) |
| 0x42fb50 | `R_SetBlendMode` | ESI 0 … 4, cached in 0x49e6fc: none; alpha; one / one (fog black); dest colour / zero, a multiply (fog white); dest colour / src colour (Direct3D's blend 1 is ZERO, 2 ONE) |
| 0x4359d0 | `R_SetTexture` | A texture handle (EAX; 0 none; records of 0x8c bytes at 0x21d31c0, the Direct3D texture at +0) on stage EDX |
| 0x435ad0 | `R_StageTexture` | Stage 0 texture × diffuse for colour and alpha, coordinates set 0; stage 1 off |
| 0x435a30 | `R_StageColor` | Stage 0 the diffuse colour alone (SELECTARG2), alpha off |
| 0x437f80 | `R_DrawTerrain` | Fog colour, blending off, Gouraud, the terrain tree (0x437c60), flat again |
| 0x437c60 | `R_DrawTerrainNode` | The terrain tree: leaves in the frustum (0x41d360) widen the visible box (0x2113794 …); per leaf the water's waves (0x41d8d0), its colours lit (0x41a7d0), stages (0x4362a0), strips streamed as 32-byte vertices; then the leaf's tiles (0x4377d0) |
| 0x41a7d0 | `R_LightTerrainLeaf` | Per visible leaf each frame before its draw (was read as its textures): the 9 vertex rows' colours (0x2102e60) = the sunlight (0x2102dd0) + each dynamic light within its radius facing the normal (0x2102dcc): (r − d) / r × (0.7 n · t̂ + 0.3) × a spot's cone, × colour × 255, at most 255, truncated ([../game/rendering.md](../game/rendering.md), Terrain) |
| 0x41d8d0 | `R_WaterWaves` | With water (0x2103ca4), per visible leaf before its draw: the water vertices' z (0x2102e6c) = the water height 0x2103cb0 + (sin(0.75 row + time) + sin(column + time)) × 0x2103cb4 (16, stored at 0x41bea8: also the alpha's depth, 0x41bb60) × the vertex's alpha × 0.5 (the row's factor 6 × 0.125, `time` 0x49f924) (alpha < 0.0001, the first or last row: the terrain's z, normal up); normals (0x2102e70) from the neighbours; the colour (0x2102e74) the sun on them + ambient |
| 0x4377d0 | `R_DrawTerrainTiles` | A terrain block's tiles (+0x14 count, +0x18 records of 0x34 bytes): blend mode 1, depth writes off, z-bias 1; per run of one texture `R_StageTexture` and a triangle list, (i2, i3, i0), (i0, i1, i2) per tile with the terrain's positions (0x2102e5c) and colours (0x2102e60, alpha 255), v flipped; depth writes on, z-bias 0 after |
| 0x430280 | `R_DrawSkidMarks` | Blend mode 1, depth writes off, z-bias 3, Gouraud; 0x4300e0 per listed record (0x21a7bc8, count 0x2113074) |
| 0x4300e0 | `R_DrawSkidMark` | A skid mark record (EDI; [../game/entities.md](../game/entities.md), Skid marks): its texture (+0x1c), a strip (kind 4) of each point's edges (+0x14, +0x28), white with alpha 1 − (age − 5) / 5 clamped (0 past 10), u 0 / 1, v the point's length (+0x04) / the width (+0x28) |
| 0x414850 | `G_RunSkidMarks` | After `G_RunEntities`: frees the records of freed entities without points, ages the points, drops those 10 s old, lists the records for the draw (64), adds or moves the newest point beside the entity |
| 0x435970 | `R_DrawParticleSystems` | Depth writes off; 0x435070 per running instance ([../game/particles.md](../game/particles.md)) |
| 0x435070 | `R_DrawParticleSystem` | One instance: its blend, RF_NODEPTHTEST, the texture (BLEND_FILTER added), a quad per living particle by `coords` and `draw_mode` (the body Ghidra drops as unreachable; read in the assembly) |
| 0x419740 | `PS_Start` | An instance (definition in EAX, position ECX, oriented on the stack): texture or texture_set pick; EMIT_ONCE emits all, else a ring of rate × life + 4 dead particles |
| 0x4196f0 | `PS_Alloc` | An instance from the pool (free list 0x20e454c) to the end of the running list (0x20e5550) |
| 0x419960 | `PS_Emit` | One particle (record on the stack, instance EAX, definition EBX): nine rand() draws |
| 0x4198f0 | `PS_Place` | The holder's position (EDX) and axes (ECX) into the instance; the first time also the emission's start |
| 0x419cd0 | `PS_Run` | One instance's frame (EDI): emission, the particles' motion, fade, frames, ageing; frees it when done |
| 0x40bbc0 | `PS_Damage` | A particle's damage (position EAX, touch EDX, amount on the stack): projected (0x41cee0); TOUCH_PLAYER every helicopter whose screen box holds it, else the first live entity in view with health of side 2 / 5 by the touch bits; `G_Damage` (entity EBX, player −1) |
| 0x417330 | `R_InitSineTable` | 450 floats of sin(i°) at 0x20e1d70 (cos at 0x20e1ed8) |
| 0x40b940 / 0x40b990 | (see `G_Activate`) | Also restart / stop the entity's emitter |
| 0x438860 | `R_DrawWater` | The phase += dt π / 10; blend 1, 0x436440's stages, Gouraud, 0x438650 per visible leaf |
| 0x438650 | `R_DrawWaterLeaf` | A block's water strips (+0x0c count, +0x10 records: count, indices): positions 0x2102e6c, alpha 0x2102e74 × the water value 0x2103cb8 (its colour the waves' lighting, unused by the stages), detail coordinates 0x2102e68 |
| 0x436440 | `R_WaterStages` | Shine (0x2103cac) stage 0 × 2 drifting, water (0x2103ca8) stage 1 BLENDTEXTUREALPHA × 1.5 drifting; one stage without 0x2219147 (two texture stages, from the caps' MaxSimultaneousTextures) |
| 0x433e60 | `R_EnvMapCoords` | Per (absolute) normal its direction through world × view, × 0.5 + 0.5, into 0x21c6f38 |
| 0x435e70 | `R_EnvMapStages` | By the env mode (stack): GLITTER skin + map, CHROME map with the skin blended over, QUAD the map turned by the clock 0x49f924 × 30°; skin (ESI), map (EDI) |
| 0x4305f0 / 0x430670 | `R_AddLight` / `R_AddSpotLight` | A dynamic light record (0x34 bytes at 0x2197820, 32 at most, count 0x2112b8c): position, colour, radius; a spot's direction (0x2219364) and cos(angle × 0.5°), cos(angle × 0.4°) |
| 0x417120 | `VectorByAxes` | A vector (ECX) through axes (EAX) into EDX: x · row 0 + y · row 1 + z · row 2 |
| 0x4309b0 | `R_Draw2D` | The 2D layer: 0x430880, fog off, each record of 0x54 bytes at 0x2114420 (count 0x21133fc) by 0x42e1c0; fog on again with the level's |
| 0x430880 | `R_Setup2D` | Viewport 0, 0, 0x49f878 × 0x49f87c, depth 0 … 1; projection orthographic off-centre 0 … 800 × 600 … 0, z ±99,999; view and world identity; depth test off |
| 0x42e1c0 | `R_Draw2DQuad` | A 2D record: x, y (−0.5 each: pixel centres), w, h, two texture rectangles (+0x10, +0x20; v up), +0x30 the texture handle (−1 a line from x, y to w, h; −2 a rectangle outline; 0 a filled quad), +0x34 a second texture (both stages, 0x435bf0), +0x38 … +0x44 colour (r, g, b, a), +0x48 angle (degrees, about the centre through the world matrix), +0x4c blend mode; a 4-vertex strip ([../game/hud.md](../game/hud.md)) |
| 0x4362a0 | `R_TerrainStages` | Stage 0 texture × diffuse; stage 1 detail with ADDSIGNED / MODULATE2X / MODULATE by the caps' TextureOpCaps (0x219d340), coordinates set 1 |
| 0x433f40 | `R_DrawModel` | A model record ([../game/rendering.md](../game/rendering.md), Models); 0x1000 → 0x433260, 0x4000 → 0x4336f0; a flat model (+0xa0 clear) is its skin alone, the environment map only for a smooth one (Gouraud) |
| 0x433260 | `R_DrawLightning` | A beam from the record's +0x18 to +0x24: two crossed quads 16 wide, `gfx\lightning2.tga` (0x4c2038) scrolled by `time`, additive, no depth test |
| 0x4336f0 | `R_DrawLine` | A white line from +0x18 to +0x24, depth test off (render flag 0x4000: set by nothing) |
| 0x433800 | `R_LightModel` | The ambient cube (six colours from the ambient 0x2103c98, the sun's colour 0x2103c8c × its direction 0x2103c80 in the model's axes, the dynamic lights) and each normal's colour into 0x21cef34 |
| 0x4180a0 | `R_ModelNormalAxes` | Per normal (model +0xc0, count +0xbc) three cube faces and weights into +0xc4 |
| 0x42ff70 | `R_DrawMarks` | Depth writes off, z-bias 2, each mark record: its blend, skin, 0x4331f0 with its colour |
| 0x430440 | `R_DrawShadows` | Blend mode 3, depth writes off, z-bias 4, the main (with a model) and sort-2 lists' shadows (+0x9c): kind 4 0x430340, 7 0x433180 / 0x432b80, else the mark at +0xa0 |
| 0x4331f0 | `R_DrawMarkRecord` | A mark record (EDI) with one colour (EBX) into the streamed buffer, a triangle list |
| 0x4311e0 | `R_AllocMark` | A mark record |
| 0x431ef0 | `R_BuildMark` | A mark from an axis-aligned box over the terrain's cells (0x431240 per triangle); the cell ranges' row-end clamp sets the column end (a slip) |
| 0x431240 | `R_ClipMarkTriangle` | A terrain triangle (EAX) clipped to the box, fanned into 0x21c0f08 with u, v across it |
| 0x432120 | `R_ShadowMark` | A projected shadow's mark: the shadow's box + the record's position (0x431ef0) into the record's +0xa0 |
| 0x432b80 | `R_DrawPlanarShadow` | The shadow's box turned by the yaw at the position, its edge planes, the cells (0x432180 per triangle), drawn |
| 0x432180 | `R_ClipShadowTriangle` | A terrain triangle clipped to the four edge planes (0x21c6f08), u, v from the edges |
| 0x433180 | `R_DrawShadowPlanar` | The map's texture and 0x432b80 for a main-list record |
| 0x430340 | `R_ShadowTextureMatrix` | Kind 4: a texture matrix from the record; draws nothing |
| 0x41a0f0 | `R_RegisterShadow` | (mode, model, skin; angle in EAX for modes 1 … 3): found by model, skin, angle, else made (0x4366f0); "Too many shadowmaps." past 0x1000 |
| 0x41a1a0 | `R_FreeShadows` | The level's shadow records and textures freed (count 0x20fedb0) |
| 0x4366f0 | `R_MakeShadowMap` | The silhouette along the sun or straight down into the render target, + 0x99 grey, filtered into the map ([../game/rendering.md](../game/rendering.md), Shadows) |
| 0x42fe80 | `R_DrawSprites` | The view matrix's columns as the sprites' axes (0x21a7b88), cull none, `R_DrawSprite` (0x4371e0) per sprite record |
| 0x4371e0 | `R_DrawSprite` | One sprite record ([../game/rendering.md](../game/rendering.md), Sprites): depth flags, blend, skin, the frame grid's cell, the world matrix by type, a 4-vertex strip |
| 0x42f070 | `R_LockStream` | Locks room in the streamed vertex buffer (count, primitive kind: 3 list, 4 strip, 5 fan), discarding when full |
| 0x42f0f0 | `R_DrawStream` | Unlocks the streamed vertex buffer (0x22191a8), sets its format (0x242) and stream, draws by the primitive kind (0x22191ac: 0 points … 3 list, 4 strip, 5 fan) from the vertex count (0x2112af4) |
| 0x44ce6d / 0x44cc32 | `D3DXMatrixRotationZ` / `D3DXMatrixScaling` | (statically linked D3DX; through its processor dispatch 0x450485, defaults at 0x4995e8) |
| 0x20e4510 | (global) | The view matrix's 3 × 3 columns as rows, set by `R_SetupScene` (the sprites' axes) |
| 0x219d2b0 | (global) | The device's caps (D3DCAPS8); 0x219d344 MaxTextureBlendStages |

### HUD ([../game/hud.md](../game/hud.md))

| Address | Our name | What it does |
|---|---|---|
| 0x40acc0 | `G_LoadComic` | From `G_StartLevel` (0x40e216): the loading bar's progress (0x4c2034) 0; by the start level (0x2219140) above 12 the comic 3, above 6 the comic 2, else 1: `gfx\ui\comix\loading<n>_<column 1 … 3>_<1, 2>` (no extension; 0x438550, no mipmaps) into 0x4c205c … 0x4c2070 |
| 0x40adf0 | `G_DrawLoading` | Redrawn as the loading goes on (`G_LoadParticles` and the others advance 0x4c2034): `R_BeginFrame`; a black fill 800 × 600; unless 0x54329a (the menus' background level), white, the three columns opaque: (267 × c, 135) 267 × 264 UV (1/512 … 0.998) and (267 × c, 399) 267 × 66 UV (1/512, 1/128) … (0.998, 0.992); the bar orange (0xa0ff): its outline (type −2) (340, 500) 200 × 10, its fill 200 × the progress; "Loading" at (260, 496) orange; drawn and shown at once |
| 0x40ac80 | `HUD_Draw` | In `G_Frame` after the updates: unless an intermission (0x54329a) or the level's end / game over (0x54329b): 0x407ab0, then 0x408b00 in multiplayer (0x2219145) else 0x407d20, then 0x406f80 |
| 0x407ab0 | `HUD_DrawLevelName` | From the level clock 0x49f90c ≥ 1: the level's name (record 0x543288 + 0x10) typed at 8 a second (0x2219424 the last typed; `sounds\type.wav` 0x4c2040 per character but a space), shown 3 s more, faded in the next; centred at y 500, shadow at + 2, 502 |
| 0x407d20 | `HUD_DrawPanels` | Player 1's lives (at most 10), health bar (clamps the helicopter's health to +0x70), weapon panel, missile panels, score, power-up panels |
| 0x408b00 | `HUD_DrawPanels2P` | Multiplayer's panels: player 1 (record 0x20c5b64, helicopter 0x20c5ad0) down the left, player 2 (+0x164, helicopter 0x20c5c34) mirrored down the right (negative widths, culled); score digits right-aligned at 200 / from 600; counts right-aligned at 80 / 780 (missiles, double 0x48f360) / 782 (power-ups, 0x48f350) |
| 0x406f80 | `HUD_DrawMessage` | The message 0x49f9fc for 3 s (timer 0x4c2024), faded in the last; centred at y 555, shadow 557. Set only by the cheat codes (0x407130 …: `invulnerability`, `igonnaliveforever`, `showmetheweapons`, `moremoreweapons`, `glitteringprizes`, …) |
| 0x40b1c0 | `HUD_DrawFade` | A full-screen quad in 0x4c2030 with alpha 0x4c204c while it is above 0: nothing sets it (dead) |
| 0x40aa40 | `HUD_DrawStats` | Developer counters under config.ini's [Debug] flags: ShowFPS (0x49f8d8) "FPS: %3i" at (20, 200) white (the count by 0x40a9e0), then ShowTris (0x49f8dc), ShowTexBinds (0x49f8e0), ShowCounters (0x49f8e4) as label at x 20 and number at x 150, 25 apart |
| 0x40a9e0 | `HUD_CountFrames` | The FPS count: frames counted (0x4c2054) while 0x4c2050 gathers the frame time (0x49f920); past 0.5 s, 0.5 off and the shown rate 0x4c2058 = twice the count |
| 0x42b3c0 | `UI_Frame` | With a menu open (0x2111e5c): its fades, the cursor, the menu's draw (+0x120, else 0x426570), then `R_Draw2D` and the lists emptied |
| 0x4077b0 | `HUD_Init` | Loads `menu\cursor_1.tga` / `cursor_2.tga`, `gfx\ui\mainbar2.tga` (0x4c202c), `life.tga` (0x4c2074), `weapons.tga` (0x4c203c), `missiles.tga` (0x4c2044), `items.tga` (0x4c2028), `gfx\mc_cur.tga` (0x4c2048) with 0x438550; `gfx\lightning2.tga`; `sounds\type.wav` |
| 0x42b1f0 | `UI_Init` | The cursor scale, the menus' textures (`gfx\ui\font.tga` 0x21115e4, `font_alpha.tga` 0x2111864, the logo set, `interface.tga` 0x2111abc, `snow.tga`) and sounds (menu1 0x2111a24, menu2 0x2111d2c) ([../game/menus.md](../game/menus.md)); the sheet for characters from 0x80 (0x2111c94) is never loaded |
| 0x415d20 | `MainWndProc` | The window's messages: activation (pause, BASS), mouse move / buttons / wheel, keys ([../game/menus.md](../game/menus.md), Input) |
| 0x4110f0 / 0x4110a0 | `G_KeyEvent` / `G_CharEvent` | A key down or up (EBX the key): the menus first, else Escape pause menu, P / Pause, F5 … F9, the bindings |
| 0x411390 | `UI_MouseMove` | The mouse × 800 / width into 0x5432a4 / 0x5432a8, then `UI_UpdateFocus` |
| 0x42acf0 | `UI_ItemAtMouse` | The first enabled item whose box (edges inclusive) holds the mouse, −1 if none |
| 0x42ab90 / 0x42af60 | `UI_KeyEvent` / `UI_DefaultKey` | A key for the current menu (its +0x124 or the default); the default: pop, focus steps, Return / click activation |
| 0x42ae90 | `UI_FocusNext` | Nothing focused: the first enabled item; else the next enabled one round the end |
| 0x42b8c0 / 0x42b890 / 0x42b610 | `M_MainMenuFrame` / `M_MainMenuKey` / `M_MainMenuBackdrop` | The main menu's frame, key handler and logo backdrop |
| 0x417b60 / 0x417a90 | `R_Add2DTexels` / `R_Add2DLogo` | A 2D record from a texel rectangle; the two-texture logo record (logo + clouds, op 2) |
| 0x435bf0 | `R_Set2DTwoStages` | The 2D layer's two-stage state (stage 1 op by the record's +0x50) |
| 0x42b2c0 | `UI_PushMenu` | The menu (EAX) pushed and made current (stack 0x2112698, count 0x2219180, at most 16); clock and fades reset; focus from the mouse ([../game/menus.md](../game/menus.md)) |
| 0x42b340 | `UI_PopMenu` | The current menu popped; the one below current |
| 0x42b950 | `UI_BuildMenus` | The main menu's six text buttons (Start Game, Top Scores, Options, Information, Credits, Quit), then the other menus (0x422cb0) |
| 0x42b7c0 | `M_MainMenuEvent` | The main menu's handler (item, event 1 = activated): by id, the submenus; 6 quits |
| 0x42adb0 | `UI_AddItem` | An item (ECX) added to a menu (EAX; at most 64) and set up by type |
| 0x426570 | `UI_DrawMenu` | The default menu frame: each item drawn by type (or its +0x48 override), then the focused item's tooltip after 1 s |
| 0x42ac00 | `UI_UpdateFocus` | The item under the mouse (0x42acf0) focused: the old one unfocused (handler event 3), the new one flagged and told (event 2) |
| 0x423e40 / 0x423f00 | `UI_SetupButton` / `UI_DrawButton` | Type 9, the text button: width from the label; the slide-in from the screen's bottom and the three-piece frame |
| 0x42ad40 | `UI_PlaceItem` | An item's mouse box (+0x28 … +0x34) from x, y, the width (EAX) and height (EDI): 0x4000 centred, 0x2000 right-aligned, else from x |
| 0x423e00 | `UI_DrawLabel` | Type 0, a text label (setup in `UI_AddItem`: 10 × the label's length by 16): the label with the item's flags, grey / orange / green |
| 0x426ae0 | `UI_DrawPanel` | A dialog: x, y, w, h, fade (stack), title (EDI); snow.tga multiplied in, the frame from interface.tga sliding in, cables to the screen's edges, the title's tab ([../game/menus.md](../game/menus.md)) |
| 0x428090 | `M_BuildQuitMenu` | The quit confirmation (0x2111390): YES (1) and NO (2) labels; frame 0x428000 (question, items, the "Confirm Exit" panel, the main backdrop), items' handler 0x427fb0 (YES: 0x40e660, 0x421ce0, 0x406c70 when 0x2219144, then WM_CLOSE; NO: pop) |
| 0x406c70 | `G_SaveGameBin` | Writes `game.bin` (the profiles 0x49df60, the top scores, 0x49ddf4 …, XORed with a random key, CRC-16 checked) |
| 0x42d8b0 | `M_BuildStartMenu` | The start-game menu (0x21137a0): a list (type 5, likely the profiles), Difficulty / Game mode (type 6), a type 8, Back / Next; frame 0x42d840, items 0x42d7b0 (to read) |
| 0x4069e0 | `G_LoadBin` | Reads `game.bin` (version 1.0, a key, the CRC-checked XORed tables: top scores, helicopters, levels, the last game) |
| 0x424800 / 0x424bb0 / 0x4248a0 | `UI_SetupList` / `UI_DrawList` / `UI_ListKey` | Type 5, a list with a scrollbar ([../game/menus.md](../game/menus.md)) |
| 0x425020 / 0x425250 / 0x425100 | `UI_SetupCycler` / `UI_DrawCycler` / `UI_CyclerKey` | Type 6, a value cycler; every key goes to it while focused |
| 0x42d7b0 | `M_StartMenuEvent` | The start-game menu's items: Back, Game mode, Next (0x4297d0) |
| 0x4297d0 / 0x429530 | `M_OpenChooseHelicopter` / `M_BuildChooseHelicopter` | grid.tga, Choose Helicopter (0x2111f90) built and pushed; AL: in a game |
| 0x4291f0 / 0x428fb0 / 0x428f10 | `M_ChooseHelicopterFrame` / `M_ChooseHelicopterEvent` / `M_ChooseHelicopterPreview` | Its frame (grid, preview, bars), its items (start, arrows, player), the preview entity |
| 0x423d90 / 0x423ca0 | `M_BuildCredits` / `M_CreditsFrame` | The credits |
| 0x429800 | `M_BackEvent` | Id 1 pops (the credits' Back) |
| 0x42e0d0 / 0x42deb0 / 0x42de60 | `M_BuildTopScores` / `M_TopScoresFrame` / `M_TopScoresEvent` | The top scores (0x21141c8) |
| 0x42a880 / 0x42a7b0 / 0x42a6e0 / 0x429820 | `M_OpenInformation` / `M_BuildInformation` / `M_InformationFrame` / `M_InformationKey` | The information pages (0x21121e8); the pages' draws 0x429890, 0x429950, 0x429bd0, 0x429df0, 0x429f60, 0x42a1e0, 0x42a2e0, 0x42a550 (`M_InfoPage1` … `M_InfoPage8`) |
| 0x42cd30 / 0x42c8d0 / 0x42c860 / 0x42c700 | `M_OpenOptions` / `M_BuildOptions` / `M_OptionsFrame` / `M_OptionsEvent` | The options (0x2113240) |
| 0x42c3d0 / 0x42c4a0 | `M_OptionsValues` / `M_OptionsApply` | The options' values from the settings; Apply (to read) |
| 0x424300 / 0x4245a0 / 0x424370 | `UI_SetupSlider` / `UI_DrawSlider` / `UI_SliderKey` | Type 7, a slider |
| 0x423ac0 / 0x423a00 / 0x423930 / 0x4236d0 / 0x423630 | `M_BuildControls` / `M_ControlsFrame` / `M_ControlsKey` / `M_DrawBindingRow` / `M_ControlsCapture` | Configure Controls |
| 0x423560 | `UI_KeyName` | A key code's name ("???", digits, letters, NumPad%i, F%i, Joy%i, the table 0x49d198, 0x%x) |
| 0x42c690 | `M_BindMouseButton` | Mouse Control's button bound to an action in player 1's bindings, cleared from the rest |
| 0x401b90 | `Sys_ReadSettings` | config.ini's keys and defaults (the bindings' fallbacks for both players) |
| 0x42aa20 / 0x42a9e0 / 0x42a9a0 / 0x42a8c0 | `M_BuildPause` / `M_PauseFrame` / `M_PauseKey` / `M_PauseEvent` | The pause menu |
| 0x427f40 | `M_LevelDone` | The level's helicopter and the next level opened; the game's end or Mission Complete |
| 0x427db0 / 0x427b60 / 0x427b30 / 0x427a20 | `M_BuildMissionComplete` / `M_MissionCompleteFrame` / `M_MissionCompleteKey` / `M_MissionCompleteEvent` | Mission Complete |
| 0x414540 | `G_CarryOver` | Per player: the saved score, rating and lives updated (Next, Game Over's Quit) |
| 0x4145d0 | `G_Rank` | A rating's rank index (thresholds 0x49e654; the cheat flag: 0) |
| 0x428db0 / 0x428b90 / 0x428b60 / 0x428ac0 | `M_BuildGameOver` / `M_GameOverFrame` / `M_GameOverKey` / `M_GameOverEvent` | Game Over and its comic |
| 0x4289c0 / 0x428430 / 0x428190 / 0x428140 | `M_BuildGameDone` / `M_GameDoneFrame` / `M_GameDoneKey` / `M_GameDoneEvent` | The game's end: its comic, Continue ([../game/menus.md](../game/menus.md)) |
| 0x4281c0 | `M_GameDoneText` | The game's end's text typed ("Congratulations!" …), the tail of 0x428430 |
| 0x4234b0 / 0x4231b0 / 0x423050 | `M_OpenTalk` / `M_TalkFrame` / `M_TalkKey` | The levels' radio talk (0x21104d0; the table 0x49d530: level × 2 + end, (speaker, text) pairs; portraits2.tga); docs/game/menus.md |
| 0x4079c0 | `M_DrawHelicopterPreview` | Choose Helicopter's 3D preview: its own viewport and the entity drawn |
| 0x438550 | `R_RegisterTextureNoMips` | `R_RegisterTexture` with one mip level |
| 0x417970 | `R_SetColor` | The current 2D colour (0x20e4500, four floats) from EAX (0xAABBGGRR); the stack byte 0: alpha 1 |
| 0x417910 | `R_ColorToFloats` | EAX (0xAABBGGRR) into four floats at ECX |
| 0x4179f0 | `R_Add2DQuad` | A record (texture EDX; x, y, w, h, u0, v0, u1, v1, blend, angle on the stack) in the current colour; at most 4,096 |
| 0x417c60 | `R_Add2DPicture` | A record at x, y (stack, int) of the texture's size (EDX, its record's +0x80 / +0x84), its rectangle inset by half a texel; the blend |
| 0x417d50 | `R_Add2DFill` | A filled record (texture 0): x, y, w, h, colour, blend |
| 0x425d50 | `R_DrawText` | Text (EAX, flags ECX: 0x4000 centred, 0x2000 right-aligned, 0x10000 `{` `}` white markup): x, y, colour (alpha 1); 30 × 15 cells of font.tga, additive, the advance from 0x49cc50 |
| 0x426230 | `R_DrawTextShadow` | The same layout on font_alpha.tga, alpha-blended in the colour's alpha |
| 0x4263e0 | `R_DrawDigits` | Text (EAX) at x, y, scale: whole 32 × 16 cells × scale of font.tga, additive, 14 × scale apart |
| 0x42b8c0 | (the main menu's frame, its text) | After 0x422eb0, the backdrop (0x42b610), the items (0x426570 on 0x21128a0), then Settings.xml's version (0x22192a4) at (20, 580) flags 0x1000 and copyright (0x22192c0) at (780, 580) flags 0x2000 (right), both 0x808080, each only when not empty |

### Intros and Settings.xml ([../game/intro.md](../game/intro.md), [../formats/settings-xml.md](../formats/settings-xml.md))

| Address | Our name | What it does |
|---|---|---|
| 0x41e130 | `Settings_Parse` | Settings.xml's tree: CheckCD, PostScores, Demo (Purchase, NagScreen), Info (version 0x22192a4, copyright 0x22192c0: std::strings), AtExit, Intros (BuiltIn 0, Image 1 with BackColor, Video 2: records of kind, name, colour into the list 0x22192fc), Logotypes (Image: name, x, y, invertAxisX / Y into 0x2219308) |
| 0x410530 | `G_StartIntros` | The brightness kept (0x54328c) and 0.5 meanwhile; with intros allowed (0x49f8fc): per Settings intro an `IntroPageDivoGames` (BuiltIn named DivoGames, 0x410b80) or `IntroPageImage` (Image; Video none), then `IntroPageStory1` … `4`, into the page list 0x22191d4; none: the menus at once (0x410cd0) |
| 0x410850 | `G_IntroFrame` | The page's clock (+0x20) += the speed (0x543290) × the frame time (0x49f920); its done (vtable +8) → the next page, whose init (+4) sets the speed 1 (a failed init skips it); past the last: 0x4104b0, BASS stopped, the brightness back, the menus (0x410cd0); then the page's draw (+0xc) in a 2D frame (0x430e50, 0x4309b0, 0x431110) |
| 0x4110f0, 0x416041 | (the key and the click in the intros) | With the intros on (0x4c2023): the speed × 4 |
| 0x4218b0 | `SL_ShowTutorialHint` | The script's string argument (its strings + the offset) to 0x42dd20; no ShowHints check (the "?" help items' touch, `scripts\items\help\*.scr`) |
| 0x42dd20 | `M_ShowTutorialHint` | The pause on (0x543298); the text split at `^` into lines of 64 bytes (16 at most, 0x2113dc8, count 0x211276c), the widest's width (0x49cc50's advances, `{` `}` skipped) into 0x211214c; a justification per line computed into 0x2113cf0 … (overwritten by 0x42dc10's build: unused); the menu built and pushed (0x42b2c0) |
| 0x42dc10 | `M_BuildTutorialHint` | The menu 0x2113bc8 (frame 0x42db70, keys 0x42db30): the panel max(w + 40, 360) × max(18 lines + 60, 160) centred (0x21125fc, 0x21121e4, 0x2112564, 0x2112694); "  Ok  " (type 9, id 1, centred, (400, 520), handler 0x42daf0) |
| 0x42db70 / 0x42db30 / 0x42daf0 | `M_TutorialHintFrame` / `M_TutorialHintKey` / `M_TutorialHintEvent` | Once faded in the lines centred at x 400 (flags 0x14000: centred, markup), the block centred in the panel, 18 apart, orange; the "Tutorial Tip" panel (0x426ae0); `UI_DrawMenu`. Return, Escape, Space or Ok: the pause off, both players' p_action (0x20c5cc0, 0x20c5b5c) cleared, popped |
| 0x411c10 | `G_RegisterObjectType` | An object type's model, skin, environment map, script and attachments (recursive) registered once a level (its flag in 0x20c52d0, 2,048 bytes) |
| 0x40ed10 / 0x40ed40 / 0x40ed60 | `IntroPageDivoGames_Init` / `IntroPageDivoGames_Done` / `IntroPageDivoGames_Draw` | gfx\logo.tga (R_RegisterTexture), the clock from −0.5; done past 8; white, the symbol (u 0.7 … 1) at (400 − 52f, 166) 104f × 268 for f = min(c / 2, 1); from 2 the lettering (322, 180) 164 × 52 (0.01, 0.8 … 0.64, 1) and (318, 232) 164 × 204 (0.01, 0 … 0.64, 0.8), alpha (c − 2) / 2 until 4; past 7 white at alpha c − 7 |
| 0x40f1e0, 0x40f280 / 0x40f000 / 0x40f020 | `IntroPageStory1_Init`, `IntroPageStory2_Init` / `IntroPageStorySimple_Done` / `IntroPageStorySimple_Draw` | Story1 starts music\track02.mo3 (0x422880, BASS stopped first); eight pieces `Frame#<n>_<row>_<column>` (0x438550) at (256 column, 150 + 256 row) on black, opaque; from 0 to 2 the fade colour (+0x48: Story1 and 2 white) at alpha (2 − c) / 2, from 5 the other (+0x4c: Story1 white, Story2 black) at (c − 5) / 2; done from 7 |
| 0x40f310 / 0x40f3f0 / 0x40f410 | `IntroPageStory3_Init` / `IntroPageStory3_Done` / `IntroPageStory3_Draw` | Sixteen pieces; the top four (3_1_0_*) at y (1 − c / 2) × 200 to 2 s then 0, black over them at (2 − c) / 2; groups fading in by alpha over a second: at 3 s 3_2_* (0, 162) (256, 162) (0, 418) (256, 418), 5 s 3_3_* (190, 147) (446, 147), 10 s 3_4_* (472, 100) (728, 100) (472, 356) (728, 356), 12 s 3_5_* (264, 384) (520, 384); from 18 black at 1 − (20 − c) / 2; done from 20 |
| 0x4100b0 / 0x410140 / 0x410160 | `IntroPageStory4_Init` / `IntroPageStory4_Done` / `IntroPageStory4_Draw` | 4_1_* at (256 column, 90 + 256 row), black over them at (2 − c) / 2; from 3 4_2_0_0 (39, 120) and 4_2_0_1 (295, 120) fading in over a second; from 9 black at 1 − (11 − c) / 2; done from 11 |

### Sound ([../game/sound.md](../game/sound.md))

| Address | Our name | What it does |
|---|---|---|
| 0x401b90 | `Sys_LoadSettings` | `config.ini`: … `[Sound]` SfxVolume (0x49f8d0, default 0.5), MusicVolume (0x49f8d4, 0.5), Sound3D (0x49f8cc, 0) |
| 0x4224f0 | `S_SetVolumes` | (sfx, music): BASS's global volumes, × 100 (music × 50 with Sound3D), truncated |
| 0x422af0 | `S_RegisterSound` | (name ESI, 2D byte): the sample's index (0x2107340, 0x48 bytes, 511 at most); 2D max 1, else max 4 (Sound3D: 3D, override the oldest, distances 400 / 700) |
| 0x422a90 | `S_FindSound` | A registered name's index, else 0 |
| 0x406440 | `F_LocateForBass` | A path's archive and offset (the first pak that has it), else the loose `data\` path |
| 0x422a50 | `S_StartSound` | (index EAX): a channel of the sample played as it is |
| 0x422950 | `S_StartSoundAt` | (index ECX, entity EAX, loop BL): 2D / no entity: as S_StartSound; else one of 32 slots (0x2110348) and 0x422400 / 0x422470 |
| 0x422400 / 0x422470 | `S_PlayChannel` / `S_PlayChannel3D` | A channel from the start, looped or not; the 3D one at a position |
| 0x422790 | `S_Update` | After G_Frame: the listener (position 0x20e4534 / 0x20e4538, never written: the origin), the slots' positions, ended ones freed |
| 0x4223b0 | `S_PlayMusic` | The music channel (0x221916c) from a position, flags 0x204 |
| 0x422880 | `S_ChangeMusic` | The music stopped; a module loaded when given; played from an order |
| 0x4226d0 | `S_FreeAll` | Every sample and the music freed, the table and slots emptied |
| 0x40e660 | `G_Teardown` | The map objects' paths freed; with sound, `BASS_Stop` and the 32 slots (0x2110348) cleared; the sound's teardown (0x4226d0); the quake's timer (0x2219148) 0; every entity freed (0x40b510); the skid marks back to their pool (0x414800); the types' registered flags (0x20c52d0) cleared; then 0x417e90: the particle systems (0x41a090), shadows (0x41a1a0) and models (0x418af0) freed, every texture released (0x4385f0, the table 0x21d3138 and count 0x22191c0 cleared), the particle definitions (0x20e55b0, count 0x2219164) cleared, the terrain freed (0x41c200) |
| 0x414800 / 0x41a090 / 0x418af0 / 0x4385f0 / 0x41c200 | `G_FreeSkidMarks` / `G_FreeParticleSystems` / `R_FreeModels` / `R_FreeTextures` / `R_FreeTerrain` | G_Teardown's (above) |
| 0x420ee0 / 0x420f60 / 0x420f30 | `SL_StartSound` / `SL_StartLoopingSound` / `SL_StopLoopingSound` | The script built-ins; the loop's channel at entity +0x7c |

### Globals

| Address | Our name | What it is |
|---|---|---|
| 0x49f9f8 | `f_numPaks` | Number of mounted paks |
| 0x49fa00 | `f_paks` | The pak table, 128 records of 0x44C bytes: path (64), FILE* (+0x40), key (+0x44, 1,024), entry count (+0x444), directory (+0x448) |

### Other

| Address | Our name | What it does |
|---|---|---|
| 0x4156b0 | `Com_Printf` | The log (as AirStrike 3D's) |
