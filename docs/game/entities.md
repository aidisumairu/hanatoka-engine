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
| +0x180 … +0x190 | | min | definition `min` (4 numbers; the first 3 are the box minimum) |
| +0x194 … +0x1ac | | max, frames | definition `max`, `frames` |
| +0x1b0, +0x1b4 | | frame, sprite angle | from +0x108; the yaw for sprites |
| +0x1b8, +0x1bc | | shadow | shadow record (map objects: made at level start) |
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
players, likely), `G_RunEntities`, 0x414850, the particle systems, …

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
level's height when FL_ONWATER_FLAT, else the waves), axes from the terrain normal (FL_ONGROUND_NORMAL), the water
normal (FL_ONWATER_NORMAL) or the angles; world and old position; for all: colour, scale, frame copied. Unattached
ones (and `AttachEntity` ones) are clipped (`G_ClipEntity` 0x40ca00: "in view" flag; side 0 without touch is always
in view). Emitter holders place their emitter and stop there; others not FL_NODRAW are added to the scene with their
light; enemies hit less than a second ago with max health > 150 get a health bar (0x40bd70). Then the children
(`run` passed on unless this one is waiting).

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
  level's enemy count), dead = 1, the item is spawned, and for a player's hit the score popup (`G_ScorePopup`).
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

So a helicopter flying high and a tank on the ground touch when their pictures overlap: the height between them only
matters through the perspective. A point (a bullet) against a model is a **segment test** from last frame's screen
point to this frame's (0x417650): longer than √0.5 pixel → clipped against the rectangle, else the midpoint tested;
fast bullets don't tunnel. For Hanatoka: overlaps don't change under a uniform scale of the window, so the resolution
doesn't matter except for that half-pixel threshold; the widescreen enhancement keeps collisions as the original if
the vertical field of view stays the original's.

## Paths

A map object's path record (0x1c bytes, made by `G_LoadMap`, sampled by `G_InitPath` 0x40db10 at level start):
+0x00 loop byte (the HMAP flag ≠ 0), +0x01 finished byte, +0x04 point count, +0x08 the points (world units),
+0x0c sample count, +0x10 / +0x14 / +0x18 per-sample arrays: the curve parameter, the yaw (±180°), the turn.
Between consecutive points (the last back to the first when looping) the path is a **cubic Bézier** (weights 1, 3,
3, 1) through the points' x / y with the points' four floats as the handles; `G_InitPath` steps the parameter by
0.001 and records a sample every **8 units of length**, so the samples are equally spaced along the curve. Paths are
2D: z is the entity's own.

`MoveToNextWP(face)` (0x40d130, latent): finished or no path → the entity is **deactivated**, done. Else the distance
+0x54 += speed (+0xe0) × frame time; past the end: distance and waypoint 0, and without loop the path is finished,
+0x118 = the last point's delay, done. Otherwise the position comes from the curve at that distance (0x40cf20,
interpolating the samples); reaching a new point: +0x58 = it, +0x118 = its delay, done; between points: +0x118 = 0,
with `face` the yaw from the curve, with a bank (+0xe8) angle y from the turn; not done (the `wait` repeats it next
frame). `RotateToNextWP` (0x40d260, latent): turns the yaw towards the next point at +0xe4 degrees per second, done
within 0.1°. `GetWaypointDelay(i)`: point i's (mod count) delay.

## Targets

`LockTarget` (0x414c50): of the living, in-view enemies (side 2, not FL_NONTARGET, not dead), the nearest to the
entity's player's helicopter whose direction from it points ahead (normalised y > 0.3: within about 72° of
the level's forward direction, +y); flags it 0x100 and returns its block (0 if none). `IsValidTarget(e)`: 1 when e is not dead
and has health.

## Players

Player records at 0x20c5ad0 (0x164 bytes, 2; count at 0x49ded0):

| Offset | Field |
|---|---|
| +0x00 | the helicopter entity |
| +0x88 | helicopter choice (index into the name table 0x49ddf9, 33 bytes each) |
| +0x8c | `p_action`: input bits (0x80 x + 1, 0x40 x − 1, 0x10 y + 1 (ahead), 0x20 y − 1; scripts set 0x100 next missile, 0x200 next power-up, 0x400 next weapon, done and cleared by the engine) |
| +0x90 … +0xb4 | `p_maxHealth`, `p_scores`, ?, `p_lives` (+0x9c; < 0 = out of the game), `p_stars`, `p_counter1` … `3`, `p_speedfactor` (+0xb0), `p_weapon` (+0xb4) |
| +0xb8 | health frozen: a count (`PlayerFreezeHealth` + / −); no damage while > 0 |
| +0xbc | byte: actions disabled (`PlayerDisableAction`; clears `p_action`) |
| +0xc0 | power-up counts, 16; +0x100 the current one (−1 none) |
| +0x104 | missile counts, 5; +0x118 the current one (−1 none) |
| +0x11c … | the weapons (cycled by 0x400) |
| +0x148 | kills (enemies destroyed, capped at the level's count) |
| +0x14c | the movement input, x / y / z (`GetPlayerAccel`) |

`G_PlayerInput` (0x413c50, each frame): the scripts' one-shot requests (0x100 → 0x413780, 0x200 → 0x413680, 0x400 →
0x413870, each cycling to the next owned item); **game over** when every player's lives are below 0 (pause, the
game-over menu 0x2111ac0); unless paused, each player's movement input from the direction bits, normalised to length
1; with the mouse enabled (0x49f908) and no key held, player 1's input is the cursor's offset from the window centre
normalised to length 2, and the cursor is put back to the centre every frame. The helicopter itself moves in its
script (through `GetPlayerAccel`).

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
Intermission levels take the camera from the level record's six values with a slow sway (sin of the time). 0x41d4b0
keeps the helicopter inside the view (a margin of 10).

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
the in-view tests (the projection), paths, particle-system attachments, the water's waves and normals, the score popup,
multiplayer.

## Open

- What scale 0 means for the draw code (+0x104 → +0x158 each frame; the definition's `scale` is overwritten).
- The camera record (0x20df0a8; `camera` is not an entity: +0x54 / +0x58 = viewNear / viewFar), its two set-ups.
- AirStrike 3D's spawner, states and touch compared in detail (only the constructor and the think were).
