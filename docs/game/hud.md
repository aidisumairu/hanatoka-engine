# HUD (AirStrike engine)

What the sequels draw over the level each frame, and how Hanatoka draws it. Evidence: AirStrike 3D II 2.51 (addresses in
[../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md), "HUD"; read in the assembly where the decompiler drops the x87 and
register arguments). AirStrike 3D's HUD is its own (the last section); Gulf Thunder's is not compared yet.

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
underlines are culled and only their icons and counts show. Hanatoka keeps the original's culling as an option (user,
2026-10-23: the original's behaviour as read; 2026-10-25: Options' Mirrored Panels, on by default, draws them: the last
section).

## Multiplayer's panels (0x408b00)

In place of 0x407d20 when two play: a column per player, **player 1 down the left, player 2 down the right**. Player 1's
are the single player's left panels, 34 pixels lower below the health bar, with the score frame placed between them and
the power-ups stacked under the missiles. Player 2's are the same mirrored: its frames, panels, level bars and
underlines get x' = 800 − x and a negative width (so they are culled like the single player's power-up panels: as read,
kept), while its icons and counts are placed with positive sizes.

| What | Player 1 | Player 2 | Notes |
|---|---|---|---|
| Lives | x 15 + 32 each, y 555 | x 753 − 32 each | drawn first for player 1, after the score for player 2 |
| Health bar | frame (0, 6) 232 × 34; fill w × 34 | (800, 6) −232; fill −w | the same clamp, on each player's helicopter |
| Score frame | (0, 40) 232 × 34, the texture not mirrored | (568, 40) 232 × 34, the texture mirrored (u 0.906 → 0) | both shown |
| Score | digits right-aligned at 200, y 51 | from x 600, y 51 | `p_scores` truncated + the score so far |
| Weapon | panel (0, 74) 87 × 60; levels (18, 85); icon (15, 91) | panel (800, 74) −87; levels (782, 85) −w; icon (719, 91) | the icon only for weapons 0 … 8 |
| Missiles | from y 139, 60 apart: panel (0, y − 5); icon (15, y + 8); underline (22, y); count right at 80, y + 8 | panel (800, y − 5) −87; icon (719, y + 8); underline (778, y) −53; count right at 780 | the icon 8 lower, not 12 as the single player's |
| Power-ups | below the missiles (y = the missiles' next y + 12): panel (0, y − 17); underline (22, y − 12); count right at 80, y − 4; icon (15, y) | panel (800, y − 17) −87; underline (778, y − 12) −53; count right at 782; icon (721, y) | the same icons, colours and negative-count rule as the single player's |

## Also there, not drawn yet

- `HUD_DrawMessage` (0x406f80): a centred message for 3 seconds; only the cheat codes set one.
- `HUD_DrawFade` (0x40b1c0): a full-screen fade whose value nothing sets (dead in this build).
- `HUD_DrawStats` (0x40aa40): developer counters.

## AirStrike 3D's HUD (read 2026-10-25)

AirStrike 3D's January build (addresses in [../re/airstrike-3d.md](../re/airstrike-3d.md), "HUD and input"). `HUD_Init`
(0x401aa0) registers without mipmaps `menu\cursor_1/2`, **`gfx\ui\mainbar.tga`** (not the sequels' `mainbar2.tga`),
`life`, `weapons`, `missiles`, `items`, **`gfx\mc_cur.tga`** and `sounds\type.wav`. Its frame (0x4041b0), unless the HUD is
off: the level's name (0x401c60, as the sequels' 0x407ab0), the co-op HUD (0x402a90) or the single player's (0x401ed0), a
timed message (0x401330, the cheats', not drawn as the sequels'), then with Mouse Control on `mc_cur.tga` added at its own
size at the cursor − (7, 7).

Its player record differs from the sequels' (0x171 bytes, packed; player 1's at 0x1ebd3a8, the scripts' variables from
the table at 0x456270: {name, player 1's address, player 2's}): the helicopter +0x00, `p_action` +0x8c, `p_scores`
+0x90 (float), `p_lives` +0x98, `p_speedfactor` +0xac, `p_weapon` +0xb0 (float, 0 … 19), the actions disabled +0xb8 (a
byte), the 16 power-ups +0xb9 and the current one +0xf9, the 5 missiles +0xfd and the current one +0x111, the saved score
+0x165. Hanatoka's World keeps the sequels' layout for its own: the HUD reads the same values from it.

The single player (0x401ed0), all from `mainbar.tga` added, the frames and panels in grey 128 (`0x80`), the bar white:

