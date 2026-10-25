# TGA textures (AirStrike engine)

Every texture in the data is an uncompressed TGA (no JPEG, PNG or other image files ship, though the sequels could
load JPEG). Reader: `modules/airstrike/formats/TgaImage.h`; the lookup: `modules/airstrike/formats/Texture.h`; tools:
`hanatoka-airstrike textures <game folder>` (every image) and `models` (every model's and object's texture).

Evidence: AirStrike 3D's `R_RegisterTexture`, `R_LoadTextureFile`, `R_LoadTGA` and `R_UploadTexture` (0x418cf0,
0x4189d0, 0x4187e0, 0x418a20); the sequels' `R_RegisterTexture` and `R_LoadTextureFile` (0x4384b0, 0x4380e0), which
hand the file to D3DX ([../re/airstrike-3d.md](../re/airstrike-3d.md), [../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)).
Checked on every TGA of every install (2026-10-19): all load, none with warnings (464 in AirStrike 3D, 761 in AirStrike
3D II, 541 in Gulf Thunder; the second installs the same).

## What the data uses

| Type | Pixels | AirStrike 3D | AirStrike 3D II | Gulf Thunder |
|---|---|---|---|---|
| 1, colour-mapped | 8-bit indices, 24-bit palette | 101 | 538 | 417 |
| 2, true-colour | 24-bit BGR | 268 | 73 | 19 |
| 2, true-colour | 32-bit BGRA | 95 | 144 | 99 |
| 3, grey | 8-bit | — | 6 | 6 |

All are stored bottom row first, none has an image ID, none is RLE-compressed. The colour-mapped and grey files say 8
alpha bits in their descriptor (meaningless there); 14 32-bit files in AirStrike 3D II say 0 alpha bits. AirStrike 3D's
textures are all power-of-two sized (at most 256); the sequels have a few that aren't (5 and 4), up to 512.

## Reading (AirStrike 3D's `R_LoadTGA`)

The 18-byte header, then straight to the pixels:

- **Type 1**: the palette (`colour map length` entries of `colour map bits` / 8 bytes, the first-index field ignored),
  then one byte per pixel, each expanded to the palette entry with B and R swapped: 24-bit RGB.
- **Type 2**: width × height × bits / 8 bytes, B and R swapped in each pixel: RGB or RGBA.
- **Type 3**: one byte per pixel, as is.
- Anything else: no texture.

The image ID, the origin bits and the palette's first index are ignored (none of them is used by a file in the data).
The sequels give the same files to `D3DXCreateTextureFromFileExA`, which honours those fields; the reader skips the
image ID and flips top-down files as D3DX does, with a warning.

**Upload** (`R_UploadTexture`): `glTexImage2D` as GL_LUMINANCE (8 bits), GL_RGB (24) or GL_RGBA (32), rows as stored, so
row 0 is the bottom (texture coordinate v = 0, [mdl.md](mdl.md)). Mipmaps through `gluBuild2DMipmaps` for models and
skins; filtering GL_LINEAR, GL_LINEAR_MIPMAP_NEAREST or (a setting) GL_LINEAR_MIPMAP_LINEAR; a "nearest" setting forces
GL_NEAREST. At most 0x7ff textures in both branches. The reader hands out RGBA, bottom row first, with the format the
game would upload (`TextureFormat`).

**The 14 32-bit files with 0 alpha bits** (checked 2026-10-26): all are AirStrike 3D II's intro comic pieces
(`gfx\ui\comix\intro\Frame#3_*`, `Frame#4_2_*`) with real cut-out masks (20 … 99% of the texels alpha 0, the rest
full or graded), every alpha-0 texel black. Their alpha is used: `IntroPageStory3_Draw` (0x40f410) fades groups in
over pieces already shown, which only works with it ([../game/intro.md](../game/intro.md)); on the other pages
(black behind) opaque would look the same. D3DX's own loader not read.

## Lookup

A texture name (a model's header, an object's `skin`, a particle system's texture, …) leads to a file differently in
the two branches:

- **AirStrike 3D**: the extension is cut and `.tga` appended (always), and the file is opened through the game's file
  system: a loose file under `data` or an archive entry.
- **The sequels**: `fopen("data\<name>")` as given, else with the extension cut and `.tga`, else with `.jpg`; loose files
  only, because D3DX opens the file itself. This is why the sequels ship `pak0`'s textures again as loose files.

**The extension cut** (`COM_StripExtension`, the same in both): from the end of the name backwards, a `.` at index 1
or later ends the name there; a `/` or `\` before it stops the search (`maps.v2\jeep` stays whole, `.tga` too).

An empty name gives no texture. A name registered before gives the same texture (in AirStrike 3D an exact, case-sensitive compare; the sequels'
`R_FindTexture` 0x438070 not read yet).

**In the data** (2026-10-19): of the objects' skins, AirStrike 3D finds 619 of 624, AirStrike 3D II 1,195 of 1,328 and
Gulf Thunder 722 of 729. The rest (3, 64 and 5 distinct names) are in no archive and no folder: leftover definitions
(the sequels' list is mostly AirStrike 3D's planes and cannons). No skin exists only inside an archive, so the
sequels' loose-only lookup loses nothing.
