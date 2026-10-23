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
