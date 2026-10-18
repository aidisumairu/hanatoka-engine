# AirStrike 3D II: Gulf Thunder

DivoGames, 2005–2007 (v2.71): a stand-alone sequel to AirStrike 3D II on the same executable. The shared engine:
[../engine.md](../engine.md).

## The copy inventoried (aidisumairu's, 2026-10-18)

| | |
|---|---|
| Version | v2.71 (`data/Settings.xml`: "Copyright 2003-2007 DivoGames"), full version (the executable has trial texts as AirStrike 3D II's) |
| Runs | Yes, in Windows Sandbox on Windows 11 (user, 2026-10-18) |
| Executable | `AirStrike3D II - Gulf.exe`, 655,360 bytes, SHA-1 `d503799a2f68570229d90510bca62cb29d452ad2`, PE timestamp 2007-05-15 (5 minutes before AirStrike 3D II's) |
| Data | `data/pak0.apk` (35.8 MB, 1142 files, SHA-1 `5d753a380ffbc4c813d95bf7b60f66b824b67008`), `pak1.apk` (2.5 MB, 733, `e592d9dfc46d24646964da9ce6e24cfe0261298d`), `pak2.apk` (5.1 MB, 45, `7ef33bd80560802bac33c7cf51e2dc9bf65b7db2`), `pak4.apk` (67 KB, 1 file: a patch pak, `35ae7ec9218f73b6b0ac7b7d9516ccd437294e58`) |
| Loose data | 1,193 files in the same folders as AirStrike 3D II (601 `.mdl`, 541 `.tga`); 746 of II's loose paths are absent here, 280 are new. They cover `pak0.apk` and `pak4.apk`; **103 differ from their `pak0` copies** (e.g. the `gfx\ui\comix\gamedone_*` images), and the game uses the loose ones ([../formats/apk.md](../formats/apk.md)) |
| Other | `game.bin` (1,792 bytes, starts with float 1.0 like the paks, then obfuscated: probably saves or scores), `game.log` (a log from the publisher's machine, 2007: the engine's start-up output) |

## Executable

The same build as AirStrike 3D II: identical Rich header, imports, sections (`.text` 0x7C7C5), libraries and strings,
except the game's own content: no story intro pages (`IntroPageStory*`), the Gulf logo and interface images
(`logo_gulf.tga`, `lines_gulf.tga`, `interface_gulf.tga`), its own trial texts, a registry CLSID one digit apart
from II's, and no `.mo3` reference. One engine, two games: the differences are data and a few game-specific
switches.

## What `game.log` shows

The engine's start-up order: the file system (`pak0`–`pak4`, file counts), display mode enumeration, the main window,
the joystick, the sound system (BASS), Direct3D (renderer, driver, multitexture), then `G_LoadObjects: 956 objects
parsed`.

## Second install (`games/OtherBuilds/AirStrike II Gulf Thunder`, 2026-10-18)

Identical executable and archives (an Inno Setup uninstaller, `unins000.exe`, so a different installer); `config.ini`
present. Its `astrike.log` is an **OpenGL** log (AirStrike 3D's log name and renderer, a GeForce 8800 GTX in 2007)
listing Gulf Thunder's three archives, up to `G_LoadObjects: 956 objects parsed`: AirStrike 3D's executable was
evidently run on this data once and read it. Its extension line is 3,394 bytes, still within the log's 4,096-byte
buffer in 2007; today's drivers return far longer lists.
