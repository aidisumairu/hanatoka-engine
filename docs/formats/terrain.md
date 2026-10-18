# The terrain (AirStrike engine)

How the game turns a level map ([hmap.md](hmap.md): a height and a tile per cell) and its level-list entry
([text-definitions.md](text-definitions.md): `textures`, `hmin`, `hmax`, `sun`, `water`) into the ground it draws.
Built once at level load, by `R_BuildTerrain` at the end of `G_LoadMap`. Code: `modules/airstrike/world/Terrain.h`;
tool: `hanatoka-airstrike terrain <game folder> [level id [output folder]]` (with an output folder, the level's
generated textures and sunlight as TGA files, to look at).

Evidence: AirStrike 3D II's `R_BuildTerrain` (0x41bd90) and its helpers, AirStrike 3D's (0x416fd0)
([../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md), [../re/airstrike-3d.md](../re/airstrike-3d.md)). Checked on every
level of every install (2026-10-19): all build, every texture and tile sheet they name is found.

## Vertex grid

- **(width + 1) × (length + 1) vertices** (33 × 257 for the usual 32 × 256 map), 40 units apart: x = column × 40,
  y = row × 40 (rows run along the level).
- **Heights**: the map's width × length cell heights are **resampled** to the vertex grid (16.16 fixed point, bilinear,
  edge cells repeated; each of the two interpolation steps rounded to a byte, ties to even, as the x87 rounds). So the
  cells stretch slightly over the extra vertex rather than sit at cell corners. Then z = hmin + (hmax − hmin) × h / 255.
- **Texture coordinates**: (column / 32, row / 32) for the generated texture, (column / 4, row / 4) for `detail.tga`
  (from the `textures` folder; a repeating detail layer).

## Normals

The branches differ:

- **AirStrike 3D II** (0x41b2e0): slopes from the neighbours, dx = (z right − z left) / 2 / 40 and dy likewise along
  the rows (0 on the edge columns and rows); normal = normalise(normalise(−dx, 0, 1) + normalise(0, −dy, 1)).
- **AirStrike 3D**: each cell is two triangles, (v, v+1, v+W+1) and (v, v+W+1, v+W) (W = the vertex columns), each with
  a normalised face normal. A vertex's normal averages the six triangles that touch it **by angle**: for each component,
  the mean of acos(component) over the triangles, then cos of that, then normalised. The triangles are summed in this
  order: both of its own cell, the first of the cell to its left, the second then the first of the cell below-left, the
  second of the cell below (fewer at the edges).

## Sunlight (vertex colours)

`sun` is the sun's colour, its direction (normalised) and the ambient colour. Per vertex, with d = normal · direction:

- **Under water**: if the level has `water` and the vertex is below the water height, everything is scaled by
  (z − hmin) / (water height − hmin), down to black at hmin. Otherwise the scale is 1.
- **AirStrike 3D II**: d is clamped to 0 … 1; colour = (sun colour × d + ambient) × scale × 255, capped at 255.
- **AirStrike 3D**: the same for d > 0 (d capped at 1, the product in the order × 255 × scale). **Facing away from the
  sun (d ≤ 0) the vertex gets the ambient value itself, not × 255**: round(0.3) = 0, black. With the sun high, terrain
  rarely faces away.
- Rounded to a byte as the x87 rounds (to even); there is no lower clamp.

## Generated textures (`mapTexture<n>`)

Per 32 map rows (8 for a 256-row map), a **256 × 256 RGB texture** (0x41ab30; AirStrike 3D 0x4167f0, the same):

- The level's `<textures>\texture1.tga` … `texture4.tga` are read through the file system (archives included, both
  branches; the game's own TGA reader, not D3DX). In the data all are 256 × 256 colour-mapped TGAs; the blend reads
  texel i of each at the same position (it assumes 256 × 256 at 3 bytes a texel and doesn't check).
- The chunk's 32 rows of cell heights are resampled to 256 × 256 (as above, edges clamped within the chunk).
- Each texel: t = h / 86 (as a float); it mixes texture ⌊t⌋ + 1 and texture ⌈t⌉ + 1 by t − ⌊t⌋: heights 0 … 86 blend
  texture1 into texture2, 86 … 172 texture2 into texture3, 172 … 255 texture3 most of the way into texture4 (255 / 86 =
  2.97). Each channel rounded to a byte. The sequels write the bytes as BGR for Direct3D's R8G8B8, AirStrike 3D as RGB
  for OpenGL: the same colours.
- Texture row 0 is the chunk's first map row; the vertex v coordinate is row / 32, so each chunk's texture repeats
  with v (the renderer picks chunk row / 32 for the cells of rows 32n … 32n + 31).

## Tiles

The map's per-cell tile bytes (set, piece, rotation) put a 64 × 64 piece of a tile sheet over the cell (0x41b020;
AirStrike 3D 0x416d00):

- The sheet is `tiles\tiles<set>.tga`, the set formatted signed, registered like any texture (so the sequels need it
  loose; they ship them loose). In the data the sheets are 32-bit TGAs 128 … 512 wide, 64 … 256 high.
- The piece is read signed: column = piece % (width / 64), row = piece / (width / 64), row 0 at the sheet's top (in
  OpenGL's convention, v from the bottom: v = 1 − (row + 1) / rows … 1 − row / rows). **Pieces past the sheet** (as in
  a few cells: index 54 of an 8-piece sheet in AirStrike 3D, 20 of 8 in AirStrike 3D II) give coordinates outside 0 … 1
  and show whatever the texture's wrapping gives.
- **AirStrike 3D II** insets the coordinates by half a texel on each side. **AirStrike 3D** meant to inset by a texel,
  but computes it with integer division (2 / width = 0): no inset.
- Corners (x, y), (x + 1, y), (x + 1, y + 1), (x, y + 1) get (left, bottom), (right, bottom), (right, top),
  (left, top); rotation 3 gives (left, top), (left, bottom), (right, bottom), (right, top); 6 and 9 turn on by a further
  quarter each. Any other value (49, 1, 150 occur) is no turn.
- A sheet narrower or lower than 64 pixels would divide by zero in the original; none exists.
- Per 8-row block the game sorts its tiles by texture (a stable bubble sort) to batch them; each cell has at most one
  tile, so the order doesn't show.

## Water (the sequels)

When the level has `water` (0x41ba70, 0x41bb60): the water texture and the shine texture are registered; a second grid
of vertices at the water height; per vertex an alpha of (water height − terrain z) / 16, capped at 1, 0 above the water.
Only the vertex rows covered by 8-row blocks get one (rows 0 … 8 × ⌊length / 8⌋ − 1): the last row keeps −1. Water
strips are built where any corner of a cell is at or below the water height. AirStrike 3D registers its one water texture
(read straight through its TGA reader); how it draws water is not read yet.

## How the game draws it (for the renderer; not in the code)

- 8-row blocks (32 for a 256-row map), each using generated texture block / 4; a triangle strip per row, two vertices
  per column. The sequels leave out flat stretches below the water (a vertex whose six neighbours have its height, at
  or below the water height).
- A binary tree over the length (0x41af00 / 0x416ba0), split until 8 rows, for culling.
- AirStrike 3D draws the terrain from vertex arrays (positions, colours, two texture coordinate sets; multitexture
  when available: the generated texture and the detail texture).
