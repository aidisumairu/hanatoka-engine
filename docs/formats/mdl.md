# `MDL!` models (AirStrike engine)

The models (`models\…\*.mdl`, named by the object definitions' `model`): one textured triangle mesh with normals and
named tags (attachment points). One format in both engine branches; all the data is version 2. Reader:
`modules/airstrike/formats/ModelFile.h`; tool: `hanatoka-airstrike models <game folder> [path]`.

Evidence: `R_LoadModel` in AirStrike 3D (0x4116f0) and AirStrike 3D II (0x418270), the same function
([../re/airstrike-3d.md](../re/airstrike-3d.md), [../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)). Checked on
every model of every install (2026-10-19): 442 of 446 load in AirStrike 3D, 842 of 847 in AirStrike 3D II, 597 of 601
in Gulf Thunder (the rest are empty files, below); the second installs the same.

## Layout

All values little-endian. **Header**, 0x78 bytes, read in one go:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | magic `MDL!` (else "File header corrupted.") |
| 0x04 | 4 | version: 2 or 3 (else "Illegal model version.") |
| 0x08 | 4 | normals flag: non-zero = smooth (one normal per vertex, rebuilt at load), 0 = flat (one per face) |
| 0x0c | 64 | texture name (zero-terminated) |
| 0x4c | 4 | vertex count |
| 0x50 | 4 | texture coordinate count |
| 0x54 | 4 | face count |
| 0x58 | 4 | normal count |
| 0x5c | 4 | tag count |
| 0x60 | 24 | bounding box: mins x y z, maxs x y z (floats) |

Then the sections, each read whole when its count isn't 0:

| Section | Record | Fields |
|---|---|---|
| vertices | 12 bytes | x, y, z (floats) |
| texture coordinates | 8 bytes | u, v (floats); v = 0 is the image's bottom row (OpenGL's convention: AirStrike 3D uploads the bottom-up TGA rows as they are, the sequels' Direct3D build flips v to 1 − v) |
| faces | 12 bytes | 3 vertex indices, then 3 texture coordinate indices (16-bit each) |
| normals | 12 bytes | x, y, z (floats) |
| tags, version 3 | 80 bytes | name (32), axes (3 × 3 floats, row by row), origin (3 floats) |
| tags, version 2 | 56 bytes | name (32), origin (3 floats), 12 unused bytes; the axes are the identity |

The game's model record (0xd0 bytes) keeps the name, the registered texture, the box, the flag and the sections; tags
are 80 bytes in memory for both versions.

## At load time

- **The texture** named in the header is registered at once ([tga.md](tga.md) "Lookup"). For most models it's an
  artist's leftover: absolute 3ds Max paths (`D:\3dsmax4\…`), `.psd` and `.bmp` names, names cut short (`.tg`, `.p`).
  The objects' `skin` gives the texture instead: in AirStrike 3D 624 of 700 objects with a model have one, in the
  sequels all but 7. Which texture an object without a skin draws with is decided in the draw code (not read yet);
  the model's own texture is found for all of those but one (`shell2.mdl`, whose texture is a sky `.jpg`).
- **Smooth normals** (flag set, only when the normal count isn't 0): each face's normal is (v1 − v0) × (v2 − v0) with
  the face's three vertices, normalised; then normal *i*, for every *i* below the normal count, is the normalised sum
  of the normals of the faces that use vertex *i* (any of the three). The stored normals are discarded. Normalising
  leaves a zero vector alone. In the data the normal count is always the vertex count for smooth models and the face
  count for flat ones.
- **Normal axes** (`R_ModelNormalAxes`, whenever the normal count isn't 0): a 24-byte record per normal for a
  six-direction lighting lookup: for x, y and z an axis index (0 / 1 / 2, plus 3 where the component is negative; the
  component is then made positive in the normal itself) and a weight. With a = acos(|x|) / (π/2) and b = acos(|z|) /
  (π/2): x gets b − a·b, y gets a·b, z gets 1 − b (acos confirmed: the CRT routine's x87 path computes
  atan2(√(1 − x²), x)).
  Not in the reader yet: it belongs with the renderer, together with its use.
- **The radius**: the longest of the bounding box's 8 corners, each squared length stored as a float before the square
  root. The box is the header's, not recomputed: it matches the vertices exactly in every model but the two broken ones
  below, where it's junk and the radius becomes infinite.

## Damaged files in the data

The game reads every section blindly, so these load with garbage where the reader puts zeros (and warns):

- **Empty files** (0 bytes): `items\ammo\asec.mdl`, `items\ammo\bonus.mdl`, `mapobjects\ruins\stone_comb1.mdl` (all
  three games), `jeeps\jeep_bug_cannon.mdl` (AirStrike 3D), `bosses\boss_2\boss_2_boss_2_base_turret_r.mdl` (AirStrike
  3D II), `mapobjects\houses\angar_rightdoor.mdl` (both sequels). The game finds no magic: "File header corrupted.",
  no model.
- **`mapobjects\bridges\bridge1.mdl`** (AirStrike 3D and AirStrike 3D II): the header counts 24 texture coordinates
  but the file stores 21, so every later section is read 24 bytes late: the first two faces become texture
  coordinates, the last two "faces" are the start of the normals (indices in the thousands), and 24 bytes are missing
  at the end. Its box is junk (mins x = −4.2 × 10³⁷) and its texture an absolute path.
- **`mapobjects\bridges\japbridge.mdl`** (AirStrike 3D): 336 bytes short with the same kind of damage (two faces with
  wild indices, junk box).

The renderer has to skip faces with indices out of range (the original reads whatever memory follows).
