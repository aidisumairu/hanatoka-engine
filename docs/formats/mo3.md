# MO3 music (AirStrike engine)

The music is five tracker modules per game, `music\track01.mo3` … `track05.mo3` in pak2, named by `levels.txt`'s music
field ([text-definitions.md](text-definitions.md)). How and when they play: [../game/sound.md](../game/sound.md),
"Music".

MO3 is un4seen's compressed module format (BASS's own, made with its MO3 encoder): a tracker module (MOD, S3M, XM or
IT) with its patterns and samples compressed, samples possibly as MP3 or Ogg Vorbis. Its layout isn't documented here:
Hanatoka doesn't parse it, libopenmpt does (`source/hanatoka/audio/ModulePlayer`, with minimp3 and stb_vorbis for the
compressed samples).

Evidence: the sequels load the file with `BASS_MusicLoad` (flags 4, looped) and start it with flags 0x204
([../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md), "Sound"). Tool: `hanatoka-airstrike sounds <game folder>`
renders 10 seconds of each and prints the peak; checked on every install (2026-10-26): all 15 load and play.

| Game | Sizes (bytes) |
|---|---|
| AirStrike 3D | 230,739 … 663,503 |
| AirStrike 3D II | 677,913 … 912,053 |
| Gulf Thunder | 451,092 … 795,299 |

Playback: linear interpolation (BASS's default), looped from the start; BASS's mixing levels and ramping are left to
libopenmpt's own (to compare by ear).
