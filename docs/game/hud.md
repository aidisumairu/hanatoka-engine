# HUD (AirStrike engine)

What the sequels draw over the level each frame, and how Hanatoka draws it. Evidence: AirStrike 3D II 2.51 (addresses in
[../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md), "HUD"; read in the assembly where the decompiler drops the x87 and
register arguments). Gulf Thunder's and AirStrike 3D's HUD are not compared yet.

Hanatoka: `modules/airstrike/game/Hud` fills the records after `World::runFrame`; `LevelRenderer::draw2D` draws them at
the end of the frame.

## The 2D layer

`HUD_Draw` (0x40ac80) runs in `G_Frame` after the world's updates and adds **2D records** (0x54 bytes, at most 4,096 a
frame); `R_SetupScene` draws them last (`R_Draw2D`, [rendering.md](rendering.md), "The 2D layer") and the frame's start
empties them. A record: x, y, width, height on an **800 × 600 screen** (y down), a texture rectangle (u0, v0, u1, v1,
v up: v1 is the quad's top), a texture (0: a filled quad), a colour (four floats), a blend mode, and parts the HUD doesn't
use (a second texture, an angle, the line and outline kinds).

The adders keep a **current colour** (four floats, 0x20e4500; set from 0xAABBGGRR, alpha forced to 1 unless asked):
`R_Add2DQuad` takes it; `R_Add2DPicture` places a texture at its own size with its rectangle inset by half a texel.

The textures (`HUD_Init` 0x4077b0, one mip level): `gfx\ui\mainbar2.tga` (256 × 256: the frames, panels, bars),
`life.tga`, `weapons.tga`, `missiles.tga`, `items.tga` (power-ups). The fonts (`UI_Init` 0x42b1d0, with mipmaps):
`gfx\ui\font.tga` and `font_alpha.tga`, 256 × 256, 8 columns × 16 rows of 32 × 16 cells by character code.

**Text** (`R_DrawText` 0x425d50): 30 × 15 of a cell from font.tga per character, **additive**, in the colour (alpha 1),
advanced by a width table (0x49cc50; 0x80 … 0xff hold a Cyrillic font's widths, but the sheet for those characters is
never loaded: they would draw as filled quads). Flags centre or right-align and turn `{` … `}` white (not used by the
HUD). **Its shadow** (0x426230): the same on font_alpha.tga, alpha-blended in the colour's alpha. **Digits** (0x4263e0):
whole cells × a scale (32 × 16 at 1), additive, 14 × scale apart.

## The level's name (0x407ab0)

From the level clock's first second (0x49f90c, from 0 at each level start): the level's name (`levels.txt`'s name)
**typed at 8 characters a second** (each new character but a space plays `sounds\type.wav`), then shown 3 seconds more
and faded out in the next: the alpha 255 − (t − typing time − 3) × 255 truncated. Centred on x 400 (the text's width ÷
2) at y 500 in white × the alpha (additive), over its shadow 2 pixels right and lower in black with the alpha.

## The panels (0x407d20), player 1

| What | Where (800 × 600) | Notes |
|---|---|---|
| Lives | life.tga at its size, x 15 + 32 each, y 555 | at most 10 (`p_lives` truncated); grey 0.627, additive |
| Health bar | frame (0, 6) 232 × 34; fill (0, 6) w × 34 | w = 17 + 5 × ⌊health ÷ max × 42⌋, its texture as wide; **health above the maximum is set to it here** |
| Weapon | panel (0, 40) 87 × 60; levels (18, 51) 7 per level × 6, twice; icon (15, 57) 66 × 35 | `p_weapon` truncated: first the levels the weapon has (4, 5, 7, 8, 5, 5, 4, 5, 3), then its upgrade over them, additive; the icon from weapons.tga |
| Missiles | from y 105, 60 apart, kinds held (count ≠ 0) | panel (0, y − 5); icon (15, y + 12) from missiles.tga, opaque if current else a quarter; the current one underlined (22, y) 53 × 1; the count right-aligned at 80 (digits × 0.75 at y + 8), orange-red if current else dark red |
| Score | frame (568, 6) 232 × 34 mirrored; digits at (600, 17) | `p_scores` truncated + the score so far (+0x140), in 0.753, 0.188, 0 |
| Power-ups | from y 61, 60 apart, kinds held | panel (800, y − 17) width −87 (mirrored); with a positive count the underline (778, y − 12) −53 × 1 and the count at 782 (y − 4); the icon (721, y) from items.tga, kinds 0 … 9 only; 6, 7, 9 always opaque white, 0 grey (0.251) when not current |

**The mirrored panels**: a negative width turns the quad clockwise on the screen and the device culls clockwise faces
(the sprite pass restores it before the 2D layer; `R_Setup2D` doesn't change it), so as read the power-ups' panels and
underlines are culled and only their icons and counts show. Hanatoka keeps the original's culling (user, 2026-10-23: the
original's behaviour as read).

## Also there, not drawn yet

- Multiplayer's panels (0x408b00, not read).
- `HUD_DrawMessage` (0x406f80): a centred message for 3 seconds; only the cheat codes set one.
- `HUD_DrawFade` (0x40b1c0): a full-screen fade whose value nothing sets (dead in this build).
- `HUD_DrawStats` (0x40aa40): developer counters.
