# Pizza Panic — address list

Our names for functions and globals. Behaviour in our words; see
[../reverse-engineering.md](../reverse-engineering.md) for the rules. The inventory: [../games/pizza-panic.md](../games/pizza-panic.md).

## v1.02 (`PizzaPanic.exe`, SHA-1 `fe89745991e9bc80447bc917bdb23a74cae4b9c9`)

### Start-up and the frame loop

| Address | Our name | What it does |
|---|---|---|
| 0x427856 | `entry` | The MSVC 6 CRT start-up; calls `WinMain` |
| 0x41e7c0 | `WinMain` | Picks the user folder (Windows major version ≥ 6: `%PROGRAMDATA%\Arcade Lab\` made if missing, else the working folder) and the log path in it, empties the log; `Sys_SetDefaults` (via 0x426500); `Sys_CreateWindow`; DirectDraw set up (`Dd_InitFullscreen` or `Dd_InitWindowed` by `g_fullscreen`); `Game_Init`; then the loop: messages (waits for one while `g_active` is 0), one `Game_Frame`, the present (`Dd_Flip` full screen / `Dd_BlitToWindow` windowed), then `Input_EndFrame`, `Input_MouseLook`, `Input_MouseDelta`, until `g_quit`; a frame shorter than 4 ms sleeps the rest. At exit: shut-down, the window closed, "File missing or corrupt" when `g_fileError` |
| 0x418ef0 | `Sys_SetDefaults` | The first map `Loading`; the display 640 × 480 × 16 bits; the window class name "Pizza Panic"; the default key codes (cursor keys 0x25-0x28, shift 0x10, control 0x11, space 0x20) |
| 0x41e690 | `Sys_CreateWindow` | Registers the class, a caption + system-menu + minimise window sized to 640 × 480 client; full screen hides the cursor |
| 0x41e190 | `Sys_Milliseconds` | The clock: `QueryPerformanceCounter` since the first call, in milliseconds; `timeGetTime` when there is no performance counter |
| 0x426540 | `Game_Init` | (0x425590 first: clears the object pool, to name) 16 fixed colours in the screen's pixel format (0x41f230), lists the files under `TileSets/`, `Graphics/`, `Maps/` (0x41bbf0), the clip rectangle to the screen (0x419990), then `Map_LoadFirst` |
| 0x4267e0 | `Game_Frame` | Times itself (`Sys_Milliseconds`); `Sys_TimeStep`; when `g_surfacesLost` `Dd_RestoreSurfaces` and `Img_ReloadAll`; `Map_ApplyPending`; `View_DrawAll` (the game's update and drawing run from its one view's function, `Game_ViewDraw`); keeps the frame's and the last frame's duration (0x93faf8, 0x9141c4) |
| 0x425b40 | `Sys_TimeStep` | The frame's time step in **ticks of 4 ms** (`g_ticks`): the milliseconds since the last step / 4; a step over 32 ticks (128 ms) or a clock going back reuses the last step and restarts the count; 0 ticks stays 0 (the last step remembered as 1); the leftover milliseconds carry over (the base advances by ticks × 4). A float path when 0x940b8c ≥ 1 (a speed factor? to read) |
| 0x425640 | `Map_ApplyPending` | When a map change is pending (0x915204, a `Maps/` file list entry, set by `Map_SetPending` from `Fade_Update`): makes it the list's current one, `Map_Load` by its name, `Map_Started`, clears the pending one |
| 0x426420 | `Map_LoadFirst` | 0x4259b0 (resets: 0x200 dwords at 0x91399c), finds the first map's name (0x940348, `Loading`) in the `Maps/` list (`FileList_Find`), else a fallback entry (0x9141b4); `Map_Load`, `Map_Started` |
| 0x421260 | `Map_Load` | Clears the map's state; reads `Maps/<name>` (docs/formats/maps.md): `Map_Clear`, the dwords `MRDT` `LEVL`, a version, (version > 0) a dword (kept at 0x93fadc), a layer count, per layer a name (`List_Add` on the layer list) and a 0x6b0-byte layer (`Map_ReadLayer`); then `Map_ReadObjects`; version > 1: a picture name loaded with `Img_Load` (0x915a58; empty in every map) |
| 0x4213f0 | `Map_Clear` | Frees the last map's layers, objects and state (0x423ba0, 0x4263f0, 0x420f20, 0x420860) |
| 0x420890 | `Map_ReadLayer` | A layer: a dword skipped, two dwords (+0, +4), the tile set's path (`Img_Load`, +8), width and height in tiles (+0xc, +0x10), four floats (+0x20 … +0x2c), two dwords (+0x30, +0x34), width × height 16-bit tiles (+0x14) |
| 0x420fa0 | `Map_ReadObjects` | A version and a count (0x9149d8), the objects (0x9135f0, 0x6c bytes each): x, y, a dword; (version > 1) two floats, a dword; the type by name (the type list 0x913974, unknown: its first) with its `.gfx`; a path's points; three dwords; (version > 0) a flags dword whose bits 0-3 / 4-7 add dwords / floats; the type's function called with 3. Then the start object (0x9135f8) and its current point |
| 0x425680 | `Map_SetPending` | The pending map: the `Maps/` list's entry with a name (`FileList_Find`) |
| 0x4239e0 | `Map_Begin` | A map's start: the main layer (`g_mainLayer`: the one named `Main`, else the last) and a working copy of its tiles; every tile set's frame remap (0x4c) reset to itself; the object layer the last (`Map_SetObjectLayer`); screen-sized cells over the main layer (0x423540); the camera at 0, 0; `Level_Begin`; each map object's path (`Map_BuildPath`), then (its second link −1) made: a decor into its cell (`Decor_AddToCell`), else `Obj_Create` |
| 0x4234e0 | `Map_SetObjectLayer` | `g_objectLayer`: the layer after which the objects are drawn |
| 0x4207f0 | `Layer_Free` | Frees a layer, its tiles and their working copy; clears `g_mainLayer` when it was |
| 0x4263a0 | `Map_Started` | 0x425b20 (clears the object pool, 0x425590, and more), zeroes 0x434a70 / 0x434a74 |
| 0x41baa0 | `FileList_Find` | A file list (count at +4, 16-byte entries at +0x14, the name first): the entry whose name matches (0x41f1d0) |
| 0x41bb50 | `FileList_SetCurrent` | Sets a file list's current index (+0xc) to an entry |
| 0x419d70 | `View_DrawAll` | The 32 views (0x912104: function, visible, dirty, …, x, y, width, height): `View_InputBegin`; each visible view drawn by its function with the clip set to its rectangle (`Gfx_SetClip` / `Gfx_ResetClip`), its dirty flag cleared; the view 0x911ffc draws with 0x912870 cleared; `View_InputEnd` |
| 0x419990 | `View_Open` | A view (`this`) at x, y, width, height, moved inside the screen; added to the 32 if not there (visible and dirty set), then `View_Raise` |
| 0x419a80 | `View_Raise` | Moves a view to the top of the 32 |
| 0x4264d0 | `GameView_Construct` | The game's view (`g_gameView`): the view's base (0x419940), its function table 0x43171c (draw: 0x4264f0 → `Game_ViewDraw`); built by the static initialiser 0x426490, opened full screen by `Game_Init` |
| 0x425c80 | `Game_ViewDraw` | The game, per frame. Input: two players' 7 buttons (the keys `Sys_SetDefaults` sets: cursors, shift, control, space; or `Joy_Buttons` when the options' joystick switch 0x915250 is on: pressed then is held and not held last frame, but down's test reads up's bit, so a held down is pressed every frame), held (0x915208) and pressed this frame (0x9149ec), the mouse's buttons. Then `g_ticks` ticks: running (`g_paused` 0) `Obj_UpdateAll`, the camera kept as the last one (0x913994), `Game_Tick`, `Camera_Set` (clamped), `g_tickCount` + 1, the pressed bits and the mouse delta cleared; paused: `Game_PausedTick`. Then the drawing: the map's picture (0x915a58) if any; the clip to the viewport (0x913980, 0x91397c, 0x9135e0 × 0x940344); without layers the objects (`Obj_SortGroup`, `Obj_DrawAll`); else every layer scrolled (`Layer_SetScroll`: the camera's integers times its factors, unless the layer's +0x1c is set) and gridded (`Layer_BuildGrid`), `Layers_Occlude`, then each layer drawn (`Layer_Draw`) and after `g_objectLayer`'s the objects with the screen's clip; the clip back; `Game_DrawHud` |
| 0x4259e0 | `Camera_Set` | The camera (`g_cameraX`, `g_cameraY`, floats); with its third argument set, kept so the viewport stays inside `g_mainLayer` (not along a wrapping side) and not below 0; its integers (0x93fb08, 0x93fb0c) and their offset from the viewport (0x9141d4, 0x9141c8) |
| 0x420990 | `Layer_SetScroll` | A layer's scroll (+0x20, +0x24), with the same limits as `Camera_Set` against the layer itself |
| 0x420a70 | `Layer_BuildGrid` | The layer's visible tiles (23 × 18 frame pointers at +0x38, one tile of margin round the screen) from its scroll: wrapping sides (+0x30, +0x34) take the tile number modulo the size; tile 0 and those past the tile set left empty; the tile set's remap (+0x4c) applied |
| 0x420bd0 | `Layers_Occlude` | From the top layer down: a tile under an opaque tile (frame flags 2) of a layer above, whose eight neighbours are opaque too, is dropped (a speed-up; the picture is the same) |
| 0x420d40 | `Layer_Draw` | The grid's 21 × 16 tiles at −(scroll mod 32) by their frame's flags (frame +0x20, the CTBL's ninth dword): 2 `Gfx_BltOpaque`, 1 `Gfx_BltKeyed`, else nothing; a tile set without a surface made first (0x41b520) |
| 0x41cca0 | `Gfx_BltOpaque` | `BltFast` of a surface's rectangle into the back surface, clipped, no colour key; restores lost surfaces |
| 0x41cdd0 | `Gfx_BltKeyed` | The same with the source colour key (magenta) |
| 0x416ff0 | `Game_Tick` | One tick of the game's state (`g_gameState`): 0, a level: (first tick) the `Subway` layer and `Tiles2.gfx` looked up; the camera follows `g_player`: a race (`g_race`) at x − width / 4, y − height / 2; else x − width / 2, and y − height / 2 eased (sin over 200 ticks, 0x911dfc counting, 1000 at the start) from a look elsewhere (0x911df4 / 0x911df8 → 0x911e00; 0 none) back to the player's; the update range round the camera (−128 … +768), the level's updates (`Level_Messages`, `Level_StartPanel`, `Pause_Update`, `Level_Pizzas`, `Cheats_Update`, `Snd_UpdateLoops`), every 16 ticks `Tiles2`'s animation (0x423270), the subway's scrolling and its sound; 1 (the world map: the camera on `g_player`), 2-6, 8, 9 (the menus) their own updates; every state then `Fade_Update` and 0x402980 |
| 0x417600 | `Game_PausedTick` | Paused: states 0 and 1 run 0x415dd0 only, then `Fade_Update` |
| 0x417620 | `Game_DrawHud` | Over the map: the state's overlay (level: the messages above the player, 0x403780, 0x4116f0, 0x416040; the world map and menus their own), the cursor in full screen, 0x4027d0, 0x402d90 |
| 0x402390 | `Game_LeaveMap` | Starts the fade out to `g_nextMap` (`g_fadeState` 2, 24, lags 0.6 and 0.5), unpauses, `Snd_MuteLoops`. In a level keeps its result in the profile: a race its stars (1 + one per coin threshold met: 0x903670, 0x9032f0, 0x8fc88c) and tune 0 unless 0x911e2c; a level with every customer served done (0x90e51c) when the tips needed were taken, its best coins (0x90b428). Going to `Map` with every level done (and the profile's 0x90b408 clear) goes to `End` instead (tune 11) |
| 0x402550 | `Fade_Update` | The fade (0.2 a tick: out down from 24, in up from 0, the cells' lags negated). Once `Fade_Draw` reports it over (in the shop at once until the fade switched to it: 0x911e58): fading out ends with `Map_SetPending(g_nextMap)` and the tune for the next map's begin (0x433bd0: `Title` 5, `Help` 6 or 5 by 0x911e20, `Options` / `Profiles` 7, `End` 10, `Shop` kept, else 12), then fades in; fading in ends with the state's tune: the world map 1, a race 4, a level 2, 3, 9 in turn (0x911dbc), the shop 14 when the tips needed are taken, else 8 by 0x911e24, else 13 |
| 0x423fc0 | `Obj_UpdateAll` | Every live object (0x150-byte records from 0x915aa8, a list from 0x9151f8), the next taken first: its last position and speed kept (+0x7c, +0x80, +0x98, +0x9c to +0xa0, +0xa4, +0xa8, +0xac); a delay (+0x20, else +0x24) counted down instead of its tick; else +0x2c counted down to 1 and its type's function with 1; the dead (+0x1c) removed (0x421bd0 out of the collision lists, the map object's +0x20 cleared, 0x423dc0 out of the draw list) |
| 0x4240a0 | `Obj_SortGroup` | Keeps the objects of the draw group 0x434aa0 in order of y (+0x80) |
| 0x4251f0 | `Obj_DrawAll` | Every object with its own clip (map or screen coordinates), its frame drawn (`Obj_DrawFrame` / `Obj_DrawFrameFlash` by +0x2c, 0x41cf00 when 0x913558, or 0x424f50 for a sheet with +0x48), only when visible (+4) and not delayed (+0x20), then its type's function with 2 |
| 0x419000 | `View_InputBegin` | Keeps the mouse buttons' last and current state (0x913544, 0x912874) and picks the view under the mouse (0x9121fc, `View_At`) unless one has captured the mouse (0x912444) |
| 0x419070 | `View_InputEnd` | Keeps the mouse position as the last one |
| 0x418fa0 | `View_At` | The topmost view containing a point (searched from the 32nd down) |
| 0x41bff0 | `Gfx_SetClip` | The clip rectangle (left, top, right, bottom; a negative one left as is), kept in the screen |
| 0x41c050 | `Gfx_ResetClip` | The clip rectangle back to the whole screen |
| 0x41ae40 | `Img_Load` | An image by name into one of 256 slots (0x91246c, 0x50-byte records; one already loaded is reused, `Img_Find`), then `Img_LoadFile`; "LoadImage(): Out of Images" when full |
| 0x41b4f0 | `Img_ReloadAll` | `Img_Reload` for every loaded image with a surface |
| 0x41b310 | `Img_Reload` | Writes an image's pixels into its surfaces again (`Img_ConvertPixels` to the screen's format) and sets the colour key (magenta in the screen's format); the second surface (+0x38) gets every frame mirrored (`Img_MirrorRect`) but those with the frame flag 1 |
| 0x4178f0 | `Game_RegisterTypes` | Registers every object type (`Obj_RegisterType`: the skater, the map's objects, lifts, swings, the enemies with their `.gfx`, particles, coins, drop-off points, 50 decors `Decor%d`), the settings path (`settings.bin` in the user folder), loads `wordlist.txt` (`Game_LoadWords`), then `Settings_Read` |
| 0x420e30 | `Obj_RegisterType` | A named object type (name, update function, `.gfx` path, first frame, origin x and y as fractions of the frame's full box, draw order, a kind: 0 placed on maps, 1 made by the game, 2 a decor): a 0x28-byte record hung on the name's entry (`List_Add`: a name taken gets a number, MapObject1 …): +0 function, +4 path, +8 sheet (loaded on first use), +0xc frame, +0x10 / +0x14 origin, +0x18 1.0, +0x1c order, +0x20 kind |
| 0x423e50 | `Obj_Create` | A free object of the 512 (0x150 bytes from 0x915aa8; free when both list links are −1) from a type, x, y, a mirror flag (+8) and a map object (+0x74): the function (+0x54), the sheet (+0x58, its surface made), visible (+4 −1), no clip (+0x44 … +0x50 −1), the position (+0x7c, +0x80), the first frame as a float (+0x84), the origin (+0x90, +0x94), the order (+0x30); the map object's x2, y2, value2 to +0x88, +0x8c, +0xc; its sides +0x5c 4 (a platform landed on from above, when in list 16; no type sets others); `Obj_Insert`, then the type's function with 0 |
| 0x423bb0 | `Obj_Insert` | Into the draw list (first 0x9151f8, last 0x93faec; links +0x148 / +0x14c): before the first object of an order ≥ its own, so the last made of an order comes first; in the group 0x434aa0 also by y |
| 0x424860 | `Obj_DrawFrame` | (x, y, sheet, frame, origin x, origin y, mirrored, blend): the frame's rectangle at its offset in the full box, the box's origin (rounded: (full − 1) × origin + 0.5, truncated) at x, y, less the camera; mirrored, from the sheet's mirrored surface (+0x38), the box flipped round the origin; `Gfx_BltKeyed`, 0x41d2e0 with a blend value, 0x424180 for 32-bit sheets |
| 0x4246a0 | `Obj_DrawFrameFlash` | `Obj_DrawFrame`'s variant while an object's +0x2c is above 0 (`Obj_DrawAll` clears it at 1 after drawing): the frame's place as `Obj_DrawFrame`'s (mirrored in place), drawn by `Gfx_DrawFlash` (`Gfx_DrawFlashWrapped` with wrap flags) |
| 0x423890 | `Map_BuildPath` | A map object's path (+0x3c, its points' count +0x24, the raw points +0x28): from its last point (round) or its first, its own place, the points, then back again (+0x30 0) or round, its own place and the first point; its segments (+0x34: points × 2, round + 1) and length (+0x38) |
| 0x423540 | `Map_MakeCells` | Screen-sized cells over `g_mainLayer` (0x915a5c columns × 0x915214 rows of map-object lists, 0x93faa8) |
| 0x4235c0 | `Decor_AddToCell` | A decor (kind 2) map object appended to its cell's list (+0x68), its sheet loaded; outside the cells dropped |
| 0x423680 | `Decors_Draw` | The decors of the camera's cell and the eight round it (columns, then rows; each list in the map's order): `Obj_DrawFrame` with the type's frame and origin, mirrored by the map object's value |
| 0x40eb70 | `DrawDecors_Func` | `_DrawDecors`' function (order 50): 0 hides the object itself, 2 runs `Decors_Draw` |
| 0x416c40 | `Level_Begin` | From `Map_Begin` before the objects: in a level (state 0) resets its counts and makes `_DrawDecors`; `Race*` maps marked; counts the tiles 300-311 of `Main` (to read) |
| 0x420580 | `Sys_Log` | Appends one line to `log.txt` (opened and closed per call) |
| 0x41ea20 | `Sys_FOpen` | `fopen` (0x427127); its third argument (0x913578) makes the `File_Read*` calls byte-swap (big-endian: the ILBM loader only) |

### Files and images

The `File_*` readers take a `FILE*`, or the handle 0x101010 for an in-memory buffer (0x913570, position 0x913590).

| Address | Our name | What it does |
|---|---|---|
| 0x41ea40 | `Sys_FClose` | `fclose` |
| 0x41ee00 | `File_ReadU8` | One byte |
| 0x41ee40 | `File_ReadU16` | A word (swapped when big-endian) |
| 0x41eb10 | `File_ReadU32` | A dword (swapped when big-endian) |
| 0x41eea0 | `File_ReadU32b` | The same, a second copy (the `VECT` keys) |
| 0x41ec10 | `File_ReadI32` | A dword, never swapped |
| 0x41eb80 | `File_ReadFloat` | A float (swapped when big-endian) |
| 0x41ec50 | `File_ReadString` | A zero-terminated string (up to 255 characters), returned as a copy (`Str_Dup`) |
| 0x41ed10 | `File_ReadStringTo` | A zero-terminated string into a buffer |
| 0x41eda0 | `File_Read` | A number of bytes |
| 0x41f0f0 | `File_Skip4` | Skips a dword |
| 0x41f070 | `File_Skip` | Skips a number of bytes |
| 0x41f120 | `Mem_Alloc` | `malloc` |
| 0x41f130 | `Mem_Calloc` | Zeroed memory |
| 0x41f160 | `Str_Dup` | A string's copy |
| 0x41f170 | `Mem_Free` | Frees memory or a string |
| 0x41b900 | `List_Add` | Adds a name to a name list (`this` in ECX: count at +4, 16-byte entries at +0x14); unique: a number appended (`%s%d`) while the name is taken |
| 0x41ba40 | `List_Clear` | Empties a name list (the word list's) |
| 0x4020a0 | `Game_LoadWords` | `Words_Load` on the word list (`wordlist.txt`) |
| 0x41bcd0 | `Words_Load` | A text file of quoted pairs (docs/formats/wordlist.md): every `"` opens or closes a string, every second one closed added to the list (`List_Add`) |
| 0x4020b0 | `Words_Get` | Text *n* of the word list (the profiles' default name: text 21, "PLAYER") |
| 0x41ef10 | `File_WriteU32` | A dword (swapped when big-endian) |
| 0x41ef90 | `File_WriteI32` | A dword |
| 0x41efe0 | `File_WriteString` | A string and its zero |
| 0x416240 | `Settings_Read` | `settings.bin` (docs/formats/settings-bin.md): the music and effects volumes (0x433b84, 0x433b88), `g_fullscreen`, 0x915250, the trial time (0x433b8c), six profiles (names at 0x9035ac, 32 bytes each; six dwords, 255 × 9 per-level dwords, 128 and 100 dwords); missing: the defaults, every profile `Profile_Clear`ed; then the volumes set |
| 0x4164b0 | `Settings_Write` | Writes the same, in the same order ("Couldn't Write Settings"); only at exit (`Game_Exit`) |
| 0x4178e0 | `Game_Exit` | `Settings_Write`, `Snd_Shutdown`: the profiles are saved only here |
| 0x412b80 | `Profiles_Draw` | `Profiles.gfx` whole; each profile at x 24 / 226 / 428, y 50 / 264: its name at + 30, + 20 (TitleSprites font 97, spacing −1), its stars (as the world map's total) and money at + 49, + 68 / + 112 (font 18 + 10 × profile), its score right-aligned to + 162, + 162 (font 4, spacing 1); not typing nor asking: the pizza lit (30 at + 99, + 64) within 37 of + 136, + 101, the cross (31 at + 150, + 16) within 14 of + 163, + 29; once the mouse stayed put 80 ticks (0x911ea4) what it is over (texts 22 the name, 23 the cross, 24 the pizza, 25 the score box + 53, + 158, 114 × 30, 26 the stars within 20 of + 27, + 77, 27 the money within 20 of + 27, + 127; the profile's name for %s) in the yellow box by the mouse; the corner's back lit (19 at 7, 8); the typing panel as the title's; the clear question (16 at 181, 201; yes 17, no 18 lit) |
| 0x4169e0 | `Level_LoadSheets` | (`Level_Begin`) The state's sheets: `System.gfx` always; loading `Loading.bmp` (when there is one) and `Loading.gfx`; title `Title.gfx`, `TitleSprites.gfx`; a level `Arrow.gfx`, `Sprites.gfx`; the world map `MapSprites.gfx`, `TitleSprites.gfx`; options `Options.gfx`; profiles `Profiles.gfx`; help `Help.gfx`; the shop `Shop.gfx`, `PizzaChef.gfx`, `PizzaChefIdle.gfx`, `ShopSprites.gfx`, `Sprites.gfx`; end `End.gfx` (the backgrounds are sheets without frames, blitted whole) |
| 0x411c90 | `Loading_Tick` | After the screen's fourth drawing the sound set up; at tick 1250 to `Title` (0x911e2c set) |
| 0x411ce0 | `Loading_Draw` | Without `Loading.bmp` (1.02): a 56, 56, 96 fill, `Loading.gfx` 0 centred on 315 at y 160, 1 at 319, 264; with it, it on top and 2; 4 at the bottom right when 0x911e9c (never set); counts its drawings (0x90b1c0) |
| 0x412220 | `Title_Tick` | Once the fade is over. Typing: the OK button (408, 260, 27 × 27) ends it, `Name_CheckTyped`. Else clicks: Start (65, 310, 140 × 140): a first run (0x911e18) names profile 0 (`Name_StartTyping`, `snd_Menu`), else `Profiles`; Options (480, 225, 140 × 140); Help (18, 196, 106 × 106; 0x911e20 0: back to the title); Exit (420, 355, 103 × 103: 0x41e130 ends the game); each `snd_Mark` |
| 0x4123f0 | `Title_Draw` | `Title.gfx` whole; not typing: TitleSprites 0 at 18, 196 within 54 of 72, 250 (help), 1 at 61, 310 within 70 of 131, 379 (start), 2 at 420, 355 within 50 of 471, 406 (exit), 3 at 476, 222 within 70 of 546, 292 (options); typing: the panel (32 at 180, 210; OK lit 33 at 408, 260), the name at 215, 265 (font 97, spacing −1), the caret (160) after it at 279 while tick & 63 > 32; text 0 (the version) right-aligned to 632, 462 (`System.gfx` font 1033, spacing −1) |
| 0x412060 | `Name_EndTyping` | (the typing's callback: Enter 0, Escape −1) Typing off; the name kept unless empty or Escape; on the title (a first run) 0x911e20, 0x911e24, 0x911e28 set and to `Help`; `snd_Menu` |
| 0x4120f0 | `Name_StartTyping` | The keys cleared, typing on (0x90332c), the profile's name copied to the typed text (0x90e4fc), its checked length 0 (0x903328); `Input_StartTyping` (13, `Name_EndTyping`, up to 255) |
| 0x412150 | `Name_CheckTyped` | The typed text's length changed: a new character above space without a glyph (`System.gfx` frame code − 32 under 3 wide) or making the name wider than 116 (TitleSprites font 97) taken back (`snd_PizzaBlink` 44100, 128); else `snd_Type` |
| 0x4126c0 | `Profiles_Tick` | Once the fade is over: the mouse's still ticks (0x911ea4). Typing: OK (407, 259, 27 × 27) ends it, `Name_CheckTyped`. Asking (0x903464): yes (239, 271, 74 × 32) or Enter `Profile_Clear` (`snd_Confirm`), no (331, 271) or Escape (`snd_Menu`). Else the profile under the mouse (0x911dc0; rects at 35 / 230 / 435, 55 / 271, 175 × 190, else −1); a click within 37 of its + 136, + 101 plays it (a new one, no score: 0x911e24, 0x911e28, 0x911e20 set, to `Help`; else `Map_SeeStates`, `Map`; `snd_PizzaFly` 44100, 200), within 14 of + 163, + 29 asks to clear it, on its name (+ 20, + 15, 110 × 30) renames it (`snd_Menu`); the corner (0, 0, 60 × 20) or Escape back to `Title` (`snd_Swosch`) |
| 0x413470 | `Help_Tick` | Once the fade is over: a click, Escape, space, Enter or a button past the cursors: a new profile's (0x911e20) `Map_SeeStates`, the tips needed −1, to `Shop`; else `Title`; `snd_Mark` |
| 0x413540 | `Help_Draw` | `Help.gfx` whole |
| 0x4135a0 | `End_Tick` | As `Help_Tick`'s keys: to `Map` |
| 0x413580 | `End_Begin` | (`Level_Begin`, state 9) The profile's end seen (0x90b408 by 0x911dc0: `Game_LeaveMap` no longer goes to `End`), `Music_Play(10)` |
| 0x413610 | `End_Draw` | `End.gfx` whole |
| 0x413680 | `Options_Tick` | Once the fade is over. The left button held over the music bar (62, 100, 517 × 87) or the sound bar (62, 210) holds that slider (0x911eb0) until let go (the sound's: `snd_EnemyFish` 44100, 200): the volume (mouse x − 61) / 23 in 0-21 (music × 7, effects × 12); clicks: full screen (62, 320, 271 × 62; 0x413650, `snd_BubblePop`), joystick (62, 400; 0x915250, `snd_ItemFloor2`); within 45 of 568, 397 or Escape back to `Title` (`snd_Mark`) |
| 0x4138e0 | `Options_Draw` | `Options.gfx` whole; lit by the mouse or the slider held: 4, 5 at 62 / 574, 100 (music), 6, 7 at 62 / 574, 210 (sound), 8 at 62, 320, 94 at 62, 400, 9 at 523, 352 (OK); the 21 notches at 80 + 23 n, 132 (10, lit 11 below the music's volume) and 241 (12, lit 13); full screen 15 / 14 and joystick 96 / 95 at 73, 329 / 409 (all `Obj_DrawFrame`) |
| 0x413650 | `Options_SwitchScreen` | With a display of more than 14 bits: the display reset windowed (24 bits) or full screen (16) |
| 0x41dca0 | `Input_Clear` | The keys' states, the buttons held and pressed, the mouse's buttons cleared |
| 0x41dd50 | `Input_StartTyping` | (text, its buffer's size, the callback, the highest character, …) Typing on (0x913564): `Input_EndFrame` then turns the keys pressed into the text (Enter, Escape end it through the callback; backspace takes one back) |
| 0x421960 | `Text_DrawRight` | `Text_Draw` with the text's right end at x |
| 0x424b00 | `Gfx_BlitFrame` | (x, y, sheet, frame): the frame's rectangle keyed with its top left at x, y (no offset, no camera) |
| 0x4160f0 | `Profile_Clear` | A profile's defaults: the name "%s %d" (text 21 and the number), the values 0 (the sixth −1), the first level table and the 128 table −1, the rest 0 |
| 0x41ac40 | `Img_Find` | The loaded image with a name (the 256 slots) |
| 0x41ad90 | `Img_LoadFile` | Tries the loaders by their headers: BMP, ILBM, GFX, TGA; "Can't load image %s" |
| 0x419e50 | `Img_TestBmp` | `BM` and 24 bits |
| 0x419ef0 | `Img_LoadBmp` | A 24-bit BMP |
| 0x41a030 | `Img_TestIlbm` | `FORM` … `ILBM` (opened big-endian) |
| 0x41a0b0 | `Img_LoadIlbm` | An IFF ILBM |
| 0x41a3b0 | `Img_TestGfx` | The first dword `GFX1` |
| 0x41a410 | `Img_LoadGfx` | A `.gfx` (docs/formats/gfx.md): the chunks `INFO`, `IMGE`, `CMAP` (one, or one per frame), `CTBL`, `VECT` read, others skipped, until `ENDF`; "File contains no info / image / palette"; per-frame palettes turn the image into 24 bits |
| 0x41aa80 | `Img_TestTga` | Type 2 or 10, 32 bits |
| 0x41ab20 | `Img_LoadTga` | A TGA |
| 0x41b0c0 | `Img_DoublePixels` | Doubles an image's pixels and its frames' coordinates (the INFO flag 2) |
| 0x41af20 | `Img_MirrorRect` | Mirrors a rectangle of a surface left to right (15 / 16, 24, 32 bits): the mirrored copy of a sheet's frames |
| 0x41f230 | `Gfx_MakeColor` | R, G, B in a pixel format (15, 16, 24 or 32 bits) |
| 0x41f2f0 | `Img_ConvertPixels` | Pixels from one format to another (8 through a palette, 15, 16 = RGB565, 24 = R G B, 32) |

### DirectDraw

DirectDraw 1 (`IDirectDraw`, `IDirectDrawSurface`); the game always draws into a back surface.

| Address | Our name | What it does |
|---|---|---|
| 0x41c080 | `Dd_InitFullscreen` | `DirectDrawCreate`, exclusive full screen, `SetDisplayMode` 640 × 480 × `g_screenBits` (failing: 15 ↔ 16 or 24 ↔ 32 tried); a primary with one back buffer (a flip chain); at 15 / 16 bits the masks logged, 555 when R + G + B ≠ 0xffff (`g_screenBits` 15), an odd red mask sets 0x913550; a popup window over the screen |
| 0x41c430 | `Dd_InitWindowed` | The desktop below 15 bits: full screen at 16 instead. Else `DirectDrawCreate`, a primary, an off-screen back surface 640 × 480 in the desktop's format (`g_screenBits` its bits), a clipper on the window; the window captioned, sized to a 640 × 480 client |
| 0x41d6c0 | `Dd_Flip` | The full-screen present: `Flip`, again while `DDERR_WASSTILLDRAWING` |
| 0x41d6f0 | `Dd_BlitToWindow` | The windowed present: the back surface `Blt` (waiting) onto the window's client rectangle on the primary |
| 0x41cad0 | `Dd_RestoreSurfaces` | `Restore` on the primary, the back surface and every image surface (0x912f40, 24-byte entries); clears `g_surfacesLost` |

### Input

| Address | Our name | What it does |
|---|---|---|
| 0x41ddd0 | `Input_EndFrame` | The mouse position (client coordinates in a window) to 0x912878 / 0x91287c; the 256 key states (0x912a64: 1 pressed → 2 held, 3 released → 0); while typing (0x913564): Enter ends it (`Input_EndTyping` 0), Escape cancels (−1), Backspace removes a character, other keys add theirs (0x41dce0) to the buffer (0x912e38, length 0x912de0, room 0x912b64) |
| 0x41dda0 | `Input_EndTyping` | Ends typing and calls its callback (0x912de4) with 0 (Enter) or −1 (Escape) |
| 0x41d940 | `Input_MouseLook` | When set, the mouse's horizontal motion moves an int (0x912de8) and a float (0x912e28) within limits, the cursor re-centred (used by the game? to check) |
| 0x41db60 | `Input_MouseDelta` | When 0x912c78 is set: the mouse's offset from the window's centre (0x912e24, 0x912e20), the cursor re-centred |
| 0x41dc60 | `Key_Held` | A key (virtual code) held (its state 1 or 2; not while typing a name or 0x913564) |
| 0x41df40 | `Joy_Buttons` | (player) `joyGetPos` of joystick 0 or 1: x below 14000 left, above 50000 right, y the same up / down (of 0 … 65535), buttons 1-3 the last three of the seven |

### Sound (FMOD 3)

| Address | Our name | What it does |
|---|---|---|
| 0x401f80 | `Snd_Init` | Needs FMOD ≥ 3.71 ("FMOD Error: Wrong DLL Version"); a 5 MB memory pool (`FSOUND_SetMemorySystem`); `FSOUND_Init` 44,100 Hz, 64 channels; `Snd_LoadAll`, the effects' volume |
| 0x402020 | `Snd_Shutdown` | `Snd_FreeAll`, `Music_Stop`, `FSOUND_Close` |
| 0x401400 | `Snd_LoadAll` | Loads every `Audio/PP-*.ogg` into its global (the 106 names, one table) |
| 0x401a90 | `Snd_FreeAll` | Frees them |
| 0x401000 | `Snd_Load` | `FSOUND_Sample_Load`: 16-bit mono signed, no loop |
| 0x401020 | `Snd_LoadLoop` | The same, looping (the `*Loop.ogg` effects) |
| 0x401050 | `Snd_LoadSingle` | `Snd_Load` into a list of up to 32 samples that play one at a time (`Snd_Play` stops the last play first) |
| 0x401040 | `Snd_Free` | `FSOUND_Sample_Free` |
| 0x401270 | `Snd_PlayFree` | `FSOUND_PlaySound` on a free channel |
| 0x4012d0 | `Snd_Play` | Plays a sample; a single one stops its previous channel first |
| 0x401330 | `Snd_PlayTuned` | (sample, frequency, volume, pan): a single sample (`Snd_LoadSingle`) as `Snd_Play`, then the frequency, volume and pan (each skipped when negative); any other sample played plain, the values ignored; the channel returned |
| 0x401280 | `Snd_PlayEx` | (sample, frequency, volume, pan): plays paused, sets the frequency, volume and pan (each skipped when negative), unpauses; the channel returned |
| 0x4013d0 | `Snd_SetVolume` | `FSOUND_SetVolume` on a channel |
| 0x4013e0 | `Snd_Stop` | `FSOUND_StopSound` |
| 0x4013f0 | `Snd_SetFrequency` | `FSOUND_SetFrequency` |
| 0x401240 | `Snd_SetEffectsVolume` | Keeps it (0x433070), sets FMOD's effects master volume |
| 0x401250 | `Music_SetVolume` | Keeps it (0x433074), sets the song's |
| 0x4010b0 | `Music_Play` | A tune 0-14 → the order of `PP-RetroBlast.oxm` it starts at: 0→0, 1→80, 2→16, 3→100, 4→48, 5→64, 6→9, 7→12, 8→36, 9→88, 10→72, 11→1, 12→3, 13→5, 14→7. The song is loaded once (looping) and then only the order changes; the same tune again does nothing |
| 0x401210 | `Music_Stop` | Frees the song |

### Objects

A type's function gets (object, message): 0 made (`Obj_Create`), 1 a tick (`Obj_UpdateAll`), 2 drawn (`Obj_DrawAll`,
after the object's frame). The object's own values from +0xc8 on are the type's. Extra frames are of the sheet
`g_spritesSheet` (`Sprites.gfx`), drawn by their top left unless said otherwise.

| Address | Our name | What it does |
|---|---|---|
| 0x402360 | `Obj_InUpdateRange` | The object's x inside `g_updateMin` … `g_updateMax` (exclusive) |
| 0x4257c0 | `Obj_Animate` | (object, first, count, speed): the frame (+0x84) put back to the first when outside first … first + count, moved on by speed, round; −1 when it went round |
| 0x421d80 | `Obj_SetBox` | (object, left, top, width, height, lists): the collision box from the position (+0xb4 … +0xc0) and the lists it joins by bits (+0xb0): 1 0x9149f4 (count 0x9135ec), 2 0x915258, 4 0x94038c, 8 0x93fb18, 16 0x9141d8; another list set leaves the old ones first (0x421bd0) |
| 0x421e50 | `Obj_FindOverlap` | The next object of list 1 (the player's) whose box overlaps the object's (strictly), from the first when the second argument is set (the place kept at 0x9141d0) |
| 0x41e090 | `Sys_Random` | A random number in [0, 1): a lagged Fibonacci generator (17 pairs of dwords at 0x9129b8, rotations 13 and 5) made into a double's mantissa |
| 0x41dfd0 | `Sys_SeedRandom` | (a double) folded into [0, 1) (below 0: 0.1473… − it; × 0.0817… until below 1); each of the 34 dwords the low half of the next x = frac((√x + 0.1473…) × 46.106…) (the doubles stored a dword apart, so only their low halves stay); the indices 0 and 10. `WinMain` seeds 0.7, then 0x426500 the clock's milliseconds |
| 0x420640 | `Math_CatmullRom` | (p0, p1, p2, p3, t): 0.5 × (2 p1 + (p2 − p0) t + (2 p0 − 5 p1 + 4 p2 − p3) t² + (3 p1 − p0 − 3 p2 + p3) t³) |
| 0x4205c0 | `Math_Distance` | The distance between two points |
| 0x422e90 | `Obj_MoveAlongPath` | (object, speed, keep side): the map object's path (`Map_BuildPath`) at the object's place on it (+0x78, in segments): x and y by `Math_CatmullRom` on the segment's four control points; the side (+8) turned to the motion (moving right −1) unless the third argument (then the motion's angle to +0x88, 0x4205f0); the place moved by speed / length × segments, round |
| 0x4020e0 | `Map_TileCentre` | A map pixel's tile's centre: 16 − 32 × trunc(v × −1/32) |
| 0x423430 | `Map_TileSolid` | Main's working tile at a map pixel (inside the layer, else 0): its tile set frame's tenth CTBL dword (+0x24): the sides it stops, bits 1 walls, 2 floor (landed on from above), 4 ceiling (hit from below); 0 none. 1.02's tile sets hold 0, 2 (ledges) and 7 |
| 0x423390 | `Map_TileAt` | Main's working tile number at a map pixel (inside the layer, else 0) |
| 0x4232f0 | `Map_SetTile` | Sets Main's working tile at a map pixel (inside the layer) |
| 0x423270 | `Img_StepRemap` | (image, entry, first, count, step): the image's frame remap (+0x4c) at the entry stepped on by `step` while in first … first + (count − 1) × step, else back to `first`; `Game_Tick` steps `Tiles2.gfx`'s tile 1 (the water) 1 … 16 every 16 ticks |
| 0x422120 | `Obj_HitLeft` | (object, push): moving left (x below the last x) into a wall: the platforms (list 16) with side bit 1 whose right was left of the box's last left (0.01 slack), the hit one to +0x60; then Main's tiles with bit 1 in the column of the box's left, if the box's last left was right of it (≥ column × 32 + 31): every 32 pixels down from the box's top, then its last row; push: x put against it. True when hit |
| 0x422440 | `Obj_HitRight` | The same to the right (platforms to +0x64; the tile column of the box's right, the last right ≤ column × 32 + 1) |
| 0x422750 | `Obj_HitCeiling` | The same upwards: platforms with bit 2 (to +0x68), tiles with bit 4 in the row of the box's top, across from its left every 32 pixels, then its last column; push: y below the tile |
| 0x422a60 | `Obj_HitFloor` | (object, push, ride): moving down onto a floor: first the platforms (list 16, bit 4) whose top is at or above the tile row's top + 1, whose top the box's last bottom was above (0.01 slack); then the tiles with bit 2 in the row of the box's bottom (the last bottom ≤ row × 32 + 1; a row outside the layer ends it there: not hit); then the platforms below. Push: y on it; ride: the platform to +0x6c, the object to its +0x70 |
| 0x421f40 | `Obj_FindOverlap4` | `Obj_FindOverlap` over list 4 (0x94038c, count 0x9135d4): what hurts the player |
| 0x425850 | `Obj_AnimateOnce` | (object, first, count, speed): the frame from first moved on by speed, held at first + count − 0.01 (true then) |
| 0x403e80 | `Skater_Func` | The player. Made: `g_player`, box −20, −71, 40 × 72 (list 1), the camera's x on it. A tick (+0xc8 … in our names: ducking +0xc8, jump hold +0xcc, pushing +0xd0 and its count +0xd4, on the ground +0xd8, the last frame +0xdc, bumped +0xe0, the lean +0xe4, the y before moving +0xe8, hurt +0xec, steered +0xfc, stopped +0x100): the camera's y on it at tick 1; the coins at six points round it (`Skater_TakeCoins`: x − 16 then + 16, y − 8 / 40 / 72); hurt by list 4 (`Obj_FindOverlap4`) from above (landed on: bounces, the enemy's +0x1c set) or else (`Skater_Hurt`, 500 ticks blinking, 250 safe); hit in a race (+0x104 set): after 450 ticks back to the world map, smoke every 30 ticks; riding: moved with the platform (+0x6c) by its motion; the lean: the mouse's motion added, left / right held ±25 a tick, let go back by 25 to within ±25, at most ±256 (±768 sped up, 0x90fd58); stopped (speed 0) it needs ±64 to go, moving ±128 (a race holds it 0 before tick 751, then full); bumped (+0xe0) counts down without steering; past the lean the speed goes to lean / 256 by 0.01 + 0.005 × that a tick, facing that way (turning on the ground or from a stop: frame 16, pushing); else it slows 0.008 a tick, 0 within ±0.05 on the ground. Down (or the right mouse button) ducks: box −20, −54, 40 × 55, frame 40. Then speed × 0.988, gravity + 0.02 a tick up to 2; x moved: `Obj_HitLeft` or the map's left edge, `Obj_HitRight` or the view's right edge (in a race, the end): bounced (at least 0.15 back, 100 ticks bumped, lean 0) or pushed by the platform; y moved: `Obj_HitCeiling`: speed × −0.5 within 0.02 … 0.1 (a platform: its motion + 0.2), jump hold 0; `Obj_HitFloor` (riding): the place to come back to after a fall (0x908188 / 0x908184, a floor tile's), a sound, speed 0; not ducking: up, shift, control or space pressed (or the left mouse button) jumps: −1.2 a tick, jump hold 80, the platform's motion added; else on the ground. Below the screen over the subway (`Tiles2`, after tick 50): splashes, slows 0.99 a tick, back at the place after 250 ticks (500 hurt-safe). Jump held (up, shift, control, space or the left mouse button): −1.4 a tick while the hold ≥ 40, then −1.6, hold − 1. The frames (`Obj_Animate` / `Obj_AnimateOnce`): ducking 40-44 (0.12), getting up 40-47 (0.12), going up 28-32 (0.08), coming down from 34 (28-36, 0.08), landing 28-39 (0.12), rolling 0-15 (0.08; three times round with a key held: pushes again), pushing 16-27 (0.12, then back to 6). Drawn: hidden on blinking ticks while hurt (tick & 31 ≤ 16) |
| 0x403c10 | `Skater_TakeCoins` | A coin in Main's working tiles at a point (tiles 300-311): the tile cleared; at its centre `_Particles` (0x8fc844), then `g_popupValue` the tile's points (0x433b9c by tile − 300: 10 10 10 10 50 25 25 25 50 50 50 25), 0x908194 0, `g_coins` + 1, a `_ScorePopup` (0x90366c); `Snd_PlayTuned` 0x8fc53c (0x8534 less a random amount), then by the tile: below 304 0x8fc578, 305-307 or 311 0x8fc588 or 0x4377fc (even odds), else 0x8fc580 (40000 less a random amount) |
| 0x4037e0 | `Particles_Func` | `_Particles` (Sprites, frame 2, order 76): made hidden, +0xcc a random angle; a tick the frame and +0xc8 + 0.08, gone at 9; drawn (not delayed): five of its frame round its place at radius +0xc8 + 4, angles (+0xcc + 0.4 n) × π (x + sin, y + cos), centred; in state 7 also a fill (not read) |
| 0x403ab0 | `ScorePopup_Func` | `_ScorePopup` (order 100): made hidden, 200 ticks (+0xcc), the points `g_popupValue` (+0xc8); 0x908194 −1: not shown (+0xd0), else added to the profile's score (0x8fc890 by 0x911dc0); 0x908194 back to 0. A tick: y − 0.5; at 0 ticks gone, `_Particles` at its place. Drawn: "%d" in `g_systemFont` centred (width / 2 truncated) at its place |
| 0x421870 | `Text_Width` | (text, font, first, spacing): the sum of each character's frame (code + first − 32, inside the sheet's frames) full width (+0x18) + spacing |
| 0x4218c0 | `Text_Draw` | (text, x, y, font, first, spacing): each character's frame (code − 32 + first; the fonts in System.gfx from 1 and 225 …) rectangle at x, y (truncated) + its offset, keyed; x on by its full width + spacing |
| 0x403df0 | `Skater_Hurt` | Text 2 shown, 500 ticks of the message (0x911e3c); a tip coin taken (0x911de0) lost: a `_LostCoin` (0x8fc8a8) falling from 75 above the player; the hurt sound |
| 0x40e930 | `Fx_MakeInView` | Makes the type 0x8fea14 (the subway's splash) at a place inside the view's width |
| 0x4028f0 | `Level_SetDone` | (slot; only 0, from a race's end) once per slot (0x8fc8b4): `g_levelDone` set, its first tick skipped (0x908180), the panel's ticks (0x8fc824) 0, its parts' places (0x8fc848, 0x8fc84c, 0x8fc840, 0x8fc850 at 700; 0x8fc83c, 0x8fc854 at −700), the count (0x90358c) 0 |
| 0x403600 | `Level_Messages` | Level texts: at tick 150 the level's name (95 + its number, from level 2) for 1000 ticks; on levels 2-3 not yet done, at 1450 a hint (48) for 1750; text 49 and `snd_MapBonus` when every coin is taken (`g_coins` = `g_coinsInLevel`, once: 0x911e44). Then the delay counted down; past it the chili's and the last pizza's chimes (0x911e48, 0x911e4c: `snd_MapBonus`); the slide up by 0.01 a tick, the ticks held, the slide down to 2, then none |
| 0x411580 | `Level_StartPanel` | (Not the end panel: misnamed before) until the level is done (`g_levelDone`) and once the fade is over: `g_startTicks` counted to 750 (0x433be4), then `g_startOver`; t (the ticks, counted back past 375) × 1/75 kept in 0 … 1, s = (sin(t π + π / 2) + 1) / 2: the left piece at (1 − s) × 320 (0x90fd54), the right at s × 330 (0x90fd50), the line s × 250 (0x8fc6b4); drawn by `Level_DrawHud`: Sprites.gfx 97 at 200 high, x the left − half, 98 at the right − half + 97's width + 326 (half: the two widths + 6, halved, − 5); the line at its place + 240: 209, the tips needed (the font from 195, spacing −1, + 2), 210 (5 on), centred on the view; a race: 99, 100 (half not − 5), 208 centred at 320 |
| 0x415dd0 | `Pause_Update` | (Game_Tick in states 0 and 1, `Game_PausedTick`) Nothing once `g_levelDone`. Escape, space or P (`Key_Pressed`): shown: `g_pauseMenu` set, its items (`Pause_FillMenu`), the first lit, `Game_SwitchPause`, the mouse let go (`Mouse_Capture` 0), `Snd_MuteLoops`, the music × 3, `snd_Menu`; hidden: cleared, `Game_SwitchPause`, a level's mouse held again, `snd_Menu`, the music × 7. Shown: a click outside the box (x 320 − `g_pauseWidth` / 2, `g_pauseTop`, `g_pauseWidth` × `g_pauseHeight`) hides it (the music left × 3); `Menu_Update` at 320 − text 93, the top + 36 (font 1): chosen, a level's item 0 continues (as hidden, no sound), 1 restarts (0x8fc6dc 0, `Music_Play(0)`, `g_nextMap` the maps list's current entry, 0x9141a0), 2 the world map (`g_leaveTune11` set), 3 the title (`Music_Play(0)`); the world map's 0 continues, 1 the title; then `Game_LeaveMap` (`g_paused` stays set until `Map_Started`: the fade still runs) |
| 0x411560 | `Level_ResetStartPanel` | (`Level_Begin`) `g_startTicks`, 0x8fea0c and `g_startOver` 0 |
| 0x415a40 | `Pause_FillMenu` | The pause menu's items (`List_Add` of texts): a level's 7, 8, 9, 10 (continue, restart, the world map, the main menu); the world map's 7, 10 |
| 0x415ac0 | `Pause_ClearMenu` | `List_Clear` of the pause menu's list (0x903468) |
| 0x415ad0 | `Menu_Update` | (list, x, y, font) A text menu's tick: each item (y + 15 each, 0x433c04) under the mouse (x, y, its width in System.gfx's font + 224, 11 high) is the hovered one, lit (`snd_Type`) when the mouse moved (`Mouse_Moved`); up and down (`List_Prev`, `List_Next`, round, `snd_Type`); a click on the hovered one picks it; picked, or Enter, or a button past the cursor keys (`g_buttonsPressed` ≥ 16): `snd_Confirm`, the music × 7, true |
| 0x415c50 | `Menu_Draw` | (list, x, y, font) Text 6 at x + text 92 / 5, y − 22; the items 15 apart, the lit one in the font + 224 with System.gfx 448 + font (`Obj_DrawFrame`) 14 to its left |
| 0x415da0 | `Pause_InitTop` | (A start-up initializer) `g_pauseTop` = 240 − `g_pauseHeight` / 2 (96 then: 192) |
| 0x4263c0 | `Game_SwitchPause` | Unless 0x434a74: `g_paused` switched, the clock's last time now, `Input_Clear` |
| 0x41da90 | `Mouse_Capture` | (on) Holds the mouse (0x912c78): its place kept, the cursor hidden and put at the view's middle; (off) the place back, the cursor shown |
| 0x41bb10 | `List_Selected` | (this) The list's current entry (+0xc of +4 entries, 16 bytes each from +0x14), or null |
| 0x41bbb0 | `List_Prev` | (this) The current entry one back, round to the last |
| 0x41bbd0 | `List_Next` | (this) The current entry one on, round to the first |
| 0x419be0 | `Mouse_Moved` | The mouse not where it was (0x91244c, 0x912450) |
| 0x426a78 | `sscanf` | The C runtime's |
| 0x4269e3 | `sprintf` | The C runtime's |
| 0x421750 | `Gfx_DrawBox` | (x, y, width, height, sheet, first, stride) A box of 3 × 3 frames: the top and bottom rows (0x421550), the left and right columns (0x421650), the middle tiled (0x421440) |
| 0x403a60 | `Level_Tips` | (`Game_Tick`) The tips paid (0x911e5c) counted into the tips taken (0x911de0) one every 25 ticks (0x911e60); the HUD's tips blink (0x911dc4) counted down |
| 0x416720 | `Cheats_Update` | (a key pressed this frame, not typing) Every key pressed kept (64, virtual codes); a word at their end: SKATE toggles 0x911e08 (every world map marker and obstacle shown and open; on the world map with no fade it is left for `Map` again, else `snd_PickUpA`), SLIPPERY 0x911e0c (the skater kept safe), SPEEDUP 0x911e10 (sped up kept at 5; 0x911e14 cleared), SKIP in a level (not a race, no fade) the tips needed taken and to `Shop`; each sets `g_cheated`. P pauses first (`Pause_Update`, `Input_Clear`), so the words with a P never get through |
| 0x4166d0 | `Cheats_Typed` | The word at the end of the kept keys |
| 0x41dc10 | `Key_AnyPressed` | A key pressed this frame (0x912c6c), not while 0x912870 |
| 0x402210 | `Snd_UpdateLoops` | One of the 9 looping sounds a tick: played at 255 − distance / 2 while its nearest (`Snd_KeepNearest`) is under 512, else stopped |
| 0x419b40 | `View_MousePressed` | (view): the left mouse button pressed this frame over that view |
| 0x415640 | `ShopCoin_Func` | `_ShopCoin`: a tip thrown onto the counter: speed 1.2, −1.8, + 0.02 a tick down, hidden; after 150 ticks gone, `_Particles`, `snd_CoinGet` (44100, 192), `snd_CoinCollect` (40000 + random 4100, 192). Drawn: Sprites 207, clipped left of the wipe |
| 0x421a00 | `Text_Wrap` | (text, width, font, first, spacing): the last space before a line passes the width made '@' (a line break); the lines' count and the widest |
| 0x421af0 | `Text_DrawWrapped` | (text, x, y, font, first, line height, spacing): '@' starts the next line |
| 0x419b60 | `View_MouseHeld` | (view): the left mouse button held over that view |
| 0x419b70 | `View_MouseRightHeld` | (view): the right mouse button held over that view |
| 0x4022b0 | `Snd_KeepNearest` | (slot, distance): keeps the smallest distance this tick for a looping sound (0x8fc690 + slot × 4; the fire posts' slot 8) |
| 0x40ed30 | `Hamster_Func` | `AnimDecor_Hamster`: hides its own frame; only inside the update range: the hamster's x runs 5 … 45 at ±0.15 (frame 46 one way, 47 back), a fast bob sin(+0xd8, + 0.06 a tick) × 1.5 and a slow one sin(+0xdc, + 0.002) × 3; drawn: 45 (the cage), 48 at +32, +10, the hamster at +x, +17 + both bobs while the slow one is below 2, then 44 over them |
| 0x40ebc0 | `Fish_Func` | `AnimDecor_Fish`: its place kept; speeds 0.03 … 0.09 across and 0.01 … 0.03 down at random, turned back (new random speeds, across 0.03 … 0.08) past ±13 across, below +10, above −6; frame 49 moving left, 50 right |
| 0x40eb90 | `Parrot_Func` | `AnimDecor_Parrot`: frames 42-43 at 0.03 a tick |
| 0x406920 | `LookingEyes_Func` | Two pupils looking at `g_player`: 0.02 of the distance, kept within −2 … +1 (left), −1 … +2 (right), −2 … +1 (down); drawn: frame 54 at x − 7 + trunc(left), and at x + 3 + trunc(right), y − 1 + down |
| 0x4066e0 | `Chili_Func` | The chili: bobs sin(+0xcc + 1.5, + 0.02 a tick) × 10 round its place; box −30, −30, 60 × 60 (list 2); a ring of 10 stars (frame 182, centred) at radius 50, angle (a + 0.2 n) × π, a turning 0.001 a tick, drawn inside the update range. Touched by the player (`Obj_FindOverlap`): 0x90817c set, the first time a sound (0x437840) and text 50 shown (0x4035c0, 1000, 400); then for 700 ticks it blinks (shown when tick & 31 > 16), the ring spins faster (+ 0.00002 a tick) and its radius shrinks then grows (speed −0.52, + 0.005 a tick); after that `_EnemySmoke` and gone (0x90b1b8 set) |
| 0x408c10 | `Exit_Func` | The exit: box 0, −50, its path's first point's x less its own (else 65) × 50 (list 2). Open once no customer is left (0x911dd4 0; level 1 also needs 6 tips, 0x911de0): the first time text 5 shown (500 ticks); the arrow's target (0x911e90 / 0x911e94) its place; touched: 0x8fc6fc set (the level ends); its frame 36 ↔ 37 when the tick count's low five bits are 31 |
| 0x407300 | `DropOffPoint_Func` | A customer, the look by the type's frame (38, 39 at a window or door; 51, 52, 53, 55, 56, 148 in the street). Made: 0x911dd4 + 1, 0x911ddc + 3, the profile's level value (0x9099d0) + 5; a box per look (52's in list 16, a platform); a random face 0-9 (+0xc8; frames 25-34, 4 without eyes) and its eyes' places (+0xe0, +0xe4, +0xe8) by look and face. A tick: not the current one (its map object's first int ≠ 0x911de8): 38, 39, 51, 53 hidden; the current: 0x90fd5c, shown, the arrow's target its place, the pizza's place by look; touched (`Obj_FindOverlap`, the first time): +0xcc 450; at 450 `_DeliveredPizza` there, the skater held (0x8fea10 1450), 0x911df0 set, the camera's look there (0x911df4 / 0x911df8, 0x911dfc 0); counting down to 0: its third int 1 sets 0x911de4, `_Reciept` there, 0x911dec the current, 0x8fc6d8 the rating (3 → 5 coins), 0x911de8 −1, 38 and 39 gone, a sound by face. Every one: the eyes look at the player (+0xd4 … +0xdc: a step past 30 pixels, two past 100); 148 carried by its first link's object (y − 35), a rope's sway (+0xf0, +0xf4). Drawn (2, when shown): body (40 or 41), face and eyes (35, or 54), 148's rope (40 × 149); message 1024 (`Level_DrawHud`, the current one): until touched the bubble (11, and 13 when the tick count & 127 > 64) at a place by look (+0xfc, +0x100) |
| 0x408820 | `DeliveredPizza_Func` | `_DeliveredPizza`: frame 15 − the rating (0x433bcc); 0x8fc87c; from the HUD's last pizza (width − 40 − 35 × (customers left − 1), 10) where it blinks 250 ticks (shown when the tick count & 63 ≥ 33), then eased (sin, 200 ticks) to its place; there `_Particles`, gone. Message 1024: its frame |
| 0x406ac0 | `Reciept_Func` | `_Reciept`: its y the camera's look (0x911e00) + 140, at most the player's y − 200, at least the camera's + 100; 0x9032f8. A tick (+0xcc, held by the left mouse button, control, Enter or shift / control / space pressed: between 50 and 898 it jumps to 899): the stages (+0xd0) at 300, 450, 600, 800, 900, 1000; stage 0 unrolls (+0xc8 to 85 in 75 ticks), 7 rolls up from 950: done, three `_Particles` (order 290) 40 apart, the next customer (0x911dec + 1), 0x911dd4 − 1, 0x911dd8 + 1, the look and the hold cleared, the rating 3; the last customer: text 51, 0x911e4c set. Stage 5: 0x8fc6d8 `_BonusCoins` at its x and the customer's y. Bobs sin(+0xd4 + 1.5, + 0.02) × 10. Message 1024: the clip parting at its line: 65 above, 66 below, between them the lines 67-71 by stage, the rating and the tip (2 at 3) in Sprites.gfx's font from 56 |
| 0x406370 | `BonusCoins_Func` | `_BonusCoins`: thrown 0.4 … 0.7 a tick (0.1 … 0.19 when 0x911de4) to a random side, −0.6 … −2.6 up; box −16, −16, 32 × 32 (list 2); frames 17-24 at 0.06 … 0.07. A tick: falls 0.02; after 100 ticks taken by the player (a `_FlyingCoin` of 1: 0x903304, a sound); floors bounce it at half the last speed three times, then it stops; walls and the screen's sides turn it |
| 0x4061b0 | `FlyingCoin_Func` | `_FlyingCoin`: its place on the screen kept, eased (sin, ×0.005 a tick) to the HUD's tips (25, 60); after 180 ticks `Level_AddTips` with its value (0x903304), gone |
| 0x403a30 | `Level_AddTips` | (n) 0x911e5c + n, the HUD's tips blink 320 ticks, a sound |
| 0x4116f0 | `Level_DrawHud` | (`Game_DrawHud`) Message 1024 to the current customer (not in a race), the pizza delivered and the receipt; the score (System.gfx 484 at 10, 10, its font from 489 at 50, 13); not in a race: the tips (485, 486 blinking, 487; the number at 63, 49) and those needed (Sprites.gfx 228 at 44, 76, its font from 213); a pizza (12) a customer left from the top right (the last one not while delivering); the arrow (`Graphics/Arrow.gfx` at 310, 10: 32 frames round from the angle between the player's x, the camera's y + 32 and 0x911e90 / 0x911e94) unless delivering, the exit reached or no target; the level's start panel (0x9115b0) |
| 0x425790 | `Obj_LinkedObject` | The object made from the object's map object's first link (the map's records +0x20), or 0 |
| 0x424b60 | `Obj_DrawFrameAt` | (x, y, sheet, frame, …): a frame at a screen place (the HUD) |
| 0x4205f0 | `Math_Angle` | (x1, y1, x2, y2): atan2 of the unit vector's x over its y (radians) |
| 0x420630 | `Math_ToDegrees` | Radians × 57.295776 |
| 0x408ae0 | `LostCoin_Func` | `_LostCoin` (`Skater_Hurt`): 0.6 a tick, negated when the player's speed is not below 0, negated again when it moved right; −1.2 up, falling 0.01 a tick; box −16, −16, 32 × 32 (list 2). Its bounces (floors −0.8, walls) need +0xc8 below 0, which never happens: it falls away |
| 0x40b990 | `Cat_Func` | Cat: box −22, −40, 44 × 40 (list 4), hit points (+0x38, `Enemy_HitPoints`), a cry timer (+0xcc 50). A tick: `Obj_WalkPath` 0.15; inside the update range frames 0-19 at 0.1; the hit (+0xc8 safe ticks clear +0x1c; +0x1c set and not safe: a point lost; none left: `_EnemySmoke` worth 50 at y − 15, a sound, gone; else flash 16, safe 10); a cry every 0 … 250 ticks by distance |
| 0x40b820 | `Bird_Func` | Bird: box −25, −6, 50 × 20 (list 4). A tick: `Obj_MoveAlongPath` 0.8 (facing its way); inside the update range frames 0-24 at 0.13, the hit as the cat's (75 points, at its place), its cry |
| 0x40c5c0 | `Fish_Func` | Fish (leaping): box −15, −15, 30 × 30 (list 4), its place kept (+0xcc y, +0xd0 x), +0xc8 50. A tick: falling, frames 0-15 at 0.25 (`Obj_AnimateOnce`); +0xc8 − 1 reaching 0: back at its place, up at its map object's first float, frame 0, a splash 30 below (in view, `Obj_BoxInView`), a sound; falling 0.01 a tick, x − its second float; back below its place − 20 while falling: +0xc8 500, a splash 60 below; the hit (+0xd4 safe) as the cat's, 50 points |
| 0x423000 | `Obj_WalkPath` | (object, speed): across towards the x of the path's control point at +0x78 (the path from its start: for a there-and-back path of one point, that point then the object's own place), facing its way (+8); there, the next one, round the path's segments (+0x34) |
| 0x4256a0 | `Obj_BoxInView` | The object's box inside the view (map coordinates, or the screen's when its first dword is set) |
| 0x411c60 | `Enemy_HitPoints` | (type function): 1 for every type |
| 0x408d60 | `Lift_Func` | Lift1, Lift2, BuoyLift: a platform (list 16), box by frame (0: −48, 1, 96 × 12; 1: −44, 1, 88 × 12; 153: −40, 0, 80 × 12), its speed its map object's first float (+0xcc). A tick by its map object's first int: 0 `Obj_MoveAlongPath` always; 1 while ridden (+0x70, cleared); 2 from the first ride on (+0xc8); 3 while +0xc8, which +0x10 toggles (set elsewhere: to read); never mirrored |
| 0x409a60 | `Boat_Func` | Boat: a platform (list 16; −80, 0, 160 × 30), its place's y (+0xd0). Rocking (+0xd8): sin(+0xc8, + 0.01 a tick) × the amplitude (+0xd4, back up to 8 by 0.03); a spring to its place (0.01 a tick, damped 0.002; settled within 0.1 and 0.4 pixels: rocking again). Ridden (+0x70) by the player after a tick without a rider (+0xdc): sinks 0.6 a tick, rocking and amplitude 0, splashes 70 pixels to each side and below, a sound |
| 0x40c970 | `Duck_Func` | Duck: within the screen's width of the player, frames 0-15 at 0.1, `Obj_MoveAlongPath` 0.25, bobbing sin(+0xc8, + 0.02) × 5 round its place's y (+0xd0); a quack every 0 … 250 ticks |
| 0x40ca90 | `Duckling_Func` | Duckling: follows its first link's object (`Obj_LinkedObject`): more than 50 pixels behind or ahead, ± 0.001 a tick, else easing off 0.0005; frame 154 going left, else 155; bobbing sin(+0xc8, + 0.04) × 3; a peep every 0 … 250 ticks (one of two at random) |
| 0x40b140 | `Cone_Func` | Cone: box −9, −20, 18 × 21 (list 2). Touched by the player (list 1) or an enemy (list 4): thrown their way (their last speed × 0.7 ± 0.4 … 0.8), up −0.6 − half their speed − 0 … 0.6, flying (+0xc8), spinning +0xcc (0.1 … 0.5, negative to the left: frames 0-31 forwards or back, `Obj_AnimateBack`), a sound unless one in the last 8 ticks (+0xd0). Flying: moved, falling 0.01 a tick |
| 0x40df80 | `Drill_Func` | Drill: box −15, −65, 30 × 65 (list 4), hidden (drawn by itself). A tick: `Obj_WalkPath` 0.3; in view (`Obj_BoxInView`): frames 0-1 at 0.05, the hit (75 points, smoke at y − 30), a shake (+0xcc) of −3 … 3 every 16 ticks, every 8 ticks its motion to 0x9032e8 and a `_StoneParticle`; its sound's distance (slot 1). Drawn inside the update range: its frame at y + shake and 2 or 3 (tick count & 63 > 32) at y + 3, both by (0.5, 1) of Drill.gfx |
| 0x40dec0 | `StoneParticle_Func` | `_StoneParticle`: 0 … 0.6 a tick to a random side plus 0x9032e8, 0 … 0.6 up, frame 170 … 172.99; moved 41 ticks, then gone |
| 0x40c270 | `Saw1_Func` | Saw1: box −12, −32, 18 × 60 (list 4). `Obj_MoveAlongPath` 0.5 (facing its way); inside the update range frames 0-7 at 0.05, the hit (50 points), its sound's distance (slot 0) |
| 0x40c3a0 | `Saw2_Func` | Saw2: as Saw1 with the box −32, −14, 60 × 18 |
| 0x40e470 | `Tire_Func` | Tire: box −21, −42, 42 × 42 (list 4); 0.6 a tick towards its path's first point. Waits until in view (+0xc8); then within the screen's width of the player: rolls (frames 0-3 at 0.08, back when moving right), walls turn it, falls 0.01 a tick, a floor throws it up at 1 (`_Particles`, a sound); landed on (+0x1c) it's cleared, a sound (+0xcc 16 ticks between) |
| 0x4258c0 | `Obj_AnimateBack` | (object, first, count, speed): the frame put back to first when outside first … first + count, moved back by speed, round (count added while below first); true when it went round |
| 0x40e800 | `EnemyStars_Func` | `_EnemyStars`: hidden, +0xcc a random angle. A tick: +0xc8 + 0.2; below 30 frames 0-15 of Star.gfx at 0.12; then its sheet Sprites.gfx (+0x58) and 110-115 once at 0.12, gone. Drawn inside the update range: five frames centred at angle (+0xcc + 0.4 n) × π, radius +0xc8 + 8 |
| 0x40d880 | `Sparkle_Func` | `_Sparkle`: frames 173-181 once at 0.015, then gone |
| 0x40ae30 | `Cart_Func` | Cart: box −23, −45, 44 × 45 (list 4); 0.5 a tick (left; right when its map object's first int is set). Within the screen's width of the player: frames 0-15 at 0.1 (round, a sound), moved, walls turn it (mirrored left); landed on (the hit): five `_Vegetable` (frames 92-96) and a `_CartParticle` at y − 20, a sound; its sound's distance (slot 6) |
| 0x40a9e0 | `Vegetable_Func` | `_Vegetable`: 0.3 … 0.7 a tick to a random side, −0.6 … −1.6 up (+0xcc), falling 0.02; after 200 ticks (+0xd0) taken by the player: `_ScorePopup` of 75, a sound; floors bounce it at half three times (+0xc8), then it stops; walls turn it. Box −10, −10, 20 × 24 (list 2) |
| 0x40ac60 | `CartParticle_Func` | `_CartParticle`: hidden, −1 up unless set, +0xcc a random angle, +0xd0 a random frame 0 … 8. A tick: +0xc8 + 0.3, falling to 3 by 0.015; gone at 500. Drawn (not delayed): 24 pieces, piece n while n + 12 > +0xc8, at angle +0xcc × π + (n / 8) × 0.375, distance (n / 8 + 1) × (+0xc8 + 20) / 4, frame + (+0xd0 + n round 8) |
| 0x409790 | `DoubleLift_Func` | DoubleLift1, DoubleLift2, DoubleSwing: platforms (list 16, box 6, 6, 70 × 8), hidden (drawn at their top left by themselves; 63, the swing, with its ropes: frame 64 at x + 6 and + 76, from y − 2 up by 4), +0xd4 its place's y, 10 lower. Ridden (+0x70) the first time: its target speed (+0x98) 0.3, its linked object's −0.3 (+0xd8 set); not ridden after: both 0; past its map object's first int below its place: both 0. The speed (+0x9c) to the target by 0.003 a tick (0 within 0.01 when the target is 0) |
| 0x40c0c0 | `Scissors_Func` | Scissors: box −10, −30, 20 × 30 (list 4), +0xc8 1. Frames 0-7 at 0.1, falling 0.02; a floor: −1.3 up (+0xc8 + 1) or, the third time, −2.5 (+0xc8 1), a sound near; the hit: 100 points |
| 0x40c4d0 | `Tool_Func` | Tool: box −12, −32, 18 × 60 (list 4). `Obj_MoveAlongPath` 0.5, frames 0-49 at 0.15, the hit: 25 points |
| 0x40da20 | `Hand_Func` | Hand, Hand1 (Sprites 151, 152): box −10, 0, 20 × 20 (list 4), hidden, its place's y (+0xd4), delayed (+0x20) its map object's first int. Within the screen's width of the player: +0xcc + 0.015, +0xd0 sin × 25, y its place + that; going up a sound (+0xd8); the hit: 50 points at y + 5. Drawn inside the update range: clipped at its place + 3 on the screen; its box's top 0 and height its place − y (top 100000 when below: none); its frame by (0.5, 0) |
| 0x40cc70 | `SmokeVent_Func` | Smoke: a vent, its box (−20, −80, 40 × 80, list 4) empty but while blowing; delayed (+0x20) its map object's first int. In view: +0xc8 a tick; stage (+0xcc) 0 frames 0-1 at 0.05, after 500 ticks 1 (a sound); 1 frames 1-6 once at 0.065, then 2; 2 the box, frames 6-7 at 0.05, after 500 ticks 3; 3 no box, frames 6 back to 0 (`Obj_AnimateOnceBack` 0.065), then 0. Landed on: cleared (the skater doesn't bounce off it) |
| 0x40d8c0 | `Suitcase_Func` | Suitcase: box −25, −40, 50 × 40 (list 4). Within the screen's width of the player: frames 0-1 at 0.03, `Obj_WalkPath` 0.5, the hit (25 points at y − 20), its sound's distance (slot 7) |
| 0x40dc80 | `Umbrella_Func` | Umbrella: box −25, −60, 50 × 60 (list 4), its place's x (+0xd8), +0xc8 minus its map object's first int. Falling 0.02 a tick up to 0.2, then frame 0 and swaying sin(+0xd0, + 0.018) × 25 (+0xd4); rising faster than 0.1, every 8 ticks a `_Sparkle` (in view) at x − 10 … + 10; x its place + the sway; on a floor still, +0xc8 + 1, at 250 jumps (−2.5, frame 1, a sound, +0xc8 0); the hit: 100 points at y − 40 |
| 0x40c850 | `Crab_Func` | Crab: box −25, −30, 50 × 30 (list 4). Within the screen's width of the player: `Obj_WalkPath` 0.25, frames 0-15 once at 0.1 then again from a random place in 0 … 1 (a sound the first time, +0xd0); landed on: cleared (it can't be beaten; the skater is hurt) |
| 0x425940 | `Obj_AnimateOnceBack` | (object, first, count, speed): the frame put to first when above it or at first − count or below, moved back by speed; at or past first − count: held at first − count + 0.01, true |
| 0x40bb10 | `Dog_Func` | Dog: box −30, −50, 60 × 50 (list 4), +0xcc 50. `Obj_WalkPath` 0.5; inside the update range frames 0-23 at 0.2, the hit (100 points at y − 15), a bark (one of two) every 200 … 300 ticks |
| 0x40bcd0 | `Hedgehog_Func` | Hedgehog: box −25, −30, 50 × 30 (list 4), its place's y (+0xcc), +0xc8 500. Within the screen's width of the player, +0xc8 + 1: below 500 curled (frames 16-31 at 0.15, y + 2, a sound once: +0xd0); below 1250 `Obj_WalkPath` 0.25, frames 0-15 at 0.25, y − 1; then walking, its frames once more, then frame 22, y − 2, +0xc8 100 … 300. Landed on: cleared (the skater is hurt) |
| 0x40d250 | `Swirl_Func` | Swirl: box −15, −45, 30 × 45 (list 4), its speed its map object's first float (+0xcc; negated when its path's first point is right of it), moving (+0xd0) at once when its first int is 0. Frames 168-169 at 0.04; the player within its first int: moving; moving: walls turn it (1 a tick up), falling 0.02, floors stop the fall; every 8 ticks a `_StoneParticle` (its motion to 0x9032e8); the hit: 50 points at y − 30 |
| 0x40b4e0 | `Bumblebee_Func` | Bumblebee: box −18, −10, 36 × 20 (list 4), its speed its map object's first float (+0xcc). Within the screen's width of the player: frames 0-23 at 0.2; no points: `Obj_Chase` the player, else `Obj_MoveAlongPath`; the hit: 75 points; its sound's distance (slot 4) |
| 0x4230d0 | `Obj_Chase` | (object, target, collide): the unit direction to the target; each speed towards 0.25 of it by 0.005 a tick; facing it (+8); moved, stopped by walls, ceilings and floors when collide |
| 0x409fa0 | `Fountain_Func` | Fountain: as `FirePost_Func` (a platform −40, −10, 80 × 10, list 16; speed its first float × 0.9; frames 86-87; drops; slot 8) with its ground less 16 (+0xc8); drawn: 84 at x − 40, ground − 106, the jet clipped above that (frame + 2 at x − 10; + 4 at x − 5, y + 37 / 143 / 249) |
| 0x40a820 | `Leaves_Func` | Leaves, Leaves1-3 (126-129): box −2, −2, 4 × 4 (list 2), its base x (+0xd0). Falling (+0x9c), the base moved by +0x98, x the base + the sway (+0xcc); a floor stops it; walls stop it across; else up to 0.2 falling 0.03 more a tick and slowing 0.003, then swaying sin(+0xc8, + 0.018) × 25. Touched by the player or an enemy while at rest: up −|the player's speed × 1.7|, across its speed × 0.8 |
| 0x408ef0 | `Rope_Func` | Rope (57): hidden, its end its path's first point's x (+0xc8). At tick 10 a platform −5, 6, the length + 10 × 7 (list 16). Drawn: 57 at x − 87; 1 + (end − x) / 18 links (58-61 by turns) every 18 pixels, sagging 1 / 2 / 3 with the player within 40 / 30 / 15 of the link's middle and not moving up or down; 62 at the end |
| 0x40b670 | `Ball_Func` | Ball: box −14, −30, 28 × 33 (list 4). Within the screen's width of the player: falling 0.01; in the air its fastest fall kept (+0xc8); on a floor frames 0-7 once at 0.1, then thrown up at that speed, frame 0 (sounds by +0xcc); landed on: cleared, stopped |
| 0x40e370 | `BubbleMaker_Func` | Bubble: hidden; every N … 2N ticks (+0xc8; N its map object's first int) a `_Bubble` at x − 10 … + 10, a sound |
| 0x40e1d0 | `Bubble_Func` | `_Bubble`: box −5, −5, 10 × 10 (list 2), its place's x (+0xd8), +0xcc −1, a phase 0 … 2π (+0xd0), sway 10 … 20 (+0xdc), rising 0.04 … 0.14 (+0x9c). Rising: frames 156-161 once at 0.05, x its place + sin(phase, + 0.015) × sway, y − the rise; touched by the player: +0xcc 250 (a sound); after 2500 ticks (+0xc8) +0xcc 1; above 0: frames 162-167 once at 0.07, then gone |
| 0x40ce50 | `Car_Func` | Car: box −21, −16, 42 × 16 (list 4), its speed its first float (+0xd0; negated and mirrored when its path's first point is left of it). Started once within the screen's width of the player (+0xd8): frames 0-1 at 0.04, moved; a wall, or another car (list 4) with +0xd4 0: −1 up, three bounces (+0xcc), the speed × −0.4, 100 ticks (+0xd4), a sound; falling 0.03; a floor: bouncing at half, else counting down +0xd4 still, else stopped cars turn round (mirrored by the new speed); the hit: 100 points; slot 2 |
| 0x40d600 | `Lawnmower_Func` | Lawnmower: box −20, −35, 75 × 35 (list 4). `Obj_WalkPath` 0.5; within the screen's width of the player: frames 0-2 at 0.015, the box's left −20 facing right (+8) else −55; the hit: 50 points, the smoke at x ± 15, y − 20; in view `_Grass` at y − 30 (15 %); slot 3 |
| 0x40d800 | `Grass_Func` | `_Grass`: frame 122 … 125.99, −1 … −2 up, falling 0.02; gone after 200 ticks |
| 0x40a6c0 | `Biplane_Func` | Biplane: box −22, −11, 44 × 22 (list 4). `Obj_MoveAlongPath` 0.8; within the screen's width of the player frames 0-14 at 0.05, the hit (75 points), slot 5 |
| 0x40bf40 | `Snake_Func` | Snake: box −45, −12, 90 × 12 (list 4). Within the screen's width of the player: +0xc8 + 1, below 50 frame 0, else `Obj_WalkPath` 0.1 and frames 0-7 once at 0.1 (then +0xc8 0, a sound); the hit (+0xcc safe): 25 points |
| 0x40d4b0 | `SwirlNodes_Func` | SwirlNodes: box −15, −45, 30 × 45 (list 4), its speed its first float (+0xcc). Frames 168-169 at 0.04, `Obj_MoveAlongPath` at its speed, every 8 ticks a `_StoneParticle`; the hit: 50 points at y − 30 |
| 0x409110 | `Swing_Func` | Swing: a platform (list 16; 6, 6, 70 × 8), hidden, its pivot its path's first point's y (+0xc8), its place's y (+0xd4), ready (+0xd0), its clip (`Obj_SetClipRect`) from its x, its y less whole 16s down to the pivot, 100 right and down. Ridden while ready: 0.3 down (+0xd8 10); falling by its speed, the speed − 0.005; back at its place still, ready when not ridden. Drawn: 63; 2 + (y − pivot) / 4 rope links (64 at x + 6 and + 76, from y − 2 up by 4) |
| 0x409340 | `Swing2_Func` | Swing2: a platform (list 16; 6, 6, 70 × 8), hidden, its pivot (+0xc8), its place's y (+0xcc, +0xd4), 10 below. Not ridden: above its place + 0.1 going up (+0x3c 1), below − 0.1 down (2); ridden: down, past its first int below its place up; down: speed to 0.3 by 0.003, up: to −0.3. Drawn as `Swing_Func` without the clip |
| 0x409590 | `SwingMoving_Func` | SwingMoving: a platform (list 16; 6, 6, 70 × 8), its pivot its path's first point (+0xc8, +0xcc), its place (+0xd0, +0xdc), its rate ±0.016 by its first int (+0xe8). A tick: x its place + sin(+0xd4, + rate / 2) × 100, y its place + cos(+0xe0, + rate) × 20. Drawn: (y − pivot) / 4 rope links slanting from the pivot to it (64 at + 6 and + 76) |
| 0x409cb0 | `BuoyWater_Func` | BuoyWater: a platform (list 16; −35, 0, 70 × 20). `Obj_MoveAlongPath` at its first float, its y kept; rocking up to 5 as `Boat_Func` (the spring 0.01, damped 0.002); the player landing after a tick without a rider (+0xe0): 0.5 down, a splash 60 below (`Fx_MakeInView`) |
| 0x421410 | `Obj_SetClipRect` | (object, left, top, right, bottom): its own clip (+0x44 … +0x50; −1 none), used by `Obj_DrawAll` |
| 0x406640 | `SpeedUp_Func` | SpeedUp (not placed in 1.02's maps): box −8, −8, 16 × 16 (list 2), its place's y (+0xd0); bobbing sin(+0xc8 + 1.5, + 0.02) × 10; touched by the player: 0x90fd58 2500, gone |
| 0x41cf10 | `Gfx_DrawFlash` | A sheet's rectangle clipped to the clip rectangle, every pixel its mask (+0x28, a byte a pixel) marks drawn as colour 240, 240, 240 (16, 24 or 32 bits), read backwards when mirrored: the hit flash's silhouette |
| 0x41d480 | `Gfx_DrawFlashWrapped` | `Gfx_DrawFlash` round the screen's edges by flags (1 x, 2 / 4 y): the parts past an edge drawn again at the other |
| 0x4022e0 | `Snd_VolumeAt` | (x, y): an effect's volume, 255 less half the distance from (x × 0.3 + the player's x × 0.7, the player's y) to it; 0 from 510 |
| 0x402340 | `Snd_RandomFrequency` | (base, spread): base − 1 + a random 0 … spread (truncated) |
| 0x402100 | `Snd_MuteLoops` | (`Game_LeaveMap`, pausing) the 9 loops' volumes 0; the train's (0x433b94) and the skater's roll (0x433b90) stopped |
| 0x402160 | `Snd_ResetLoops` | (`Level_Begin`) the 9 loops stopped, none near (999), their samples in slots: saw, drill, car, mower, bee, plane, cart, suitcase, fountain |
| 0x4035c0 | `Level_ShowMessage` | (text, ticks, delay): the message at the screen's bottom (0x90e3fc), held that many ticks (0x8fc8ac; −1 none), after the delay (0x90359c), its slide (0x903598) from 0 |
| 0x403780 | `Level_DrawMessage` | While 0x8fc8ac ≥ 0: the message centred at x 320 in the system font (from frame 1), y (sin(slide × π + 1.5) + 1) / 2 × 30 + 455: up from below the screen as the slide goes 0 … 1, down again 1 … 2 |
| 0x4168b0 | `Game_StateFromMap` | (`Level_Begin`) `g_gameState` by the current map's name: `Map` 1, `Loading` 2, `Trial` 3, `Title` 4, `Options` 5, `Profiles` 6, `Shop` 7, `Help` 8, `End` 9; any other map 0, a level |
| 0x4027d0 | `Fade_Draw` | While fading: a 20 × 15 grid of System.gfx frames over the screen, each cell's frame the fade (0x911e54) + 459 + trunc(column × 0x9035a0 + row × 0x9035a8), kept in 459 (black) … 483 (clear); 0x8fc6b8 set when every cell is at the fade's end (459 out, 483 in) |
| 0x402980 | `Race_EndPanel` | A tick of the race's end panel (after its first): a button, Enter, Escape or a click after 100 ticks closes it (the skater's box and look back): counted, to `Map` (0x911e2c set); else the count finished at once. The parts eased in (× 0.96 + k from ticks 120, 300, 340, 360: the title to 200, the lines 175, the coin 237, the count and labels 330, the stars 230); the count + 0.25 a tick once the count is near its place, while below the coins + 0.7; `snd_Swosch` at 130 (32000 Hz), 310, 340, 370; `snd_ShopBlink` every 64 ticks once a new best is counted; `snd_ShopCount` every 4 coins; at each threshold (0x903670, 0x9032f0, 0x8fc88c) a `_StarParticles` at the stars' x + 81 / 111 / 141, 268, `snd_ShopStar` |
| 0x402d90 | `Race_DrawEndPanel` | While `g_levelDone` (from tick 11): slot 0, clipped to rows (160 − ticks) × 4 … ticks × 4 − 160 (opening from the middle): System.gfx's box (450-458) at 150, 100, 340 × 240; clipped to 152 … 487: text 11 (font from 585), Sprites 185 lines, 189 the coin, text 12, the count (809) of text 13 (1033), the best (14) or "new record" (15) blinking once counted, text 16, the rank's stars (187, then 186 / 187 lit by each threshold), the thresholds "%d = " with small stars (188). Slot 1 (never set): text 94's box with texts 18, 19 |
| 0x403910 | `StarParticles_Func` | `_StarParticles`: made, the last one (0x90fd3c), hidden, a random angle (+0xcc); a tick: moved by its speed, +0xc8 + 0.08, gone at 6; drawn (also again by `Game_DrawHud` in a race): its five frames from its first (223-227), centred, round its place on the screen 8 + 3 × +0xc8 out, from the angle × π, 0.4 apart |
| 0x405280 | `SkaterMini_Func` | `SkaterMini`: the skater on the world map, `g_player`; box −10, −10, 20 × 20 (list 1); its place the profile's values 3, 4 (0x90fd04, 0x90fd1c: its tile's centre, kept every tick) when both set. Walking (+0xc8) to a target tile (+0xd0, +0xd4) from the last tile passed (+0xd8, +0xdc), the way (+0xe0: 1 left, 2 right, 3 up, 4 down): at each tile (+0xcc −1) the target's angle (`Math_Angle`: 0 down, 90 right) picks among Main's open sides (not solid), never back: 45-134 right, else (below 90) down, else up; 135-224 up, else (below 180) right, else left; 225-314 left, else (below 270) up, else down; else down, else (from 315) left, else right; none: on its way, or (no way yet) left, right, up, down; none: stopped (0x911e88, its place 0x911e74 / 0x911e78). 1 a tick, × distance / 16 within 8 of the target, × 0.1 within 1, snapped within 0.1. A cursor key held (not walking; keys read after 0x911e84 ticks): the first way open, the target the last tile along it before a side opens, a marker's tile (`Map_IsMarkerTile`), 10000 pixels or a solid tile; 0x911e80 set, 0x911e7c −50. A click on a path tile (20, 24, 31, 44, 4-7, 61-64): the target there (0x911e8c). The obstacles (list 8, `Obj_FindOverlap8`): frames 41, 42 stop it (their hint 0x433be0 = +0x34); one with +0x3c set: its +0x38 1, the keys wait 250. Rolling: `snd_SkaterRoll`; frames 0-3 left, 4-7 right (0.075), 8-11 down, 12-15 up (0.05) |
| 0x40ef40 | `MapMarker_Func` | `Level` (16), `Home` (18), `Race` (19): a world map marker, its number the map object's first int (+0x3c), box −14, −10, 30 × 21 (list 2); lit (+5: 21-24) while the mouse is over it. Made: its slot opened (−1 → 0), a done level's look 17, `Home` done; its bob's phase random 0-10. A tick: the bob (+0xd4) sin(+0xd0 + 0.02 + 1.5) × 8.5 (done 3.5); first: hidden while the marker it links to is not done, blinking (+0xdc) when it is but not seen (0x9081e8), the cheat 0x911e08 shows all; shown its tile in the marker tiles (0x9115b4 …), its race flag (table 8). Chosen (no fade; Enter, a button past the cursor keys or a click, or the skater stopped on it after a click's walk) with the skater on its tile (or clicked there): `Shop` (Home), `Race%s%d` (its thresholds, ints 1-3, into 0x903670 …) or `Level%s%d` ("0" before 1-9), the slot (0x433b98), 0x911e2c set, `Game_LeaveMap`. Blinking: after 160 ticks `snd_Mark` (44100 Hz, 224) every 64; at 767 seen, a `MapStarPuff` when in view. Drawn: hidden (not Home) or blinking a dot (20; 19's 25); open and not done (a race: no best) the flag (26) at −7, −40 − bob; done its stars (28 none, 29; all four twinkle with 30: (ticks − trunc(+0xd0 × −8)) & 255 between 10 + 15 n and 45 + 15 n, exclusive) at −25, −12, +2, +16, −30 − bob; Home its sign (31) at −9, −37 − bob. After the fade, not paused: a new profile's (0x911e28) marker 2 text 20 blinking (tick & 127 > 64); else the mouse over it, or the skater on it 50 ticks after a key's walk: its name (text 95 + number) in a yellow (242, 232, 107) box with a black line (`g_spritesSheet` font from 321), `snd_Mark` once |
| 0x405210 | `Map_IsMarkerTile` | A map place's tile centre is one of the shown markers' (0x9115b4 / 0x9119b0, 0x8fc6e0 of them) |
| 0x422030 | `Obj_FindOverlap8` | `Obj_FindOverlap` over list 8 (the world map's obstacles) |
| 0x40ef10 | `Map_SeeStates` | The profile's level states copied to the seen ones (0x9081e8; picking a profile, the help screen to the shop) |
| 0x41dc30 | `Key_Pressed` | A key (virtual code) pressed this frame (not while typing a name or 0x913564) |
| 0x419ba0 | `View_MouseInRect` | (view, x, y, w, h): the mouse inside the rectangle of that view |
| 0x40ff50 | `MapObject_Func` | The world map's `MapObject`s (frames 41-64, 72, 88, 104, 120). Made: its frame kept (+0xd8), 43-64 drawn as 33 (a closed gate); hidden (drawn by itself); numbered as made (+0xe8 = +0x34, 0x9002d8): the profile's table 0x907578 by that number −1 → 0, 1 (removed before) starts removing at once (+0x38 1); cages (72-123) numbered (+0xec, 0x911dc8). Tick 3: unlinked shown (+0xc8): cones (41) and rocks (42) in list 8 (box −22, −22, 44 × 44), open (+0xcc sign, +0x3c removable) once the levels done (slots 2-254 done, not races; +0xf0) reach the map object's int 1, the rest open by the stars total ≥ int 0; linked: shown once that level is done, open by its stars ≥ int 0 (box −24, −32, 48 × 46, list 8); shown not open (cages, gates) in list 4 (−14, −10, 30 × 21); the cheat 0x911e04 opens all. A tick: the sign's bob sin(+0xdc + 0.02 + 1.5) × 5; cages (exactly 72, 88, 104, 120) animated 0.03 round 4. Removing: the table's entry 1, 50 ticks, then gone: a cone or rock `MapStarPuff` at y + 1 and `snd_MapCone` / `snd_MapRock`; a gate a `MapPresentBox` of its frame (+0x3c); a cage its cat (72-75 `MapCat`, 76-91 `MapCatBlack`, 92-107 `MapCatGrey`, 108-123 `MapCatRed` at y + 3, its name 0x911dcc = +0xec), a puff and `snd_StompCart` (44100, 128); puffs and sounds only after the fade (0x8fc6b8) past tick 100. Drawn in view (−40 … +680, −40 … +520): shown its frame + the cage's, open the sign (32) at −1, −24 − bob. Named (not gone, after the fade, not paused): the mouse in −12, −12, 24 × 24 (not a key's walk), the skater on it after a key's walk (0x911e7c ≥ 1), or 0x433be0 its number: texts 44 (levels left), 45 (stars; 0x911e40 set), 43 (stars on the linked level, its name), open 46 (47 cones and rocks) in the yellow box (x − width / 2 kept 2 … screen − width − 6; y − 5 at most screen − 44; box at + 23), `snd_Mark` once |
| 0x410a70 | `MapPresentBox_Func` | A gate's present: hidden (drawn by itself); the lid's speed −1.1 (+0xd0), the look's rise 12 (+0xd8), closed (+0xe0); after the fade `snd_MapBoxOpen`, else (from an earlier visit) the lid gone (+0xd4 10). A tick (+0xc8 + 1): at 180 (past tick 260) a `MapStarPuff`; at 200 open; the bob sin(+0xe4 + 0.02 + 1.5) × 5 − 5; to 90 the rise − 0.2 (`snd_MapBonus` at 90 after the fade); the lid's y + speed, speed + 0.01, frame + 0.04. Drawn: closed (past tick 260) the box (34); the look (+0x3c) at y − 6 + bob + rise clipped above y − 3 (before 70 also left of x + 7: `Gfx_SetClip`); open (or before tick 261) 27 at y + 2, else the lid 35 + frame + 1 (to 6) at x − 1, y − 8 + lid's y |
| 0x411350 | `MapStarPuff_Func` | Made only after the fade (0x8fc6b8), else gone; hidden; t (+0xc8) 9, scale (+0xcc) 0.5, `snd_MapPoof`. A tick t − 0.06, gone at 0. Drawn: five stars at angles (1 + 0.4 n) π, (90 − t²) × scale away (sin for x, cos for y), frame 71 − t × 2 / 3; while 2 < t < 7 five more from 1.2 π, (49 − t²) × scale, frame 71 − t / 4 |
| 0x410d90 | `MapCat_Func` | `MapCat`, `MapCatBlack`, `MapCatGrey`, `MapCatRed`: a cat let out of a cage; its look +0xd8 = first frame − 80, its name +0xdc = 0x911dcc, put on its tile's centre, box −6, −10, 12 × 16 (list 16). After 200 ticks (+0xc8): at a tile's centre (both ways 15-17 into it, once: +0xcc) a random open way (up, down, left, right in that order, not back the way it came: +0xd0; none, a dead end: the list's unset first slot read, stack garbage), 0.1 a tick, frames look + 76 left, 80 right (4), 86 up, 84 down (2) at 0.015; an obstacle (list 8) turns it round. Named (every message): the mouse in −16, −20, 32 × 32 (not a key's walk), or the skater on it after a key's walk while in view: text 52 + name in the yellow box at x − width / 2 − 2, y + 8, `snd_Mark` once (+0xe0) |
| 0x413c90 | `Shop_Func` | `_Shop` (made by `Level_Begin` on `Shop`). Made: `_SkaterShop` at −50, 330; hidden; the level's (0x433b98) stars before (done, all tips, best coins all, chili) and now (the chili table set 1, the tips, served (0x90cc14), best coins written, then the chili taken counted): the better kept as tables (2 or more: tips all, 3: coins all, 4: chili 1); money (0x9081b8) the tips table summed; the pickups' looks (0x911560, 20: 195 + trunc(random × 11.99)); 0x8fc880 0; the bar +0x38 640; a new profile (tips needed −1) its hint (0x90344c) + 1 up to 23. A tick: past tick 500, open: a click, Enter, space, Escape or a button: at the summary's end (scroll ≥ 480), failed or a new profile (and the tips thrown or enough): the wipe (0x8fc6f4 3, the skater out: 0x903440 1); else skipped to the end (scroll 480, the stars, `snd_ShopStar`, a `_StarParticles` at 509 / 539 / 569 / 599, 427 each). +0x3c + 1. Before the tips are thrown (0x8fc880 < 251) or a new profile: the chef idle (0-19, 0.15), a babble once (`snd_ChefBabble1` / 2 even odds); after: the top bar uncovered 5 a tick, failed 0-19 at 0.1 and `snd_ChefTryAgain1`, else 20-39 at 0.15 and `snd_ChefExcellent1`, tune 8; scrolled past 430 that line stopped, `snd_ChefExcellent2` (3 or 4 stars) or `snd_ChefTryAgain2`. Past 400 the scroll + 0.5 to its target. Open: the stage's ticks (+0xd4) + 1, a star's blink (+0xf8, `snd_ShopBlink` each 32; in its last 64 `snd_ShopStar` and its burst); failed or new: the target 80; else the stages (+0xd0): 80, then a star (delivered), 1750 ticks, + 100, 750, the tips counted (+0xd8 / 25) then a star or `snd_ShopNoStar`, 1000, + 100, 500, the pickups counted (/ 10, 200 or more / 5), a star or not, 1000, + 100, 500, the chili's star or not, 1500, + 100 (the stages' ticks twice a tick). Drawn: before tick 381 black; the shutter opening from the middle (1.5 a tick from 380, the clip to it), the wipe from the right (1.85 a tick; at 640 to `Map`, or a new profile's first `Level01`); `Shop.gfx`; the chef (`PizzaChefIdle.gfx` at 460, 184 / `PizzaChef.gfx` at 460, 170); ShopSprites 2 at 490, 247; failed its banner (0 at 3, 3, 1 at 515, 3); the top bar black (new, or not thrown), its cover; text 28 centred on 555, 445; the four stars (186, lit 187, the newest blinking) at 495 + 30 n, 415; clipped to rows 387-466, scrolled: a new profile's hint (192; text 30 or 29; text 68 + hint wrapped at 520), failed (191; 31; 32 wrapped at 500), else 190 33, 193 34 with the tips counted (font 809) of text 13 and the coins' row (17-21 at 190 + 25 n, 595), 194 12 with the pickups counted and their row (at 190 + 12 n, 700), 109 35 with 36 / 37, 192 with 38-41 by the stars and 42 (`ShopCount` as counts rise, `ShopLine` at each new row) |
| 0x415780 | `SkaterShop_Func` | `_SkaterShop`: `g_player`, mirrored, its start x (+0xc8); `snd_SkaterRoll` (44100, 160). A tick: past 0x8fc880 250 the thrown count (+0xd0) the tips; at x 370 one more `_ShopCoin` at y − 50 every 32 ticks (`snd_Swosch` 44100, 224) until all the tips; all thrown: 0x8fc880 + 1. In (0x903440 0): x = start + (1 − (sin(t π + π / 2) + 1) / 2) × 420, t = ticks × 0.0025 up to 1 (then the roll stopped), frames 0-15 at 0.08; told to leave (1): unmirrored, out (2): x = start + (sin(t π + π / 2) + 1) / 2 × 420, frames 16-27 |
| 0x416040 | `Pause_Draw` | While `g_pauseMenu`: `g_pauseHeight` = the items × 15 + 51; the box (`Gfx_DrawBox`: System.gfx 450, rows 3 apart) at 320 − `g_pauseWidth` / 2, `g_pauseTop`; `Menu_Draw` at 320 − text 93, the top + 36, font 1 |
| 0x40e6a0 | `EnemySmoke_Func` | `_EnemySmoke`, where something went (an enemy beaten, the chili): made hidden, an `_EnemyStars` at its place (0x9081a4), `g_smokePoints` kept (+0xcc) and, unless −1, added to the profile's score; a tick: frames 130-145 at 0.12 (`Obj_AnimateOnce`, gone at the last), the points rise 0.15 a tick (+0xc8); drawn inside the update range: the frame centred, the points (`%d`) at x − 10, y − rise in System.gfx's font from frame 225 |
| 0x40e980 | `WaterSplash_Func` | `_WaterSplash`: hidden; takes the next of 32 droplet slots (`g_splashNext`; 25 droplets each: x 0x903678, y 0x9036dc, speeds 0x903740 / 0x9037a4, frame 0x903808, 126 floats a slot): from its place, frame 116 + 5.99 × random, x speed random − 0.5, y speed −0.9 − 0.9 × random; a tick: y speed + 0.02, both added; gone after 501 ticks (+0xcc); drawn inside the update range: each droplet's frame (top left) |
| 0x409ed0 | `WaterDrop_Func` | `_WaterDrop`: made 0 … 40 pixels to a random side, 0.2 … 0.4 a tick that way; falls 0.02 a tick faster each tick; gone 50 pixels below the screen |
| 0x40a300 | `FirePost_Func` | A fire hydrant: its speed the map object's first float (+0x58); box −40, −10, 80 × 10 (list 16); the ground (+0xc8) the first solid tile down from its place (32-pixel steps, up to 2000 below), its centre + 22. A tick: `Obj_MoveAlongPath` at 0.9 × speed (the jet's top); closer to `g_player` than the screen's width: frames 86-87 at 0.03, a `_WaterDrop` at +5 below when tick & 63 is 63 or at random (> 0.995), `Snd_KeepNearest` slot 8. Drawn: 83 at x − 20, ground − 106; clipped to the screen's rows down to ground − 106: the jet, frame + 2 at x − 9, y, frame + 4 at x − 4, y + 37 / 143 / 249; then 221 or 222 (tick & 31 > 16) at x − 7, ground − 108 |

### Globals

| Address | Our name | What it holds |
|---|---|---|
| 0x91289c | `g_screenWidth` | 640 |
| 0x912c74 | `g_screenHeight` | 480 |
| 0x9129a4 | `g_screenBits` | 16 (the DirectDraw set-up turns 15 / 16 / 24 / 32 from the mode into the one in use) |
| 0x912898 | `g_window` | The window |
| 0x91354c | `g_fullscreen` | Non-zero: full screen (`SetDisplayMode`, no cursor) |
| 0x913548 | `g_active` | Zero: the loop waits for messages (minimised, not focused: to check) |
| 0x913568 | `g_quit` | Non-zero ends the loop |
| 0x913560 | `g_fileError` | A data file was missing or corrupt: the message at exit |
| 0x912c84 | `g_userFolder` | `%PROGRAMDATA%\Arcade Lab\` (Vista and later) or empty |
| 0x912b68 | `g_logPath` | `log.txt` in the user folder |
| 0x90b204 | `g_settingsPath` | `…\Pizza Panic\settings.bin` (or `settings.bin` in the working folder) |
| 0x913540 | `g_surfacesLost` | Non-zero: the surfaces need restoring (`Game_Frame`) |
| 0x93fb14 | `g_ticks` | The frame's time step in 4 ms ticks (`Sys_TimeStep`) |
| 0x912894 | `g_ddraw` | The `IDirectDraw` |
| 0x912e08 | `g_primary` | The primary surface |
| 0x912c70 | `g_backBuffer` | The back surface the game draws into |
| 0x915218 | `g_gameView` | The game's one view (full screen) |
| 0x915204 | `g_pendingMap` | The map to switch to (`Map_ApplyPending`) |
| 0x8fc720 | `g_nextMap` | The map name the fade switches to |
| 0x911e50 | `g_fadeState` | 2 fading out, 1 fading in, 0 none |
| 0x9032e0 | `g_gameState` | 0 a level, 1 the world map, 2-9 the menus (to name) |
| 0x903338 | `g_player` | The player's object (`Skater_Func`; position +0x7c, +0x80) |
| 0x8fc884 | `g_race` | −1 on a `Race*` map (`Level_Begin`) |
| 0x911e1c | `g_levelDone` | −1 once the level is done (`Level_SetDone`) |
| 0x9081b0 | `g_coins` | The coins taken in the level |
| 0x90b1b8 | `g_smokePoints` | The points the next `_EnemySmoke` shows and scores (−1: none; the chili's) |
| 0x90817c | `g_chiliTaken` | −1 once the level's chili is taken (`Chili_Func`; also written at 0x416db7); the end panel counts it with the level's other goals (0x413d97, 0x41546f: text 36) |
| 0x911e98 | `g_splashNext` | The next `_WaterSplash` droplet slot (0 … 31, round) |
| 0x8fc838 | `g_typeEnemySmoke` | The `_EnemySmoke` type (`Game_RegisterTypes`) |
| 0x9081a4 | `g_typeEnemyStars` | The `_EnemyStars` type (made by `_EnemySmoke`) |
| 0x911dd4 | `g_customersLeft` | The level's customers not yet served (`DropOffPoint_Func`, `Reciept_Func`); 0 opens the exit |
| 0x911dd8 | `g_customersServed` | |
| 0x911ddc | `g_tipsNeeded` | 3 a customer; the level passed when the tips taken reach it (0x402390) |
| 0x911de0 | `g_tips` | The tip coins taken (`Level_Tips`; lost one at a time when hurt) |
| 0x911e5c | `g_tipsPending` | Tips on their way into `g_tips` (`Level_AddTips`) |
| 0x911de8 | `g_customer` | The current customer's number (the map object's first int), −1 while one is served |
| 0x911db4 | `g_mapStars` | The profile's stars (`Level_Begin` on the world map: slots 2-254 done, a race's table 9, else 1 + all tips + the chili + all coins); drawn at the world map's top left once slot 2 is done (`Game_DrawHud`) |
| 0x911e6c | `g_miniTileX` | The world map skater's tile centre (0x911e70 its y) |
| 0x911e80 | `g_mapKeyWalk` | Set by a key's walk, cleared when the mouse moves 4 pixels; 0x911e7c counts from −50 (the marker under the skater named once above 0) |
| 0x8fc880 | `g_shopServed` | The shop: ticks since the skater threw the last tip (past 250 the summary and the chef's verdict) |
| 0x8fc6f4 | `g_shopPhase` | The shop: 0 the shutter opening, 1 open, 3 the wipe out |
| 0x903440 | `g_shopSkater` | The shop's skater: 0 in, 1 told to leave, 2 out |
| 0x9032e4 | `g_shopWipe` | The shop's wipe (0-640) |
| 0x911560 | `g_shopPickupLooks` | The shop's pickups' row: 20 frames 195-206 |
| 0x90344c | `g_profileHints` | The profiles' sixth values: the chef's next hint (−1 none yet) |
| 0x90332c | `g_typing` | A name being typed (0x90e4fc the text, 0x903328 its length last checked) |
| 0x903464 | `g_profileAsk` | The profiles screen asks whether to clear the profile |
| 0x911e18 | `g_firstRun` | No settings.bin was read: the title's Start names the first profile |
| 0x911e20 | `g_helpToShop` | A new profile: the help screen goes on to the shop |
| 0x911e24 | `g_shopFirst` | A new profile's first shop |
| 0x911ea4 | `g_mouseStill` | The profiles screen: ticks the mouse stayed at 0x911ea8, 0x911eac |
| 0x911eb0 | `g_optionsSlider` | The options' slider held: 1 music, 2 sound |
| 0x433b84 | `g_musicVolume` | 0-21 (FMOD's × 7; 0x433b88 the effects' × 12) |
| 0x9035ac | `g_profileNames` | The six profiles' names, 0x20 each |
| 0x433be0 | `g_mapHint` | The world map's `MapObject` (its number) whose text stays shown: the obstacle the skater ran into after a key's walk; −1 at a click or a key's walk |
| 0x433bd8 | `g_mapAnchor` | The mouse at a key's walk (0x433bdc its y); off by 4 pixels, 0x911e80 cleared |
| 0x911e8c | `g_mapClickWalk` | Set by a click's walk; the marker the skater stops on is then chosen |
| 0x911e84 | `g_mapInputWait` | Ticks the world map's clicks and keys aren't read (250 after an obstacle starts going) |
| 0x9002d8 | `g_mapObstacles` | The `MapObject`s numbered as made (`Level_Begin` 0) |
| 0x911dc8 | `g_mapCages` | The cats' cages numbered as made (`Level_Begin` 0) |
| 0x911dcc | `g_mapNextCat` | The next `MapCat`'s name (text 52 + it) |
| 0x911e40 | `g_mapStarBlink` | A stars obstacle named: `Game_DrawHud`'s star total blinks (29 / 30), then cleared |
| 0x907578 | `g_profileObstacles` | The profiles' 128 `MapObject` entries (settings.bin): 1 removed |
| 0x912878 | `g_mouseX` | The mouse in the view (0x91287c its y) |
| 0x8fc6b8 | `g_fadeOver` | `Fade_Draw`: every cell at the fade's end |
| 0x911e04 | `g_cheated` | A cheat typed (opens every `MapObject`) |
| 0x911e08 | `g_cheatShowAll` | SKATE: every marker shown, every obstacle shown and open |
| 0x911e0c | `g_cheatSlippery` | SLIPPERY: the skater kept safe (never hurt) |
| 0x911e10 | `g_cheatSpeedUp` | SPEEDUP: the skater kept sped up |
| 0x911e28 | `g_mapHint` | A new profile's (the profiles screen): marker 2 shows text 20; cleared by a level past the first beginning |
| 0x911dec | `g_lastCustomer` | The one served last |
| 0x8fea10 | `g_deliveryHold` | Ticks the skater can neither steer nor jump and slows to a stop (1450 a delivery, 0 when the receipt goes) |
| 0x911df0 | `g_delivering` | −1 from the touch until the receipt goes (the HUD's last pizza and the arrow hidden) |
| 0x911df4 | `g_lookX` | With 0x911df8: where the camera looks (`Game_Tick`: its y eased there over 200 ticks by 0x911dfc, 0x911e00 the camera's y for it; both 0: back to the player) |
| 0x911e90 | `g_arrowX` | With 0x911e94: the HUD's arrow's target (the current customer, the open exit) |
| 0x8fc6fc | `g_exitReached` | −1 once the player touched the open exit |
| 0x9032ec | `g_skaterSafe` | Ticks the skater can't be hurt: 250 after a hurt and while held (a delivery), 5 at the exit, counted down (the invulnerability cheat keeps it) |
| 0x9032e8 | `g_stoneDrift` | The drill's motion this tick, added to the next `_StoneParticle`'s speed |
| 0x8fea14 | `g_typeWaterSplash` | The `_WaterSplash` type (`Fx_MakeInView`) |
| 0x90fd58 | `g_speedUp` | Ticks sped up (`SpeedUp_Func`; the cheat keeps it at 5): the skater's lean up to ±768 |
| 0x433bcc | `g_rating` | The delivery's rating: 3 (only ever) |
| 0x9081b4 | `g_popupValue` | The points the next `_ScorePopup` shows and scores |
| 0x903308 | `g_systemFont` | `Graphics/System.gfx` (0x4169e0): the font sheet (frames from 1 are the characters from the space) |
| 0x8fc888 | `g_coinsInLevel` | Main's coin tiles (300-311) at the start (`Level_Begin`) |
| 0x915208 | `g_buttonsHeld` | The buttons held (two players' dwords): 1 left, 2 right, 4 up, 8 down, 16 shift, 32 control, 64 space by default (the keys 0x9135c0, 0x9135fc, 0x913950, 0x9149e4, 0x9149dc, 0x915a60, 0x94033c, set by `Sys_SetDefaults`) |
| 0x9149ec | `g_buttonsPressed` | The buttons pressed this frame (cleared after the first tick) |
| 0x912e24 | `g_mouseDeltaX` | The mouse's motion this frame (`Input_MouseDelta`; cleared after the first tick) |
| 0x434a70 | `g_paused` | Non-zero: the ticks run `Game_PausedTick` |
| 0x903488 | `g_pauseMenu` | The pause menu shown (`Pause_Update`; cleared by `Level_Begin`, `Game_LeaveMap`); a level's skater doesn't start its roll sound, the world map's skater doesn't walk |
| 0x903468 | `g_pauseList` | The pause menu's list (+4 the count, +0xc the lit item, +0x14 the entries) |
| 0x903484 | `g_pauseTop` | The pause box's top (192, `Pause_InitTop`) |
| 0x911eb4 | `g_pauseWidth` | The pause box's width: text 92 (220), read by `Level_Begin` |
| 0x433c08 | `g_pauseHeight` | The pause box's height (96 at the start; `Pause_Draw`: the items × 15 + 51) |
| 0x90e50c | `g_startTicks` | The start panel's ticks (`Level_StartPanel`) |
| 0x9115b0 | `g_startOver` | The start panel done (750 ticks) |
| 0x911e2c | `g_leaveTune11` | Set before `Game_LeaveMap` (a marker chosen, the race's panel closed, the loading screen's end, the profiles, help, the pause's world map): it plays tune 11 (and a race's tune isn't stopped), then clears it |
| 0x9141a0 | `g_mapList` | The `Maps/` file list; its current entry the map being played |
| 0x913988 | `g_tickCount` | Ticks since the map started |
| 0x90fd64 | `g_subwayLayer` | A level's `Subway` layer's list entry (`Game_Tick`'s first tick; cleared by `Level_Begin`): its +0x1c set (scrolled by hand, not by `Layer_SetScroll`), its x scroll (+0x20) moved each tick by the camera's motion and the train's speed (only the speed while the camera's x ≤ 0) |
| 0x8fc6c0 | `g_tiles2` | `TileSets/Tiles2.gfx` in a level (`Game_Tick`'s first tick): its water tile animated |
| 0x911e30 | `g_trainTicks` | The train's ticks (never reset by a map): to 2500 its speed down 0.0025 a tick to 0, to 5000 up to 4, at 6000 round again |
| 0x90cc10 | `g_trainSpeed` | The train's speed (pixels a tick) |
| 0x911e34 | `g_trainCameraX` | The camera's x at the last tick (the subway moved by its change) |
| 0x911db8 | `g_trainWagon` | The way since the last wagon: past 200 `snd_TrainWagon1` (21000 + 1000 × speed Hz, volume 200 − 30 × speed) |
| 0x433b94 | `g_trainChannel` | `snd_TrainLoop`'s channel (−1 none): volume 64 + 30 × speed, 21000 + 1000 × speed Hz; stopped without a subway and by `Snd_MuteLoops` |
| 0x91398c | `g_cameraX` | The camera (float; 0x913990 its y) |
| 0x9141cc | `g_mainLayer` | The layer the camera stays in (`Main`) |
| 0x93fb00 | `g_objectLayer` | The objects are drawn after this layer (the last) |
| 0x437800 | `g_song` | The music (`PP-RetroBlast.oxm`) |
| 0x8fc638 | `g_spritesSheet` | By the state (`Level_Begin`): a level's `Graphics/Sprites.gfx` (the sheet the types' functions draw their extra frames from), the world map's and the menus' `TitleSprites.gfx` (its font from 321), `Loading.gfx` |
| 0x911e38 | `g_updateMin` | A level's update range (`Game_Tick`): the camera's x (not below 0, not past Main's width less 20 tiles: then the width − 640) − 128 |
| 0x8fc6bc | `g_updateMax` | The same + 768 |

### Sound samples

`Snd_LoadAll`'s globals, each `Audio/PP-<name>.ogg`: loaded plain, looping (`Snd_LoadLoop`) or single (`Snd_LoadSingle`: a channel group by the number, the group's last play stopped by the next).

| Address | Our name | Loaded |
|---|---|---|
| 0x8fc51c | `snd_BubbleInflate` | plain |
| 0x437858 | `snd_BubblePop` | plain |
| 0x8fc484 | `snd_ChefBabble1` | plain |
| 0x8fc48c | `snd_ChefBabble2` | plain |
| 0x437838 | `snd_ChefExcellent1` | plain |
| 0x437860 | `snd_ChefExcellent2` | plain |
| 0x4377d4 | `snd_ChefTryAgain1` | plain |
| 0x4377c4 | `snd_ChefTryAgain2` | plain |
| 0x437840 | `snd_Chili` | plain |
| 0x4377c8 | `snd_CoinBounce` | plain |
| 0x437818 | `snd_CoinCollect` | single, group 1 |
| 0x4377f4 | `snd_CoinGet` | single, group 2 |
| 0x8fc47c | `snd_CoinLose` | plain |
| 0x437808 | `snd_ConeBounce` | single, group 3 |
| 0x8fc54c | `snd_Confirm` | plain |
| 0x4377e8 | `snd_CustomerCloseDoor` | single, group 0 |
| 0x8fc61c | `snd_CustomerGet01` | single, group 0 |
| 0x8fc62c | `snd_CustomerGet02` | single, group 0 |
| 0x8fc628 | `snd_CustomerGet03` | single, group 0 |
| 0x8fc544 | `snd_CustomerGet04` | single, group 0 |
| 0x8fc538 | `snd_CustomerGet05` | single, group 0 |
| 0x8fc558 | `snd_CustomerGet06` | single, group 0 |
| 0x8fc548 | `snd_CustomerGet07` | single, group 0 |
| 0x8fc57c | `snd_CustomerGet08` | single, group 0 |
| 0x8fc568 | `snd_CustomerGet09` | single, group 0 |
| 0x8fc610 | `snd_EnemyBallFloor` | plain |
| 0x437870 | `snd_EnemyBallJump` | plain |
| 0x8fc518 | `snd_EnemyBeeLoop` | looping |
| 0x437894 | `snd_EnemyCarLoop` | looping |
| 0x8fc550 | `snd_EnemyCartItems` | single, group 10 |
| 0x4377c0 | `snd_EnemyCartLoop` | looping |
| 0x4378a0 | `snd_EnemyCarWall` | plain |
| 0x4377cc | `snd_EnemyCat` | plain |
| 0x4377e4 | `snd_EnemyCrab` | plain |
| 0x437828 | `snd_EnemyDog1` | plain |
| 0x437830 | `snd_EnemyDog2` | plain |
| 0x8fc530 | `snd_EnemyDrillLoop` | looping |
| 0x437884 | `snd_EnemyDuck` | plain |
| 0x437890 | `snd_EnemyDuckling1` | plain |
| 0x8fc3f0 | `snd_EnemyDuckling2` | plain |
| 0x4377d0 | `snd_EnemyFish` | plain |
| 0x43780c | `snd_EnemyGull` | plain |
| 0x43789c | `snd_EnemyMowerLoop` | looping |
| 0x4378a4 | `snd_EnemyPlaneLoop` | looping |
| 0x437844 | `snd_EnemySawLoop` | looping |
| 0x4377dc | `snd_EnemyScissorCut` | plain |
| 0x437878 | `snd_EnemyScissorTap` | plain |
| 0x8fc3f4 | `snd_EnemySnake` | plain |
| 0x437854 | `snd_EnemySniff1` | single, group 9 |
| 0x437850 | `snd_EnemySniff2` | single, group 9 |
| 0x43783c | `snd_EnemySniff3` | single, group 9 |
| 0x8fc528 | `snd_EnemySteam` | plain |
| 0x8fc520 | `snd_EnemySuitcaseLoop` | looping |
| 0x43788c | `snd_EnemyTire` | plain |
| 0x8fc524 | `snd_EnemyUmbrella` | plain |
| 0x437814 | `snd_FountainLoop` | looping |
| 0x8fc564 | `snd_ItemFloor1` | single, group 0 |
| 0x8fc540 | `snd_ItemFloor2` | single, group 0 |
| 0x8fc554 | `snd_MapBonus` | plain |
| 0x437880 | `snd_MapBoxOpen` | plain |
| 0x8fc560 | `snd_MapCone` | plain |
| 0x8fc60c | `snd_MapPoof` | plain |
| 0x43787c | `snd_MapRock` | plain |
| 0x437804 | `snd_Mark` | single, group 0 |
| 0x4377f0 | `snd_Menu` | plain |
| 0x8fc53c | `snd_PickUp` | single, group 5 |
| 0x8fc578 | `snd_PickUpA` | single, group 6 |
| 0x8fc580 | `snd_PickUpB` | single, group 7 |
| 0x8fc588 | `snd_PickUpC` | single, group 8 |
| 0x4377fc | `snd_PickUpD` | single, group 8 |
| 0x8fc52c | `snd_PizzaBlink` | plain |
| 0x8fc624 | `snd_PizzaFly` | plain |
| 0x4377ec | `snd_PlayerHit` | plain |
| 0x437888 | `snd_PlayerLastPizza` | plain |
| 0x8fc584 | `snd_ReceiptKaching` | plain |
| 0x437810 | `snd_ReceiptRollout` | plain |
| 0x8fc55c | `snd_ReceiptStamp` | plain |
| 0x437868 | `snd_ReceiptWrite` | plain |
| 0x8fc570 | `snd_ShopBlink` | plain |
| 0x8fc574 | `snd_ShopCount` | plain |
| 0x43786c | `snd_ShopLine` | plain |
| 0x437834 | `snd_ShopNoStar` | plain |
| 0x8fc618 | `snd_ShopStar` | plain |
| 0x8fc3f8 | `snd_SkaterJump` | plain |
| 0x8fc620 | `snd_SkaterLand` | plain |
| 0x437874 | `snd_SkaterRoll` | looping |
| 0x4377d8 | `snd_StompBee` | plain |
| 0x43784c | `snd_StompCar` | plain |
| 0x43781c | `snd_StompCart` | plain |
| 0x437864 | `snd_StompCat` | plain |
| 0x4377e0 | `snd_StompCrab` | plain |
| 0x437848 | `snd_StompDog` | plain |
| 0x437898 | `snd_StompDrill` | plain |
| 0x8fc630 | `snd_StompFish` | plain |
| 0x4378a8 | `snd_StompGeneral` | plain |
| 0x4378ac | `snd_StompMower` | plain |
| 0x43782c | `snd_StompPlane` | plain |
| 0x8fc510 | `snd_StompSaw` | plain |
| 0x8fc56c | `snd_StompScissor` | plain |
| 0x437820 | `snd_StompSnake` | plain |
| 0x8fc614 | `snd_StompTire` | plain |
| 0x4377f8 | `snd_Swosch` | single, group 0 |
| 0x43785c | `snd_TrainLoop` | looping |
| 0x8fc514 | `snd_TrainWagon1` | single, group 0 |
| 0x8fc534 | `snd_Type` | single, group 4 |
| 0x8fc480 | `snd_Water` | plain |
