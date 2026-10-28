# Maps (Pizza Panic)

`Maps/<name>`, no extension: every level (`Level01`-`Level47` without 38-40), every race (`Race51`-`Race69`), the
world map (`Map`) and the menus (`Title`, `Shop`, `Options`, `Profiles`, `Help`, `Loading`, `End`, `Trial`): a map
change is the game's state change (re: `Map_ApplyPending`). Reader: `modules/pizzapanic/formats/MapFile.h`; tool:
`hanatoka-pizzapanic maps <game folder>` (every map, checked against its tile sets) and `map <game folder> <name>`
(one with every object).

Evidence: `Map_Load`, `Map_ReadLayer`, `Map_ReadObjects` (0x421260, 0x420890, 0x420fa0;
[../re/pizza-panic.md](../re/pizza-panic.md)). Checked on the 72 maps of 1.02 (2026-10-28): all read to their last
byte, every tile number inside its tile set's frames.

## Layout

Little-endian dwords, floats and zero-terminated strings, no alignment.

| Field | Content |
|---|---|
| Magic | The dwords `MRDT` `LEVL` (`TDRMLVEL` on disk); anything else: the map stays empty |
| Version | 1 (the menus) or 2 (levels, races, the world map) |
| Header value | Version > 0: a dword, kept (0x93fadc): 0 (Title, Map, …), 3 … 6 (the levels, races), −1 (Help, Loading, Profiles, Shop, Trial); the music's tune? (P4) |
| Layers | A count, then per layer: its name (the layer's entry, `List_Add`), and the layer (below) |
| Objects | Below |
| Start | Two dwords: an object index (≥ 0: made current, one past the end: the first) and a point index (≥ 0: its current point); −1 −1 in all but four maps |
| Picture | Version > 1: an image name, loaded with the map (empty in every file) |

**A layer** (0x6b0 bytes in memory): a dword (skipped), two dwords (−1 and 0 in every layer), the tile set's path
(`TileSets/Tiles.gfx`, loaded with `Img_Load`), the width and height in tiles, four floats, two dwords (wrap x, wrap y:
0 or −1, 0),
then width × height 16-bit tile numbers, row by row (frames of the tile set, [gfx.md](gfx.md); 0 is the empty tile).
The four floats are the layer's scroll when saved (x, y) and its scroll factors (x, y): each layer's saved scroll is
`Main`'s times its factors (`BG1` 29, 48, 1, 0.25; `BG2` 7.25, 192, 0.25, 1; `Main` 29, 192, 1, 1), parallax
backgrounds behind the `Back` / `Main` / `Front` layers.

**Drawn** (`Game_ViewDraw`, `Camera_Set`, `Layer_SetScroll`, `Layer_Draw`): the camera stays so the 640 × 480 view is
inside the `Main` layer (no `Main`: the last layer), not along a side that wraps, and not below 0. Each layer's scroll
is the camera's integer part times its factors, kept inside that layer the same way; a wrapping side repeats the
layer's tiles. Each tile is drawn by its frame's flags (the CTBL's ninth dword, [gfx.md](gfx.md)): 2 opaque, 1 keyed
(magenta transparent), 0 not at all. The layers are drawn first to last, the objects after the last one.
Tiles are 32 × 32; Level01's `Main` is 150 × 21 tiles. The menus have one layer `Untitled` 20 × 15 without a tile set
(the full-screen picture is drawn by the menu's code).

**The objects**: a version dword (1 or 2) and a count, then per object (0x6c bytes in memory):

| Field | Content |
|---|---|
| x, y | Floats: the position (pixels in the map) |
| A dword | Non-zero: drawn mirrored (−1 on the skater, else 0) |
| x2, y2, a dword | Object version > 1: two floats and a dword (all 0 but one object's 0, 1, 0); the made object keeps them (+0x88, +0x8c, +0xc: the rotated draw's values? to read) |
| Type | A name looked up in the registered types (`Game_RegisterTypes`; an unknown one gets the list's first); its `.gfx` loaded |
| Points | A count, then x, y floats each: a path (lifts, fire posts, the exit) |
| Three dwords | One (+0x30): how the path runs, 0 there and back (`Map_BuildPath`: the points, then back), −1 (99 objects) round a loop (the objects move on it as a Catmull-Rom spline through their place and the points, `Obj_MoveAlongPath`); then two (+0x40, +0x44, −1 when unused): the world map's `Level` objects chain through the first (0, 1, 2, …); an object whose second is ≥ 0 isn't made when the map begins |
| Optional | Object version > 0: a flags dword; bits 0-3 each add a dword (+0x48 …), bits 4-7 each add a float (+0x58 …), in that order. Drop-off points carry `7` (three dwords: 0 or 1, …), fire posts `16` (a float 0.7), the world map's levels `15` (a number first: 2, 3, 4, …) |

After reading an object, its type's function is called with the message 3 (set up). 143 types appear in the data
(Cone 214, Cat 210, Bird 102, …, the `Decor0`-`Decor49` decors, the world map's `MapObject*`), each registered with
its update function and `.gfx` (re: `Obj_RegisterType`; every name in the data is registered).

**The map's start** (`Map_Begin`): a level first makes `_DrawDecors`, then each object (second link −1) is made
(`Obj_Create`) from its type: the type's sheet, first frame, origin and draw order, the map object's position and mirror
flag; the decors (`Decor0`-`Decor49`, kind 2) aren't objects but go into screen-sized cells over `Main`
(`Decor_AddToCell`, in the map's order; outside the cells: dropped). The objects' list is kept by draw order, lowest
first, a new object before those of its order (so the last made of an order is drawn first); `_DrawDecors` (order 50)
draws the decors of the camera's cell and the eight round it, column by column. A frame is drawn with its full box's
origin (fractions of the box, rounded) at the object's position: the trimmed rectangle at its offset; mirrored, from the
sheet's mirrored copy, the box flipped round the origin (`Obj_DrawFrame`).
