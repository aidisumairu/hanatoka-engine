# AirStrike 3D

DivoGames, 2002–2004 (re-released by GameTonic, 2010, as v1.70). Programming: Anton Petrov; art and level design:
Dmitry Zakharov (from the game's manual). The shared engine: [../engine.md](../engine.md).

## The copy inventoried (aidisumairu's, 2026-10-18)

| | |
|---|---|
| Version | v1.70 (`data/Settings.xml`: "Copyright 2010 GameTonic.com, DivoGames Ltd."), full version |
| Runs | The patched October build: yes, in Windows Sandbox on Windows 11; the January build crashes at start (user, 2026-10-18): its log overflows on a modern driver's OpenGL extension string ([../re/airstrike-3d.md](../re/airstrike-3d.md)) |
| Executables | Two builds (below); the engine needs neither at run time, so versions are identified by the data files |
| Data | `data/pak0.apk` (16.7 MB, 1201 files, SHA-1 `7dccc419306cf4ba2a5864f7d439399b013781cc`), `pak1.apk` (5.2 MB, 113, `b14737d501e32d78c23571bb77a79d39591fd3f0`), `pak2.apk` (3.1 MB, 37, `1f79bb6d47b8a81abce492a868207b90c20538e7`); loose: `data/Settings.xml`, `data/gfx/logo2s.tga` |
| Other | `bass.dll` (BASS 2.1, the same file in all three games), icons, `.url` links, an HTML manual |

## The two builds

| File | Build | Notes |
|---|---|---|
| `AirStrike3D.orig.exe` | 704,512 bytes, SHA-1 `14b627c66ddc616a963061bd77e1a28bc50fc6f9`, PE timestamp 2007-01-10 | Unmodified; logs to `astrike.log`. **The reverse engineering reference** for reading (user, 2026-10-18); crashes at start in Windows Sandbox, so the October build is the one run for checking |
| `AirStrike3D.exe` | 708,608 bytes, SHA-1 `2c9da0a69cf0000ed22b75b04c4e47151030a320`, PE timestamp 2007-10-01 | A later rebuild (the GameTonic re-release: different Rich header, code differs throughout), then patched by a third-party "v1.70 startup fix" (`readme_patch.txt`, 2023). Adds `game.log`, `play.url` and a data integrity check ("Some files are corrupt. The game may not run.") that the fix likely works around |

Both read the same data; differences in game logic between them are noted as they are found.

## Executable

- PE32, GUI, MSVC 2005 (linker 8.0, Rich header build 50727), static CRT. Not packed (section entropy 6.1–6.7).
- `.text` 0x42C27 (January build) / 0x43517 (October build) bytes (~270 KB of code); `.data` virtual size 0x1B877BC (~27.5 MB, almost all zero-initialised:
  fixed-size static pools, Quake style); `.rsrc` 0x53040 (~330 KB: icons, dialogs, likely the built-in DivoGames
  intro).
- Mostly C with Quake-style subsystem prefixes (see engine.md); a small C++ layer with RTTI: `IntroPage`,
  `IntroPageDivoGames`, `IntroPageImage`, `Utility::XmlNode` (the 2007 rebuild's intro and `Settings.xml` reader).

## Imports

| DLL | Use |
|---|---|
| OPENGL32 (70), GLU32 (2) | **OpenGL 1.x fixed function**: immediate mode, display lists, vertex arrays, fog, `glTexGeni` (environment maps), `gluBuild2DMipmaps`; extensions `GL_ARB_multitexture`, `GL_EXT_texture_env_add`, `GL_EXT_texture_env_combine`, `GL_EXT_vertex_array`, `WGL_EXT_swap_control`. A software fallback message exists ("GL_Init: Software mode enabled") |
| BASS (28) | BASS 2.1: samples with 3D positioning and EAX, music modules (`BASS_MusicLoad`) |
| WINMM | `timeGetTime` / `timeBeginPeriod` (timing), `joyGetPosEx` (joystick) |
| WININET | posting top scores to divogames.com (a dead service) |
| USER32 / GDI32 / KERNEL32 / SHELL32 | window, display mode changes, pixel format, `config.ini` through `GetPrivateProfileString`, file search for `data\*.apk` |

No DirectX, no CD audio, no copy protection beyond an optional CD check that `Settings.xml` turns off
(`<CheckCD check="0">`).

## Files the executable names

`\config.ini` (settings: `Fullscreen`, `ForceFullscreen`, `WaitVSync`, `Joystick*`, `PostScores`, resolution),
`Settings.xml`, `maps\levels.txt`, `tiles\tiles%i.tga`, `%s\texture%i.tga`, `%s\detail.tga`, `gfx\ui\*.tga`,
`menu\*.tga` (the menu is drawn from images), `sounds\*.wav`, `shot00.tga` (screenshots).

## Differences from the sequels

The oldest branch of the engine: OpenGL instead of Direct3D 8, no libjpeg / libpng / zlib, fewer object flags
(no `FL_ONWATER_FLAT` / `FL_ONWATER_NORMAL`, no `TOUCH_CIVILIAN`), fewer model loader checks, no registry use, no
story intro (comic pages); the executable doesn't name `objects.txt` (its object files are found another way). Details in engine.md.

## Second install (`games/OtherBuilds/AirStrike 3D`, 2026-10-18)

| | |
|---|---|
| Version | v1.70 (`Settings.xml`: "Copyright 2003-2007 DivoGames"; CD label `AS3DRU`) |
| Executables | `AirStrike3D.exe` = the January 2007 build (SHA-1 `14b627c6…`, as `AirStrike3D.orig.exe`); **`game.exe` = the unpatched October 2007 build** (708,608 bytes, SHA-1 `6f39228dbb1f1f5a2b3c332fd52db11acf254d84`): the third-party fix's starting point, which shows the fix is one NOPed call ([../re/airstrike-3d.md](../re/airstrike-3d.md)) |
| Data | `pak0`–`pak2` identical to the first install; plus **`pak3.apk`** (369 entries, SHA-1 `4e196bbad8c24737cad89b13f9a78560d3eb6b89`: all object definitions and scripts again) and **`pak4.apk`** (1 entry, `objects\futuristic.obj`, SHA-1 `d8652c67440fbd35f4bae8f17035d04afff22d54`); 11 loose files |
| Settings | `config.ini` present (the settings format: [../engine.md](../engine.md)) |

The game as resolved (loose files over `pak4` over `pak3` …) differs from the first install in 30 files: the enemy
helicopters' AI (`scripts\helics\*\bot1.scr`), the enemy weapon definitions, the hint pickups (`i_help_*.scr`), a few
item scripts, `models\banner\banner.mdl` and `Settings.xml`. So **two data releases share the version string 1.70**;
which is newer is not known yet (the second one's extra paks look like a patch). Version identification lists each
data set.
