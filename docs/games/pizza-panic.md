# Pizza Panic

Arcade Lab, 2007 (v1.02). A 2D platformer: the player skates through the levels delivering pizzas. Its own module
(`modules/pizzapanic/`), its own private repo (`aidisumairu/hanatoka-pizza-panic`). Address list:
[../re/pizza-panic.md](../re/pizza-panic.md).

## The copy inventoried (aidisumairu's, 2026-10-28)

| | |
|---|---|
| Version | v1.02, full version (the trial's files are there too: `Maps/Trial`, `Graphics/Trial*.gfx`, never shown: design.md) |
| Executable | `PizzaPanic.exe`, 311,296 bytes, SHA-1 `fe89745991e9bc80447bc917bdb23a74cae4b9c9`, PE timestamp 2007-01-30; not needed at run time, so the version is identified by its data files |
| Data | 232 files (their SHA-1s: the game repo's `source/files-1.02.inc`): `Maps/` (72, no extension: Level01-47 without 38-40, Race51-69, the menus End, Help, Loading, Map, Options, Profiles, Shop, Title, Trial), `Graphics/` (41 `.gfx`, `logo.gif`), `TileSets/` (10 `.gfx`), `Audio/` (106 `.ogg`, `PP-RetroBlast.oxm`), `wordlist.txt` (276 lines, English) |
| Other | `fmod.dll` (FMOD 3, 162,816 bytes, SHA-1 `e64409d3677b73c1ecb072f07f4630f50096e013`, UPX-packed), `ReadMe.html` |

## Executable

- PE32, GUI, **MSVC 6** (linker 6.0; Rich header builds 8447 / 8755 / 9782: Visual C++ 6.0 SP5-SP6), static CRT.
  **Not packed**, no copy protection (section entropy 6.5 for `.text`).
- `.text` 0x2fd12 bytes (~190 KB of code); `.rdata` 0x1998; `.data` virtual size 0x50f15c (~5 MB, almost all zero:
  static pools); `.rsrc` 0x130dc (icons only: 3 icons, 1 group).
- **C, no C++ RTTI** (no `.?AV` names). Object types are registered by name with an update function, a `.gfx` file,
  its first frame, an origin (two floats, 0.5 = centre) and a draw order (re: `Obj_RegisterType`).
- **Display: 640×480 at 16 bits** (set at start-up, re: `Sys_SetDefaults`; the full-screen pictures `Title.gfx`,
  `Shop.gfx`, … are 640×480, 16 bits), DirectDraw: full screen through `SetDisplayMode`, or a window (a clipper); the
  log names the pixel format's masks (565 or 555 handled: a 15-bit case).
- **The frame loop**: messages, then one frame, then a sleep to at least 4 ms per frame (re: `WinMain`); the clock is
  `QueryPerformanceCounter` in milliseconds (`timeGetTime` without one). **The time step: ticks of 4 ms** (250 per second), the
  milliseconds since the last frame / 4, the remainder carried over; a frame over 32 ticks (128 ms) repeats the last
  step (re: `Sys_TimeStep`).
- **Present**: full screen flips a two-surface chain; windowed blits the back surface onto the window. Lost surfaces
  are restored and every image written again (re: `Dd_RestoreSurfaces`, `Img_ReloadAll`).
- **Sound**: FMOD ≥ 3.71, 44,100 Hz, 64 channels; every effect loaded at start (16-bit mono, the `*Loop` ones
  looping, some one voice at a time); the music is the one module `PP-RetroBlast.oxm`, its 15 tunes each a start order
  (re: `Music_Play`).

## Imports

| DLL | Use |
|---|---|
| DDRAW (1) | `DirectDrawCreate`: DirectDraw (the interface version to read), primary and back surface, a clipper in a window |
| fmod (20) | FMOD 3: `FSOUND_Sample_Load` / `PlaySound(Ex)` / `SetVolume` / `SetPan` / `SetFrequency` (the `.ogg` effects), `FMUSIC_LoadSong` / `PlaySong` / `SetOrder` / `SetLooping` / `SetMasterVolume` (the `.oxm` music: one module, its orders picked per screen), `FSOUND_GetVersion` ("FMOD Error: Wrong DLL Version") |
| WINMM (2) | `timeGetTime` (the clock's fallback), `joyGetPos` (a joystick) |
| GDI32 (9) | `CreateFontA` ("MS Sans Serif"), `TextOutA`, `GetTextExtentPoint32A`: text drawn by GDI (where: to read; the game's own font is likely in `System.gfx`) |
| USER32 (37) | the window, keyboard (`GetKeyboardState`, `ToAsciiEx`: typed names for the profiles), mouse (`SetCapture`, `GetCursorPos`), `MessageBoxA` |
| SHELL32 (1) | `ShellExecuteA`: the trial's order page (`http://www.arcadelab.com/order_pizzapanic.html`, not used) |
| KERNEL32 (62) | files (`CreateFileA`, `FindFirstFileA` over `Maps/*.*`, `TileSets/*.*`, `Graphics/*.*`), `QueryPerformanceCounter`, `GetVersionExA`, `CreateDirectoryA` |

## Files the executable names

- Data: `Maps/%s` (the maps by name: `Level%s%d`, `Race%s%d`, `Title`, `Map`, `Shop`, `Options`, `Profiles`, `Help`,
  `Loading`, `End`, `Trial`), `Graphics/*.gfx` and `TileSets/*.gfx` by name, `Audio/PP-*.ogg` (all 106 named, one
  table), `Audio/PP-RetroBlast.oxm`, `wordlist.txt`.
- The image loader also reads ILBM, BMP and TGA (`LoadILBM()`, `TestBMP()`, `TestTGA()` messages): the `.gfx` format is
  IFF-like (`1XFGCSED`, then chunks `OFNI` info, `EGMI` image, …: four-character tags stored as little-endian dwords: `GFX1` `DESC`, `INFO`, `IMGE`).
  The game ships only `.gfx`.
- **The user folder**: on Windows Vista and later `%PROGRAMDATA%\Arcade Lab\Pizza Panic\` (made if missing), on older
  Windows the working folder; there `settings.bin` (the settings and profiles: "No Settings File; Using Default
  Values") and `log.txt` (the start-up log: DirectDraw's steps, FMOD's init).
- Errors: "File missing or corrupt. Please reinstall the application!" at exit when a data file failed.

## First look at the data

- `.gfx`: the `OFNI` chunk holds 0x20, the width (640 for every file: frames sit in a 640-wide sheet), the height, the
  bits (8 for the sprites: a palette; 16 for the tile sets and pictures), a colour key (0xff00ff, magenta, for most),
  and a flag (−1 on the animals' sheets: to read). P2.
- `Maps/*` (`MRDTLVEL`: the dwords `TDRM` `LEVL`): a version (2), layer records (`BG1`, a tile set path,
  sizes, floats), then 16-bit tiles. P2.
