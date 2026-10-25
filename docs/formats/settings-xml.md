# `data\Settings.xml`

The sequels' and AirStrike 3D's 2007 rebuild's settings (windows-1251 XML, read by `Settings_Load` / 0x41e130 in
AirStrike 3D II; the address list in [../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)). Reader:
`modules/airstrike/formats/GameSettings.h` (the parts Hanatoka uses; comments removed first, then the tags found).

| Element | Attributes | Used for |
|---|---|---|
| `CheckCD` | check, label, title, message | The CD check (all 0 in the shipped files; not built) |
| `PostScores` | allow, address, path | Top scores posted to divogames.com (a dead service; not built) |
| `Demo` / `Purchase`, `NagScreen` | showButtonInMainMenu, shellCommand; show | The trial build's (the full version ignores them) |
| `Info` | version, copyright | **The main menu's grey lines**: the version at (20, 580), the copyright right-aligned at (780, 580) ([../game/menus.md](../game/menus.md)) |
| `AtExit` | shellCommand | Run on quitting (none in the shipped files) |
| `Intros` / `BuiltIn`, `Image`, `Video` | name; `BackColor` r, g, b (Image) | **The intros** ([../game/intro.md](../game/intro.md)); `ImageTemp` entries are disabled ones |
| `Logotypes` / `Image` | name, x, y, invertAxisX, invertAxisY | Logos over the menus (AirStrike 3D's `logo2s.tga` at (10, 20) from the right and bottom; not built yet) |

The shipped values: AirStrike 3D "v 1.70", "Copyright 2010 GameTonic.com, DivoGames Ltd."; AirStrike 3D II "v 2.51" and
Gulf Thunder "v 2.71", "Copyright 2003-2007 DivoGames"; each with one intro, `BuiltIn DivoGames`.
