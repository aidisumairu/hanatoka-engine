# The AirStrike 3D engine

The engine the three games share, from the H1 inventory (2026-10-18). Per game: [games/airstrike-3d.md](games/airstrike-3d.md),
[games/airstrike-3d-ii.md](games/airstrike-3d-ii.md),
[games/airstrike-3d-ii-gulf-thunder.md](games/airstrike-3d-ii-gulf-thunder.md).

## Side by side

| | AirStrike 3D | AirStrike 3D II | Gulf Thunder |
|---|---|---|---|
| Version | 1.70 | 2.51 | 2.71 |
| Executable | 704,512 B (Jan 2007, the reference); 708,608 B (Oct 2007 rebuild, third-party patched) | 663,552 B | 655,360 B |
| Code (`.text`) | 267 / 270 KB | 505 KB | 499 KB |
| Compiler | MSVC 2005 | MSVC 2005 | MSVC 2005 (same build as II) |
| Language | C, small C++ layer | C, small C++ layer | C, small C++ layer |
| Renderer | OpenGL 1.x fixed function | Direct3D 8 | Direct3D 8 |
| Image libraries | (TGA only) | libjpeg 6, libpng, zlib | libjpeg 6, libpng, zlib |
| Sound | BASS 2.1 | BASS 2.1 | BASS 2.1 |
| Music | BASS modules | BASS modules, `.mo3` | BASS modules |
| Input | keyboard, mouse, WinMM joystick | same | same |
| Archives | 3 `.apk`, 1351 files | 3 `.apk`, 2359 files | 4 `.apk`, 1921 files |
| Loose data | none | 1,613 in `data` (a copy of `pak0`, identical) | 1,147 in `data` (a copy of `pak0` and `pak4`; 103 differ and win) |
| Settings | `config.ini`, `Settings.xml` | same, plus registry | same, plus registry |
| Packer / protection | none (CD check off) | none (CD check off; trial texts) | none (CD check off; trial texts) |

**Conclusion: one engine.** The same programmer, the same subsystem names, log messages and file layout. II and Gulf
Thunder are one executable build with different data. The first game is an earlier branch: OpenGL instead of
Direct3D 8, fewer features. The renderer is the main difference, and a reimplementation replaces it anyway.

## Structure (from the executables' strings)

Quake-style C, one prefix per subsystem:

