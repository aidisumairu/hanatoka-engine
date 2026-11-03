# `settings.bin` (Pizza Panic)

The settings and the saves in one file: the volumes, the display mode and six player profiles with their progress.
In the user folder (`%PROGRAMDATA%\Arcade Lab\Pizza Panic\` on Vista and later, else the working folder;
[../games/pizza-panic.md](../games/pizza-panic.md)). Reader and writer: `modules/pizzapanic/formats/SettingsFile.h`;
tool: `hanatoka-pizzapanic settings <settings.bin>`.

Evidence: `Settings_Read` (0x416240, at start-up from `Game_RegisterTypes`), `Settings_Write` (0x4164b0),
`Profile_Clear` (0x4160f0) ([../re/pizza-panic.md](../re/pizza-panic.md)). Checked with a round trip on synthetic data
(no file from the original on hand yet, 2026-10-28; when one is: the tool reads it).

## Layout

Little-endian dwords, the names zero-terminated; nothing else (no magic, no version, no checksum). The game reads it
whole once and writes it whole (`wb`); a missing file means the defaults ("No Settings File; Using Default Values"),
a short one is read on regardless (`fread` failing leaves garbage), which the reader refuses instead.

| Field | Default | Use |
|---|---|---|
| Music volume | 16 | FMOD's song volume = × 7 (`Music_SetVolume`) |
| Effects volume | 21 | The effects' = × 12 (`Snd_SetEffectsVolume`) |
| Full screen | −1 | `g_fullscreen` (non-zero: full screen) |
| A value (0x915250) | 0 | The joystick flag (`Game_ViewDraw`; Hanatoka keeps it but reads every gamepad always) |
| Trial time (0x433b8c) | 450,000 | The trial's time left (7.5 minutes in ms?; not used in the full version) |
| Six profiles | | Below |

**A profile**: the name (zero-terminated; 32-byte slots in memory, unchecked; at most 8 characters by the word list's
note), six dwords (defaults 0, 0, 0, 0, 0, −1: the money, the score, …; below),
then 255 level slots of nine dwords each (stored level by level, the nine values together; defaults −1 for the first,
0 for the others: below), 128 dwords (default −1) and 100 dwords (default 0). That is
(6 + 255 × 9 + 128 + 100) × 4 = 10,116 bytes after the name; a whole file of six default profiles ("PLAYER 1" …
"PLAYER 6": text 21 of the word list and the number) is 60,770 bytes.

## The profile's values in the game (2026-11-02, from `Settings_Read`)

The profile in use is 0x911dc0 (set by the profiles screen; not saved: 0x915250 is the joystick flag, `Game_ViewDraw`).
Each per-level table is 255 dwords a profile in memory (stride 0x3fc), indexed by the level's slot (0x433b98: the
level's or race's number).

| In the file | In memory | Use (as read so far) |
|---|---|---|
| Value 1 | 0x9081b8 | The money: table 2 summed (`Shop_Func`; the profiles screen) |
| Value 2 | 0x8fc890 | The score (`Level_DrawHud`'s number) |
| Value 3, 4 | 0x90fd04, 0x90fd1c | The skater's place on the world map (its tile's centre, `SkaterMini_Func`; 0: the map's own) |
| Value 5 | 0x90b408 | Set once the end was seen (`Game_LeaveMap` sends to `End` while clear: no slot open, more than one done, a score) |
| Value 6 | 0x90344c | The chef's next hint in the shop (text 68 + it; default −1, + 1 at each visit of a new profile up to 23) |
| Level table 1 | 0x90e51c | The level's state: −1 locked, 0 open, 1 done (`Game_LeaveMap`: every customer served and the tips needed taken; the world map's markers) |
| Level table 2 | 0x9002e0 | The tips taken (`Shop_Func`); equal to table 3: a star |
| Level table 3 | 0x9099d0 | Reset by `Level_Begin`; each customer adds 5 (`DropOffPoint_Func`) |
| Level table 4 | 0x8fd214 | The chili found (1: a star; `Shop_Func`) |
| Level table 5 | 0x90b428 | The best coins (`Game_LeaveMap`, a race's end; a race marker's stars by its thresholds) |
| Level table 6 | 0x90fd78 | The level's coins (`Level_Begin`: Main's coin tiles); best = all: a star |
| Level table 7 | 0x90cc14 | The customers served (`Shop_Func`) |
| Level table 8 | 0x901ad4 | 1: a race (its stars from table 9; the world map's `MapMarker_Func` / `MapObject_Func`) |
| Level table 9 | 0x8feae4 | A race's stars (1 + one per threshold met; `Game_LeaveMap`) |
| 128 dwords | 0x907578 | The world map's `MapObject`s by the order they are made (0x9002d8): 1 removed (an obstacle cleared, a present opened, a cat let out), else 0 (default −1, made 0 when the map shows it) |
| 100 dwords | 0x8fc8b4 | `Level_SetDone`'s slots, −1 once done (slot 0: a race's end reached; `Level_Begin` clears it for a race) |

A level marker's four stars on the world map: done, table 2 = table 3, the chili, every coin. The world map's total
(0x911db4, `Level_Begin` state 1; the profiles screen the same): over slots 2-254 done (table 1 > 0), a race's table 9,
else those four; 0x911db0 the most (4 a slot opened: table 1 ≥ 0).

Written: `Level_Begin` (table 6, table 3 cleared, a race's slot 0), `DropOffPoint_Func` (table 3), `Game_LeaveMap`
(tables 1, 5, 9), the race's end (`Skater_Func`: tables 1, 5, `Level_SetDone`), the score popups (value 2), the shop
(values 1, tables 2, 4, 5, 7: the result's stars kept when more than before), the world map's markers (table 1
opened). The file is written only at exit (`Game_Exit` 0x4178e0); the engine does the same (`PizzaPanicGame::shutdown`).

