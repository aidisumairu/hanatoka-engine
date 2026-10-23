# The menus (AirStrike 3D II)

Reverse engineered from `AirStrike3D II.exe` 2.51 (addresses in [../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)).
Started 2026-10-23: the framework, the main menu's data and the text button are read; nothing is built yet. The
x87 arguments of the draw calls (textures, text positions, colours) still have to be read in the assembly (the
decompiler drops them), as for the HUD.

## The menu stack

- `UI_PushMenu` (0x42b2c0, the menu in EAX): at most 16 deep ("UI_PushMenu: Menu stack overflowm"); the menu clock
  (0x2111ef4) back to 0, the covered menu's fade (+0x11c) to 0; the menu stacked (0x2112698, count 0x2219180) and made
  current (0x2111e5c); a focused item is unfocused (its flag bit 0 cleared, +0x104 / +0x108 = −1) and the focus
  taken again from the mouse (`UI_UpdateFocus`, 0x42ac00).
- `UI_PopMenu` (0x42b340): "UI_PopMenu: Menu stack underflow."; the clock and the leaving menu's fade to 0; the one
  below becomes current (none at the bottom), its focus as on a push.
- `G_Init` (0x410eb0) builds the menus (`UI_BuildMenus`, 0x42b950), pops every open menu, pushes the main menu.
- `UI_Frame` (0x42b3c0, each frame): see the address list (the fade at 4 a second, the cursor, the hover timer, the
  menu's own frame handler at +0x120 or the default `UI_DrawMenu`, 0x426570).

## Records

**Menu**: +0 the item count (at most 64: `UI_AddItem` 0x42adb0, the menu in EAX, the item in ECX), +4 … the item
pointers, +0x104 the focused item (−1 none), +0x108 the item under the mouse (−1), +0x10c the hover time (seconds the
mouse rests on +0x110 / +0x114, the mouse position it rests at), +0x118 closing, +0x11c the fade 0 … 1, +0x120 the
frame handler (null: `UI_DrawMenu`).

**Item** (about 0x98 bytes): +0 the type, +4 the id (passed to the handler), +8 the flags (1 focused, 2 disabled,
4 hidden — except type 9, drawn while hidden to slide out —, 0x4000 on every main-menu button, 0x10000 another colour,
0x20000 not focusable by the mouse), +0xc the label, +0x10 the tooltip (shown after the mouse rests 1 s), +0x14 x,
+0x18 y, +0x1c the colour, +0x2c the drawn x, +0x44 the handler (item, event: 1 activated, 2 focused, 3 unfocused),
+0x48 a draw override, +0x50 the width (type 9: the label's width from the glyph table 0x49cc50, `{` and `}` not
counted, at least +0x5c), +0x54, +0x58 the slide-in 0 … 1, +0x5c the minimum width.

**Types** (`UI_AddItem`'s setup, `UI_DrawMenu`'s draw): 0 (setup 0x42ad40, draw 0x423e00), 1 an image with a
highlight when focused (0x4179f0 twice), 2 an image, 3 a list (0x427940), 4 nothing, 5 (0x424800 / 0x424bb0),
6 (0x425020 / 0x425250), 7 (0x424300 / 0x4245a0; a timer at +0x5c reset on refocus), 8 (0x4252d0 / 0x4254b0),
9 **the text button** (setup 0x423e40, draw 0x423f00). Types 0, 3, 5 … 8 are drawn only once the menu's fade is
past 1 (a quirk of the compare: `1.0 < f != (f == 1.0)`).

**The text button's draw** (0x423f00): the slide (+0x58) up 4 a second while shown, down while hidden; drawn at
y = 600 − (600 − item y) × slide (rising from the screen's bottom); a frame of pieces from the bound UI texture
(0x417b60: x, y, w, h, u, v): left 23 × 30 at (18, 79), middles up to 40 wide at (41, 79) across the width, right
23 × 30 at (80, 79); the label (0x425d50) in grey 0x404040 when disabled, else one colour when focused, another
otherwise (0x10000 picks a third); four 26 × 15 decorations at (0, 230) below and (0, 215) above, at both ends.
To read: the texture bound, the label's position and the colours' exact values (the x87 arguments).

**The tooltip** (`UI_DrawMenu`'s end, with the setting 0x49f900): the focused item's +0x10 text after 1 s, in a box
(0x417d50 fill 0xa0ffff, 0x417dc0 border 0x404040, both with alpha (rest − 1) × 255), 20 high, at the mouse
(+0x110 + 4, +0x114 + 12), moved left to stay inside 800.

## The main menu (`UI_BuildMenus` 0x42b950)

Six type-9 buttons, flags 0x4000, white, minimum width 200, centred at x 400, handler `M_MainMenuEvent` (0x42b7c0):

| Id | Label | y | Activated |
|---|---|---|---|
| 1 | " Start Game " | 230 | 0x42d8b0, then that menu pushed |
| 2 | " Top Scores " | 275 | 0x42e0d0, pushed; 0x21142f8 \|= 2 |
| 3 | " Options " | 320 | 0x42cd30 |
| 4 | " Information " | 365 | 0x42a880 |
| 7 | " Credits " | 410 | 0x423d90, pushed |
| 5 | " Quit " | 455 | 0x428090 (a confirmation), pushed |

Id 6 (not in this menu: the confirmation's yes) quits: 0x422760 (the sound), 0x405860, 0x410fb0, 0x405c80. The menu's
draw handler 0x42b8c0 and 0x42b890 are set on another record (0x21129c0 / 0x21129c4). `UI_BuildMenus` ends with
0x422cb0: **the other menus** (to read: start game, top scores, options, information, credits, quit, the
in-game ones: pause, end of level 0x4234b0, game over 0x2111ac0).

## To build (next)

1. Read the assembly of 0x423f00 / 0x425d50 / 0x417b60 (the UI texture, the label's place and colours), the input
   (`UI_ItemAtMouse` 0x42acf0, the click / key handling: find the callers of the handler with event 1), 0x426230
   (the tooltip text).
2. `game/Menus`: the stack, records, `UI_Frame` / `UI_DrawMenu` on the HUD's 2D layer (`LevelRenderer::draw2D`, the
   same 800 × 600 space and font), the text button; the main menu over the intermission level (`intro1` / `intro2` by
   `rand() & 1`, as `G_Init`), Start Game → the start-game menu.
3. Then each submenu, the options (with Hanatoka's own options drawn the same way: user decision 2026-10-19), the
   in-game menus.
