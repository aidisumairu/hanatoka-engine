# Rendering (AirStrike engine)

What the sequels' Direct3D 8 renderer does each frame, and how Hanatoka draws it. Evidence: AirStrike 3D II 2.51
(addresses in [../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md), "Renderer"). AirStrike 3D's OpenGL 1.x renderer is not
read yet; the same module draws it for now.

## Hanatoka's side

- `source/hanatoka/gpu/Renderer.h`: Direct3D 8's fixed-function pipeline as an interface (matrices as rows, clip z 0 … 1,
  `0xAARRGGBB` colours, culling by the winding on the screen, texture v = 0 at the top; the enums keep Direct3D's
  numbers). Per draw a `DrawState` (depth, z-bias, blending, alpha test, culling, flat or Gouraud shading, lighting,
  fog) with two texture stages (Direct3D's ops and arguments, texture coordinate sources and matrices).
- `OpenGlRenderer` (the opengl backend's extension, libhanahanu's `gpu::BackendExtension`): one shader for it all, the frame drawn into a texture of the game's image
  size with a depth buffer; the backend presents that texture instead of the uploaded image once the game draws with
  the renderer. The shader negates clip y (row 0 of the target is the image's top, as the uploaded image), so the
  screen's winding is OpenGL's reversed: Direct3D's counter-clockwise culling is OpenGL's back faces with
  counter-clockwise front faces. Flat shading: Direct3D takes a triangle's first vertex, OpenGL its last: lists are
  rotated (strips and fans not). Z-bias as a polygon offset. The vulkan backend has no renderer yet (the game shows
  its logo there).
- `modules/airstrike/game/LevelRenderer`: the original's pass, on the renderer.

**Nothing compiled in play** (user, 2026-10-25: no stutter at a model's or effect's first appearance). `Renderer::
prepare(state, primitive)` makes what a draw with those states needs without drawing (d3d12 / vulkan: the pipeline;
d3d11 / opengl: a draw of one zero-area triangle, so the state objects and the driver's shader variant are built).
`LevelRenderer::prepareStates` prepares every combination its draw sites can make (topology, depth test / writes, the
four blends, culling, z-bias 0 … 4: 61 calls, 55 Vulkan pipelines; the same for every level), once per renderer: on its
first frame after a loading screen. `AirStrikeGame` shows that loading screen whenever the renderer isn't prepared: at
the start (the menus' initial setup, or during the intros) and after a renderer switch, in a level too (its loading
picture) or in the menus (without one). A level's start (`makeTextures`, behind its loading picture) also loads every
object type's skin and environment map and every particle system's textures, not only the map objects'. The new
pipelines are saved (vulkan: with the driver's cache), so the next start prepares them before its first frame.

**Debug markers** (2026-10-26): `Renderer::beginMarker` / `endMarker` (the backend's, libhanahanu `GpuBackend`) around the
frame's passes: terrain; marks, skid marks, shadows; models, water; particles, sprites; the 2D layer, for RenderDoc and
PIX on every backend. **The renderers on the backends' modern paths**: vulkan's barriers in synchronization2's form
through `VulkanBackend::pipelineBarrier`; OpenGL's vertices and indices in a persistently mapped ring (three frames' parts,
fenced), immutable textures, sampler objects (the floor: `glBufferData` per draw, `glTexImage2D`). Checked on mission 1
(`-framestep`): vulkan modern, its floor and under the validation layer (sync validation: nothing reported) identical;
d3d11 identical to vulkan, d3d12 by 6 pixels; OpenGL's ring and floor identical, 0.14 / 255 from vulkan as before; WARP
(`HANAHANU_WARP=1`) for d3d11 and d3d12 alike, 0.2 / 255 from the GPU's.

## The frame (`R_SetupScene` 0x430a20)

**Its size** (Hanatoka's, user 2026-10-26): the originals drew at their video mode; Hanatoka draws at the window's
pixels, the largest 4:3 in them (a wider window pillarboxed: the 2D layer's and the originals' shape; the Widescreen
enhancement apart), so the presentation's scaling is 1:1. `AirStrikeGame::runFrame` resizes the frame's image when the
window's size changes; the renderers remake their target and depth at the next `beginFrame` (the same pipelines and
states: nothing compiled). The world's screen size (the touch tests) follows, as the originals' followed the mode. The
shadow map and the water keep their own sizes. **The texture filter** (Options' Texture Filter, `Renderer::
setTextureFilter`): a linear stage with mipmaps samples the nearest level (Bilinear, the originals' default), between
levels (Trilinear) or trilinear at the backend's highest anisotropy, 16 at most (Anisotropic; Vulkan's
samplerAnisotropy and OpenGL's anisotropic extension enabled where present); a sampler per combination in all four.

At the frame's start (0x430e00) the draw lists are emptied and **only the depth is cleared** (the terrain covers
the view). Then, with the view record: the viewport, the projection (FovRH) and the view (see
[entities.md](entities.md), "The view"); the view matrix's rows are kept for the sprites' axes. Unless the level is an
intermission: the terrain (0x437f80), the frustum, the marks (0x42ff70), the skid marks (0x430280, below), the
shadows (0x430440); then the main model list, the water (0x438860, below), the sort-2 list, the sort-3 list, the
particle systems (0x435970, [particles.md](particles.md)), the sprites (0x42fe80), the 2D layer (0x4309b0, below).

The device's defaults (0x42f620): lighting off (models are lit on the CPU), solid fill, **clockwise faces culled**,
linear minification and magnification with point mip filtering, and with fog: table (per pixel) linear fog from the
level's near to its far distance in its colour. The device's caps are kept at 0x219d2b0 (its TextureOpCaps decide the
terrain's detail op).

**Blend modes** (`R_SetBlendMode` 0x42fb50, cached): 0 none; 1 alpha (source alpha, 1 − source alpha); 2 additive
(one, one; the fog colour black while it lasts); 3 filter (destination colour, zero: a multiply; the fog white); 4
destination colour, source colour (Direct3D's blend numbers: 1 is ZERO, 2 ONE). Object definitions' `blend` gives 0 … 3; the shadows use 3.

## Terrain (0x437f80, 0x437c60)

Gouraud shading around it (flat again after). The terrain tree's visible leaves (also the box the leaving entities are
kept in), per leaf its 32-row chunk: stage 0 the chunk's generated texture × the vertex colour (the baked sunlight,
alpha 255), stage 1 (0x4362a0) the detail texture (texture coordinates set 1) **added signed** to that (where the card
has ADDSIGNED: every card; else modulate 2×, else modulate), no alpha. Vertices are streamed per strip (32 bytes:
position, colour, two coordinate sets). Then the leaf's **tiles** (0x4377d0; built by 0x41b780 / 0x41b020,
[../formats/terrain.md](../formats/terrain.md), Tiles): blend mode 1 (alpha), depth writes off, z-bias 1, still Gouraud;
per run of records with one texture the sheet × the vertex colour (alpha too) as a triangle list: per tile, with its
corners i0 = (x, y), i1 = (x + 1, y), i2 = (x + 1, y + 1), i3 = (x, y + 1), the triangles (i2, i3, i0) and (i0, i1, i2)
with the terrain vertices' positions and colours (alpha 255) and the tile's coordinates, v flipped (1 − v); depth
writes back on, z-bias 0.

The tree's strips (`R_BuildTerrainBlocks` 0x41b780): per 8-row block, rows from the last to the first, a strip of
pairs (v + columns, v) along each row, so every cell is split on its v … v + columns + 1 diagonal; with water, a
column's pair is left out where its six neighbours (columns c − 1 … c + 1 of both rows) are all at one height at or
below the water (the strip then spans the flat stretch: the same surface).

Hanatoka: the chunks drawn whole (a chunk in the frustum), every cell split on the same diagonal (the flat stretches'
pairs kept: the same surface, more triangles), each chunk's tiles after it (`LevelRenderer::makeTiles`, per sheet).

**The dynamic lights on the terrain** (`R_LightTerrainLeaf` 0x41a7d0, read 2026-10-25): before each visible leaf is
drawn, every frame, its vertices' colours are rebuilt: the baked sunlight plus, per light of this frame (the
[Dynamic lights](#models) list the models use), with t̂ the unit direction from the vertex to the light and d the distance:
a spot outside cos(m / 2) adds nothing, inside cos(0.4 m) its cone is 1, between it fades in (as the models'); nothing
past the radius or unless n · t̂ > 0 (n the vertex's normal); else (r − d) / r × (0.7 n · t̂ + 0.3) × the cone × the
light's colour. Each channel: the sunlight + that sum × 255, at most 255, truncated. The tiles read the same colours. This
is what lights the ground in pools around the player's lights, the fires and the enemies' lamps. Hanatoka:
`LevelRenderer::lightTerrainChunk`, per visible chunk and its tiles, in all three games: **AirStrike 3D's leaf draw**
(0x415730, read 2026-10-26) does the same inline before each leaf's strips (its lights at 0x1f286a8, 0x34 bytes each, the
count 0x1efe6a4; the baked colours 0x1f5a2dc into 0x1f5a36c, truncated: the FPU set to chop), and its tiles
(`glColor3ubv`, polygon offset −1, depth writes off, alpha blend) read the lit colours.

**The water's waves** (`R_WaterWaves` 0x41d8d0, the sequels with water, per visible leaf before its draw): each water
vertex with alpha ≥ 0.0001, not on the map's first or last row, z = the water height + (sin(0.75 row + `time`) +
sin(column + `time`)) × 16 (0x2103cb4, the alpha's depth, set at 0x41bea8) × its alpha × 0.5, so at most ±16 units
where the water is 16 or more deep (the others the terrain's z, normal up; `time` the clock 0x49f924, the row's factor
6 × 0.125); its normal from the neighbours' heights, normalised; its colour the sun on that normal + the ambient. The
draw's stages take the shine and water textures' colour alone, so the colour shows nothing; the waves move the surface
and what floats on it (`G_WaterHeight` 0x41d530, [entities.md](entities.md)). Hanatoka (2026-10-26): `waveHeight`, the
water strips' z set per visible chunk at each draw (the colour still left out).

## Water (0x438860, the sequels)

The phase (0x2219360) goes up by the frame time × π × 0.1 at each draw. Blend mode 1, Gouraud, depth writes on; per
visible leaf its block's water strips (0x438650; built by 0x41bb60, [../formats/terrain.md](../formats/terrain.md),
Water): the water grid's vertices (x, y of the terrain's, z the water height), the colour's alpha = the vertex's alpha
× the level's water value × 255 rounded (its red, green and blue the waves' lighting, below, which the stages don't
use), the **detail** coordinates (set 1).
The stages (0x436440), with two texture stages (every card; else the shine texture × the colour alone): stage 0 the
level's **shine** texture, its colour as it is and its alpha × the vertex's, the coordinates × 2 and moved by
(0.4 sin(φ / 2) + 0.2, −0.2 sin(φ / 4) − 0.3); stage 1 the **water** texture blended over it by its own alpha
(BLENDTEXTUREALPHA), the alpha the vertex's, the coordinates × 1.5 and moved by (0.4 sin φ, 0.4 sin(φ / 2)) (texture
matrices with two coordinates). Hanatoka: `LevelRenderer::drawWater`, the strips per chunk in the frustum.

**AirStrike 3D's** (`R_DrawWater` 0x4160d0 in its January build; read 2026-10-26): one texture, no strips. The same phase;
per visible 8-row block of the terrain (every one, whatever its heights: the terrain hides the water where it's higher) a
flat quad from (0, 320 b) to (1280, 320 b + 320) at the water height + sin φ (a slow bob of one unit), the water texture
repeated 8 × 2 and drifting by the texture matrix (0.4 sin φ, 0.4 sin(φ / 2)), alpha-blended in one colour: the sun's
colour × its normalised direction's z + the ambient, alpha the level's water value. Hanatoka: `drawWaterAirStrike3D` (the
chunks' blocks; OpenGL's `t` from the image's bottom, so v = −t and the drift's v negated; culling off).

## Models

The entity's draw record is part of the entity (+0x11c, 0xa8 bytes: script fields 38 on): +0x00 type, +0x04 render
flags, +0x08 sort, +0x0c world position, +0x18 axes, +0x3c scale, +0x40 model, +0x44 skin, +0x48 blend, +0x4c
environment map, +0x50 env mode, +0x54 … +0x60 colour (R, G, B, A: the entity's colour, clamped). `G_RunEntity`
submits it after the think unless FL_NODRAW (`R_AddEntity` 0x430740: models by sort into three lists of 512 / 128 /
256: sort 2, sort 3, the rest; sprites and marks into their own), so **a parent is submitted before its attachments**,
`AttachEntity` ones too (`G_RunEntities` thinks an entity's parent first): the player's invincibility shield
(`player1_shield` …: smooth, additive, depth writes on, `envmode 3` with `gfx\effects\moln.tga`, its colour fading in
and out over its 20 seconds) is drawn over the helicopter, never before it (it would hide it through the depth test).

The model draw (0x433f40): render flag 0x1000 draws **a lightning beam** instead (0x433260, below) and 0x4000 a white
line between the same two points (0x4336f0, depth test off; nothing sets that flag in either sequel's code or scripts);
both read the record's first two axis rows (+0x18, +0x24) as the start and the end. Otherwise the world matrix is a uniform scale
(the record's, when above 0.001) × the axes and the position. Render flags: 0x2 no culling, 0x4 no depth test, 0x8 no
depth writes, then the blend mode, 0x80 no texture (the colour alone, 0x435a30), else the skin (the record's, else the
model's own) × the colour, alpha too (0x435ad0); Gouraud for a model with smooth normals, else flat. The vertices are
built on the CPU each draw (position, colour, the model's coordinates, a second set for the environment map).

**Environment map** (render flag 0x20, set by `envmap`; **only for a model with smooth normals**: a flat one is drawn
with its skin × the colour whatever its flags): per normal (absolute: `R_ModelNormalAxes` changed them in place
at load) its direction through world × view, (x, y) × 0.5 + 0.5, as each corner's second coordinate set (0x433e60);
then, unless 0x80, by the record's env mode (0x435e70; the record's +0x4c map, the skin): **ENV_GLITTER** (1) stage 0
the skin × colour, stage 1 the map **added** (coordinates set 1), alpha passed on; **ENV_CHROME** (2) stage 0 the map
(set 1) × colour with the colour's alpha, stage 1 the skin (set 0) blended over it by its alpha, alpha × the skin's;
**ENV_QUAD** (3) the map (set 1) × colour alone, its coordinates turned about (0, 0) by `time` × 30°; any other mode
keeps the skin. (Without a second texture stage: the skin alone.)

**AirStrike 3D's** (0x410ac0, 0x4127e0; read 2026-10-26): the same gate (the model's smooth byte +0xa0: a flat model
gets one colour per face and never the map) and the same three modes as OpenGL texture environments (1: stage 1
GL_COMBINE add; 2: stage 1 GL_INTERPOLATE of the skin and the map by the skin's alpha; 3: the texture matrix turned by
`time` × 30° about z), but the map's coordinates are **GL_SPHERE_MAP**: per vertex u the eye-space direction to it, n̂
the eye-space normal (absolute: `R_ModelNormalAxes` 0x411520), r = u − 2 n̂ (n̂ · u), m = 2 √(rx² + ry² + (rz + 1)²),
(s, t) = (rx / m + ½, ry / m + ½). No multitexture: no map. Hanatoka: that per vertex on the CPU, v = 1 − t (OpenGL's t
from the image's bottom, as the water's); the eye normal normalised (OpenGL rescales only with GL_NORMALIZE: the same for
unscaled models, shortcut).

**Lightning beams** (0x433260, the records `Lightning` adds, [entities.md](entities.md)): depth test off, culling off,
additive, `gfx\lightning2.tga` × white. With d the direction from the start A to the end B (normalised, `VectorNormalize`
returns the length L), p a vector perpendicular to it (0x416c50, Quake's `PerpendicularVector`: the axis of d's smallest
component under 1 in size, less its part along d, normalised) and q = p × d: two crossed quads A − 8p, A + 8p, B + 8p,
B − 8p and the same with q, an indexed list (0, 1, 2), (2, 3, 0), (4, 5, 6), (6, 7, 4); u = `time` × 3 at A and that +
L / 96 at B (the texture scrolls and repeats every 96 units), v 1 on the − side and 0 on the + side. Hanatoka:
`World::lightning` keeps the frame's beams, `LevelRenderer::drawBeam` draws them after the sort-3 list (in the original
each sits in that list just before its caster's own record: shortcut).

**Model lighting** (0x433800, without RF_NOLIGHTING; with it every vertex has the record's colour): an ambient cube.
Six colours, one per ±x, ±y, ±z of the model's own axes, start at the level's ambient; the sun's direction (the
terrain's, normalised) dotted with each axis adds the sun's colour × that amount to the + face (or × its negative to
the − face); then, unless RF_NODLIGHT (0x200), the **dynamic lights** below. Per normal, `R_ModelNormalAxes`
(0x4180a0, at model load) keeps three faces (each axis, + 3 for a negative component; the normals made absolute in
place) and their weights from a = acos |x| / 90°, c = acos |z| / 90°: x c (1 − a), y a c, z 1 − c. A vertex's colour:
per channel the weighted sum of its three faces, at most 1, × 255 truncated; alpha 255.

**Dynamic lights** (0x2197820: 32 records of 0x34 bytes, emptied at the frame's start): an entity's think, when it is
drawn (not FL_NODRAW) and its definition has a `light` / `light_dir` (radius n ≠ 0), adds a point light (0x4305f0) at
its world position in the colour (a, b, c) with radius n, or for `light_dir` a spot (0x430670) along the direction
(dx, dy, dz) through the entity's axes (0x417120: x · row 0 + y · row 1 + z · row 2) with cos(m × 0.5°) and
cos(m × 0.4°) (m the last value, degrees). In `R_LightModel` per light: d = the distance from the model's position to
the light, t̂ the unit direction to it (left as it is at distance 0); nothing past the radius; a spot: c = −t̂ · its
direction, nothing below cos(m / 2), (c − cos(m / 2)) / (cos(0.4 m) − cos(m / 2)) below cos(0.4 m), else 1; then per
axis of the model, t = axis · t̂: a = (0.7 t + 0.3) × (radius − d) / radius × the cone on the + face when t ≥ 0, else
−(0.7 t − 0.3) × … on the − face, the face += a × the light's colour.
## Skid marks (0x430280, 0x4300e0)

The records [entities.md](entities.md) "Skid marks" describes, as this frame's update listed them (at most 64): blend
mode 1, depth writes off, z-bias 3, Gouraud; per mark with points its texture × the colour, alpha too, a triangle strip
(fewer than 0x1000 vertices) of each point's left and right edge: white, alpha 1 − (age − 5) / 5 clamped to 0 … 1
(0 past 10) × 255 rounded, u 0 and 1, v = the point's length / the mark's width. Depth writes on, z-bias 0, flat after.
Hanatoka: `LevelRenderer::drawSkidMarks`.

## The 2D layer (0x4309b0)

After the sprites, the HUD's records ([hud.md](hud.md)): viewport the screen, orthographic 0 … 800 × 600 … 0
(z ±99,999), view and world identity, depth test off, fog off; the culling stays the device's (clockwise faces), so a
record of negative width is culled. Per record (0x54 bytes) `R_Draw2DQuad` (0x42e1c0): its blend; x, y moved by −0.5
(pixel centres), w × h, a texture rectangle (v flipped) × the colour (no texture: the colour alone), an optional second
texture (both stages: 0x435bf0, [menus.md](menus.md)), an angle (degrees, turned about the quad's centre), texture −1
a line, −2 an outline. Fog back on with the level's. Hanatoka: `LevelRenderer::draw2D` (textured and filled quads, texel
rectangles, the second texture, the angle; no lines or outlines). The −0.5 is **not** carried over (2026-10-26): it is
Direct3D 9's texel-to-pixel rule, and the backends' pixel centres are already at +0.5; kept, every texel straddled two
pixels and the bilinear filter blurred the text and pictures against the original's (the user's side-by-side at
800 × 600). The same for the brightness quad (0x430eb0). Hanatoka's too (user's choice (b), 2026-10-26): an upright
quad's edges snapped to whole image pixels at the image's scale (image size / 800 × 600), and with Options' Screen
Filter **Nearest** the 2D layer's texels sampled nearest (Pixel Art and Linear: linear, as the original); the text
stays the 800 × 600 font magnified (no new detail at larger sizes).

## Performance (measured 2026-10-26)

AirStrike 3D II, RTX 4060, a 180 Hz display, VSync off, `-framerate=unlocked`; per frame the difference of two runs
(`-frames=` 1,000 / 3,000, so start-up and loading cancel out), the process's CPU time over all threads:

| Build, scene | 800 × 600 window | 1920 × 1440 window |
|---|---|---|
| Release, menus | 5.59 ms (1.09 ms CPU) | 5.60 ms (1.42 ms CPU) |
| Release, mission1 | 5.39 ms (2.05 ms CPU) | 5.57 ms (2.84 ms CPU) |
| Debug, menus | 5.40 ms (2.16 ms CPU) | 5.80 ms (2.12 ms CPU) |
| Debug, mission1 | 6.00 ms (6.09 ms CPU) | 5.83 ms (6.40 ms CPU) |

Every renderer (d3d12, d3d11, vulkan, opengl), windowed and fullscreen, `-framestep` too: about 5.5 ms, the display's
refresh (180 Hz). The frame rate is held at the refresh outside the game's work (Release's CPU is 1 … 3 ms a frame,
room for several hundred fps): the backends' presents already ask for no wait (D3D12 sync interval 0 with tearing,
Vulkan mailbox / immediate, OpenGL swap interval 0), so the cap is the system's (a driver's forced VSync or frame
limit, G-SYNC's low-latency cap, the compositor). No hotspot worth optimising was found; nothing changed. Debug's
mission1 is the heaviest (≈ 6 ms CPU: unoptimised code); the user's 90 fps (Debug, 1920 × 1440) wasn't reproduced
by these runs.

## Sprites

`R_AddEntity` puts the records of types 1 (sprite), 3 (hsprite) and 4 (vsprite) into the sprite list (512). The pass
(`R_DrawSprites` 0x42fe80, after the sort-3 models and 0x435970) turns culling off, takes the view matrix's columns
as the sprites' axes (0x21a7b88: rows = the view's columns 0, 1, 2, i.e. its rotation inverted) and draws each record
with `R_DrawSprite` (0x4371e0); culling back to clockwise after.

The record's sprite fields (from `G_InitObject`; the parser stores `min` / `max` as x, y, an unparsed 0, u, v):

| Record | Entity | What |
|---|---|---|
| +0x64 … +0x74 | +0x180 | `min`: x0, y0, (0), u0, v0 |
| +0x78 … +0x88 | +0x194 | `max`: x1, y1, (0), u1, v1 |
| +0x8c, +0x90 | +0x1a8 | `frames`: columns, rows (integers) |
| +0x94 | +0x1b0 | the frame: the entity's `frame` (+0x108) truncated, each frame (`G_EntityPhysics`) |
| +0x98 | +0x1b4 | the angle: the entity's third angle (+0xc4, degrees), each frame, for types 1 / 3 / 4 only |

`R_DrawSprite`: render flag 0x4 depth test off, 0x8 depth writes off (both back on after); `R_SetBlendMode` with the
record's blend; the skin as the models' stage (texture × diffuse, alpha too). With columns ≠ 0 the frame's cell
replaces the texture rectangle (in the submitted copy): w = 1 / columns, h = 1 / rows, u0 = w · (frame % columns),
v0 = (1 − h) − (frame / columns) · h, u1 = u0 + w, v1 = v0 + h (v up, so frame 0 is the top-left cell). The world
matrix starts from the current one (identity) and is, with D3DX's row vectors:

- type 1: RotationZ(angle) × Scaling(s, s, 0) (s = the record's scale +0x3c, only when above 0.001) × the sprites'
  axes with the position as the translation: a billboard facing the camera;
- types 3 and 4: Translation(position) × RotationZ(angle): **placed, then turned about the world's z axis**, so a
  non-zero angle moves the sprite around the world's origin (the original's order; kept).

Four vertices into the streamed buffer (32 bytes: position, colour, two coordinate sets, the second unset) drawn as
a triangle strip: (x0, y0), (x1, y0), (x0, y1), (x1, y1) in the xy plane (types 1 and 3) or as (x, 0, y) (type 4);
texture (u, 1 − v) of the matching corner; one colour, the record's (+0x54 … +0x60, each × 255 truncated, ARGB).
Not scaled for types 3 and 4. The world matrix restored after. Hanatoka: `LevelRenderer::drawSprite`.

## Marks

A **mark** is a textured patch on the terrain: the terrain's triangles under a rectangle, clipped to it. A mark record
(0x4311e0) holds a vertex count (+0x08) and 32-byte vertices (+0x0c): position, colour, texture coordinates.

- **Building** (0x431ef0, an axis-aligned rectangle): the cells from floor(min / 40) to ceil(max / 40) in x and y
  (the starts at least 0; the column end at most the vertex columns; the row end's clamp **sets the column end
  instead**, a slip kept), columns outer, rows inner; per cell its two triangles (v, v + 1, v + W + 1) and
  (v, v + W + 1, v + W) (W the vertex columns, as the terrain's own split), each clipped (0x431240) against
  x ≥ min x, y ≥ min y, x ≤ max x, y ≤ max y in turn: points with d > 0 kept, d < 0 dropped, d = 0 kept; where the
  next point is on the other side (not on the plane) the crossing, interpolated, its coordinate on the plane set
  exactly; all points outside: nothing. The polygon fanned (0, i, i + 1) into the list with u = (x − min x) /
  (max x − min x), v = (y − min y) / (max y − min y) (each × the reciprocal); a polygon is skipped once the count
  plus its points would reach 0x300.
- **Type 2 objects** (`TYPE_MARK`): `G_SpawnEntity` builds one from the record's min / max (x, y) + the position
  given and keeps it in the model slot (+0x15c); marks made otherwise (`G_InitObject` alone) have none. Static: built
  once where they spawn.
- **Drawing** (`R_DrawMarks` 0x42ff70, after the terrain and the frustum): depth writes off, z-bias 2; per record its
  blend, its skin, and 0x4331f0: the vertices copied with the record's colour (ARGB, × 255 truncated) into the
  streamed buffer (fewer than 0x1000), a triangle list. Culling stays clockwise.

## Shadows

**Registration** (`R_RegisterShadow` 0x41a0f0, at most 0x1000 per level; freed at each level start, 0x41a1a0):
(mode, model, skin, angle) with the angle (EAX) kept only for modes 1 … 3, else 0; an existing record with the same
model, skin and angle is returned **whatever its mode**. A new one (0x3c bytes: +0x00 mode, +0x04 model, +0x08 skin,
+0x0c angle, +0x10 texture, +0x14 / +0x18 min x, y, +0x28 / +0x2c max x, y) gets its map at once (0x4366f0). Callers:

- `G_StartLevel`, per map object: its type's shadow with its skin (or none) at the object's **direction**; kept in
  the map object's record (+0x1c). `G_SpawnMapObjects` gives it to the entity (+0x1b8) and, for kind 1, builds its
  mark (0x432120: the shadow's box + the position, 0x431ef0) into +0x1bc, once.
- `G_InitObject` with its shadow flag: the skin, else the model's own texture (0x418080), angle 0. Asked by the
  player's helicopter and the `create` built-in only (not attach parts, items, score digits, the map spawner, `Shoot`).
- `create` (0x41f8f0) then, for a model: registered again with the definition's skin (no fallback) at the angle
  ftol(yaw): **degrees, which the map reads as 30° steps** (the original's slip, kept), and a kind-1 mark at the
  position.

**The map** (0x4366f0): with the light L = the level's sun direction (modes 1 … 3) or (0, 0, 1), each face corner of
the model turned about z by angle × π / 6 (x' = x c − y s, y' = c y + x s) and moved by its height:
x'' = z · (−Lx / Lz) + x', y'' likewise. The box over them (from ±9,999) widened to whole units (floor, ceil). The size
per axis: the extent truncated, e = log2 of it (8 from 256 on), size = 1 << ftol(e + 0.5); halved for modes 2, 5, 8,
doubled for 3, 6, 9; halved while twice it exceeds 512. Then, into the 512 × 512 render target (viewport 512 × 512,
cleared white with depth 1; orthographic off-centre 0 … 512 × 512 … 0, z ±99,999; view identity; blend mode 1;
culling off; world = Translation(−min x · sx, −min y · sy, 0) with sx = 2 · width / extent): each face as
(x'' · sx, y'' · sy, z), colour black, the model's texture coordinates as stored (not flipped), the skin (else the
model's texture) × the colour, alpha too: the target × (1 − the skin's alpha) where the depth test passes. Then the
colour alone, blend mode 2 (additive), depth test off, a quad over the box in 0xff999999: everything + 0x99,
saturating (the silhouette 0x99, the rest white). The 2 width × 2 height corner is filtered (linear: 2 × 2 averages)
into a managed texture of the size, one level (`D3DXLoadSurfaceFromSurface`). The mode reduced: 2, 3 → 1; 5, 6 → 4;
8, 9 → 7.

**Drawing** (`R_DrawShadows` 0x430440, after the marks, before the models): depth writes off, z-bias 4, blend mode 3
(a multiply: the ground × the map; fog white), over the main list (records with a model) then the sort-2 list:

- kind 7 (planar): 0x433180 / inline: the map × the vertex colour (white), and 0x432b80 builds a mark each frame:
  the box's corners (max, max), (min, max), (min, min), (max, min) turned by the record's yaw (+0xa4 = the entity's
  +0x1c0, its third angle; × π / 180) and moved to the record's position; the four edges as planes (normals along the
  box's sides, ÷ its width or length) clipped in that order (0x432180, as above without the exact plane values); u, v
  measured from the (min, min) corner along the sides, ÷ width / length; the cells under the corners' box (the same
  ranges and slip); every vertex white;
- kind 4: 0x430340 (a texture matrix from the record's axes and position, the map; nothing drawn; no mode gives it);
- else (kind 1) with a mark (+0x1bc): the map, 0x4331f0 in white. A kind-1 shadow of anything but a map object or a
  `create`d model has none: not drawn.

The shadows are faint: the darkest grey is 0x99 (the ground × 0.6), and leaves are mostly partly transparent.

Hanatoka: `world/Marks` (the two builders), `world/ShadowMap` (the shape; the map rasterised on the CPU instead of a
render target: pixel centres on whole coordinates, the top-left rule, depth ≤, the skin's alpha bilinear from the base
level: shortcut, Direct3D picks a mip level), `World` (the registry, the marks at spawn), `LevelRenderer::drawMark` /
`drawShadow`. Shortcut: cells past the terrain's last column or row are skipped (the original reads past its rows).

## Brightness (0x430eb0, from `R_EndFrame` 0x431110)

Options' Brightness is a gamma 0 … 1 (0x49f898, copied to 0x49cb98; config.ini default 0.6), not the display's gamma
ramp: at each frame's end, after the 2D layer and before `EndScene`, a quad over the screen (six vertices in the 2D
layer's dynamic buffer) in grey c = (int)(gamma × 255) (truncated), alpha 255, no texture, with blend mode 4: alpha
blending on, `BLENDOP` add, `SRCBLEND` = `DESTCOLOR`, `DESTBLEND` = `SRCCOLOR`, so every pixel becomes dst × 2c / 255:
0.5 leaves the image, the default 0.6 brightens it by 1.2, 0 is black, 1 doubles it. (0x410530 sets the gamma to a
constant for a while: the pre-level sequence.) **Built (2026-10-24)**: `LevelRenderer::drawBrightness`, the last draw
of the frame, the slider live. Read in AirStrike 3D II; AirStrike 3D's (OpenGL) not checked.
