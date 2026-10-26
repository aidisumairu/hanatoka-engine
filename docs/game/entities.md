# Entities (AirStrike engine)

Every thing in a level (the players' helicopters, enemies, buildings, effects, items, projectiles, attached parts) is
an **entity**: a 500-byte (0x1f4) record built from an object definition ([../formats/text-definitions.md](../formats/text-definitions.md)),
optionally driven by a compiled script ([../formats/rcsl.md](../formats/rcsl.md)). This page is AirStrike 3D II's
(v2.51); AirStrike 3D's differences are at the end.

Evidence: AirStrike 3D II's `G_InitObject` (0x411e90), `G_SpawnEntity` (0x4124c0), `G_StartLevel` (0x40e1e0),
`G_SpawnMapObjects` (0x40e7e0), `G_RunEntities` (0x40cdc0), `G_RunEntity` (0x40cb30), `G_TouchEntities` (0x40c120),
`G_Damage` (0x40b9e0) and the entity built-ins ([../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)); the script
field survey over all 631 scripts (which fields scripts read and write); AirStrike 3D's January build
(`G_InitObject` 0x409ba0, `G_RunEntity` 0x405a60) for the comparison. Fields marked "?" are guesses or unknown.

## The pool

`G_StartLevel` clears a static pool of **1,024 entities** (0x4c2278) and chains them into a free list (0x4c2078,
linked through +0x04). Live entities sit in a doubly linked list with a sentinel (0x4c2080: +0x00 previous, +0x04
next); `G_AllocEntity` (0x40b4b0) takes the first free record, zeroes it and puts it **at the front** of the list
(so the list runs newest first); the count is at 0x221913c. An empty pool gives null (the spawn fails silently).
Attached parts made by `attach` in a definition are not in the pool: they are `malloc`ed and live only in their
parent's child array.

## The record

Script fields: a script sees an entity as the address of +0x84 (its **script block**; the cell there points back to
the entity), and `index(e, n)` reaches cell n = +0x84 + 4n. Field numbers are those cells.

| Offset | n | Field | Set from / meaning |
|---|---|---|---|
| +0x00, +0x04 | | previous, next | the live list (free list: next only) |
| +0x08 | | parent | the entity this one is attached to (attach, `AttachEntity`) |
| +0x0c | | tag | name of the parent model's tag it sits at (a string) |
| +0x10 | | byte: relative | attached with orientation relative to the tag (`attach abs`, `AttachEntity`'s 4th argument) |
| +0x11 | | byte: counted | attached by `AttachEntity`: counted in the root's +0x14 |
| +0x14 | | attached count | entities `AttachEntity` attached below this root; a removed entity is freed only at 0 |
| +0x18 | | name | the definition's name (the record starts with it); for `attach` parts the `id` |
| +0x1c | | state | 0 active, 1 waiting to enter the activation zone (no main script), 2 leaving (removed once out of view); see Life |
| +0x20 | | flags | 0x1 removed, 0x2 thought this frame, 0x4 active (main runs), 0x8 in view this frame (may touch), 0x10 invulnerable (`FreezeHealth`), 0x20 attached but clipped on its own (`AttachEntity`), 0x100 locked on by `LockTarget` (not read back by the engine as far as found) |
| +0x24 | | item | object number dropped on death (the map object's item) |
| +0x28 … +0x48 | | light | from `light` / `light_dir`: number, 3 values, directional byte (+0x38), direction, last value |
| +0x4c | | shadow mode | definition `shadow` |
| +0x50 | | path | the map object's path record (see Paths; shared with the map object, not copied) |
| +0x54 | | path distance | world units along the path |
| +0x58 | | waypoint | the path point last reached |
| +0x5c | | thread | the script thread (`SL_CreateThread`), null without a script |
| +0x60 | | touch | definition `touch` bits |
| +0x64 … +0x6c | | bbox scale | definition `bbox_scale` |
| +0x70 | | max health | definition `health` × `g_health_factor` |
| +0x74 | | since hit | seconds since spawn handler / last damage (2 on activation, 0 on damage); the enemy health bar shows while < 1 |
| +0x78 | | effect timer | counts up to 5 seconds; `Lightning` spawns its hit effect when it passes a limit (0x48f4c0) and resets it. Not in AirStrike 3D |
| +0x80 | | player | index of the player this entity belongs to / targets (copied to children and created entities) |
| +0x84 | 0 | self | points to the entity |
| +0x88 | 1 | age | seconds since spawn (not while paused) |
| +0x8c | 2 | side | definition side as a float: 1 player, 2 enemy, 3 item, 5 civilian |
| +0x90 | 3 | flags | definition `flag` bits as a float (FL_*) |
| +0x94 | 4 | dead | 0 alive, 1 killed (`G_Damage`) |
| +0x98 | 5 | position | world x, y, z (`move`, `movex` … add to it) |
| +0xa4 | 8 | offset | for attached entities: the offset from the tag |
| +0xb0 | 11 | old position | the position at the end of the last think |
| +0xbc | 14 | angles | x, y, z (z = yaw; `rotate`, `rotatez` … add to them); map objects: direction byte × 30 |
| +0xc8 | 17 | velocity | scripts' (the engine only uses it for players) |
| +0xd4 | 20 | angular velocity? | scripts' |
| +0xe0 | 23 | speed | definition `speed` |
| +0xe4 | 24 | turn speed | degrees per second for `RotateToNextWP` |
| +0xe8 | 25 | bank | `MoveToNextWP` sets angle y = the path's turn × bank / 4.8 when non-zero |
| +0xf4 | 28 | colour | r, g, b, a (1 each at spawn), clamped to 0…1 into +0x170 each frame |
| +0x104 | 32 | scale | copied to +0x158 each frame (0 unless a script sets it; meaning for the draw code) |
| +0x108 | 33 | frame | copied (truncated) to +0x1b0 each frame |
| +0x10c | 34 | health | definition `health` × `g_health_factor`; `G_Damage` subtracts |
| +0x110 | 35 | damage | definition `damage` |
| +0x114 | 36 | score | map objects: definition `score` × `g_score_factor` / 10, truncated, × 10 |
| +0x118 | 37 | waypoint delay | the last float of the path point just reached (0 between points); scripts wait on it |
| +0x11c | 38 | type | definition `type` (0 model, 1 sprite, 2 mark, 3 hsprite, 4 vsprite) |
| +0x120 | 39 | render flags | definition `rflag` |
| +0x124 | 40 | sort | definition `sort` |
| +0x128 | 41 | world position | after attachment |
| +0x134 | 44 | axes | 3 × 3, identity at spawn; from the angles, the terrain or water normal, or the parent's tag |
| +0x158 | | scale | definition `scale`, then +0x104 each frame |
| +0x15c | | model | the registered model (a mark record for TYPE_MARK) |
| +0x160 | | skin | the registered skin texture (`setskin` replaces it) |
| +0x164 | | blend | definition `blend` |
| +0x168 | | environment map | registered `envmap` |
| +0x16c | | env mode | definition `envmode` |
| +0x170 | | render colour | clamped +0xf4 |
| +0x180 … +0x190 | | min | definition `min` as stored: x, y, 0 (not parsed), u, v (a sprite's rectangle and texture corner; x, y, 0 the box minimum) |
| +0x194 … +0x1ac | | max, frames | definition `max` (as `min`), `frames` (columns, rows) |
| +0x1b0, +0x1b4 | | frame, sprite angle | +0x108 truncated; +0xc4 (the third angle) for sprite types 1 / 3 / 4, each frame |
| +0x1b8, +0x1bc | | shadow | the shadow record (`R_RegisterShadow`: the player's helicopter, `create`, map objects at their direction); a projected shadow's mark (map objects and `create`, built where they are; docs/game/rendering.md, Shadows) |
| +0x1c0 | | yaw | copy of +0xc4 |
| +0x1c4 | | particle system | an emitter, for `attach`ed particle systems |
| +0x1c8 | | radius | the model's radius (models), else from the min / max box |
| +0x1cc … +0x1e0 | | screen bounds | minimum, maximum of the entity **projected to the window** (x, y in pixels, z depth) this frame; points: this frame's and last frame's screen point (see Collision) |
| +0x1e4, +0x1e8 | | skid marks | count, array (from `skid_mark`) |
| +0x1ec, +0x1f0 | | children | count, array (from `attach`) |

## Creation

`G_InitObject(type, tag, position, withShadow)` (0x411e90): a pool entity (tag null) or a `malloc`ed one (an attached
part), flag active, the definition's values into the fields above, the definition's script as a new thread, model,
skin and environment map registered, the shadow when asked; then the definition's `attach` list: an `attach` naming a
particle system makes an emitter holder, any other an attached entity (with the definition `night` only on night
levels: level +0x1c8, or always when not `night`); an unknown name logs "ERROR: G_InitObject(%s): Unknown attach
'%s'.". `G_SpawnEntity` (0x4124c0) wraps it: FL_ONGROUND puts z on the terrain, FL_ONWATER on the level's water
height, a TYPE_MARK gets its mark record from its box.

The `create(name, position)` built-in: the definition (from the script's CASH handle when precached, else by name),
`G_SpawnEntity` with a shadow, angles and player from the creating entity, the spawn handler (`G_ActivateEntity`),
enemies (not FL_NONTARGET) counted in the level's enemy count (0x5432c0), one think straight away; returns the new
entity's block (0 if none).

## Level start and map objects

`G_StartLevel(level)` (0x40e1e0): intermission levels (level +0x1e4: the menu backgrounds) spawn every map object at
once and no players. It loads the particle systems and the map (`G_LoadMap`), sets the fog, and per map object
precaches the type's script, registers its model and skin and makes its shadow; clears the particle (256 × 0x60),
entity and skid-mark (64 × 0x64c) pools; resets the camera; spawns the players (`G_SpawnPlayer` 0x413b20: player 2
first in multiplayer, ±x offset); sets `l_night`, `l_water`, `l_waterlevel`; then runs one `G_SpawnMapObjects` and
one `G_RunEntities`, and starts the music.

**Map objects** at run time (0x5432c8, 0x20 bytes each, sorted by y): +0x00 object number, +0x02 x, +0x04 y (cells),
+0x06 direction byte, +0x08 item object number, +0x0c script handle (−1 none), +0x10 path record, +0x14 model,
+0x18 skin, +0x1c shadow. Path record: see Paths.

`G_SpawnMapObjects` (0x40e7e0), every frame: from the next unspawned object, while its row is within the view's far
edge (y ≤ viewFar / 40): objects whose row is already behind the near edge (y < viewNear / 40) are skipped, the
others spawned at **(x × 40 + 20, y × 40 − 20, 0)**. The view edges come from the camera: viewNear = `g_map_pos` −
64, viewFar = `g_map_pos` + 1,000 (800 in the other camera set-up, 0x4152db). Per spawn: the map object's script
replaces the definition's; in multiplayer the entity is given to a random player still in the game (both alive:
`rand()`); the shadow; yaw = direction × 30°; with a path: the path, the yaw from its first sample, +0x118 from the
first point; the spawn handler; the item; state 1 unless FL_TEMPORARY (state 0); health × `g_health_factor`; score
rounded as above; enemies not FL_NONTARGET counted (0x5432c0); the level's total score (0x5432c4) += score.

## Life (per frame)

`G_Frame` runs, in order: 0x430e50, the camera (`G_UpdateCamera` 0x414e90), `G_SpawnMapObjects`, 0x413c50 (the
players, likely), `G_RunEntities`, the skid marks (0x414850, below), the particle systems ([particles.md](particles.md)), …

`G_RunEntities` (0x40cdc0):

1. Every entity: clear "thought"; a removed one with no `AttachEntity` children left is freed (`G_FreeEntity`
   0x40b300: thread, skid marks, path, emitter, shadow, mark, children) and returned to the free list.
2. Every entity, by state: **0** (active), not FL_TEMPORARY: once out of the activation zone → state 2. **1**
   (waiting): once in the activation zone → state 0. **2** (leaving): removed once its sphere is out of view or it
   leaves the rendered bounds (0x40c090). The state is set on the whole child tree (0x40cd70). Then, if not yet
   thought: its parent's think first, then its own.
3. Then `G_TouchAll` (0x40c560): `G_TouchEntities` for every unattached entity; in multiplayer, two living players
   whose boxes overlap are pushed apart (velocity ± 2,000 × frame time along their x / y difference).

**Activation zone** (0x40c000): x − r ≤ 1,280 and x + r ≥ 0 (the 32-cell map), viewNear + 80 ≤ y − r ≤ viewFar −
200, z + r > the level's hmin (r = +0x1c8).

**Think** (`G_RunEntity(e, run)` 0x40cb30): skipped when removed. Sets "thought"; unless paused: age, +0x74, +0x78 go
up by the frame time, and if active, `run` and state ≠ 1, the script's **main** (`SL_RunEntity` event 0). Then (if not
removed): attached entities take the parent's "in view" flag and their place from the parent's tag (0x40b730);
`G_EntityPhysics` (0x40c750): unattached ones follow FL_ONGROUND (z = terrain height), FL_ONWATER (z = water: the
level's height when FL_ONWATER_FLAT (bit 0x200), else the waves: `G_WaterHeight` 0x41d530, bilinear on the wave grid as
`G_TerrainHeight` on the terrain's, the terrain's height without water), axes from the terrain normal (bit 0x2,
FL_ONGROUND_NORMAL: `G_TerrainAxes` 0x41a360), the water normal (else bit 0x8, FL_ONWATER_NORMAL: `G_WaterAxes`
0x41d6d0, the same on the waves) or the angles (`AnglesToAxis`); world and old position. **The surface axes** (both,
the position and the yaw +0xc4): the heights h1 at (x − 10, y + 15), h2 at (x + 10, y + 15), h0 at (x, y − 25); with
a = −10, b = 10, d = 40, up = ((h1 − h0) d − d (h2 − h0), a (h2 − h0) − b (h1 − h0), b d − a d) normalised (axes row 2);
f = (cos(yaw + 90°), sin(yaw + 90°), 0), forward = f − (f · up) up normalised (row 1); side = forward × up normalised
(row 0). Flat ground gives `AnglesToAxis` of the yaw alone. Hanatoka (2026-10-26, the sequels): `waterSurfaceHeight`,
`surfaceAxes` in `World::physics` (the waves computed at the clock where the original reads the grid as the last draw
of that leaf left it; AirStrike 3D's `G_EntityPhysics` 0x4057c0, October build, 2026-10-26: FL_ONWATER always the level's water height (no waves), FL_ONGROUND_NORMAL the same surface axes on the terrain (0x4165f0), no FL_ONWATER_NORMAL branch: the angles); for all: colour, scale, frame copied. Unattached
ones (and `AttachEntity` ones) are clipped (`G_ClipEntity` 0x40ca00: "in view" flag; side 0 without touch is always
in view). Emitter holders place their emitter and stop there; others not FL_NODRAW are added to the scene with their
light; enemies hit less than a second ago with max health > 150 get a health bar (0x40bd70). Then the children
(`run` passed on unless this one is waiting).

## Skid marks

`G_InitObject` takes a record (0x64c bytes) per `skid_mark` (across x, along y, width w, texture) from a pool of 63
(0x20c5da8 …, rebuilt at each level start; none left: none), newest first on 0x20c5da0, with the entity at +0x08;
freeing the entity clears it. Each frame after `G_RunEntities` (0x414850), per record: one whose entity is gone and
with no points left goes back to the pool; else its timer and every point's age go up by the frame time, the points 10
seconds old or more drop off the front (the rest shift down; the slots after them keep what they held), the record is
copied to the draw list (64 at most: drawn as it is now, [rendering.md](rendering.md), Skid marks), and with its
entity:

- the entity's x and y axes flattened (their x, y only) and normalised (when not zero);
- every 1 / 2.4 seconds (the timer reaching 0.41666666, minus that) a new point: the next slot (its age as the slot
  left it), or with 23 points all shift down and a 24th slot, its age 0, takes it (drawn after the next shift);
  between steps the last point (the first one: slot 0) follows the entity;
- the point: the entity's x, y; the record's length += the 3D distance from its last place (the origin at first) to
  the entity's world position, which becomes the last place; the point's length that; its edges at the y axis × y +
  the point + the x axis × (x ∓ w / 2), z the terrain's height there + 2.

## Events

- **spawn**: `G_ActivateEntity` (0x40bee0): +0x74 = 2, the spawn handler, then the same for every child (the
  player index copied down).
- **touch**: `G_TouchEntities` (0x40c120), for an entity with touch bits that is in view, on the screen bounds (see
  Collision): TOUCH_PLAYER: the first living player whose rectangle it overlaps (models: rectangle overlap; others:
  its screen point inside the player's rectangle): `other` = that player, +0x80 = its index, the touch handler, and
  nothing more this frame. Other bits: every other entity of the touched sides (TOUCH_ENEMIES side 2, TOUCH_CIVILIAN
  side 5), alive, in view, not removed or invulnerable: both models → rectangle overlap; this one a model, the other
  a point → touches without a test (a quirk: every in-view point entity of those sides); this one a point, the other
  a model → its screen segment against the rectangle (0x417650); both points → never. Each hit runs the touch
  handler; stops when the handler removed it.
- **damage**: `G_Damage(amount, player)` (0x40b9e0, entity in EBX): not when dead or invulnerable, nor for a player
  entity whose player record +0xb8 is set (or 0x221913a); +0x74 = 0, health −= amount, the damage handler; at 0
  health or less: an enemy (not FL_NONTARGET) counts towards the player's kills (player record +0x148, capped at the
  level's enemy count), dead = 1, the item is spawned, and for a player's hit the score popup (`G_ScorePopup`
  0x414350, with the entity's score truncated): nothing for 0; else the player's `p_scores` += score (at most 10⁹),
  and per digit of the score (`%i`) a `score_num` entity (the type G_Init looks up), spawned without activation (as
  the death item) at x − (digits × 12 × 0.5 − 6) + 12 per digit, the same y, z + 8; its spawn handler run on its own,
  then its `frame` (+0x108) = the digit (the character − '0').
- **callback**: the `callback` built-in.

## Attachments

`AttachEntity(child, parent, tag, relative)`: parent, tag, flags active + 0x20, the root's count + 1.
`DetachEntity(e)`: takes the parent's angles, the count − 1, parent and tag cleared. `remove(e)` (`G_RemoveEntity`
0x40b280): flags removed, the emitter stopped, recursively for children, the count released; the entity is freed in
the next `G_RunEntities`. `activate` / `deactivate` set / clear the active flag (and the emitter) down the tree.
`getentity(p)` = p + 0x84; `setskin(e, name)` registers a texture into +0x160. `SetFlag(a, b)` / `ClearFlag(a, b)`
are pure: they return a | b, a & ~b.

## Collision (screen space)

**All touching is decided on the screen**, not in the world. `G_ClipEntity` (0x40ca00) projects each entity through
the current view and projection matrices (0x2106278 …) and the Direct3D viewport (0x21062f8: x, y, width, height) to
window pixels (0x41cee0):

- a model without FL_POINT_COLLISION: the 8 corners of its model's box × `bbox_scale`, through its axes and
  position (0x41cfd0), give the screen rectangle +0x1cc … +0x1e0; "in view" when it meets the screen (0x41d2c0);
- anything else is a point: the old screen point moves to +0x1d8 (the first frame: the new one), the position's
  projection goes to +0x1cc; "in view" when on the screen (0x41d270).

**The view** (2026-10-19). `G_UpdateCamera` ends by filling the camera's view record (camera + 0x28): the viewport
(cells 10–13, ints: 0, 0, the window's client width and height, 0x49f878 / 0x49f87c, which come from the display mode
the player chose), the field of view (cell 14, the camera mode's), the view position (cells 15–17 = the camera's
position) and angles (cells 18–20 = cells 3–5: the mode's pitch, 0, 0, shaken by `CameraQuake`). `R_SetupScene`
(0x430a20, with that record) sets the viewport, the projection **D3DXMatrixPerspectiveFovRH** (0x44d258; the field of
view vertical, aspect width / height, near 4, far 2,000, or with fog its far distance but at least 1,000) and the view
= translation(−position) × rotation (0x44d134 through D3DX's processor dispatch: by its arguments
RotationYawPitchRoll(yaw = cell 19, pitch = cell 18, roll = cell 20)); camera mode 1's −45° pitch looks ahead (+y) and
down, x to the right. Then `R_SetupFrustum` (0x41ca10) reads the matrices back (GetTransform view 0x21062b8, projection
0x2106238, the viewport 0x21062f8), multiplies view × projection (0x2106278, 0x41c800) and takes six planes, each
normalised by its x / y / z length (0x21061d8): column 3 − column 0, 3 + 0, 3 + 1, 3 − 1, 3 − 2 and 3 + 2 (OpenGL's
near plane formula, behind Direct3D's real one). **`R_SetupScene` runs after `G_RunEntities`** (in `G_Frame`'s draw
part), so every in-view test and touch of a frame uses the matrices the frame before left.

- `R_ProjectPoint` (0x41cee0): x = (viewport width × x′ / w + window width) × 0.5 + viewport x, y = (viewport height ×
  y′ / w + window height) × 0.5 + viewport y, **without a flip: y counts up from the window's bottom**; z = the view
  space z (negative in front). `R_PointOnScreen`: 0 ≤ x < width and 0 ≤ y < height (no depth test).
- `R_ProjectBox` (0x41cfd0; the render part of the entity from +0x11c: world position +0x128, axes +0x134, model
  +0x15c): the model's box (`R_ModelBounds` 0x4189e0) × `bbox_scale`, its 8 corners through world × view-projection; the
  rectangle starts at ±9,999 and each corner lowers the minimum **or else** raises the maximum (one or the other per
  axis, so a corner that lowers the minimum never raises the maximum); z of both is the position's view-space z. No
  model: the position as a point, minimum and maximum alike. `R_RectOnScreen`: max ≥ 0 and min < the window's size.
- The sphere test (0x41d310): inside each plane by more than −radius. The box test (0x41d360): some corner on the
  inside (distance ≥ 0) of every plane.
- `G_ClipEntity` (0x40ca00): side 0 without touch bits is always in view; else the flag is cleared, the sphere
  (position +0x98, radius) tested; a model (type 0) without FL_POINT_COLLISION projects its box and is in view when the
  rectangle meets the window; anything else moves +0x1cc to +0x1d8 (last frame's point), projects its position into
  +0x1cc and is in view when on the window; a last point of (0, 0) becomes this one (the first frame).
- `R_InViewBounds` (0x40c090), for leaving entities: the sphere against the box the terrain's drawing leaves (0x437c60,
  reset to ±99,999 each frame at 0x437f80): the terrain tree (0x41af00: from y 0 to the map's length × 40, halved while
  longer than 8 rows, 320 units) walked against the frustum by its leaves' boxes (x 0 … 1,280, z the level's hmin …
  hmax); the visible leaves give x 0 … 1,280, their y range, z hmin … hmax. Leaving entities are removed once their
  sphere is out of the frustum or out of that box (x, y, and above its z minimum).

So a helicopter flying high and a tank on the ground touch when their pictures overlap: the height between them only
matters through the perspective. A point (a bullet) against a model is a **segment test** from last frame's screen
point to this frame's (0x417650): longer than √0.5 pixel → clipped against the rectangle, else the midpoint tested;
fast bullets don't tunnel. The segment test clips: up to √0.5 pixels long, the midpoint
inside the rectangle (bounds included); else against the edges in turn, x min, x max, y min (both ends outside one:
no hit; ends on both sides: the outside end moves onto the edge, the other coordinate a − (a − b) × t with t the
distance ratio), then y max only rejects when both ends are above it.

For Hanatoka: the projection's x scale is h / aspect, so pixel offsets from the window's centre scale with the window's
height only; overlaps don't change with the resolution (except for that half-pixel threshold) and only the on-screen
tests depend on the aspect. The world projects to 640 × 480 (4:3) unless told otherwise (`World::setScreenSize`); the
widescreen enhancement keeps collisions as the original if the vertical field of view stays the original's.

**Touch in detail** (`G_TouchEntities`): an entity with touch bits, in view. TOUCH_PLAYER first: per player, a
helicopter with health > 0 (its in-view flag isn't read) is touched when the entity's maximum (a model, by type only:
+0x1d8 even when it collides as a point) or its point (any other type) is not below the helicopter's minimum and the
entity's minimum not above its maximum, both axes; +0x80 = that player, the touch handler with `other` = the helicopter
(`other` put back after), and nothing more this frame. Then (unless the bits are TOUCH_PLAYER alone) every other live
entity, newest first: TOUCH_ENEMIES side 2, TOUCH_CIVILIAN side 5, alive, in view, not removed or invulnerable; the pair
as above (box against box: the rectangles overlap, bounds included; box against point: touched; point against box: the
segment test; point against point: never). `G_TouchAll` (0x40c560): every entity without a parent; in multiplayer two
living helicopters whose rectangles overlap are pushed apart (velocity ± 2,000 × frame time along their x / y
difference, normalised).

**Area damage.** `RadialDamage(centre, radius, damage)` (0x4206b0): every live entity of side 2 or 5 with health > 0
whose position is within the radius (distance ≤ radius) takes frame time × damage × **distance / radius** × 
`g_damage_factor` (so more towards the edge: the division is the instruction's, `fdivp`), credited to player 2 in
multiplayer unless the caller's flags have 0x2000. `RadialDamagePlayer` (0x420840): the same for the players'
helicopters. `PushPlayer()` (0x4214a0): the caller's player's helicopter's velocity += the x / y direction from the
caller to it, normalised, × frame time × 4,000.

**Lightning.** `Lightning(radius)` (0x421310): from the caller's position, every entity on the live list (newest first)
not dead, in view, of side 2, within the radius **in x and y only** (√(dx² + dy²) ≤ radius): a draw record from the
caller's position to the entity's (a model record with render flag 0x1000 and sort 3, its two points in the record's
first two axis rows; drawn as a beam, [rendering.md](rendering.md), Models), damage = the caller's `damage` × frame
time × `g_damage_factor` with no player credited, and when the entity's effect timer (+0x78) is at least 0.2 s it
restarts at 0 and `wavegun_hit` (the type G_Init looks up beside `score_num`, 0x2106334) spawns at the entity's
position. The original leaves one x87 register on the FPU's stack per entity struck (a leak; not reproduced).

## Paths

A map object's path record (0x1c bytes, made by `G_LoadMap`, sampled by `G_InitPath` 0x40db10 at level start for
every map object): +0x00 loop byte (the HMAP flag ≠ 0), +0x01 finished byte, +0x04 point count, +0x08 the points
(32 bytes: int x, int y, kind, four floats, the delay; world units), +0x0c sample count, +0x10 / +0x14 / +0x18
per-sample arrays (`malloc`ed): the curve parameter, the yaw, the turn. One record per map object, shared by the
entity it spawns (the finished byte stays). Paths are 2D: z is the entity's own.

**Sampling** (`G_InitPath`; fewer than 2 points: nothing). Between consecutive points (the last back to the first
when looping: count segments, else count − 1) the path is a **cubic Bézier**: per coordinate
((p0·u³ + 3h0·u²t) + 3h1·ut²) + p3·t³ with u = 1 − t, the first point's floats 2 / 3 as its handle (x, y), the
second's 0 / 1. The parameter t steps by 0.001; after each step the length since the last sample grows by the
distance between the last two curve points, and once it reaches **8** it drops by 8 and a sample is taken: its
parameter is segment + t (t already stepped past the point just reached), and the previous sample's yaw is set
towards the curve point just reached. At t ≥ 1 the segment ends (t − 1 carries over into the next segment, whose start
isn't sampled again). The first sample is the first point (parameter 0). Yaws (0x40da80): the direction normalised,
acos of its x in degrees, 360 minus it when y < 0, then − 90 and into **0 … 360** by whole turns (0x416e40): +y
(ahead) is 0, +x 270, −x 90, −y 180. The last sample's yaw: a loop's first, else the one before. Turns: the next
sample's yaw minus this one's, into ±180; the last sample's "turn" is what the buffer (the parameters' work array,
reused) still holds there: its parameter. At most 4,096 samples (stack buffers); the sequels compute it all at the
FPU's single precision (Direct3D 8's setting).

**Position at a distance** (`G_PathPosition` 0x40cf20): s = distance / 8, k = floor(s); the parameter, yaw and turn
interpolated between samples k and k + 1 (the yaw's difference into ±180 first; the turn is written only when that
difference isn't 0, else the caller's variable keeps what it held); the segment = floor(parameter); x and y from that
segment's Bézier (points segment mod count and the next) at the parameter's fraction. Returns the segment.

`MoveToNextWP(face)` (0x40d130, latent): no path → done. A finished path → the entity is **deactivated**, done. Else
the distance +0x54 += speed (+0xe0) × frame time; once distance / 8 is past the last sample: distance and waypoint 0,
and without loop the path is finished, +0x118 = the last point's delay, done (a loop goes on from 0). Then the
position from the curve; a segment other than the waypoint (+0x58, a float): +0x58 = it, +0x118 = that point's delay,
done; else +0x118 = 0, with `face` the yaw from the curve, with a bank (+0xe8 ≠ 0) angle y = turn × bank / 4.8; not
done (the `wait` repeats it next frame). The spawner gives a pathed object its path, the first sample's yaw and the
first point's delay.

`RotateToNextWP` (0x40d260, latent): no path → done. The segment at the current distance; the direction to the next
point (from the entity's x / y) through vectoangles (0x417010: yaw − 90); the difference to the yaw into 0 … 360,
then above 180 − 360; within 0.1° → the yaw is set to it, done. A step (+0xe4 × frame time) larger than the
difference sets the yaw to it too but is **not** done (done the next frame); else the yaw moves by the step towards
it. `GetWaypointDelay(i)`: point i mod the point count's delay (0 without a path; a negative i reads before the
points in the original).

## Turning towards an entity

`RotateTo(target, flags)` (0x4209b0, latent; also `lRotateTo`): not done and nothing moves when the target or the
caller is none. The direction to the target (its position minus the caller's) is taken into the caller's own axes
through the axes' inverse (0x417250: cofactors over the determinant, **with a slip in element 7: a6·a1 − a0·a8 where
the cofactor is a6·a1 − a0·a7**; a rotation's inverse is otherwise its transpose, so this only skews the local y by the
height difference), normalised, then vectoangles (0x417010). Flag 1 turns the yaw (angle z) by the local yaw, flag 2
the pitch (angle x) by the local −pitch, each difference first into ±180: within 0.1° the angle takes the whole
difference (that axis is done); a step (turn speed +0xe4 × frame time) larger than it also lands on it, but not done;
else the angle moves a step towards it. Done when the axes done equal `flags` (so other bits are never done).
`RotateToClamp(target, flags, max, min)` (0x420c20, also `lRotateToClamp`): `RotateTo`, then each turned angle clamped
to max, then to min (absolute angles).

## Shooting

`Shoot(weapon, tag, direction)` (0x420190): only for a caller in view (0x8), not leaving (state 2) and not dead. The
muzzle is the tag's world position (`G_TagPosition` 0x40b580: the world position plus the axes × the tag's origin, ×
the scale field (+0x104) when above 0.01; `R_ModelTag` 0x417ef0: "origin" is zero, a tag the model lacks is zero and
logged "Tag '%s' not found in model '%s'", no model writes nothing). The weapon by name (`G_FindWeapon` 0x415630: the
first with it, else "ERROR: Unknown weapon '%s'." and nothing). Then:

- the **missile** (weapon +0x24) by `G_InitObject` at the origin (no shadow): side 4, position and old position the
  muzzle, the velocity the direction normalised, the angles its vectoangles; a model (type 0) is pushed along it by its
  box's −min y (`R_ModelBounds` 0x4189e0; without a model the call writes nothing and the muzzle's y is used); the
  velocity × the weapon's speed (+0x28); its spawn handler and its `attach` parts' (one level; no `G_ActivateEntity`,
  so no +0x74 = 2 and no player copied), one think (`G_RunEntity(e, 1)`); its damage × `g_damage_factor` unless player
  1's helicopter (in multiplayer either player's) fired it; in multiplayer its player is the firing helicopter's (flag
  bits 0x2000 / 0x4000 for player 1 / 2) or the caller's (+0x80); in single player it stays 0;
- the **flash** (weapon +0x20) by `G_InitObject` (no shadow), attached to the caller at the tag: parent, tag, active,
  relative and counted (0x40b260: the root's attached count + 1; not 0x20, so it's clipped through its parent); its
  spawn handler.

Shoot sets no return value and isn't latent.

## Targets

`LockTarget` (0x414c50): over the live list (newest first), of the enemies not removed, side 2, not FL_NONTARGET, in
view, not dead and with health > 0, the nearest (starting from 9,999) to **its own player's** helicopter (the
candidate's +0x80, not the caller's) whose direction from the helicopter points ahead (normalised y ≥ 0.3: within
about 72° of the level's forward direction, +y); flags it 0x100 and returns its block (0 if none). `IsValidTarget(e)`:
1 when e is not dead and has health.

## Players

Player records at 0x20c5ad0 (0x164 bytes, 2; count at 0x49ded0):

| Offset | Field |
|---|---|
| +0x00 | the helicopter entity |
| +0x88 | helicopter choice (index into the name table 0x49ddf9, 33 bytes each) |
| +0x04 | 11 key bindings of 12 bytes: two key codes and the bit (set at 0x410bf0; binding 0 has none). The ten actions of the settings in their order: 0x1 primary attack, 0x400 switch weapon, 0x2 missile attack, 0x100 switch missiles, 0x4 use power-up, 0x200 switch power-up, 0x10 forward, 0x20 backward, 0x40 left, 0x80 right |
| +0x8c | `p_action`: the bits of the keys held (the key handler sets and clears them, not while actions are disabled). The scripts read the attacks (the player's script: `p_action & 1` fires) and the directions (0x80 x + 1, 0x40 x − 1, 0x10 y + 1 (ahead), 0x20 y − 1); 0x100 / 0x200 / 0x400 are one-shot requests (the switch keys, or scripts setting them), taken and cleared by `G_PlayerInput` |
| +0x90 … +0x94 | `p_maxHealth`, `p_scores` (0 at each level start) |
| +0x98 | the lives carried into the next level start (2 at a new game; `p_lives` = it at each level start) |
| +0x9c … +0xb4 | `p_lives` (< 0 = out of the game), `p_stars`, `p_counter1`, `p_counter2`, `p_counter3` (+0xac: 1 at each level start), `p_speedfactor` (+0xb0), `p_weapon` (+0xb4: the current upgrade's index, a float) |
| +0xb8 | health frozen: a count (`PlayerFreezeHealth`: + 1 for non-zero, − 1 for 0); no damage while ≠ 0 |
| +0xbc | byte: actions disabled (`PlayerDisableAction`; disabling clears `p_action`; no movement input while set) |
| +0xc0 | power-up counts, 16 (int); +0x100 the current kind (−1 none) |
| +0x104 | missile counts, 5 (int); +0x118 the current kind (−1 none) |
| +0x11c | the upgrades, 9 (int: each weapon's level; `G_GetUpgrade` / `G_SetUpgrade`) |
| +0x140, +0x144 | the score so far (int) and the rating so far (float), copied from +0x15c / +0x160 by `G_NewGame` |
| +0x148 | kills (enemies destroyed, capped at the level's count; 0 at each level start) |
| +0x14c | the movement input, x / y / z (`GetPlayerAccel`) |
| +0x158 … +0x160 | what `EndLevel` leaves for the next level: lives (int), score so far (int), rating so far (float); 2, 0, 0 at a new game |

**Items.** `G_AddPowerUp(kind, count)` / `G_AddMissiles` (0x421550 / 0x4216c0): kinds below 16 / 5; the count adds up
to at most 99 (an unsigned compare: a negative total gives 99 too); with no current kind it becomes the current one.
`G_SetPowerUpCount(kind, count)`: not below 0, the kind unchecked. `G_GetPowerUp` / `G_GetMissiles` return the
**current kind** (not a count). `G_UsePowerUp` / `G_UseMissile` (0x413710 / 0x413800): 0 without a current kind or
with none of it left; else one fewer, and at 0 on to the next kind; 1. The next kind (0x413680 / 0x413780): from the
current one (none: nothing), the first of the next 15 / 4 with a non-zero count, mod 16 / 5; **power-ups skip 6, 7
and 9, tested before the wrap** (so 8 + 14 = 22 → 6 is reached); still none left: −1. The next weapon (0x413870):
the first of the next 8 upgrades (mod 9, from `p_weapon` truncated) that is non-zero becomes `p_weapon`.

**Spawning** (`G_SpawnPlayer` 0x413b20, also `RespawnPlayer` for a helicopter calling it): the old helicopter removed;
**both** players' power-ups and missiles cleared (counts 0, current −1) whichever player it is; the helicopter from
the player's choice (+0x88 → the name table 0x49ddf9) by `G_InitObject` at the origin with a shadow; +0x80 = the
player, the `player1` / `player2` variable, freeze count and disabled byte 0; the spawn handler (which places it);
in multiplayer then x − 100 (player 1) or + 100 (player 2).

**New game and level start.** `G_NewGame` (0x410dc0): unless the start level is not 0 and is the one the last
`EndLevel` led to (0x49ddf4): both players' +0x158 = 2, +0x15c / +0x160 = 0 and 0x49ddf4 = −1; then +0x98 / +0x140 /
+0x144 from them (so the next level carries on); the starting upgrades (0x4138f0): the 9 values of
the row for the start level (0x2219140, clamped to 0 … 17) of a table at 0x48b3a8 (Gulf Thunder: 24 rows at 0x489bc0,
function 0x412320; AirStrike 3D has **no table**: its new game, 0x408b50, gives the first of its 20 weapon slots only;
each game repo passes its table as `AirStrikeTitle::mStartingUpgrades`), for both players, `p_weapon` = the last non-zero index (row 0 = the
first weapon at level 1). `G_RestartLevel` (0x410cd0, each level start): the difficulty (0x49ded4, default 2, only
clamped above at 4) picks four floats from the table at 0x49dee8 (**the same in the three games**):

| Difficulty | g_health_factor | g_damage_factor | g_score_factor | 0x49dee4 (use open) |
|---|---|---|---|---|
| 0 | 0.3 | 0.5 | 0.6 | 0.7 |
| 1 | 0.5 | 0.7 | 0.8 | 0.85 |
| 2 | 0.75 | 0.8 | 1.0 | 1.07 |
| 3 | 1.5 | 1.25 | 1.2 | 1.2 |
| 4 | 2.0 | 1.4 | 1.4 | 1.3 |

then the pause flags off, both `p_action` 0, per player `p_counter3` 1, kills 0, `p_lives` = +0x98, stars and
scores 0; `G_StartLevel`; then **the level's enemy count and total score are set to 0** (so the enemies of the first
spawn, the first view, never count towards the kills' cap).

`G_PlayerInput` (0x413c50, each frame): the scripts' one-shot requests per player, in this order: 0x200 → the next
power-up, 0x100 → the next missile, 0x400 → the next weapon, each bit cleared after; **game over** when player 1's
lives are below 0 (in multiplayer: both players'): pause, the game-over menu (0x2111ac0); unless paused, each
player's movement input from the direction bits (0x80 x + 1, 0x10 y + 1, 0x40 x − 1, 0x20 y − 1; none while actions
are disabled), a diagonal normalised to length 1 (0x416dc0); then, with the mouse enabled (0x49f908: `config.ini`'s
`[System] MouseControl`, default 1), player 1 not
disabled and no direction held, the cursor's offset from the window's centre (x right, y up) set to length 2 (0x416dc0
`VectorSetLength`: × length / its length, a zero offset left alone); the cursor is put back to the centre every frame
unless paused. Hanatoka: SDL's relative mouse mode, the motion since the last frame as the offset. The keys set and clear the direction bits in the record
(the key handler, 0x415f70 …: per player 11 bindings of two keys and their bits). The helicopter itself moves in its
script (through `GetPlayerAccel`, which fills the vector only for a player's helicopter).

Other player built-ins: `IsMultiplayer`, `IsPlayerInGame(p)` (the record's helicopter is set), `GetMapPosOfs` (the
camera mode's y offset), `GetPlayersDistance` (multiplayer with both players' lives ≥ 0: the caller's y minus the
other's, else −1), `FreezeHealth(e, on)` (the entity's invulnerable flag), `SetModel(name)` (the caller's model; the
radius stays), `ShowTutorialHint(text)` (0x42dd20: the "Tutorial Tip" dialog, menus.md; built 2026-10-26), `TerraMorph(position, map)` (the sequels, 0x421a90 / 0x41a670: an 8-bit `morphmaps\` TGA centred on the position's cell, each pixel's (value − 128) × (hmax − hmin) / 255 added to the terrain vertex under it, with water only to those not below it; the explosions' craters; built 2026-10-26), `PlaceLight(position, colour, radius)` (0x420db0: a point light this frame, as an entity's `light`), `debug` (empty in every build), `CameraQuake(x)` (0x420e20:
the amplitude, a 3-second timer, the shake's clock 0; the shake below).

**The level's end.** `EndLevel` (0x40e730): 0x49ddf4 = the start level (0x2219140) + 1; for both player records:
+0x158 = `p_lives` (truncated), +0x15c = +0x140 + `p_scores` (truncated), +0x160 = `p_scores` / the level's total
score × 0.5 + +0x144 + `p_stars` / the map's star count (0x543294; the divisions unguarded); then a flag (0x54329b),
the end-of-level screen (0x4234b0: the level's story page if any, else the stats) and the pause. AirStrike 3D's
(0x407570) has no record values: it marks levels open in its menus (0x4269b0; after the last one the end screen) and
pauses. `GameOver` (0x410e70, the sequels only): the game-over flag (0x543299), 0x54329b, the pause, the sound
stopped, the game-over menu (as `G_PlayerInput`'s game over).

## AirStrike 3D (January 2007 build)

The same entity code (`G_InitObject` 0x409ba0, `G_RunEntity` 0x405a60, `G_AllocEntity` 0x404530), with **packed
structures** (no alignment padding): the entity is 0x1e3 bytes, the object definition 0x32d9; fields after the bytes
at +0x10 / +0x11 and +0x38 sit 2, 5 and then 9 bytes lower (state +0x1a, flags +0x1e, thread +0x57, player +0x77,
script block +0x7b, side +0x83, position +0x8f, health +0x103, model +0x153). The script block keeps the same layout
relative to itself, so **script field numbers are the same in both branches**. Missing in AirStrike 3D: the effect
timer (+0x78).

## The camera and the scroll

`G_UpdateCamera` (0x414e90) and its reset (0x415290). The camera record (0x20df0a8, the `camera` variable holds its
address): +0x00 position, +0x0c pitch, +0x18 x speed, +0x1c scroll speed, +0x24 speed factor, +0x38 field of view,
+0x54 / +0x58 viewNear / viewFar. At the level start `g_map_pos` = 32 (or a checkpoint's row × 40), x = 640, the speed
factor 1. Each frame in play: scroll speed = factor × 42; `g_map_pos` += frame time × scroll speed; the camera's y =
`g_map_pos` + the mode's offset, its height and pitch from the camera mode (the table at 0x49db28: field of view, pitch,
height, y offset; mode 1 by default: 60°, −45°, 270, 0); x follows player 1's helicopter beyond ±48 units, then is
clamped to 578 … 702; viewNear = `g_map_pos` − 64, viewFar = `g_map_pos` + 1,000. **Scripts stop and start the scroll**
through the camera's speed factor (field 9 of `camera`): AirStrike 3D II's mission 1 stops at 9,081 before its end.
Intermission levels take the camera from the level record's six values (x, y, z, pitch, yaw, roll: +0x1e8 … +0x1fc)
with a slow sway from the clock `time` (0x49f924): pitch + sin(time × 0.5) × 0.5, roll + sin(time × 0.75) × 1.4 (the
CRT's `sin`, 0x47c990), field of view 60; no scroll, no follow; the view edges and the shake as in play. In play
the mode also sets the camera's height, its field of view and pitch each frame, yaw and roll 0.

**Kept in view.** Before x follows, `G_KeepInView` (0x41d4b0, position in ECX, margin 10) clamps each helicopter's x
between the left and right frustum planes (w + x, w − x of the frame before), solved at its y and z: below left +
10 it becomes that, else above right − 10 that. Single player: player 1's helicopter (not checked for null); in
multiplayer each player's, written back only while their lives are ≥ 0. x then follows (in multiplayer: player 2's x
if player 1's lives are below 0, else player 1's if player 2's are, else the two's middle).

**The shake.** `G_CameraQuake` (0x414d80, after the view edges, before the view record is filled): while its timer
(0x2219148) is above 0, with t its clock (camera + 0x60) and a the amplitude (0x20c5da4): yaw = 2a · e^(−2t) · sin 24t,
roll = sin 12t · a · e^(−2t), field of view = the mode's + sin 18t · a · e^(−2t) (radians, each factor a float); then
the timer −= the frame time, the clock += it. The level's teardown (0x40e6fa) zeroes the timer. The same in AirStrike
3D (0x40c150, `CameraQuake` 0x41bb90; keep-in-view 0x419b10). `G_UpdateCamera` fills the view record itself (both
paths), so what scripts change in the camera during the frame shows the next frame.

## The terrain height

`G_TerrainHeight(x, y)` (0x41a1e0, the `TerrainHeight` built-in): 0 for x or y below 0 or past columns × 40 / rows × 40;
else the vertex grid's z interpolated bilinearly, along x on both rows, then along y (each step a float). A point in
the last column reads the next row's first vertex (the original's indexing).

## The code (2026-10-19)

`modules/airstrike/game/World.h`: the pool and the record (the script block in the script machine's memory, the
field numbers above), `G_InitObject` with its attach parts, `G_SpawnEntity`, the map-object spawner, the states and
the activation zone, the think order, attachments (tags, relative orientation), damage, the camera's scroll, the
engine variables; `EntityBuiltins.cpp`: create, remove, activate, deactivate, getentity, callback, AttachEntity,
DetachEntity, AttachActivate / Deactivate / Callback, ParentCallback, move*, rotate*, TerrainHeight, WaterHeight,
Damage, IsValidTarget; every other built-in a stub. `hanatoka-airstrike run <game> <level> [frames]` plays a level
headless: every level of the three games runs 40 seconds without a fault. Not yet (shortcuts in the code): touch and
the in-view tests (the projection), particle-system attachments, the water's waves and normals,
multiplayer.

Then (2026-10-19): `modules/airstrike/game/Path.h` (the sampling and the position along a path), the paths on the
spawned map objects; MoveToNextWP, RotateToNextWP, GetWaypointDelay, LockTarget, FreezeHealth, SetModel;
`PlayerBuiltins.cpp` (the items, PlayerFreezeHealth, PlayerDisableAction, GetPlayerAccel, RespawnPlayer,
IsMultiplayer, IsPlayerInGame, GetMapPosOfs, GetPlayersDistance); `World`: `G_PlayerInput` (the requests, game over,
the direction bits; not the mouse), `G_SpawnPlayer`, `newGame` (the starting upgrades are the game's to give),
`setDifficulty` and G_RestartLevel's part of the level start. Then RotateTo / RotateToClamp, Shoot (`World::setWeapons`, `tagPosition`, `findWeapon`). Then the view and collisions (`View.h`: R_SetupScene's matrices, the projection, the frustum, the terrain's visible box, the segment test; `World`: G_ClipEntity, R_InViewBounds for leaving entities, G_TouchEntities / G_TouchAll; the view set up after each frame's thinks, as drawn), RadialDamage, RadialDamagePlayer, PushPlayer.

Then (2026-10-20): the camera's full in-play update (`World::updateCamera`: the mode's height, angles and field of
view each frame, `keepInView` (View.h) on the helicopters, the multiplayer follow, the shake, the view record
filled there), `CameraQuake`, `EndLevel` / `GameOver` (`World::endLevel`, `levelEnded`, `nextLevel`, `endGame`),
`newGame(startLevel, …)` carrying on after `EndLevel`, `G_ScorePopup` (`World::scorePopup`), the `p_action` bits
named (`PlayerAction`). `run` takes the held `p_action` bits (e.g. 0x11: ahead and firing).

## Open

- What scale 0 means for the draw code (+0x104 → +0x158 each frame; the definition's `scale` is overwritten).
- The camera record (0x20df0a8; `camera` is not an entity: +0x54 / +0x58 = viewNear / viewFar), its two set-ups.
- AirStrike 3D's spawner, states and touch compared in detail (only the constructor and the think were).

## Traces (TraceLine, TraceLineDamage; built 2026-10-26)

`TraceLine(from, to, bits)` (0x420fd0) and `TraceLineDamage(from, to, damage)` (0x421180; the big lasers) decide on the
window as touches do: both points projected through the view, the segment between them tested against screen
rectangles (`G_SegmentInRect`, Collision). TraceLine with bits 0 gives 0; TOUCH_PLAYER: each helicopter not dead, the
first hit's script block; exactly TOUCH_PLAYER: 0 then; else the live entities newest first, not removed, in view, of
side 2 (TOUCH_ENEMIES) or 5 (TOUCH_CIVILIAN), with health: the first hit's block, else 0. TraceLineDamage takes the
bits from the caller's touch and damages every hit (no player credited, no damage factor); the entities must be models
(type 0, not FL_POINT_COLLISION) and not dead. AirStrike 3D's (0x41bd40, 0x41bea0): no civilians; TraceLine has no end
at bits 0; TraceLineDamage tests the players only for touch exactly TOUCH_PLAYER and the entities only for exactly
TOUCH_ENEMIES.