| Prefix | Subsystem |
|---|---|
| `MW_` | main window (Win32 window class, display modes, `ChangeDisplaySettings`) |
| `F_` | file system: `F_Init` finds `data\*.apk`, `F_LoadPackFile` mounts each pak (a fixed limit: "Too many paks") |
| `GL_` / D3D | renderer initialisation (GL in the first game, Direct3D 8 in the sequels) |
| `R_` | renderer: `R_LoadModel` (`MDL!` files, a version check, sections for vertices, normals, texture coordinates, faces), `R_RegisterModel`, `R_RegisterShadow` (shadow maps) |
| `S_` | sound on BASS: `S_Init`, `S_RegisterSound` (a fixed table of samples) |
| `Joy_` | joystick through WinMM |
| `UI_` | menus as a stack (`UI_PushMenu` / `UI_PopMenu`), drawn from images in `menu\` |
| `G_` | game: `G_LoadObjects` (object definitions parsed from text; 956 in Gulf Thunder), `G_LoadLevelList` (`maps\levels.txt`), `G_LoadBin` (versioned binary files), weapons, missiles, power-ups and upgrades (`G_AddMissiles`, `G_UsePowerUp`, `G_SetUpgrade`, …) |
| `SL_` | **a scripting language** with built-in functions the engine provides (`SL_GetExternFunc`) |

Object definitions use named constants, so the object and effect behaviour is largely data:

- object types `TYPE_MODEL`, `TYPE_SPRITE`, `TYPE_HSPRITE`, `TYPE_VSPRITE`, `TYPE_MARK`;
- flags `FL_NODRAW`, `FL_NONTARGET`, `FL_ONGROUND`, `FL_ONGROUND_NORMAL`, `FL_ONWATER` (+ `_FLAT`, `_NORMAL` in II),
  `FL_POINT_COLLISION`, `FL_TEMPORARY`;
- collision `TOUCH_ALL`, `TOUCH_ENEMIES`, `TOUCH_PLAYER` (+ `TOUCH_CIVILIAN` in II);
- render flags `RF_BANNER`, `RF_NOCULLING`, `RF_NODEPTHTEST`, `RF_NODEPTHWRITE`, `RF_NODLIGHT`, `RF_NOLIGHTING`,
  sort classes `SORT_OPAQUE`, `SORT_TRANS`, `SORT_EFFECT`, blending `BLEND_ADD`, `BLEND_ALPHA`, `BLEND_FILTER`,
  environment mapping `ENV_CHROME`, `ENV_GLITTER`, `ENV_QUAD`;
- particles and animation `EMIT_ONCE`, `EMIT_DURATION`, `FADE_LINEAR`, `FADE_EXP`, `ANIM_NORMAL`, `ANIM_LOOP`,
  `ANIM_LINEAR`, `COORD_DECART`, `COORD_SPHERE`, `COORD_CILINDER`, `DRAW_HORIZ`, `DRAW_VERT`.

Large zero-initialised `.data` (27–30 MB) points to fixed-size static pools (models, samples, objects), as in Quake.

## Data

- **`.apk` archives** (not Android packages): a header, the archive's own 1,024-byte XOR key, the files, a directory
  of 76-byte entries at the end; the directory and the gameplay definitions (`.obj`, `.wpn`, `.ps`, `levels.txt`) are
  XORed with the key. **Loose files under `data` take precedence over the archives**; the archives are searched in
  descending name order (Gulf Thunder's `pak4.apk` patches one texture). Details: [formats/apk.md](formats/apk.md).
- **Paths** inside: `maps\levels.txt`, `objects.txt`, `models\…\*.mdl`, `tiles\tiles%i.tga`, `textures\<terrain>\…`
  (`texture%i.tga`, `detail.tga`), `morphmaps\`, `gfx\…`, `menu\…`, `sounds\*.wav`, music modules.
- **Gameplay data** (from AirStrike 3D II's files, 2026-10-18; each gets a page in `formats/`):
  - `maps\levels.txt`: the level list, commented text;
  - `objects\*.obj` (object definitions), `weapons\*.wpn`, `particles\*.ps`: text, `name { key value … }` blocks with
    the named constants of the list above (`blend_mode BLEND_ADD`, `script "scripts\…\x.scr"`, `missile`, `speed`);
  - `maps\*.hsc`: the level maps, binary `HMAP` version 2 (the same in both branches): terrain heights and tiles,
    the placed objects with their items, scripts and paths: [formats/hmap.md](formats/hmap.md); the terrain built
    from them (generated height-blended textures, baked sunlight; the branches' normals and lighting differ):
    [formats/terrain.md](formats/terrain.md);
  - `scripts\*.scr` / `*.sc`: **compiled scripts**, magic `RCSL`, version 0x10: the SL language reaches the engine
    only as bytecode for a small register-style virtual machine (31 opcodes, float cells, five event entry points per
    script, latent calls that yield per frame), the same in both branches; Hanatoka needs an interpreter for it and
    the built-in functions behind `SL_GetExternFunc` (101 in the sequels, 85 in AirStrike 3D):
    [formats/rcsl.md](formats/rcsl.md);
  - sounds: PCM WAV; music: `.mo3`.
- **Models**: `MDL!`, version 2, binary: a triangle mesh, normals, tags; the texture names inside are mostly
  artists' leftovers, the objects' `skin` gives the texture: [formats/mdl.md](formats/mdl.md).
- **Images**: uncompressed TGA (colour-mapped, true colour, grey); the sequels load through D3DX (loose files only,
  JPEG possible but unused): [formats/tga.md](formats/tga.md).
- **Settings**: `config.ini` in the game folder, written by the game. Sections `[System]` (`ShowHints`, `ShowLogo`,
  `FirstRun`, `UseSystemMouse`, `Camera`, `MouseControl`), `[Display]` (`VideoMode`, `ColorDepth`, `Fullscreen`,
  `ForceFullscreen`, `WaitVSync`, `Brightness`, `RefreshRate`), `[Graphics]` (`TextureFilter`), `[Sound]`
  (`SfxVolume`, `MusicVolume`, `Sound3D`), `[Controls]` and `[Controls2]` (ten actions: `KeyMoveForward`,
  `KeyMoveBackward`, `KeyMoveLeft`, `KeyMoveRight`, `KeyPrimaryAttack`, `KeySwitchWeapon`, `KeyMissileAttack`,
  `KeySwitchMissiles`, `KeyUsePowerup`, `KeySwitchPowerUp`, each two codes: a Windows virtual key and a second
  binding, e.g. `38 243` for Up, `-1` for none), `[Debug]` (`ShowFPS`, `ShowTris`, `ShowCounters`); plus `Joystick*`
  and `PostScores`. Hanatoka keeps its own settings in the user data folder (design.md) and may import these.
  `data\Settings.xml`: CD check, score posting, demo options, intro logos, version string.
- **Data releases**: the same version string can carry different data (AirStrike 3D 1.70 with and without
  `pak3` / `pak4`; AirStrike 3D II 2.51 with two different `pak1` / `pak2`): the per-game pages list them.

## What this means for the rebuild

- Small, C, data-driven, no packer, no DirectX beyond fixed-function Direct3D 8 / OpenGL 1.x, no CD audio. A
  **reimplementation** fits well (design.md "Two ways"). Static recompilation would need Direct3D 8, OpenGL, WinMM,
  WinINet and BASS implemented under translated code, and enhancements would mean patches.
- Third-party code the games link (BASS, libjpeg, libpng, zlib, the MSVC CRT) is not reverse engineered: we use our
  own or open equivalents. BASS's features to match: samples with 3D positions, music modules (MOD / XM / S3M / IT
  and `.mo3`).
- Online score posting (divogames.com), the CD check and the trial / registration code (in AirStrike 3D II a
  millisecond countdown in the frame loop) are not rebuilt: full versions only (design.md).
- Timing: a variable time step, the frame time capped at 100 ms ([re/airstrike-3d-ii.md](re/airstrike-3d-ii.md)).
  Randomness: the C runtime's `rand()`, seeded from the clock at start (e.g. the menu background map).
- The scripts are bytecode: the module needs an `RCSL` interpreter. The machine itself is small; the work is in the
  101 built-in functions and the entity state they touch (scripts address entity fields and engine variables by raw
  address, so the interpreter has to map those cells onto Hanatoka's own entities).
