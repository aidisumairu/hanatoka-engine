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
| A value (0x915250) | 0 | The current profile? (P5) |
| Trial time (0x433b8c) | 450,000 | The trial's time left (7.5 minutes in ms?; not used in the full version) |
| Six profiles | | Below |

**A profile**: the name (zero-terminated; 32-byte slots in memory, unchecked; at most 8 characters by the word list's
note), six dwords (defaults 0, 0, 0, 0, 0, −1; total score, stars, coins, …: to read with the profiles screen, P5),
then 255 level slots of nine dwords each (stored level by level, the nine values together; defaults −1 for the first,
0 for the others: best score, pickups, stars, …? P5), 128 dwords (default −1) and 100 dwords (default 0). That is
(6 + 255 × 9 + 128 + 100) × 4 = 10,116 bytes after the name; a whole file of six default profiles ("PLAYER 1" …
"PLAYER 6": text 21 of the word list and the number) is 60,770 bytes.

## The profile's values in the game (2026-11-02, from `Settings_Read`)

The profile in use is 0x911dc0 (set by the profiles screen; not saved: 0x915250 is the joystick flag, `Game_ViewDraw`).
Each per-level table is 255 dwords a profile in memory (stride 0x3fc), indexed by the level's slot (0x433b98: the
level's or race's number).

| In the file | In memory | Use (as read so far) |
|---|---|---|
| Value 1 | 0x9081b8 | ? |
| Value 2 | 0x8fc890 | The score (`Level_DrawHud`'s number) |
| Value 3, 4 | 0x90fd04, 0x90fd1c | ? |
| Value 5 | 0x90b408 | Set once the end was seen (`Game_LeaveMap` sends to `End` while clear) |
| Value 6 | 0x90344c | ? (default −1) |
| Level table 1 | 0x90e51c | The level's state: −1 locked, 0 open, 1 done (`Game_LeaveMap`: every customer served and the tips needed taken; the world map's markers) |
| Level table 2 | 0x9002e0 | Compared with table 3 for a star on the world map's marker |
| Level table 3 | 0x9099d0 | Reset by `Level_Begin`; each customer adds 5 (`DropOffPoint_Func`) |
| Level table 4 | 0x8fd214 | The chili found (1: a star) |
| Level table 5 | 0x90b428 | The best coins (`Game_LeaveMap`, a race's end; a race marker's stars by its thresholds) |
| Level table 6 | 0x90fd78 | The level's coins (`Level_Begin`: Main's coin tiles); best = all: a star |
| Level table 7, 8 | 0x90cc14, 0x901ad4 | ? |
| Level table 9 | 0x8feae4 | A race's stars (1 + one per threshold met; `Game_LeaveMap`) |
| 128 dwords | 0x907578 | ? (default −1; the world map's obstacles?) |
| 100 dwords | 0x8fc8b4 | `Level_SetDone`'s slots (slot 0: a race's end panel shown) |

A level marker's four stars on the world map: done, table 2 = table 3, the chili, every coin.

