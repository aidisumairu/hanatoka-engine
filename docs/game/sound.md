# Sound (AirStrike engine)

What the sequels' sound layer does on BASS 2.1, and how Hanatoka plays it. Evidence: AirStrike 3D II 2.51 (addresses in
[../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md), "Sound"). AirStrike 3D's is not read; the same module plays it for
now.

Hanatoka: `source/hanatoka/audio` (WAV decoding, a mixer of voices resampled to the output rate),
`modules/airstrike/game/Sound` (the rules below), the built-ins in `EntityBuiltins.cpp`, the HUD's typing sound;
`source/hanatoka/audio/ModulePlayer` (libopenmpt) for the music. `hanatoka-airstrike sounds <game folder>` decodes
every sound and renders every module (all three games: every one loads and plays).

## Start-up and settings

`S_Init` (0x4225a0): unless `-nosound`, BASS 2.1 (version checked) on the default device at **22,050 Hz**, with BASS's
3D flag when `Sound3D` is set; volume and pan curves linear (configs 7, 8 = 0), EAX off, rolloff factor 2, distance
factor 1, no Doppler; then the volumes. The settings (`config.ini` `[Sound]`, 0x401b90): `SfxVolume` and `MusicVolume`
(default 0.5 each, clamped to 1), `Sound3D` (default 0). In play F5 / F6 take 0.1 off / add 0.1 to the effects' volume, F7
/ F8 the music's (clamped to 0 … 1). **Volumes** (0x4224f0): BASS's sample volume = SfxVolume × 100 truncated; its
music and stream volumes = MusicVolume × 100 (× 50 with Sound3D), truncated.

(On today's Windows DirectSound mixes at the device's rate whatever the primary format; Hanatoka mixes at the output
rate.)

## The samples

A table of 0x48-byte records (0x2107340: name, +0x40 the BASS sample, +0x44 a 2D byte), indices from 1, at most 511.
`S_RegisterSound(name, 2D)` (0x422af0): a name already registered gives its index again; else the next record, the
file read **from the archives first** (0x406440: the first pak in search order that has it, the loose `data\` file only
when none has; the opposite of every other lookup), then `BASS_SampleLoad`:

- **2D samples** (the HUD's `sounds\type.wav`, `sounds\cheat.wav`, the menus' `menu1` / `menu2`): **one playback at a
  time** (max 1), no override: playing it again while it plays does nothing.
- **The others** (the scripts' sounds, registered by `SL_Precache` when a script loads and by the built-ins): **4 at a
  time**; without Sound3D no override (a fifth play fails), with Sound3D 3D samples that override the oldest playback,
  min distance 400, max 700, cone angles 360.

The data: every sound is PCM WAV, mono, 16-bit 22,050 Hz (37 in each sequel) and three 8-bit ones (11,000, 11,025,
22,000 Hz).

**The level's teardown** (0x40e660, called by the menus' start of a game or level, and on errors): `BASS_Stop` (every
playback stops), the 32 slots cleared, every sample and the music freed and the table emptied (0x4226d0). The handles
HUD_Init and the menus registered at start-up are kept, so they point into the next table: what the typing plays then
depends on the menus' registration order (not built: Hanatoka registers type.wav in the level's table).

## Playing

- `S_StartSound(index)` (0x422a50): a channel of the sample (`BASS_SampleGetChannel`, which fails when its maximum
  plays), played as it is (2D, unlooped).
- **At an entity** (0x422950: index, entity, loop): a 2D sample or no entity: as `S_StartSound`. Else a free slot of 32
  (0x2110348: channel, record, entity; a slot is free when its entity is 0; none free: nothing): the entity and record
  stored, then without Sound3D a plain playback (0x422400: from the start, the sample's volume and pan, looped or not),
  with Sound3D a positioned one at (entity x, 0, entity y) (0x422470). The channel stored, **0 when the play failed:
  such a slot is never freed** (the frame update only frees slots with a channel), until the next teardown.
- **The frame update** (0x422790, after `G_Frame`): the listener at (0x20e4534, 0, 0x20e4538), **which nothing writes:
  the world's origin**, facing (the view's second column x, 0, its y), up (0, 1, 0); each slot whose channel stopped is
  freed, the others moved to their entity's (x, 0, y); `BASS_Apply3D`, `BASS_Update`. With Sound3D a sound's level
  therefore follows its distance from the origin (full within 400, × 400 / (400 + 2 (d − 400)) out to 700, then held).

## The built-ins

- `StartSound(name)` (0x420ee0): the name looked up among the calling script's precached sounds, else registered (not
  2D); played at the caller, unlooped.
- `StartLoopingSound(name)` (0x420f60): the caller's loop (+0x7c) stopped if any; the sound played looped at the caller,
  its channel kept at +0x7c.
- `StopLoopingSound()` (0x420f30): the caller's loop stopped, +0x7c cleared.

Freeing or removing an entity doesn't stop its loop (G_FreeEntity doesn't read +0x7c); a reused pool entity starts with
+0x7c cleared, so such a loop plays until the teardown.

## Music

At the level start (`G_StartLevel` 0x40e1e0): the music stopped; the level's module (`levels.txt`'s music, read the
archives-first way) loaded with BASS's loop flag (`BASS_MusicLoad`, flags 4), started from its beginning (flags 0x204).
The modules are `.mo3` (`music\track01` … `track05`, in each game's pak2). Hanatoka: `Sound::playMusic` from
`World::startLevel`, libopenmpt with linear interpolation (BASS's default) at the music volume; BASS's mixing levels
and ramping are libopenmpt's own (to compare by ear).

## Not built

F5 … F8 (built since, in AirStrikeGame); the menus' sounds and music changes (0x422880); pausing (`BASS_Pause` with the
game's pause).

## Built: the 3D path (2026-10-24)

Options' 3D Sound (applied with Apply; at once, where the original waits for its next start): the music × 50; the 3D
samples override their oldest playback at their 4; each frame (`Sound::update`, 0x422790) a slot's voice heard from the
listener at the origin facing (the view matrix's [1], [5]): the gain 1 within 400, 400 / (400 + 2 (d − 400)) to 700,
then held; the pan the direction's share across the listener's right (up × front), linear (`audio::Mixer::setPan`).
**Shortcut**: DirectSound 3D's own panning (its no-virtualization algorithm) not modelled beyond that; the gain applied
from the first update after the play (the same frame).