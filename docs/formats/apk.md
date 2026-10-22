# `.apk` archives (AirStrike engine)

The data archives of AirStrike 3D, AirStrike 3D II and Gulf Thunder, in the game's `data` folder (`pak0.apk`,
`pak1.apk`, …). Not Android packages. Reader: `modules/airstrike/formats/Apk.h`; lookup: `FileSystem.h`; tool:
`hanatoka-airstrike` (tools/).

Evidence: AirStrike 3D II's `F_Init` (0x406050), `F_LoadPackFile` (0x405f30), the XOR routine (0x405ef0), `F_FOpen`
(0x406240) and `F_Read` (0x406600) ([../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)); checked against every
archive of the three games with `hanatoka-airstrike` (2026-10-18).

## Layout

All values little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | version: float 1.0 (not checked by the game) |
| 4 | 4 | magic: 0x9999 (not checked by the game) |
| 8 | 4 | directory offset |
| 12 | 4 | entry count |
| 16 | 1024 | the key |
| 1040 | … | the files, back to back |
| directory offset | 76 × count | the directory |

Directory entry, 76 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 64 | path, zero-padded (lower case, `\` separators, e.g. `maps\levels.txt`) |
| 64 | 4 | data offset from the start of the archive |
| 68 | 4 | size in bytes |
| 72 | 4 | encrypted: non-zero if the data is XORed with the key |

## The key

Encryption is an XOR with the archive's own 1,024-byte key: byte *i* of a block is XORed with `key[(start + i) mod
1024]`.

- The **directory** is one block starting at key index 0, so entry *n* begins at key index `76·n mod 1024`.
- An **encrypted file** starts at key index 0 at its first byte; a read at file position *p* uses index *p* mod 1024.

What is encrypted: only the gameplay definitions: `.obj` (object definitions), `.wpn` (weapons), `.ps`, and
`maps\levels.txt` (AirStrike 3D II: 53 of 2,359 entries, all in `pak1.apk`). Scripts (`.scr`, `.hsc`, `.sc`), models,
textures, sounds and music are stored plain; the music and sounds have to be, as the game hands BASS the archive's
name, offset and size (0x406440) and BASS reads them in place.

## Contents (the three games)

| Archive | AirStrike 3D | AirStrike 3D II | Gulf Thunder |
|---|---|---|---|
| `pak0` | models, textures, scripts, objects, weapons (1201) | models and textures (1609) | models and textures (1142) |
| `pak1` | textures (113) | scripts, objects, weapons, levels (705) | scripts, objects, weapons, levels (733) |
| `pak2` | sounds and music (37) | sounds and music (45) | sounds and music (45) |
| `pak4` | | | one texture, a patch (1) |

## Lookup

How the game finds a file (`F_FOpen`), as `FileSystem` does it:

1. The path is lower-cased and `/` turned into `\`.
2. **A loose file `data\<path>` comes first**: if it exists, it is read, and no archive is consulted.
3. Otherwise the archives, in **descending file name order** (byte comparison: `pak4` before `pak2`, `pak1`, `pak0`);
   in each, the first entry whose path matches exactly. A file in a later archive is thus patched by an earlier one.
4. Not found: logged ("File '%s' not found.").

**The sequels' sounds and music** (BASS loads them from the pak file at the entry's offset, 0x406440) take the
**archives first**, in the same order, and the loose `data\<path>` only when no archive has it
(`FileSystem::Lookup::ArchivesFirst`; [../game/sound.md](../game/sound.md)).

Walking a folder (e.g. all object files) has its own rules, archives first and without deduplication:
[text-definitions.md](text-definitions.md), "Folder walk".

`F_Init` mounts every `data\*.apk` (at most 128); an archive that can't be read is logged as corrupted and skipped.

The second lookup for BASS (0x406440) searches the archives first and falls back to the loose path; it is used for
music and sounds, which no install has loose, so the order makes no difference in practice.

Loose files matter: the AirStrike 3D II install has every `pak0` entry as a loose file as well (identical bytes),
Gulf Thunder too, but **103 of its loose files differ from their `pak0` copies** (e.g. the `gfx\ui\comix\gamedone_*`
images): the game shows the loose ones. AirStrike 3D has no loose copies. Hanatoka matches loose paths without regard
to letter case (the originals relied on Windows' case-insensitive file system).

The lookup in AirStrike 3D's executable is not checked yet (its archives have the same layout).
