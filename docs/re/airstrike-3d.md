# AirStrike 3D — address list

Our names for functions and globals, per executable build. Behaviour in our words; see
[../reverse-engineering.md](../reverse-engineering.md) for the rules.

## January 2007 build (`AirStrike3D.orig.exe`, SHA-1 `14b627c66ddc616a963061bd77e1a28bc50fc6f9`)

| Address | Our name | What it does |
|---|---|---|
| 0x42a160 | `WinMain` | Sets the working directory to the executable's folder, splits the command line into an argument table (at most 50), loads the settings (on failure: "Can not load game settings." and exit), runs the start-up, then the frame loop |
| 0x41eea0 | `Settings_Load` | Reads `Settings.xml` into memory through the engine's file functions and hands it to the XML parser (0x41efd0); false on any failure |
| 0x429fc0 | `Sys_Init` | The start-up (opens the log `astrike.log`, then the subsystems; to name in detail) |
| 0x408ce0 | (to name) | Called once after `Sys_Init` with 0, before the loop: likely the first game state (intro / menu) |
| 0x406340 | `G_ParseLevel` | One level-list block (0x1c0 bytes at 0x4d0b58, at most 32 records); as AirStrike 3D II's but `water` reads one texture and two numbers ([../formats/text-definitions.md](../formats/text-definitions.md)) |
| 0x41e880 | `SC_GetToken` | The tokenizer (token buffer 0x1fa8a50) |
| 0x41e850 | `SC_Error` | The parse error exit |
| 0x41e0b0 | `Com_Printf` | The log: formats the message into a 4,096-byte stack buffer (`vsprintf`, no length limit), then opens `astrike.log` for appending, writes and closes it (every message) |
| 0x412220 | `GL_Init` | Logs the OpenGL renderer, vendor, version and extension strings; classifies the vendor (lower-cased vendor string containing `3dfx` = 1, `ati` = 2, `nvidia` = 3, `matrox` = 4, `s3` = 5, else 0; kept in a global); checks hardware acceleration (0x411fc0; without it: a message, the manual's FAQ opened, software mode); reads the maximum texture size; sets the fixed-function defaults (depth test, alpha test at 0.7, culling, smooth shading, texture parameters, clear colour black) |

### Models and textures ([../formats/mdl.md](../formats/mdl.md), [../formats/tga.md](../formats/tga.md))

| Address | Our name | What it does |
|---|---|---|
| 0x42a680 | `F_FOpen` | Opens a game file (loose file first, then the archives); returns a handle, the FILE* at +0xc |
| 0x42aa30 | `F_Read` | Reads from a handle |
| 0x4114c0 | `R_FindModel` | A registered model by path, 0 if none |
| 0x4116f0 | `R_LoadModel` | Loads an `MDL!` model (path in ECX, the 0xd0-byte model record in EDX): header (0x78 bytes; "File header corrupted.", "Illegal model version."), registers the header's texture, then vertices, texture coordinates, faces, normals (when the flag is set, rebuilt from the faces), `R_ModelNormalAxes`, tags (version 2 with the identity axes from 0x455cc8); the radius into +0x9c |
| 0x411520 | `R_ModelNormalAxes` | For each normal, a 24-byte record (model +0xc4): three axis indices (0 / 1 / 2 = x / y / z, +3 where the component is negative, after which the normal's component is made positive in place) and three weights from acos(\|x\|) and acos(\|z\|) (`acos` 0x4404c0) over π/2 (a, b): x gets b − a·b, y a·b, z 1 − b. A 6-direction lighting lookup; its use is in the draw code (not read yet) |
| 0x4404c0 | `acos` (CRT) | x87 path 0x440518: atan2(√(1 − x²), x); an SSE2 path when enabled |
| 0x440300 | `cos` (CRT) | x87 path 0x440358: `fcos` |
| 0x4401e0 | `sqrt` (CRT) | |
| 0x411d70 | `R_ModelRadius` | The longest of the bounding box's 8 corners (squared length stored as a float, then `sqrt`) |
| 0x41e220 | `VectorNormalize` | Normalises a vec3 (ESI); unchanged at length 0 |
| 0x418c80 | `R_FindTexture` | A registered texture by name (exact compare over the 0x94-byte records at 0x1f5ac88), 0 if none |
| 0x418cf0 | `R_RegisterTexture` | Name in ESI: empty → 0; registered → its handle; else `R_LoadTextureFile` and `R_UploadTexture` with mipmaps (BL = 1); used for models and skins |
| 0x418d60 | `R_RegisterTextureNoMip` | The same without mipmaps (BL = 0); 9 callers (0x401aa0, 0x404230, … : to name) |
| 0x4189d0 | `R_LoadTextureFile` | Copies the name, cuts its extension (`COM_StripExtension`), appends `.tga` and loads it with `R_LoadTGA` |
| 0x41f7d0 | `COM_StripExtension` | From the end back: a `.` at index ≥ 1 ends the name there; a `/` or `\` stops the search |
| 0x4187e0 | `R_LoadTGA` | Reads the 18-byte header and the pixels through `F_FOpen` / `F_Read` into a record (width +0x80, height +0x84, bits +0x88, pixels +0x90): type 1 (palette read whole, each index expanded to 3 bytes, RGB order), type 2 (B and R swapped per pixel), type 3 (grey as is); anything else fails. The image ID, the palette's first index and the origin bit are ignored |
| 0x418a20 | `R_UploadTexture` | Takes the next slot (at most 0x7ff), binds it, `glTexImage2D` with GL_LUMINANCE / GL_RGB / GL_RGBA by bits (8 / 24 / 32); with mipmaps `gluBuild2DMipmaps` too. Filters: a global "nearest" setting (0x1fa82dc) → GL_NEAREST; without mipmaps GL_LINEAR; with mipmaps GL_LINEAR_MIPMAP_NEAREST, or GL_LINEAR_MIPMAP_LINEAR when 0x1fa82f4 is set |
| 0x407080 | `G_StartLevel` (to name) | For each object type in the map: registers its model (`R_LoadModel`, at most 0x400 models, "R_RegisterModel: Too many registered models.") and, if the definition has one, its `skin` (`R_RegisterTexture`), then `R_RegisterShadow`; then resets the entity lists, starts the music |
| 0x415640 | `R_RegisterShadow` | A shadow record per (shadow type 1–3, model, skin), at most 0x1000 ("R_RegisterShadow: Too many shadowmaps.") |

### Terrain ([../formats/terrain.md](../formats/terrain.md))

| Address | Our name | What it does |
|---|---|---|
| 0x416fd0 | `R_BuildTerrain` | As AirStrike 3D II's (0x41bd90) in one function: level record in EDX (water texture +0x140, water height +0x180, value +0x184 in this branch); positions built 4 at a time; normals from the two triangles per cell averaged by angle (acos, mean, cos); sunlight with the ambient-only case for d ≤ 0; blocks and tiles; the water texture through `R_LoadTGA` + `R_UploadTexture`; sets up the OpenGL vertex arrays (multitexture: generated + detail texture coordinates) |
| 0x4185b0 | `R_ResampleHeights` | As AirStrike 3D II's 0x41c5d0 |
| 0x4167f0 | `R_BuildTerrainTextures` | As AirStrike 3D II's 0x41ab30, RGB output, `R_UploadTexture` |
| 0x416d00 | `R_TerrainTile` | As AirStrike 3D II's 0x41b020 but without the inset (computed as integer 1 / width and 2 / width: 0) |
| 0x416ba0 | `R_BuildTerrainTree` | As AirStrike 3D II's 0x41af00 |
| 0x1fda398 | `vec3_origin` | (0, 0, 0), read only |

### Scripts ([../formats/rcsl.md](../formats/rcsl.md))

| Address | Our name | What it does |
|---|---|---|
| 0x404530 | `G_AllocEntity` | As AirStrike 3D II's 0x40b4b0; entities are 0x1e3 bytes (packed structures, [../game/entities.md](../game/entities.md)) |
| 0x409ba0 | `G_InitObject` | As AirStrike 3D II's 0x411e90 (object definitions 0x32d9 bytes at 0x5503a8; "Unknown attach") |
| 0x405a60 | `G_RunEntity` | As AirStrike 3D II's 0x40cb30 without the 5-second effect timer |
| 0x419be0 | `SL_Execute` | The virtual machine, the same code as AirStrike 3D II's 0x41eb10 except the entity's player field (+0x77 instead of +0x80) |
| 0x455f70 | (table) | The built-in functions: name, function pairs (85) |
| 0x456228 | (table) | The engine variables: name, player 1 address, player 2 address (24) |
| 0x40c150 | `G_CameraQuake` | As AirStrike 3D II's 0x414d80 (timer 0x1fdb2d4, amplitude 0x1ebe5f0, clock 0x1ebe654) |
| 0x41bb90 | `SL_CameraQuake` | As AirStrike 3D II's 0x420e20 |
| 0x419b10 | `G_KeepInView` | As AirStrike 3D II's 0x41d4b0 (planes 0x1fa7d68); called from `G_UpdateCamera` (0x40c260) with 10 |
| 0x407570 | `SL_EndLevel` | Two flags (0x4d52d6, 0x458eab) and 0x4269b0: the levels opened in the menus, the next screen (after level 20 the end); no player record values |
| 0x408b50 | `G_NewGame` | The difficulty (0x4567c0, clamped above at 4) picks four floats from the 16-byte rows at 0x4567d8; per player record (0x171 bytes at 0x1ebd3a8, count 0x4567bc) health factor 1 and the saved values; `G_StartLevel`; then **both players' 20 weapon slots (+0x115, 0x50 bytes) cleared and slot 0 set to 1**, the current weapon (+0xb0) 0: no starting-upgrade table (the sequels have one per start level) |
| 0x40b2f0 | `G_SpawnPlayer` | As AirStrike 3D II's 0x413b20 with the packed record: the helicopter's object by the record's choice (+0x88: `p_apache` + index × 0x21, 0x456661), items cleared, ±100 in multiplayer |
| 0x40b280 | (the weapon switch) | From a `rand()` start, the next owned slot of the 20; sets the current weapon (+0xb0) |

### Frame loop (in `WinMain`)

Variable time step: each frame measures the time since the previous one with `timeGetTime`, **caps it at 100 ms**,
converts it to seconds (float) and adds it to two running clocks, then calls four functions in order (0x42b700,
0x408e10, 0x42c070, 0x41fbd0: to name; likely input / messages, game update, sound, render). The loop never exits
by itself (exit happens elsewhere).

### Crash at start (found, 2026-10-18)

This build crashes immediately on a modern driver (Windows Sandbox with an NVIDIA RTX 4060, driver 596.49). Evidence:
`astrike.log` ends after `version : 4.6.0 NVIDIA 596.49`, and Windows records exception 0xC0000409 (stack buffer
overrun) at offset 0x32F23, inside the C runtime's `printf` formatting, followed by an access violation at a garbage
address.

Cause: `GL_Init` logs the extension string through `Com_Printf`, which formats into a 4,096-byte stack buffer. A
current driver's compatibility-profile extension list is far longer, so the formatting overruns the buffer and the
stack. The classic failure of 2000s OpenGL games.

**The third-party "startup fix" is exactly this, nothing else** (checked 2026-10-18 against the unpatched October
build, `game.exe` in the second install, SHA-1 `6f39228dbb1f1f5a2b3c332fd52db11acf254d84`): one change, the 5-byte call
at 0x41237b in the October build's `GL_Init` (the `Com_Printf("  extensions : %s\n", …)` call) replaced by NOPs. The
October build is therefore otherwise original, and both unpatched builds crash the same way on a modern driver.

For Hanatoka: no effect (our renderer doesn't log or parse the extension string into fixed buffers). For running
this build in the sandbox: it would need a driver that reports a short extension list (e.g. the sandbox without its
GPU, `<vGPU>Disable</vGPU>`, gives Microsoft's software OpenGL 1.1, but the game then takes its "no hardware
acceleration" path). Not needed: the October build is the one run.

### Menus ([../game/menus.md](../game/menus.md), "AirStrike 3D's menus"; read 2026-10-25)

The same UI_ framework as AirStrike 3D II's (an earlier version), C functions over static menu records.

| Address | Our name | What it does |
|---|---|---|
| 0x408ce0 | `G_Init` (part) | The background level: i = (int)(rand() / 32767 × 4); from 3 intro4, else drawn again (any of intro1 … intro4, table 0x456828; rand() = 32767 reads past it); then `UI_Init`, the menus built (0x4278e0), the level started (0x4080b0) or with the argument a new game (`G_NewGame`) |
| 0x426f50 | `UI_Init` | The cursor scale 800 / width (0x4d4391); `gfx\ui\font.tga`, `font_alpha.tga`, `font_rus.tga`, `menu\corner.tga` (0x1fb55c4), `scroller_1/2`, `slider`, `slidebutt_1/2`, `icons_1/2/3`, `icon_border_1/2`; `sounds\menu1.wav`, `menu2.wav` |
| 0x4278e0 | `UI_BuildMenus` | The main menu built (0x4275e0), every open menu popped, the main menu pushed |
| 0x426980 | `UI_PushMenu` | The menu in EAX; at most 16 ("UI_PushMenu: Menu stack overflowm"); the menu clock (0x1fb55c0) to 0; stack 0x1fb5578, count 0x1fda3b0, current 0x1fb55bc; the focus taken again from the mouse. No fade |
| 0x4269f0 | `UI_PopMenu` | "UI_PopMenu: Menu stack underflow."; the clock to 0; the one below current |
| 0x426890 | `UI_UpdateFocus` | As II's 0x42ac00 (the focus sound 0x41fe90 unless 0x20000) |
| 0x426a60 | (the item at the mouse) | As II's 0x42acf0 (mouse 0x4d437d / 0x4d4381) |
| 0x426b20 | `UI_AddItem` | The menu in EAX, the item in ECX (at most 64); placed (0x426ab0, as II's 0x42ad40) by type: 0 a label 10 × length by 16, 1 a picture by its +0x54 × +0x58, 2 a text field, 4 … 7 (0x421340, 0x421b80, 0x420e30, 0x421e70) |
| 0x426820 | (the key dispatch) | A key or button to the menu's key handler (+0x11c) or the default; the left button's release ends a slider's drag (type 6) |
| 0x426cc0 | (the default keys) | As II's 0x42af60: Escape / right button pop; Tab / Up / Down (0xf3 / 0xf4) step the focus round past disabled items, none focused: the first (0x426bf0); Return or a click over an item activates (menu1.wav); the focused item's own keys: type 2 a text field, 5 a cycler, 6 a slider, 7, 4 a list |
| 0x427080 | `UI_Frame` | The clock += the frame time; the system cursor shown / hidden; the hover timer (+0x10c at the mouse +0x110 / +0x114); the frame handler (+0x118) or `UI_DrawMenu`; the drawn cursor (`menu\cursor_1` blend 1, `cursor_2` blend 2 at the mouse − (4, 2), 0x40ce50); the 2D flush |
| 0x4230c0 | `UI_DrawMenu` | The menu in EDI: each item not hidden (+8 & 4) by its draw override (+0x48) or type (0 0x420df0, 1 below, 2 0x423840, 4 0x4216e0, 5 0x421d90, 6 0x4210d0, 7 0x4220a0); type 1: white (0x808080 disabled), +0x4c blended at (+0x14, +0x18) +0x54 × +0x58 with the UVs +0x5c … +0x68; focused, +0x50 added in grey (sin(2π clock) × 0.5 + 0.5) × 255. Then the tooltip (setting 0x1fa8330) after 1 s, as II's |
| 0x422940 | (the label call) | As II's 0x425d50 (the same glyph table, 0x4555e0 = II's 0x49cc50), additive |
| 0x40cdb0 | (the 2D quad) | Texture EDX; x, y, w, h, u0, v0, u1, v1, blend: a 0x38-byte record at 0x1ec0318 (count 0x1f37a38, at most 0x1000) in the current colour (0x1ec0308, set by 0x40cd30: EAX 0xAABBGGRR, the stack's flag keeps its alpha) |
| 0x40cee0 | (the 2D record's draw) | GL_QUADS with (u0, v1) at the top left; texture 0 an untextured fill; blend (0x412be0) 0 none, 1 alpha, 2 add |
| 0x4275e0 | (the main menu, 0x1fb5790) | Five type-1 items at x 240, 320 wide: Start Game (1, y 250, 33 high, v 0.8711 … 1), Top Scores (2, 283), Options (3, 318), Information (4, 353), Exit (5, 388), 35 high, `menu\mmenu_1.tga` with `mmenu_2.tga` focused; frame 0x4272a0, keys 0x427270 (Escape, right button ignored) |
| 0x4271b0 | `M_MainMenuEvent` | 1 the start-game menu (0x428db0) pushed; 2 Top Scores (0x429d00) pushed, 0x1fb73d8 \|= 2; 3 Options (0x428a30); 4 Information (0x4263b0); 5 the quit confirmation (0x424340) pushed; 6 quits (0x41fba0, 0x429fa0, 0x408df0, 0x42a140) |
| 0x4272a0 | (the main menu's frame) | Two black bars (0, 0) and (0, 500) 800 × 100, blend 0; white; `corner.tga` (0, 487) 128 × 16 UV (0, 0, 0.99, 0.97), (128, 487) 672 × 16 UV (0.97, 0, 0.99, 0.97), (672, 97) 128 × 16 UV (0.99, 0.97, 0, 0), (0, 97) 672 × 16 UV (0.99, 0.97, 0.97, 0), blend 1; two grey texts at (20, 580) / (780, 580) (0x1fda430 / 0x1fda44c, not built); the extra images (0x4202e0, not built); the 2D flushed; the banner (0x401b30); `UI_DrawMenu` |
| 0x401b30 | (the banner) | A view record (0x38): viewport (0, 400, 800, 200) × width / 800 (OpenGL's, from the bottom: the screen's top 200 pixels), fov 60, at the origin unturned, models only (+0x34); the object `banner` (0x4099f0: an entity record from its definition) at (−34, 7, −30) turned by the caller's (7 sin c + 95, 3 sin(0.7 c + 0.5), 0) (c the menu clock); the depth cleared, drawn (0x40e0d0) |
| 0x426630 | (the pause menu, 0x1fb5328) | Resume Game (1, (240, 270), v 0.1874 … 0.3242), Options (2, 305, v 0.5977 … 0.7344), Quit Game (3, 340, v 0.0506 … 0.1874), 320 × 35 of `mmenu_1.tga`; frame 0x4264a0, keys 0x426460, handler 0x4263f0 |
| 0x4263f0 | (the pause menu's handler) | 1 pops and clears the pause (0x1ebd5a5, 0x1ebd434, 0x457f4b, 0x4d4376); 2 Options (0x428a30); 3 ends the level (0x4074b0), starts the background level (0x4062c0, 0x407080), pops, `UI_BuildMenus` |
| 0x426460 | (the pause menu's keys) | Escape / right button clear the pause, then the default keys |
| 0x4264a0 | (the pause menu's frame) | The two bars, `corner.tga` across: (0, 487) 800 × 16 UV (0.97, 0, 0.99, 0.97), (0, 97) 800 × 16 UV (0.99, 0.97, 0.97, 0); `UI_DrawMenu` |
| 0x424340 | (the quit confirmation, 0x1fb4830) | YES (1, (250, 320) 95 × 64, u 0 … 0.5278) and NO (2, (465, 320) 85 × 64, u 0.5278 … 1) of `menu\yesno_1.tga` (`yesno_2.tga` focused); frame 0x424120, handler 0x4240d0 |
| 0x4240d0 | (its handler) | YES: a level running (0x1fda332) ended (0x4074b0, 0x41c730, 0x4011b0), then WM_CLOSE posted; NO pops |
| 0x424120 | (its frame) | The bars and lines as the pause menu's; a black fill (210, 220) 380 × 160 at alpha 0x50, blend 1; "Are you sure you want to quit?" centred at (400, 240), orange 0xff00a0ff; `UI_DrawMenu` |
| 0x428db0 | (the start-game menu, 0x1fb6870) | Read 2026-10-25. The levels' table (0x456840) through 0x4062c0 into the list's entries (0x1fda5e8: the level record's name +0x10, the open byte; the ones not in the level list left out, a null text ends it); `menu\starth_1/0/2.tga` (0x1fb59dc, 0x1fb5b0c, 0x1fb5a74; R_FindTexture, else R_LoadTGA and R_UploadTexture without mipmaps); items: the list (type 4) at (295, 160) 420 × 106; "Difficulty:" (type 5, id 3, flags 0x2100) at (160, 184), 0x456df4's five, Normal; "Game mode:" (type 5, id 4) at (160, 224), "1 Player" / "2 Players" (0x456e0c), from the co-op flag 0x1fda333, handler 0x428a50; the grid (type 7) at (224, 304); Back (type 1, id 1) at (50, 450) 128 × 64 `back_1/2.tga` and Start (id 2) at (605, 450) 150 × 64 `start_1/2.tga` (with mipmaps), UVs (0, 0) … (1, 1), handler 0x428a50; frame 0x428b10 |
| 0x428b10 | (its frame) | The bars ((0, 500) 800 × 600 at the bottom) and the lines across, as the pause menu's; white, (210, 63) 380 × 64: `starth_2` blend 1, `starth_0` blend 2, `starth_1` blend 1; "Choose mission:" at (300, 140), orange (the label call); `UI_DrawMenu` |
| 0x428a50 | (its handler) | 1 pops; 2: the difficulty (0x4567c0) from its cycler, the level ended (0x4074b0), every menu popped, the player count (0x4567bc) 1 or 2 and co-op (0x1fda333) from Game mode, the start level (0x1fda338) the list's selection, the level record of the table's id at that index (0x4d4364), both player records' +0x165 / +0x169 zeroed and +0x94 = 2.0, `G_NewGame`; 4 co-op from Game mode |
| 0x421340 / 0x4216e0 / 0x4213e0 | (item type 4: a list) | As II's type 5 (0x424800 / 0x424bb0 / 0x4248a0). Draw: a fill (x, y, w, h) 0x50000000 blend 1; white, `scroller_1.tga` 32 wide at right − 22: the up arrow at y, 37 high, V 0.711 … 1; the thumb at y + 28 + (int)((h − 68) × first / (count − rows)) (0x4213b0), 24 high, V 0.5234 … 0.711; the down arrow at bottom − 32, 39 high, V 0.2187 … 0.5234; an arrow under the mouse (right − 22 … right, 26 high from the top / to the bottom) `scroller_2.tga` added over it in the pulsing grey (sin(2π clock) × 0.5 + 0.5) × 255; the rows from y + 4, 20 apart: the selection on a fill (x + 4, row y, w − 30, 18; (96, 0, 0, 128) / 255, blend 1) in orange, a disabled entry 0x808080, else 0xff0030c0, at x + 10 (the label call). Keys: II's, the left button's geometry its scroller's (the column right − 22 … right, the arrows 26 high, the track from y + 32 to bottom − 32, the rows to right − 30) |
| 0x421b80 / 0x421d90 | (item type 5: a cycler) | As II's type 6 (0x425020 / 0x425250), the keys in the default handler as II's 0x425100 (then the item's handler). Draw: the value clamped; 0xff0030c0, focused orange on a fill (left − 2, top − 1, right − left + 4, bottom − top + 2) 0x80000060 blend 1, disabled 0x404040; the label at x − 10, the value at x + 10 |
| 0x421e70 / 0x4220a0 / 0x421fb0 | (item type 7: the helicopters' grid) | Setup: the mouse's box 352 × 136; each helicopter's flag (0x4559e4, 10 dwords) 2 when its open byte (0x456660 + i × 0x21) is 0; +0x38 / +0x3c player 1's / 2's choice from the player records' +0x88 (0x1ebd430, 0x1ebd5a1). Draw: cells (i % 5, i / 5) 72 apart, 64 square: a line-mode quad (texture −2 in 0x40cee0: `glPolygonMode` GL_LINE, untextured) in (100, 0, 0) / 255 without blending; white, `icon_border_2.tga` (cell − 4, 72 square) added for player 1's choice and in co-op player 2's when another; under the mouse (edges in) and open, the same in the pulsing grey. Then the icons 85 square at the cell, 21 left where the flag has 0x2000 (helicopters 0, 1, 2, 5, 7, 8), white or locked 0x40 grey: i < 9 a third of the sheets (u (i % 3) × 0.332, v 0.668 − (i / 3) × 0.332): `icons_2.tga` added (twice for player 1's), `icons_1.tga` blended, in co-op "P1" at (cell + 3, + 48) and "P2" at (+ 35, + 48) red on `font_alpha` (0x422e00); the tenth `icons_3.tga` (0x1fb449c): (0.332, 0.336) … (0.664, 1) added (twice for player 1's), (0, 0.336) … (0.332, 1) blended, no label. Keys: Tab the first item focused; the left button over a cell of an open helicopter: player 1's (+0x38, its record), in co-op player 1's or 2's in turn (+0x40 toggled) |
| 0x422e00 | (the blended text) | Text EAX, flags ECX (0x4000 centred, 0x2000 right-aligned), x, y: the current colour with its alpha (0x40cd30 with 1), `font_alpha.tga` cells 30 × 15 blended |
| 0x424060 | (the level's end, from `SL_EndLevel` 0x40757d) | The level record's +0x110 (enable_helic) 0 … 9 opens that helicopter; the next level (start level + 1) % 20 opened; after mission20 (start level 19) the game's end (0x424ba0), else Mission Complete (0x423e50), pushed |
| 0x423e50 / 0x423a10 / 0x4239e0 / 0x423920 | (Mission Complete, 0x1fb4538: build, frame, keys, handler) | `menu\miscompl_1/2.tga` (no mipmaps); the helicopters' grid (type 7) at (224, 304); Restart (type 1, id 2) at (64, 470) 210 × 64 U 0 … 0.8203 `restart_1/2`, Quit (id 1) (332, 470) 128 × 64 `quit_1/2`, Continue (id 3) (482, 470) 256 × 64 `continue_1/2` (with mipmaps). Frame: white, miscompl_1 (124, 64) 245 × 64 V 0.5 … 1 U … 0.7656 and (369, 64) 320 × 64 V 0 … 0.5 blended, miscompl_2 the same added in the grey (sin(0.25 π clock) × 0.5 + 0.5) × 255 truncated; single player: a black fill (210, 156) 380 × 120 at alpha min(80 clock, 80) blend 1, past 1 s "Enemies destroyed:" (240, 176) and kills (+0x16d) × 100 / the level's enemies (0x4d4398) "%i%%" right-aligned at 560 (none without enemies), past 1.4 s "Stars collected:" (240, 206) and "%i/%i" the stars (+0x9c) / the map's (0x4d4370), past 1.8 s "Your current rank:" (240, 236) and the rank (0x40bda0 on (stars share + score (+0x90) / 0x4d439c × 0.5 + the saved rating +0x169) × 0x4567d0: Cheater … Elite, 0x455554), orange; `UI_DrawMenu`. No bars. Keys: Escape and the right button ignored. Handler: 1 the level ended, the background level (0x1fda3c8), popped, the main menu; 2 ended, popped, `G_NewGame` (the same start level); 3 every menu popped, ended, the scores carried (0x40bd10), the start level + 1 (mod 20), `G_NewGame` |
| 0x424ba0 / 0x424750 / 0x4244a0 / 0x424520 | (the game's end, 0x1fb4c38) | miscompl_1/2, `sounds\type.wav`; Continue (id 1) at (272, 470). Frame: as Mission Complete's with the box at (210, 296), the rows at 316, 346, 376; then 0x424520: from 1 s the five lines (local pointers: "Congratulations!", " ", three lines; the October build's 0x449d6c, 0x447abc, 0x449d80, 0x449dbc, 0x449df0) typed as II's 0x4281c0 (8 a second, type.wav but for spaces; white at 400 centred from y 160, 18 apart, a black shadow on font_alpha 2 down and right); `UI_DrawMenu`. Handler: Continue ends the level, carries the scores, the background level, the main menu, then 0x40bde0 (single player, a top-15 score: the name entry 0x427c00 pushed, its item 2 focused) |
| 0x424f50 / 0x424d20 / 0x424cf0 / 0x424c90 | (Game Over, 0x1fb4e88) | Opened by 0x40b440 (the players' input: player 1's lives below 0, in co-op both) and 0x408ca0 (the pause flags, 0x41fcc0, pushed). `gameover_3`, `gameover_0` (no mipmaps); Restart (id 1) at (130, 450) 210 × 64, Quit (id 2) at (542, 450) 128 × 64, both flags 6 (disabled, hidden). Frame: a fill over the screen multiplied (blend 3: DST_COLOR, ZERO; blend 4 would be DST_COLOR, SRC_COLOR) in R 255, G = B (int)(255 − 64 clock), from 2 s 0x80; gameover_3 (230, 200) 340 × 64 blended, white at alpha (int)(128 clock) (from 2 s opaque); past 2 s the buttons' flags 6 cleared; gameover_0 the same rect added in the grey (sin(0.25 π clock − π / 2) × 0.5 + 0.5) × 255; `UI_DrawMenu`. Keys: Escape and the right button ignored. Handler: 1 ended, popped, `G_NewGame`; 2 as the game's end's Continue |
| 0x40bda0 | (the rank) | 0 with the cheat flag 0x1fda33c; else the first of 1 … 5 whose threshold (0x456d50: 3, 7.5, 14, 22, 30) is above, else 6 |
| 0x456660, 0x456840 | (game.bin's tables) | 0x21-byte records (a 32-byte name, an open flag): the helicopters (p_apache open, p_comanche, p_apache_white, p_apache_impala, p_comanche_white, p_comanche_lava, p_apache_blue, p_comanche_sand, p_comanche_blue, p_comanche_green), the levels (mission1 open … mission20) |
| 0x429d00 / 0x429870 / 0x429820 | (Top Scores, 0x1fb72b0: build, frame, handler) | Read 2026-10-25. `topscores_0/1/2` (no mipmaps); Back (type 1, id 1) at (50, 450) 128 × 64; Post Scores (id 2, (302, 458) 196 × 32, `post_1/2`) only with the online flag 0x1fda3d0. Frame: the bars, the lines across, a black fill (130, 140) 540 × 298 at alpha 0x50; white, (225, 63) 350 × 64: `_2` blend 1, `_0` blend 2, `_1` blend 1; a fill (130, 140) 540 × 20 in (96, 0, 0, 128) / 255; "#", "Name", "Score", "Rank" orange at (138 / 168 / 393 / 533, 142); 15 rows from 164, 18 apart: the place orange, the name (the record +0) 0xff0030c0, the score (+0x20) by 0x422fa0 at scale 1, the rank's name (0x455554[+0x24]) 0xff0030c0; `UI_DrawMenu`. Handler: 1 pops; 2 posts (0x40b850), 0x1fb73d8 \|= 2 |
| 0x4563e8 | (the top scores) | 15 records of 0x28 bytes: a 32-byte name, the score, the rank (0 … 6); best first |
| 0x40bde0 | (the top scores' check) | Single player (0x1fda333 clear): the place of player 1's saved score (0x1ebd50d) among the 15 (before the first it isn't above); under 15: the name entry (0x427c00) pushed, its item 2 focused |
| 0x40be90 | (the score inserted) | The name copied; the rank: 0 with the cheat flag, else the first of 1 … 5 whose threshold (0x456d50) is above the saved rating × the rank factor (0x4567d0 × 0x1ebd511), else 6; the records below moved down a place, the new one written; Top Scores built and pushed |
| 0x427c00 / 0x4279e0 / 0x4279b0 / 0x427980 | (the name entry, 0x1fb5b10: build, frame, keys, handler) | A text field (type 2, id 2) at (275, 285) 250 wide; Ok (type 1, id 1) at (350, 320) 100 × 64, `apply_ok_1/2` U 0.6094 … 1. Frame: the bars and lines across, a black fill (210, 220) 380 × 160 at alpha 0x50, "Please enter your name:" centred at (400, 240) orange; `UI_DrawMenu`. Keys: Escape and the right button ignored, the rest the default. Handler: 1 or 2 pops, then the score inserted with the field's text (0x40be90) |
| 0x423840 | (item type 2: a text field, draw) | A fill (left − 2, top, width + 4, height) 0x80000060 blend 1; the text white at (x, y); focused, not disabled, every other 250 ms (0x1fb67d4): "_" in the digits (0x422fa0) after the text before the cursor |
| 0x428a30 | (Options opened) | The values (0x427d00), the menu built (0x428520), pushed |
| 0x428520 / 0x428230 / 0x4280e0 / 0x427ec0 / 0x427f60 | (Options, 0x1fb6058: build, frame, handler, Apply, Apply's state) | `optionsh_0/1/2` (no mipmaps); type 5 rows at x 400: Resolution (160, 0x456dcc: 640 x 480 …, tooltip "Changes screen resolution."), Refresh rate (180), Color Depth (200: Default, 16 bit, 32 bit), Fullscreen (220) (all flags 0x2102 in a level), 3D Sound (320) (0x2102); sliders (type 6, flags 0x2100, 0 … 10): Brightness (3, 240), Sound Volume (4, 280), Music Volume (5, 300); Camera (6, 360: Low Pitch, Default, High Pitch, Top-Down), Mouse Control (8, 400: Off, On); Configure Controls (type 1, id 2) at (230, 430) 340 × 32 `confkeys_1/2`; Back (1) at (50, 450); Apply (type 1, id 0, its own handler) at (600, 450) 160 × 64, `apply_ok_1/2` U 0 … 0.625. Frame: Apply's state (0x427f60: hidden and disabled, 6, unless the display rows differ from the applied ones), the bars and lines across, white, (272, 63) 256 × 64: `_2` blend 1, `_0` blend 2, `_1` blend 1; a black fill (210, 140) 380 × 290 at alpha 0x50; `UI_DrawMenu`. Handler (by id): 1 pops; 2 Configure Controls (0x420bd0) pushed; 3 the brightness (value / 10); 4 / 5 the volumes ((value − min) / (max − min)); 6 the camera; 8 Mouse Control (the mouse buttons bound to Primary Attack, Missile Attack and Use Item, 0x428070) |
| 0x420e30 / 0x4210d0 | (item type 6: a slider) | Setup: a step of 1 when none; no focus sound; the value the minimum; the box from x − (10 × the label's length + 10) to x + 138, y … y + 16. Draw: the label at x − 10 orange focused, else 0xff0030c0; `menu\slider.tga` (x + 8, y − 2) 128 × 16 blend 1 in that colour; the value clamped; white, `slidebutt_1.tga` 16 × 32 at (x + int((value − min) × 128 / (max − min)), y − 10) blend 1; focused, `slidebutt_2.tga` there blend 2 in the pulsing grey |
| 0x420bd0 / 0x4208e0 / 0x420810 / 0x4207a0 | (Configure Controls, 0x1fb3cf8: build, frame, keys, handler) | `controlsh_0/1/2` (no mipmaps); "Controls Set:" (type 5, id 2, 0x456d64: Player 1, Player 2) at (400, 145); ten rows (type 0, flags 0x22100, ids 0, 1, 3, 4, 6, 7, 9, 10, 11, 12: the table 0x455a10's, "-" its gaps) at (400, 180, 200, 240, 260, 300, 320, 360, 380, 400, 420), handler 0x4205a0 (1: capturing, 0x1fda34b), draw 0x4205c0; Back (1) at (50, 450). Frame: the bars and lines across; white, (242, 63) 316 × 64: `_2`, `_0` added, `_1`; a black fill (210, 165) 380 × 280 at alpha 0x50; `UI_DrawMenu`. Handler: 1 pops; 2 the set shown (the player record's bindings, 0x171 apart from 0x1ebd3ac, into the table) |
| 0x4205c0 | (Configure Controls' row draw) | As II's 0x4236d0: disabled 0x404040; focused a fill (left − 2, top, width + 4, height) 0x80000060 blend 1, orange; else 0xff0030c0; the name at x − 8 (right-aligned), the first key at x + 8, " or " the second when both set; capturing, "=" at x − 5 every other 250 ms |
| 0x4263b0 / 0x426060 / 0x4250e0 / 0x4250c0 | (Information, 0x1fb5170: build, frame, keys, handler) | `gfx\ui\weapons.tga`, `missiles.tga`, `items.tga` (no mipmaps); "Page:" (type 5, flags 0x2100, 0x456d70: "1 of 10" …) at (400, 440); Back (1) at (50, 450). Frame: the bars and lines across; the page by the cycler's value: 0 … 8 the title white at (60, 80) and the lines orange from (60 or, for 3 … 8, 140 with the markup flag 0x10000, 144), 18 apart; the pictures 66 × 35 at x 60 (3 … 5 weapons.tga added, 6 … 7 missiles.tga blended, 8 items.tga: places in the code's `PAGE_ICONS_AIRSTRIKE3D`); 9 the credits (0x425f90); "PgUp - Previous Page" (570, 460) and "PgDown - Next Page" (570, 480) in 0x808080; `UI_DrawMenu`. Keys: Page Up and Left the page back, Page Down and Right on (round, the cycler's +0x54 by its count +0x50), the rest the default. Handler: 1 pops. The text: the January build's 0x448b50 … 0x449950, the October build's 0x449ea4 … 0x44aff0 (the code's `PAGE_TEXT_AIRSTRIKE3D`, read from the player's copy) |
| 0x425f90 | (the credits page) | "CREDITS" white centred at (400, 144); then, orange, centred from (400, 144), 18 apart: " ", " ", PROGRAMMING, Anton Petrov, " ", ART & LEVEL DESIGN, Dmitry Zakharov, " ", SOUND EFFECTS, Konstantin Elgazin, " ", MUSIC, Alexander Matchugovsky |
| 0x404230 | (the loading picture) | The frame started (0x40e690); a black fill (0, 0) 800 × 600; unless 0x4d4375, white `menu\loading.tga` (272, 172) 256 × 256 blend 1; a fill (10, 595) 780 × the progress (0x457d48) wide, 1 high; the 2D flushed (0x40e0d0), the frame shown (0x40e6f0) |

### HUD and input ([../game/hud.md](../game/hud.md), "AirStrike 3D's HUD"; read 2026-10-25)

| Address | Our name | What it does |
|---|---|---|
| 0x401aa0 | `HUD_Init` | Without mipmaps: `menu\cursor_1/2` (0x4d4389, 0x4d438d), `gfx\ui\mainbar.tga` (0x457d40), `life` (0x457d60), `weapons` (0x457d4c), `missiles` (0x457d54), `items` (0x457d3c), `gfx\mc_cur.tga` (0x457d58); `sounds\type.wav` (0x457d50) |
| 0x4041b0 | `HUD_Frame` | Unless 0x4d4375 / 0x4d4376: the level's name (0x401c60), co-op (0x1fda333) 0x402a90 else 0x401ed0, the timed message (0x401330); MouseControl (0x1fa8338) and 0x4d437c clear: white, `mc_cur` at its size at the cursor (0x4d437d, 0x4d4381) − (7, 7), blend 2 |
| 0x401c60 | `HUD_DrawLevelName` | As the sequels' 0x407ab0 (the level record's name +0x10, 8 a second from 1 s, held 3 s, faded in the next; type.wav but for spaces) |
| 0x401ed0 | `HUD_DrawPanels` | The single player's: lives (min(`p_lives`, 5)), the health (the entity's +0x103 / 400), the weapon (`p_weapon`, 0x456ae0's UVs), the missiles (+0xfd, the current +0x111, 0x456c20's UVs), the score (`p_scores` + the saved +0x165), the power-ups (+0xb9, the current +0xf9; icons for 0 … 3); places in hud.md |
| 0x402a90 | `HUD_DrawPlayerPanels` | Co-op: both players' columns (player 2's mirrored on the right), the scores under the health bars, the power-ups in a second column |
| 0x407cb0 / 0x407ce0 / 0x407d00 | (IntroPageDivoGames init / done / draw, the October build) | II 0x40ed10 / 0x40ed40 / 0x40ed60; the same values, gfx\logo.tga from pak0 (no comic pages) |
| 0x429ec0 | (the main menu's version and copyright, the October build) | II 0x42b8c0's; the same places, flags and grey |
| 0x401330 | (the timed message) | A text (0x457d10) for a while (0x457d38 against 0x44a700); the cheats' |
| 0x456270 | (the scripts' player variables) | {name, player 1's address, player 2's} × …: `p_action` 0x1ebd434, `p_lives` 0x1ebd440, `p_speedfactor` 0x1ebd454, `p_counter2` 0x1ebd44c, `p_weapon` 0x1ebd458, … (the records 0x171 apart from 0x1ebd3a8) |
| 0x40b440 | `G_PlayerInput` | Per player the scripts' requests (`p_action` 0x200 0x40b0d0, 0x100 0x40b1b0, 0x400 0x40b280, each bit cleared); the game over (player 1's lives below 0, in co-op both: the pause flags, 0x41fcc0, Game Over 0x424f50 pushed); MouseControl on and player 1's actions enabled (+0xb8): the direction bits by the cursor against the helicopter's window rectangle's centre (+0x1c3 … +0x1d3, × 0x4d4391; y 600 − …), 20 past it: RIGHT 0x80, LEFT 0x40, AHEAD 0x10 (above), BACK 0x20 (below) |
