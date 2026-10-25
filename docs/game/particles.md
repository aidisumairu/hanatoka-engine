# Particle systems (AirStrike engine)

How the sequels run and draw the particle systems of `particles\*.ps` ([../formats/text-definitions.md](../formats/text-definitions.md),
Particle systems). Evidence: AirStrike 3D II 2.51 (addresses in [../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md),
"Particle systems"). Hanatoka: `modules/airstrike/game/Particles` (the instances), `World` (holders, the update),
`LevelRenderer::drawParticleSystem` (the draw).

**AirStrike 3D's** (its January build: 0x413820 the instance, 0x414600 the update, 0x413a50 the draw; read 2026-10-26)
are the same code but for three things: a new instance is placed at once (its position and last place, where II waits
for its holder's first think); the draw is OpenGL's (quads, BLEND_FILTER through `GL_COMBINE` with `GL_ADD`: the same
sum); and the colour is passed as floats (`glColor4fv`), so OpenGL **clamps** each channel to 0 … 1 where the sequels'
byte conversion wraps (Hanatoka: per version). The parser differs only in `damage`'s touch (text-definitions.md). So the
look of AirStrike 3D's effects against the sequels' comes from **the games' data** (their `particles\*.ps` and textures),
not from the engine.

**Dropped, not built: "Sequel Effects"** (an enhancement for AirStrike 3D, off by default, user 2026-10-26 "plan to make
an enhancement option"; 2026-10-25 the user considers not doing it, so it's off the next steps; kept here if that changes). The only way to give AirStrike 3D the sequels' effects is to use the sequels' particle
definitions and textures, which come from a sequel's copy, not AirStrike 3D's. It would read them from the player's own
set-up AirStrike 3D II (or Gulf Thunder) data in Hanatoka's user folder when there is one (the option greyed otherwise),
mapping each AirStrike 3D particle system to the sequel's of the same name. Open for the user: whether drawing one
game's assets in another is wanted at all (both copies being the player's own), and which sequel's set to prefer.

## The definition (0x138 bytes at 0x20e55b0, 256 at most)

| Offset | Key | Offset | Key |
|---|---|---|---|
| +0x00 | the name (64) | +0x9c / +0xa8 | `init_offset`: base, spread |
| +0x40 | `coords` | +0xb4 / +0xc0 | `init_velocity`: base, spread |
| +0x44 | `draw_mode` | +0xcc, +0xd0 | `init_size`: base, spread |
| +0x48 | `texture_set` count | +0xd4, +0xd8 | `init_frame` (floats from integers) |
| +0x4c … | its textures (8) | +0xdc … +0xe8 | `init_color` |
| +0x6c | `texture` | +0xec, +0xf0 | `init_angle`: base, spread |
| +0x70, +0x74 | columns, rows | +0xf4, +0xf8 | `anim_mode`, `anim_speed` |
| +0x78 | `blend_mode` | +0xfc | `accel` |
| +0x7c | `rflag` | +0x108, +0x10c | `fade_mode`, `fade_factor` |
| +0x80 … +0x8c | `emit_mode`, `emit_time`, `emit_rate`, `life_time` | +0x110, +0x114 | `size`, `spin` |
| +0x90 | `axis` | +0x118 … +0x124 | `color` |
|  |  | +0x128 … +0x134 | `damage`: touch, amount, two values |

## Instances

A pool of 256 instances (0x60 bytes; free list 0x20e454c, the running ones in creation order on 0x20e5550), cleared at
each level start. The only maker is **`G_InitObject`'s `attach`** naming a particle system (looked up first, 0x418be0;
else an object): a **holder** (a zeroed 500-byte part, no script, the attach's tag, relative when the attach is) whose
+0x1c4 is the instance made by 0x419740 at the object's position given to `G_InitObject` (attach parts are made at the
origin), oriented when the attach is relative. The instance:

- +0x08 definition, +0x0c stopped, +0x0d placed, +0x0e free when dead, +0x0f oriented, +0x10 time, +0x14 texture,
  +0x18 position, +0x24 the emission's last place, +0x30 axes (3 × 3, zero until placed), +0x54 the ring's next slot,
  +0x58 / +0x5c the particles (0x38 bytes: age, frame (integer), position, velocity, size, angle, colour RGBA).
- The texture: with a `texture_set`, entry trunc(rand() × (−1 / 32767) × count) negated (0 … count − 1; count itself for
  rand() = 32767); else `texture`.
