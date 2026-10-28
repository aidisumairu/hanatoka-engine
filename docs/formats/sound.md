# Sound files (Pizza Panic)

`Audio/`: 106 sound effects `PP-*.ogg` and the music, `PP-RetroBlast.oxm`. Readers: hanatoka::audio's
`decodeOggVorbis` (stb_vorbis, built into libopenmpt) and `ModulePlayer` (libopenmpt), the module's
`modules/pizzapanic/formats/Sound.h` (the music's file and tunes); tool: `hanatoka-pizzapanic sounds <game folder>`
(every effect decoded, the music loaded, each tune rendered for 2 seconds).

Evidence: `Snd_Init`, `Snd_LoadAll`, `Snd_Load` / `Snd_LoadLoop` / `Snd_LoadSingle`, `Music_Play`
([../re/pizza-panic.md](../re/pizza-panic.md)). Checked on 1.02 (2026-10-28): all 106 effects decode, the music loads.

## The effects

Ogg Vorbis, one file per effect, every one **mono**; 101 at 44,100 Hz, 5 at 22,050 Hz (the train and the water),
0.1 to 1.5 seconds. FMOD 3 loads each as a 16-bit mono sample at start-up (`Snd_LoadAll`, one table naming all 106);
the ten `*Loop` files (the enemies' engines, the fountain, the train) loop. Some effects play one voice at a time
(`Snd_LoadSingle`: a new play stops the last). Mixing: 44,100 Hz, 64 channels (`Snd_Init`).

## The music

`PP-RetroBlast.oxm`: an **XM module whose samples are Ogg Vorbis** (the OXM variant of FastTracker 2's format, which
FMOD 3 and libopenmpt read), 112 orders. It holds every tune: `Music_Play(tune)` loads the song once (looping) and then
only jumps to the tune's start order:

| Tune | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Order | 0 | 80 | 16 | 100 | 48 | 64 | 9 | 12 | 36 | 88 | 72 | 1 | 3 | 5 | 7 |

Each tune then plays on through the orders as the module's own pattern jumps lead it (the short ones, orders 1-8,
are likely jingles). Tune 0 renders silent for its first 2 seconds (order 0: the menus' silence, or a slow start? to
hear, P4). Which screen plays which tune is read with the game (the maps' header value is a candidate, P4).
