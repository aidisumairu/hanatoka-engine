# `HMAP` level maps (AirStrike engine)

The levels' maps (`maps\*.hsc`, named by `map` in the level list): the terrain and every object placed in the level.
One format, version 2, in both engine branches. Reader: `modules/airstrike/formats/LevelMap.h`; tool:
`hanatoka-airstrike maps <game folder>`.

Evidence: AirStrike 3D II's `G_LoadMap` (0x4113c0) ([../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)); checked on
every map of every install (2026-10-19): each reads to its last byte (24 maps in AirStrike 3D, 20 in AirStrike 3D II,
26 in Gulf Thunder, the second installs the same).

## Layout

All values little-endian.

**Header**, 28 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `HMAP` (else "File header corrupted.") |
| 4 | 4 | version: 2 (else "Illegal file version.") |
| 8 | 4 | width in cells (32 in the data) |
| 12 | 4 | length in cells (256, or 128 for two maps) |
| 16 | 4 | object count (at most 16,384: "Too many map objects.") |
| 20 | 4 | object type count |
| 24 | 4 | item count |

**Object types**, then **items**: one name each, a length byte (counting the terminating zero) and the name. Each is
resolved to an object number by name (`G_FindObjectType`: an unknown name logs "ERROR: Unknown object '%s'." and gives
0). The item named `item_star` is remembered. The game's tables hold 1,024 types and 256 items (it doesn't check).

**Terrain**: width × length cells, row by row, 4 bytes each: a height byte, then the cell's **tile**: the tile set
(0 = no tile; `tiles\tiles<set>.tga`), the piece in that sheet, and a rotation (3, 6, 9 = quarter turns). These three
bytes were first taken for a colour; the terrain build shows what they are ([terrain.md](terrain.md)).

**Objects**, each:

| Size | Field |
|---|---|
| 2 | type: index into the type table |
| 2 | x: the cell across the level |
| 2 | y: the cell along the level |
| 1 | a byte from 0 to 15 in the data (likely the facing in 16 steps; to confirm) |
| 1 | item it leaves: 1-based index into the item table, 0 for none |
| 2 | path point count |
| 1 + n | script: a length byte and the name of a compiled script (the length counts the zero); 0 for none |
| 2 | a flag: kept (as non-zero) only with a path; without one it's often junk in the files (e.g. 9318) |
| 32 × points | the path |

**Path point**, 32 bytes: x and y (int32, cells), a kind (int32: 0, 1 or 2 in the data), four floats, a last float
(e.g. 100 or 50). On load, x, y and the four floats become world units: × 40, then + 20 (the centre of a 40-unit
cell); the kind and the last float stay.

## On load

- Each object keeps: object number (its low 16 bits), x, y, the byte, the item's object number, the script (loaded
  then: `SL_Load`), the path.
- The number of objects leaving `item_star` is counted (the level's stars).
- Then the objects are **bubble-sorted by y**, equal ones keeping their file order: the order the level unrolls in.
- Then the terrain is built from the heights and tiles (`R_BuildTerrain` 0x41bd90, [terrain.md](terrain.md)).
- The loading bar advances by 3 % after the tables, 2 % after the terrain, 10 % spread over the objects and 15 % after
  the terrain is built.
- Missing file ("Map file '%s' not found.") and the header errors stop the game; a truncated file isn't checked after
  the header (the reader reports it).

## What the data shows

- Every map is 32 cells wide; five objects in four maps sit at y = length (the far edge), kept as they are.
- Four maps name object types no object file defines (AirStrike 3D II `level8.hsc`: `cutter_small_dead`; Gulf Thunder
  `level02.hsc`: `stone1_gray`, `tank_medium2_dead`; `level08.hsc`: `plane_fighter_green`): the game logs them and uses
  object 0, and so does the reader.
