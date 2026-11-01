# `.gfx` images (Pizza Panic)

Every picture of the game: the sprite sheets (`Graphics/*.gfx`), the tile sets (`TileSets/*.gfx`) and the full-screen
pictures (`Title`, `Shop`, …). Reader: `modules/pizzapanic/formats/GfxImage.h`; tool: `hanatoka-pizzapanic gfx <game
folder> [output folder]` (every image listed, each written as a PNG with an output folder).

Evidence: `Img_LoadFile`, `Img_LoadGfx`, `Img_Reload`, `Img_ConvertPixels` (0x41ad90, 0x41a410, 0x41b310, 0x41f2f0;
[../re/pizza-panic.md](../re/pizza-panic.md)). Checked on the 51 files of 1.02 (2026-10-28): all load, none with
warnings; the pictures and sheets look right as PNGs.

## Chunks

The file starts with the dword `GFX1` (little-endian, so the bytes read `1XFG`), then chunks: a four-character tag as a
little-endian dword (`OFNI` on disk is `INFO`), a dword size, the data. The loader reads the chunks it knows field by
field (not trusting the size) and skips any other by its size, until `ENDF`.

| Tag | Size | Content |
|---|---|---|
| `DESC` | 32 | Zeros in every file; skipped |
| `INFO` | 32 | Eight dwords: width, height, bits per pixel, a colour key, a value (−1 on the animals' sheets, else 0: to read), the palette count, flags, unused |
| `IMGE` | width × height × bits / 8 | The pixels, top row first, no padding |
| `CMAP` | 768 | A palette: 256 × R, G, B, 8 bits each |
| `CTBL` | frames × 40 | The frame table: a dword count (not counted in the size), then per frame ten dwords |
| `VECT` | — | Points and links (read by the loader: a count, 0x4c-byte points, then 0x28-byte groups of 0x18-byte keys); no file has one |
| `ENDF` | 0 | The end |

**INFO flags**: bit 0 on the animals' sheets (Biplane, Bird, Dog, Skater, …): the image gets a second surface with
each frame mirrored left to right (`Img_MirrorRect`), except frames whose own bit 0 is set (the characters face both
ways); bit 1 doubles every pixel and frame coordinate after loading (`Img_DoublePixels`; no file has it). The colour
key field is stored (0xff00ff in most, the RGB565 0xf81f in two, something else in the 640 × 480 pictures, which have
nothing keyed) but not used: the key is always magenta.

**Pixels**: 8 bits are palette indices; 16 bits are **RGB565** (little-endian). With a palette count of 0 the image
has one `CMAP` (the 16-bit pictures carry a zero one, unused). With a count above 0 (`MapSprites`: 136, `Sprites`:
290) each frame has its own palette: frame *n*'s rectangle is drawn through the *n*-th `CMAP` into a 24-bit copy; the
pixels outside every frame stay black. An 8-bit image without a palette fails ("File contains no palette"), so does a
file without `INFO` or `IMGE`.

**Frames** (`CTBL`, ten dwords each): x, y, width, height of the rectangle in the sheet; x and y offset of the
rectangle in the sprite's full box; the full box's width and height (trimmed sprites keep their place: Dog's frames are
~82 × 58 rectangles of a 112 × 72 box); flags (the sheets: bit 0, no mirrored copy; the tile sets: how the tile is drawn, 2 opaque, 1 keyed, 0 not at all,
`Layer_Draw`); a value (the tile sets: the sides the tile stops, bits 1 walls, 2 floor landed on from above, 4 ceiling: 2 a ledge, 7 solid; `Map_TileSolid`, `Obj_HitLeft` … `Obj_HitFloor`). The tile sets' frames are 32 × 32 tiles in rows of 20; frame 0 of `Tiles.gfx` is
all zero (the empty tile).

## Transparency and conversion

`Img_Reload` converts the pixels into the screen's format (16 bits: 565 or 555) and sets the surface's colour key to
magenta in that format, so a pixel is transparent when its colour, in 16 bits, is 0xf81f: RGB565 0xf81f, or a palette
colour with R and B ≥ 248 and G < 4. The reader keeps the palette colours at 8 bits per channel and expands RGB565 to
8 bits (the top bits repeated), and gives those pixels alpha 0.

## In the data (1.02)

| | Files | Bits | Frames |
|---|---|---|---|
| Sprite sheets (`Graphics/`) | 33 | 8, one palette (MapSprites, Sprites: one per frame) | 2 … 1,257 (`System`: the font and the HUD) |
| `TitleSprites`, `Loading` | 2 | 16 | 545, 3 |
| Pictures (`Title`, `Shop`, `Options`, `Profiles`, `Help`, `End`) | 6 | 16, 640 × 480 | none |
| Tile sets (`TileSets/`) | 10 | 16 | 300 … 400 tiles of 32 × 32 |

All are 640 pixels wide (the sheets' frames are packed into a 640-wide picture). The loader also reads BMP (24 bits),
IFF ILBM and TGA (types 2 and 10, 32 bits) by their headers; the game ships none (`logo.gif` is not loaded).
