# WAV sounds (AirStrike engine)

Every sound effect in the three games is a RIFF WAVE file with uncompressed PCM, in `sounds\` (pak1, loose copies in
the sequels' `data\sounds\`). How they are registered and played: [../game/sound.md](../game/sound.md).

Reader: `hanatoka::audio::decodeWav` (`source/hanatoka/audio/Mixer.h`); tool: `hanatoka-airstrike sounds <game folder>`
decodes every one and counts the formats. Evidence: the sequels hand the file's bytes to BASS 2.1 (`BASS_SampleLoad`
from memory, [../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md), "Sound"), which reads standard WAVE; checked on every
sound of every install (2026-10-26): all decode.

## The file

- `RIFF`, the size, `WAVE`; then chunks (4-byte id, 32-bit little-endian size, the data, padded to an even size).
- `fmt `: format tag 1 (PCM), channels, sample rate, byte rate, block align, bits per sample.
- `data`: the samples, interleaved by channel; 8-bit unsigned (128 silence) or 16-bit signed little-endian.
- Other chunks are skipped.

## In the data

| Game | Files | 22,050 Hz 16-bit mono | 8-bit mono |
|---|---|---|---|
| AirStrike 3D | 32 | 29 | 3 (11,000, 11,025, 22,000 Hz) |
| AirStrike 3D II | 40 | 37 | 3 (the same) |
| Gulf Thunder | 40 | 37 | 3 (the same) |

All mono. Hanatoka rejects what BASS would play but the data never has (other format tags, more than 2 channels,
other bit depths).