- **EMIT_ONCE**: `emit_rate` particles, all emitted at once (below; the axes still zero: an oriented one's velocities
  come out zero). Otherwise a ring of trunc(emit_rate × life_time + 4) particles, all dead (age life + 1).

**The emitter** (0x419960), with r = rand() / 32767 stored as a float and s = (r − 0.5) × 2: age 0; position = the
offset's base + the last place (`coords` 0) or the base alone, + spread × s per axis; velocity = spread × s + base per
axis, then through the axes (oriented, `coords` 0: x · row 0 + y · row 1 + z · row 2); colour `init_color`; angle =
spread × s + base (oriented: base + vectoangles(row 1)'s yaw − 90, then + spread × s); size = spread × r + trunc(base);
frame = trunc(base) + trunc(r × trunc(spread)). Nine rand() calls each, from the C runtime's sequence the scripts share.

**The holder's think** (`G_RunEntity` 0x40cb30): after attaching, physics and clip it places its instance (0x4198f0:
the position its world position, the axes its axes when relative, else identity; the first time, unless stopped, the
last place too) and stops there (no draw record, no light, no children). `remove` and freeing stop the instance and mark
it free-when-dead; `activate` clears stopped and the time, `deactivate` sets stopped and clears placed.

## The update (0x419cd0, after the entities and the skid marks, not when paused)

1. time += the frame time. Unless stopped or EMIT_ONCE: interval = 1 / emit_rate; the step = (position − last place) /
   floor(time / interval); **while time > interval**: emit into the ring's slot, last place += the step, time −=
   interval, the slot = (slot + 1) % count.
2. Each particle with age ≤ life_time: (`damage`: every k-th slot, k = trunc(100 / amount), hurts what it touches,
   below); size += `size` × dt, angle += `spin` × dt, colour RGB += `color` × dt; velocity += `accel` ×
   dt, position += velocity × dt; FADE_LINEAR: f = (1 − age / life) × fade_factor: BLEND_ALPHA alpha = init alpha × f,
   BLEND_ADD colour = init colour × f, BLEND_FILTER colour = init colour × (fade_factor − f); ANIM_LINEAR: frame =
   trunc(age / life × columns × rows); age += dt. The others count as dead.
3. Free when dead and every particle dead (counted before this frame's ageing): back to the pool.

**Damage** (`damage <touch> <amount> <a> <b>`; 0x40bbc0, before the particle moves): the slots whose index (dead ones
counted) is a multiple of k = trunc(100 / amount) (amount 0: infinity, converted to INT32_MIN, so slot 0 only; above
100 k would be 0, a division by zero; the data's amounts are 3 … 25). The damage: (b − a) × age / life + a. The
particle's position projected to the window (`R_ProjectPoint`, through the view of the frame before), strictly inside a
screen box (+0x1cc … +0x1dc): **TOUCH_PLAYER** (bit 2, also in TOUCH_ALL): every player's helicopter, no other test;
otherwise the **first** entity on the live list (newest first) with health > 0, in view, and side 2 with TOUCH_ENEMIES
or side 5 with TOUCH_CIVILIAN. `G_Damage` with player −1 (no score credited). Hanatoka: `runParticleSystem`'s hurt
callback, `World::particleDamage`.

## The draw (0x435970 / 0x435070, after the sort-3 models)

Depth writes off for the pass; per instance with a living particle: its blend mode, RF_NODEPTHTEST (+0x7c bit 4) the
depth test off, the texture × the colour (alpha too), BLEND_FILTER the colour **added** instead; an indexed list of a
quad per living particle, (0, 1, 2), (2, 3, 0), fewer than 0x1000 vertices. Culling stays clockwise.

- Where: COORD_DECART the position; COORD_CILINDER (angle x, radius y, height z) around the instance's position:
  (cos x · y, sin x · y, z); COORD_SPHERE (angle x, elevation y, radius z): (cos x cos y · z, sin x cos y · z, sin y · z);
  the angles from a 450-entry table of sin(i°) (0x417330; cos at + 90), truncated and wrapped into 0 … 359.
- The corners k = (−1, −1), (1, −1), (1, 1), (−1, 1) × the size: on the view's first two columns (0x20e4510; the spin
  unused), or for DRAW_VERT turned by the angle in the xz plane (x = kx c − ky n, z = kx n + ky c with c, n = size × cos,
  sin of the angle), DRAW_HORIZ the same in the xy plane.
- The texture: frame % columns across, frame / **rows** down (the original's slip, kept); v from the top: (row + 1) /
  rows at the bottom corners, row / rows at the top.
- The colour: each channel × 255 truncated to its low byte (no clamping).
