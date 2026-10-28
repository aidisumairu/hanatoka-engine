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
"PLAYER 6": text 21 of the word list and the number) is 60,786 bytes.