| What | Where | Notes |
|---|---|---|
| Lives | `life.tga` at its size, x 15 + 32 each, y 555, grey 160, added | at most 5 |
| Health | frame (10, 10) 180 × 21, UV (0, 0.836) … (0.703, 1); bar (12, 10) 172 × h × 21, UV (0.0078, 0.672) … (174 × h / 256, 0.836) | h = the helicopter's health / 400, not clamped |
| Weapon | panel (10, 32) 70 × 39, UV (0, 0.375) … (0.273, 0.672); icon (11, 35) 66 × 35 added, white | `p_weapon` truncated; 0x456ae0's 20 UV rows, the last ten empty |
| Missiles | from y 73, 41 apart, each held: the panel (10, y) (twice for the current one); the icon (11, y + 3) blended, white; the count at 76 − 10.5 × digits, y + 3, scale 0.75 | the count orange (208, 64, 0) for the current, else dark red (128, 8, 0); UVs 0x456c20 |
| Score | frame (610, 10) mirrored (UV 0.703 → 0); `p_scores` truncated + the saved score at (630, 12), scale 1, (192, 48, 0) | |
| Power-ups | from y 35, 41 apart, each held: the panel (720, y − 3) mirrored (twice for the current one); the count above 1 at 786 − 10.5 × digits, y; the icon (721, y) | icons for the first four only (the first added, the others blended); an unselected count sets only its green (8), its red stays the last set (the score's 192 or a current count's 208): kept |

Co-op (0x402a90): player 1 down the left, player 2 mirrored down the right. Per player: the lives (player 2's from 753, −32
each); the health (player 2's frame (610, 10) mirrored, its bar ending at 788, UVs reversed); the score's own frame under
it (10 / 610, 32), the score at (170 − 14 × digits, 34) / (630, 34); the weapon's panel (10 / 720, 54) (player 1's
mirrored), its icon (11 / 721, 57); the missiles from y 95 (counts at 76 / 786 − …); the power-ups in a second column from
y 57: player 1's at x 82 (icons 86, counts 148 − …), player 2's at 648 mirrored (icons 649, counts 714 − …).

**Its input** (0x40b440, each frame before the scripts): the scripts' one-shot requests (0x200, 0x100, 0x400) as the
sequels'; the game over (player 1's lives below 0, in co-op both: 0x424f50 pushed); then **Mouse Control** (0x1fa8338, as the
original's option; player 1 with its actions enabled): the cursor (800 × 600, the window's) against the helicopter's
window rectangle's centre (its entity's +0x1c3 … +0x1d3, × 800 / width; y as 600 − y): RIGHT set past x + 20, else
cleared; LEFT before x − 20; AHEAD above y − 20; BACK below y + 20. Its player script moves only by `p_action`'s direction
bits (each held adds 1000 × the frame time to the velocity, which decays by 330 a second, at most 150); there's no
analog movement (no `GetPlayerAccel`). **Hanatoka's**: the mouse's player (Configure Controls' Device) is Mouse Control's;
the cursor moves by the mouse's motion (the window holds the mouse), centred at a level's start, drawn as the original's
`mc_cur.tga`; a gamepad's movement rows set the direction bits (the stick from half its depth: 8 directions, not the
sequels' 360°). **Analog Movement** (Hanatoka's enhancement, Options' Enhancements, off by default): a gamepad's stick
steers instead of the bits: before the scripts, each axis's velocity moves toward 150 × the stick at 670 a second (the
bits' net, 1000 − 330) and the script's decay (330 a second) is added ahead, so after the script it is that velocity:
any angle, the speed by the stick's depth. **Mouse Movement** (Hanatoka's enhancement, user 2026-10-26, Original by
default): the other games' steering. The cursor steering (AirStrike 3D's, or the sequels' with "AirStrike 3D") is the
mouse's position over the image with the window holding the mouse (not relative), the bits as above, the sequels'
movement from them; the sequels draw their own `gfx\mc_cur.tga` (II's `HUD_Init` loads it too); with **System Cursor**
on the system's cursor is shown instead of `mc_cur.tga`. AirStrike 3D with "AirStrike 3D II": the mouse's motion (SDL's
relative mode) adds 2000 a second along it to the helicopter's velocity (a key's 1000, the sequels' offset at length 2),
which the script clamps and decays.

**Mirrored Panels** (Hanatoka's enhancement for the sequels, on by default: user, 2026-10-25): the records of negative
width (player 2's frames, health bar, panels and underlines in multiplayer; the single player's power-up panels and
underlines) drawn as the original meant them: from the other edge, positive, the texture's u reversed, instead of culled.
