# AirStrike 3D II

DivoGames, 2003–2007 (v2.51). Project leader: Dmitry Zakharov; programming: Anton Petrov (from the game's manual).
The shared engine: [../engine.md](../engine.md).

## The copy inventoried (aidisumairu's, 2026-10-18)

| | |
|---|---|
| Version | v2.51 (`data/Settings.xml`: "Copyright 2003-2007 DivoGames"), full version |
| Runs | Yes, in Windows Sandbox on Windows 11 (user, 2026-10-18) |
| Executable | `AirStrike3D II.exe`, 663,552 bytes, SHA-1 `2a079c4a07b0265cf4e4823d937fe17cde9eb8dd`, PE timestamp 2007-05-15 |
| Data | `data/pak0.apk` (39.4 MB, 1609 files, SHA-1 `39deddc3d0b26b2af946bdac5db2d155fbfb5c70`), `pak1.apk` (2.5 MB, 705, `04777a73fbe40da0760a44caf8ebfee17a69a947`), `pak2.apk` (6.0 MB, 45, `26454d655974464b4e89d0f5f9b01bd8551deb61`) |
| Loose data | 1,662 files (~89 MB with the paks) in `data/gfx`, `data/menu`, `data/models` (847 `.mdl`), `data/morphmaps`, `data/textures`, `data/tiles` (761 `.tga` in all), and one 3ds Max source file (`models/mapobjects/misc/fonar.max`). The game reads them: loose files take precedence over the archives ([../formats/apk.md](../formats/apk.md)). The 1,613 under `data` are byte-identical copies of `pak0.apk`'s 1,609 entries plus 4 others |
| Other | `bass.dll` (BASS 2.1), icons, `.url` links, an HTML manual (with `full-version.html`, `systemreq.html`) |

## Executable

- PE32, GUI, MSVC 2005 (linker 8.0, build 50727), static CRT; not packed.
- `.text` 0x7DEC5 bytes (~505 KB, about twice the first game: the image libraries account for part of it);
  `.data` virtual size 0x1D82724 (~29.5 MB, zero-initialised pools); an extra `.data1` section (0x900 bytes) and a
  small `.rsrc`.
- C with the same subsystem prefixes as the first game, plus C++ with RTTI: `IntroPage*` including
  `IntroPageStory1`–`4` and `IntroPageStorySimple` (the comic intro), `Utility::XmlNode` / `XmlAttribute`.
- Linked libraries: **libjpeg 6** ("Copyright (C) 1996, Thomas G. Lane"), **libpng**, **zlib**.

## Imports

| DLL | Use |
|---|---|
| d3d8 (`Direct3DCreate8`) | **Direct3D 8** (fixed function; device reset handling: "Could not reset D3D device") |
| BASS (28) | the same 28 functions as the first game |
| WINMM | timing, joystick |
| WININET | top scores to divogames.com (a dead service) |
| ADVAPI32 | registry: a CLSID-style key (`Software\CLASSES\CLSID\{72C33BB5-…}\ProgID`), most likely the trial / registration state; `Software\Microsoft\Direct3D` |
| KERNEL32 extras | `GetVolumeInformationA` / `GetDriveTypeA` (the CD check, off in `Settings.xml`), `MapViewOfFile` |

## Files the executable names

As the first game, plus `objects.txt`, `.mo3` music (BASS's compressed tracker modules), `.jpg`,
`gfx\logo\*.tga` (the animated logo), `gfx\ui\comix\…` (intro and game-over comic frames), `gfx\ui\interface.tga`,
`portraits2.tga`, `helicna.tga`, `snow.tga`.

## Trial build

The executable contains the trial texts ("To continue playing, please upgrade to the full version", "Buy AirStrike
II full version now to get:") and `Settings.xml` enables the purchase button and nag screen ("Full version ignores
this settings"). The same executable serves trial and full; this copy is the **full version** (user, 2026-10-18), so
the data hashes above are full-version hashes. Hanatoka supports full versions only (user, 2026-10-18). How the
executable decides between trial and full (likely the registry key), and whether a trial copy's data differs, is
found in the reverse engineering; it matters only if a trial's data is identical to the full version's.

## Second install (`games/OtherBuilds/AirStrike II`, 2026-10-18)

The same executable and `pak0.apk`; **`pak1.apk` (SHA-1 `b06f1a75d1c5770ed31d2b2051cbd8d55e2db3d5`) and `pak2.apk`
(`fc92914ba8b3e15a7a5c04436b9dc21576a505ba`) differ**. Resolved, 7 files differ: the six player scripts
(`scripts\player\player1..6\player*.scr`, ~250 bytes smaller) and the end-of-level script `scripts\eol.scr` (larger).
Another data release under v2.51; `config.ini` present.
