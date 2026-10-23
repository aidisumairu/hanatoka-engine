# The menus (AirStrike 3D II)

Reverse engineered from `AirStrike3D II.exe` 2.51 (addresses in [../re/airstrike-3d-ii.md](../re/airstrike-3d-ii.md)).
2026-10-23: the framework, the main menu and the text button read. 2026-10-24: the draw calls' arguments read in the
assembly, the input (0x415d20), UI_Init; **built** (`game/Menus`): the stack, the text button, the main menu with its
backdrop and handler, the drawn cursor, the mouse and keys; AirStrike 3D II only (`AirStrikeTitle::mMenus`: Gulf
Thunder's `interface.tga` is laid out differently, its menus to read). 2026-10-24 (later): the quit confirmation, the
text label (type 0) and the dialog panel (0x426ae0) read and built.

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

**The text button.** Setup (0x423e40): the label's width w (glyph table, `{` `}` not counted); flag 0x20000 (no
focus sound); the box w + 46 wide (the minimum +0x5c instead of w when larger), 30 high, placed by 0x42ad40 (flag
0x4000: x ± half, else 0x2000 right-aligned at x, else from x). Draw (0x423f00): the slide (+0x58) up 4 a second while
shown, down while hidden; y = 600 − (600 − item y) × slide; white; from `gfx\ui\interface.tga` (0x2111abc) through
0x417b60 (texture EDX; x, y, w, h, texel u, v; the UVs over the texture's size, v from the top): left 23 × 30 at (18, 79),
middles min(40, left) wide at (41, 79) across w, right 23 × 30 at (80, 79), all blend 1; the label (0x425d50, flags
0x4000: centred) at ((left + right) / 2, y + 7) in 0xAABBGGRR grey 0x404040 (disabled), orange 0xff00a0ff (focused),
white 0xffffffff (flag 0x10000) or green 0xff00b000; then white, four 26 × 15 at (left + 25, y + 21) and
(left + w − 6, y + 21) from texel (0, 230), at y − 5 from (0, 215).

**The text label** (type 0): set up by `UI_AddItem` itself, 10 × the label's length (bytes, not glyphs) wide and 16
high, placed by 0x42ad40; drawn (0x423e00) only once the menu's fade reaches 1: the label through 0x425d50 with the
item's own flags (so 0x4000 centres it, 0x10000 reads the markup) at its x, y, grey 0x404040 when disabled, orange
0xff00a0ff when focused, else green 0xff00b000. No focus-sound flag: the mouse focusing it plays menu2.

**The label call** (0x425d50: text EAX, flags ECX, x, y, colour): 0x4000 centres on x, 0x2000 right-aligns, 0x10000
reads `{` (white) and `}` (back to the colour); additive 30 × 15 cells of `font.tga`.

**The 2D calls**: 0x417b60 (a texel rectangle), 0x4179f0 (UVs, blend, angle), 0x417c60 (a picture at the texture's
size), 0x417a90 (two textures: `logo.tga` and `clouds.tga` fixed, two UV rectangles, the second stage's op +0x50 = 2,
an angle). `R_Draw2DQuad` (0x42e1c0) turns an angled record about its centre; with a second texture 0x435bf0 sets stage 0
texture × diffuse (alpha too) and stage 1 the second texture over the current by +0x50 (1 blend by its alpha, 2 add,
3 modulate, else select), alpha modulated, its own coordinates.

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

Id 6 (not in this menu: the confirmation's yes) quits: 0x422760 (the sound), 0x405860, 0x410fb0, 0x405c80. The main
menu's record is 0x21128a0: its frame handler +0x120 = 0x42b8c0, its key handler +0x124 = 0x42b890 (Escape and the right
button ignored, the rest to the default). `UI_BuildMenus` ends with 0x422cb0: **the other menus** (to read: start game,
top scores, options, information, credits, quit, the in-game ones: pause 0x42aa20, end of level 0x4234b0, game over
0x2111ac0).

**The main menu's frame** (0x42b8c0): 0x422eb0 (a list of extra images, 0x2219314: not built), the backdrop 0x42b610,
`UI_DrawMenu`, then two grey (0x808080) texts at (20, 580) and (780, 580) when 0x22192b8 / 0x22192d4 are set (not
built). The backdrop, clock c (0x2219184, half speed): white; `glow.tga` at (124, 0) added (blend 2);
s = 15 + 15 sin(c + 0.2): `two3.tga` at (580 − s, −s), 2s + 128 square, blend 1, turned sin(2c) × 15 + 20 degrees;
c += dt / 2; `logo.tga` 512 × 128 at (124, 0), blend 1, with `clouds.tga` added on stage 1 at u 0.1c … 0.1c + 2.

**UI_Init** (0x42b1f0): the cursor scale 800 / the display's width (0x5432bc, both axes); `gfx\ui\font.tga`,
`font_alpha.tga`, `gfx\logo\logo.tga`, `glow.tga`, `two3.tga`, `clouds.tga`, `gfx\ui\interface.tga`,
`gfx\ui\snow.tga` (one level); `sounds\menu1.wav` (0x2111a24, an activation) and `menu2.wav` (0x2111d2c, a mouse
focus). `UI_Frame`'s drawn cursor (system cursor setting 0x49f904 off): white, `cursor_1` (0x5432b0) blend 1 and
`cursor_2` (0x5432b4) blend 2 at the mouse − (4, 2). Its fade rises twice a frame unless closing (8 a second: kept).

## The dialog panel (0x426ae0)

Arguments x, y, w, h, the fade (stack) and the title (EDI, null for none). The UVs are the texel ÷ 256 (written out
here in texels of `interface.tga`; blend 1 unless said):

- Two `rand()` / 32767 first (r1, r2), then the fade f clamped to 0 … 1. The frame's top T = (int)(y × f) and bottom
  y + h + (1 − f)(600 − (y + h)), its height H = (int)(bottom − T): it closes in from the screen's top and bottom.
- White. `snow.tga` (0x211154c, one mip level) multiplied in (blend 3): x, centre − f·H / 2 (centre y + h / 2), w ×
  f·H, UVs (r1, r2) … (r1 + w / 256, r2 + f·H / 256): a flickering static, a repeat per 256 pixels.
- White. The top at T − 15, 28 high: a corner at x − 4 (title: 67 wide from (9, 219); none: 20 wide), middles from
  (76, 219) at most 111 wide across w − 120 (none: w − 32), a corner (title: 61 wide from (187, 219); none: 20 from
  (228, 219)). The bottom at T − 13 + H, 31 high: corners 67 wide from (9, 183) at x − 4 and 61 from (187, 183) at
  x + w − 57, middles from (76, 183) across w − 120 from x + 63.
- The cables, 9 wide from texel column (0, 174 − length … 174), pieces at most 90 long, at x + 46 and x + w − 50: with a
  title, up from the frame over the T pixels above (the left one ending at T − 40, the tab's top + 7; the right at
  T − 15); always down from 582 − T − H to the screen's bottom.
- With a title: its tab at (x − 4, T − 47), 39 high: a start 65 wide from (105, 37), middles from (170, 37) at most 64
  wide across the title's glyph width tw, an end 15 wide from (234, 37); the title centred at
  x + 1 + (tw + 65) / 2 (truncated), y T − 35, orange; then the colour white (0x417970).

## The quit confirmation (0x428090)

The menu 0x2111390: two type-0 labels, centred, " YES " (id 1) at (300, 330) and " NO " (id 2) at (500, 330), the
handler 0x427fb0 (event 1 only): YES, while a level runs (0x2219144: also under the menus' background level), ends it
(0x40e660: the sounds stopped, the level freed …), frees the object types (0x421ce0) and writes `game.bin` (0x406c70),
then posts WM_CLOSE to the window; NO pops the menu. No key handler (the default: Escape and the right button pop).
Its frame (0x428000): white; once faded in, "Are you sure you want to quit?" centred at (400, 250), green;
`UI_DrawMenu`; the panel at (210, 230) 380 × 160 with the fade and "Confirm Exit"; then the main menu's backdrop
(0x42b610) last, over it all.

## The start-game menu (0x42d8b0, read in part)

The menu 0x21137a0 (its count reset, frame handler +0x120 0x42d840), five items: a type 5 at (190, 200) 420 × 144
listing the entries of 0x49df60 (0x21 bytes each, 0x40d410 on their name: likely the profiles; the list 0x22194f0);
"Difficulty:" (type 6, id 3, y 375, the values from 0x49e6d8: "Very Easy" …; its value from 0x49ddf4 when 1 … 17) and
"Game mode:" (type 6, id 4, y 405, from 0x49e6f0: "Single Player" …; its value 0x2219145), both flags 0x2100 at x 400;
a type 8 at (324, 304); " Back " (type 9, id 1, x 40) and " Next " (type 9, id 2, x 645), y 520, +0x24 0xffffff. Item
handler 0x42d7b0 on Game mode, Back and Next.
To read: types 5, 6 and 8 (setup and draw), the handlers, the menu Next opens.

## Input (the window procedure 0x415d20)

While the game runs (0x2219144): mouse move → 0x411390 (the position × the scale, then `UI_UpdateFocus`: the item
under the mouse (not disabled, edges inclusive; none: +0x108 = −1, the focus kept) becomes hovered (timer reset) and
focused, menu2 played unless it has 0x20000, the old item told event 3, the new event 2). Left button: the menu's key
handler with 200 (or, without one, the focused item's type action / handler event 1 with menu1). Right button: the key
handler with 201, else `UI_PopMenu`. Keys (WM_KEYDOWN → 0x4110f0): a menu takes them first (0x42ab90: the key handler or
the default 0x42af60); else Escape pauses and opens the pause menu (0x42aa20), P / Pause pause (0x410cb0), F5 / F6
the effects volume ∓ 0.1, F7 / F8 the music's, F9 cycles 0x49db68 (0 … 3), and the bindings.

**The default key handler** (0x42af60): Escape / 201 pop; nothing focused: Tab, Up, Down (and 0xf3 / 0xf4) focus the
first enabled item (0x42ae90); a focused item's type keys (lists: editing; 6: cycle; 7, 8: theirs); then Tab / Down /
Up step the focus round the ends past disabled items; Return activates the focused item with menu1; the left button
(200 / 0xcb) activates **the focused item** when the mouse is over any item, with menu1.

## Built (2026-10-24) and next

Later the same day: the quit confirmation (`Menus::Kind::QuitConfirm`, the panel `Menus::drawPanel`, the text label);
YES asks the game to quit (**shortcut**: no `game.bin` is written, nothing of it is built), NO pops.


`game/Menus` (the stack, push / pop, `UI_UpdateFocus`, the default keys, `UI_Frame`, the text button, the main menu and
its backdrop, the drawn cursor), `Layer2D` (the HUD's drawing calls shared; the label flags), `Quad2D` with the texel
rectangle, the second texture and the angle (`LevelRenderer::draw2D`). `AirStrikeGame`: without `-level`, `G_Init`'s
background level (intro1 / intro2 by `rand() & 1`, the C runtime seeded as `Sys_Init`) under the main menu; the mouse
over the window into 800 × 600 per axis (the original: one factor, 800 / width), key presses without repeat; Start
Game starts the first level (**shortcut**: the start-game menu 0x42d8b0 not read), Quit quits (**shortcut**: the
confirmation 0x428090 skipped); the other four log that they aren't built.

Next: the start-game menu (above: types 5, 6, 8 and its handlers), options (Hanatoka's own options drawn
the same way: user decision 2026-10-19), top scores (game.bin), information, credits; the other item types; the pause
menu (Escape in play), end of level, game over; the tooltips; Gulf Thunder's and AirStrike 3D's menus.
