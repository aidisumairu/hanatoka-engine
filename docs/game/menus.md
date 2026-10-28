# The menus (AirStrike 3D II; Gulf Thunder's and AirStrike 3D's at the end)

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

**The version and copyright** (0x42b8c0 after the items; AirStrike 3D 0x429ec0, Gulf Thunder 0x42a180, the same):
Settings.xml's `Info` ([../formats/settings-xml.md](../formats/settings-xml.md)), the version at (20, 580), the copyright
right-aligned at (780, 580), grey 0x808080. Hanatoka's (user decision, 2026-10-25): under the version "Hanatoka v1.0.0"
(the engine's) and "Hanatoka <the game's name> v<its repo's version>", under the copyright "2026 aidisumairu"
(AirStrike 3D's copyright "Copyright 2003-2007 DivoGames" instead of its file's GameTonic line, user decision); each
column 16 apart, its last line at 580 (`Menus::setInfoText`, `drawInfoText`); with a wider image (Aspect Ratio)
the version column at its bottom left corner and the copyright at its bottom right (user, 2026-10-28).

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

## More item types

**Type 2, an image** (setup: 0x42ad40 with the width +0x54 and height +0x58): drawn by `UI_DrawMenu` whatever the fade:
the colour grey 0x808080 (disabled), orange 0xff00a0ff (focused) or green 0xff00b000, alpha 1 (0x417970), then
0x4179f0 with the texture +0x4c at x, y, +0x54 × +0x58, UVs +0x5c … +0x68, blend 1. No focus-sound flag.

**Type 5, a list** (setup 0x424800: flag 0x20000; +0x50 the entry count, entries 8 bytes at +0x4c {text, enabled byte},
ended by a null text; +0x54 the rows shown, (height − 4) / 20; +0x58 the selection, +0x5c the first row shown; the box
x … x + w, y … y + h, w, h at +0x1c / +0x20). Draw (0x424bb0, once faded in): an outline (0x417dc0: x, y, w, h,
0x5000ff00, blend 1); the scrollbar from `interface.tga` texels at x + w − 18, all 15 wide, blend 1, coloured
(0, 0.690196, 0, 1) or orange (0xff00a0ff) while the mouse is over that arrow: the up arrow at y + 3 from (153, 113), 15 high (orange
for the mouse in x + w − 18 … x + w − 3, y + 3 … y + 18); the track from y + 21 over h − 42 in pieces at most 15 high
from (153, 138); the thumb 6 high from (153, 130) at y + 21 + (int)((h − 48) × first / (count − rows)); the down arrow
at y + h − 19 from (153, 154) (orange for the mouse in … , y + h − 18 … y + h − 3). Then the rows shown, 20 apart: the
selected one on a fill (x + 4, y + 3 + 20 r, w − 25, 18; (0, 0.376, 0, 0.502), blend 1) in orange, a disabled entry
grey 0x808080, else green, the text at (x + 10, y + 4 + 20 r) (0x425d50, no flags). Keys (0x4248a0): Tab focuses the
first item (0x42ae90); Page Up / Down a page; Home / End the ends; Up / Down (and 0xf3 / 0xf4) one entry; the left button
(200): over the scrollbar column, the arrows step and the track sets the first row from the mouse (0x424870); else
the row under the mouse (x + 4 … x + w − 23, 20 high from y + 4) is selected if enabled. Then the selection steps back
past disabled entries and the first row follows it. No handler call, and Return doesn't activate it.

**Type 6, a cycler** (setup 0x425020: flag 0x20000; +0x50 the value count from the text array +0x4c; the box from
x − label width − 16 to x + 16 + the widest value, 16 high). Draw (0x425250, once faded in): the value +0x54 clamped to
0 … count − 1; the label at x − 10 with the item's flags (0x2000: right-aligned) and the value at x + 10 (flags 0x100),
in the label colours (grey / orange / green). Keys (0x425100): Return, Right, the left button (200 / 0xcb) and 0xf0 the
next value, Left, 0xef and 0xf1 the previous one, both round the ends; **every key**, the others too, then calls the
item's handler with event 1 and stops there: a focused cycler keeps Tab / Up / Down (a quirk, kept).

**Type 8** (setup 0x4252d0, draw 0x4254b0, keys 0x4253c0): a 5 × 2 grid of helicopters (72 apart, 64 squares), the
locked ones dimmed; filled by the start-game menu but never added in 2.51 (dead): not built.

**Type 3, a text field** (`UI_AddItem`: the box x … x + width (+0x1c), y … y + 16; the text +0x4c, at most 63
characters, empty; the cursor +0x8c 0; +0x90 overwrite). Keys (0x427630, from the default handler, which stops there:
it keeps Tab / Up / Down): Backspace the character before the cursor, Delete the one at it, Home / End / Left / Right
the cursor, Insert toggles overwrite, Return the handler (event 1). Characters (WM_CHAR → 0x4110a0 → 0x427860, for the
top menu's focused type 3): 0x20 … 0x7f while the cursor is under 63 and the text (glyph widths, `{` `}` not counted)
narrower than the width − 20: appended at the end, else overwritten or inserted at the cursor, which moves on. Draw
(0x427940, once faded in): a fill (left − 2, top, w + 4, h) 0x80006000 blend 1; the text white at (x, y); focused,
not disabled, every other quarter second (0x49f91c ÷ 250 odd) "_" in the digits (0x4263e0, scale 1) at x + the width
of the text before the cursor (0x425d00). **Shortcut** (Hanatoka): the characters from the virtual keys (letters, Shift
for capitals, digits, space), not the layout's.

**The name entry** (0x414610, after Game Over's Quit and the game's end's Continue, once the main menu is up): not
co-op (0x2219145), player 1's saved score (0x20c5c10) has a place among the 15 (before the first entry it isn't below):
the menu 0x2112cf0 built (0x42bcd0) and pushed, its field focused. Items: a type 3 field (id 2) at (275, 285), 250
wide; "  Ok  " (type 9, id 1, centred at (400, 520)); both with the handler 0x42bc10: Ok or Return pops it, then
0x4146c0 with the name. Keys (0x42bc40): Escape and the right button ignored, the rest the default. Frame (0x42bc70):
white, the panel (210, 220, 380 × 160, "Enter Your Name"), `UI_DrawMenu`. 0x4146c0: the entry {name (32 bytes), the
score, the rank: 0 with the cheat flag 0x2219146, else 0x4145d0's on the saved rating (0x20c5c14) × the rank factor
0x49dee4} inserted at its place (the rest moved down, the 15th dropped), Top Scores built and pushed; with a place and
a rank above 0, 0x49cbc0 = the place and Post Scores (id 2) focused (never shown). **Built (2026-10-24)**: the progress
written at once.

## The progress (G_LoadBin 0x4069e0, G_SaveBin 0x406c70)

`game.bin` in the game's folder: a float 1.0 version and a 256-byte random key (0x108 bytes), 0x574 bytes (a CRC-16 of
the rest, then the top scores, the helicopters and the levels, XORed with the key), 0x20 bytes (the last game: its
level 0x49ddf4, …, with its own CRC). Restored: the top scores (0x49db78: 15 × {name 32 bytes, score, level}), the
helicopters (0x49ddf8: 6 × {open byte, object name 32}) and the levels (0x49df60: 18 × {open byte, id 32}), the last
game's level (0x49ddf4, −1 none) and its player records. The executable's defaults: `player_1` open (`player_2`,
`player_4`, `player_6`, `player_5`, `player_3` locked, in that order), `mission1` and `mission2` open (to
`mission18`), the scores "Divo Master" 1,000,000 (level 6) down to "Linda" 30,000. The helicopters' names (0x49cbec):
Green Viper, Sky Keeper, Steel Falcon, Venomous Thorn, DG 17-F, Lava Hammer.

## The start-game menu (0x42d8b0)

The menu 0x21137a0 (frame 0x42d840), five items (a sixth record, type 8 at (324, 304), is filled but not added):
- a list (type 5) at (190, 200) 420 × 144 of the 18 levels: their names from the level list (0x40d410 on the id,
  +0x10), enabled when open; selected: the last game's level (0x49ddf4) when 1 … 17, else the first;
- "Difficulty:" (type 6, id 3) at (400, 375), flags 0x2100: "Very Easy", "Easy", "Normal", "Hard", "Nightmare" (0x49e6d8),
  Normal (2) at first;
- "Game mode:" (type 6, id 4) at (400, 405), flags 0x2100: "Single Player", "Cooperative" (0x49e6f0), from 0x2219145;
- " Back " (type 9, id 1) at (40, 520) and " Next " (type 9, id 2) at (645, 520), white labels.

Its frame (0x42d840): white, `UI_DrawMenu`, the panel (150, 180, 500 × 270, "Start Game"), the main backdrop. Its items'
handler (0x42d7b0, event 1): Back pops; Game mode sets co-op (0x2219145) from its value; Next: the difficulty
(0x49ded4) from its cycler, the start level (0x2219140) the list's selection, co-op and the player count (0x49ded0, 1
or 2) from Game mode, then 0x4297d0 with AL 0 (not in a game): `gfx\ui\grid.tga` registered (0x2110e44), Choose
Helicopter built (0x429530) and pushed.

## Choose Helicopter (0x429530)

The menu 0x2111f90 (frame 0x4291f0), items in this order: a right arrow (type 2, id 6) at (600, 278) 16 × 40 from
interface.tga UVs (0.5078, 0.4023) … (0.5703, 0.5586); a left arrow (type 2, id 7) at (180, 278) 20 × 44 from
(0.4297, 0.4023) … (0.4922, 0.5586); the start button (type 9, id 1, in a game id 8) right-aligned (0x2000) at
(760, 520): " Accept " in a game, " Continue " when the start level is the last game's (and above 0), else " Start ";
" Back " (type 9, id 2) at (40, 520), not in a game; in co-op "Player:" (type 6, id 5) at (400, 435), flags 0x2100,
"Player 1" / "Player 2" (0x49e678; its value picks whose helicopter is shown, 0x2110dac). Then whether each player's
helicopter is locked (0x49cbe8 / 0x49cbe9) and the preview made (0x428f10: the shown player's helicopter type spawned
as an entity 0x2219178, at 0x221914c).

Its frame (0x4291f0): the preview's camera from the menu clock (5 sin(2 clock) + 100) and a turn (0x221917c, 60 degrees
a second); once faded in: the grid (0x4290c0: colour (0, 0.376, 0, 1), grid.tga texels from (0, 0) added (blend 2) in
120 × 120 tiles over x 210 … 591, y 190 … 421), the 2D records drawn so far flushed (0x4309b0), then for a locked
helicopter `gfx\ui\helicna.tga` at (272, 241) and "NOT AVAILABLE" centred at (400, 300) in red, else the helicopter
drawn in 3D (0x4079c0, **not read yet**); its name (0x49cbec) at (220, 200) green; "Speed:" (220, 378) and "Armor:"
(220, 398) green; outlines (300, 381) and (300, 401), 280 × 10, 0x6000ff00; bars over them, speed × 280 / 1.5 and max
health × 280 / 800 wide (the entity's +0xe0 and +0x70), same colour; the start button disabled while a shown helicopter
is locked (either in co-op); white, `UI_DrawMenu`. Always: the panel (160, 160, 480 × 290, co-op 310, "Choose
Helicopter"), the main backdrop. Handler (0x428fb0, event 1): 1 starts (0x40e660 ends the background level, every menu
popped, the level record of the start level's id, 0x410dc0 starts the game); 2 pops; 5 the shown player from the
cycler; 6 / 7 the shown player's helicopter + 1 / − 1 of 6, its lock and preview updated; 8 pops.

## Credits (0x423d90)

The menu 0x2110e48 (frame 0x423ca0): " Back " (type 9, id 1, label padded "  Back  ") at (50, 520), handler 0x429800
(id 1 pops). Its frame: 21 lines (the blank ones a space) centred at x 400 from y 120, 18 apart, orange with the markup (flags 0x14000):
"PROJECT LEADER", "{Dmitry Zakharov}", " ", "PROGRAMMING", "{Anton Petrov}", " ", "3D MODELING & LEVEL DESIGN",
"{Evgeny Yakhin}", "{Anton Vakhlachev}", " ", "2D ART & TEXTURING", "{Ilya Borisov}", " ", "ADDITIONAL ART",
"{Evgeny Khlunev}", " ", "MUSIC", "{Alexander Khomutovskiy}", " ", "SOUND EFFECTS", "{Konstantin Elgazin}"; then
`UI_DrawMenu`, the main backdrop.

## Top Scores (0x42e0d0)

The menu 0x21141c8 (frame 0x42deb0, items 0x42de60): " Back " (type 9, id 1) at (30, 520); " Post Scores " (id 2,
centred at (400, 520), posted online by 0x414080) only with 0x2219248, which only the online module's init clears: never
shown (and disabled by the main menu's id 2). Frame: white; once faded in a bar (130, 180, 540 × 20, 0x80006000,
blend 1), the header in orange at y 182 ("#" x 138, "Name" 168, "Score" 393, "Rank" 533), the 15 scores from y 204, 18
apart: the place (%i) orange at 138, the name green at 168, the score in digits (0x4263e0, scale 1) at 393, the rank
by the score's level (0x49cba4: Cheater, Rookie, Junior Pilot, Pilot, Master Pilot, Berserker, Elite) green at 533; then
`UI_DrawMenu`, the panel (120, 170, 560 × 318, "Top Scores"), the main backdrop. Built (2026-10-24), without Post Scores.

## Information (0x42a880)

The menu 0x21121e8 (frame 0x42a6e0, keys 0x429820: Page Up and Left a page back, Page Down and Right a page on, round,
on the cycler's value (+0x54 of 0x21120b8, its count +0x50); the rest default): "Page:" (type 6, flags 0x2100, (400,
520), "1 of 8" … "8 of 8", 0x49e684), "  Back  " (type 9, id 1, (50, 520), handler 0x429800: pops); weapons.tga,
missiles.tga, items.tga registered (0x211109c, 0x211125c, 0x2111004). Its frame: the colour white, the page's draw by
the cycler's value (0x429890, 0x429950, 0x429bd0, 0x429df0, 0x429f60, 0x42a1e0, 0x42a2e0, 0x42a550: overview, primary
weapons 1 … 3, missiles 1 … 2, items 1 … 2), "PgUp - Previous Page" (570, 520) and "PgDown - Next Page" (570, 540) grey,
`UI_DrawMenu`, the main backdrop (no panel). **Hanatoka's** (user decision, 2026-10-24): Left / Right only (the pad's
d-pad and stick as those; Page Up / Down and LB / RB do nothing), the hints "Left - Previous Page" / "Right - Next Page". **Each page**: its title white at (60, 120); its lines (string addresses in
the code, " " 0x48b728 the blank ones) orange from y 184, 18 apart, the overview's at x 60 without flags, the others' at
140 with the markup (0x10000: the `{names}` white); then the pictures, white, 66 × 35 at x 60 through 0x4179f0 (the
sheet, y, UVs, blend 1 or 2; the table in `Menus.cpp`). **Built (2026-10-24, user decision: the text read from the
player's executable)**; without a readable copy the main menu's button is left out (Credits and Quit a row up).

## Options (0x42cd30)

0x42bda0 and 0x42bfa0 (the display's resolutions "%dx%d" and refresh rates "%d Hz", with "default"), then 0x42c8d0
builds the menu 0x2113240 (frame 0x42c860: 0x42c560, white, `UI_DrawMenu`, the panel (210, 180, 380 × 290,
" Options "), the main backdrop; items' handler 0x42c700), at x 400 (flags 0x2100):
"Resolution:" (type 6, y 200), "Refresh rate:" (6, 220), "Color Depth:" (6, 240: "Default", "16 bit", "32 bit"),
"Fullscreen:" (6, 260: "Off", "On"), "Brightness:" (type 7, id 3, 280), "Sound Volume:" (7, id 4, 320), "Music Volume:"
(7, id 5, 340), "3D Sound:" (6, 360: Off / On), "Camera:" (6, 400: "Low Pitch", "Default", "High Pitch", "Top-Down"),
"Mouse Control:" (6, id 8, 440: Off / On) (added in this order, the gaps at 300, 380 and 420 left empty; with 0x54329a clear Resolution and Refresh rate get
disabled, Color Depth, Fullscreen and 3D Sound flags 0x2102; then 0x42c3d0 sets the values; Apply's handler 0x42c4a0),
" Configure Controls " (type 9, centred at 400, y 520) and "  Back  " (type 9, id 1, (50, 520)), " Apply " (type 9,
(620, 520)). The values (0x42c3d0): Resolution and Refresh rate the display's (0x42c270 on 0x49f874; 0x49f870), Color Depth the
setting's bits ÷ 16 (0x49f880), Fullscreen 0x49f88c, 3D Sound 0x49f8cc, Camera 0x49db68 (the camera mode F9 cycles),
Mouse Control 0x49f908; the sliders: Brightness the gamma 0x49f898 × 10, Sound and Music the volumes (0x49f8d0,
0x49f8d4) × (max − min) + min. The items' handler (0x42c700, event 1, by id): 1 pops (Back); 2 Configure Controls
(0x423ac0 builds the menu 0x2110698, pushed); 3 Brightness: the gamma = value ÷ 10 (0x49f898, 0x49cb98); 4 / 5 the
sound / music volume = (value − min) ÷ (max − min), applied at once (0x4224f0); 6 Camera: 0x49db68 = its value;
8 Mouse Control: 0x49f908 = its value, the buttons rebound (0x42c690 three times: the action bits 1, 2, 4 to Mouse 1 … 3,
0xc8 … 0xca, or with it off to the joystick's 0xcb … 0xcd); 7 nothing. The display rows and 3D Sound wait for Apply
(0x42c4a0: the display rows kept, then the video restarted, 0x405b40). The frame's update (0x42c560): Apply's flags
|= 6 (hidden, so it sinks, and disabled) unless a display row differs from the setting; Color Depth disabled while
windowed; the refresh rates rebuilt for another resolution. **Type 7, a slider** (setup 0x424300: flag 0x20000; the step +0x58, 1 when 0; the minimum +0x4c (0) and maximum +0x50 (10), the value
a float at +0x54 (set from the minimum, then by 0x42c3d0); the box from x − 10 × the label's length − 10 to x + 138, 16 high; draw 0x4245a0: the label at x − 10 (orange focused, else
green: never grey), the track interface.tga (107, 156) 128 × 11 at (x + 8, y + 3) in that colour, the value clamped, the
knob (239, 154) 6 × 15 at (x + 5 + 128 × (value − min) ÷ (max − min), y + 1) orange / green, once faded in (focused, the
colour then left pulsing). Keys 0x424370: Return, Right, 0xf2 a step up, Left, 0xf1 a step down, clamped; the left
button (200): past x + 136 the maximum, before x + 8 the minimum, else (mouse x − x − 8) ÷ 128 of the range, dragged
(+0x5c) when it lands on the knob (16 wide); every key then calls the handler and the default keys go on. The drag:
`UI_UpdateFocus` (0x42ac98) with the focused slider still under the mouse clicks again; off it, or the left button up
(0x415d20), it ends). User decision (2026-10-24): the display rows mean Hanatoka's (Resolution the window size,
Refresh rate the frame-rate cap, Fullscreen borderless), Color Depth goes, Hanatoka's own options are extra rows.
**Hanatoka's Options** (user, 2026-10-24): **three tabs** on one panel ((190, 165) 420 × 320, Configure Controls'
size), the tabs' names on the panel's title tab (the shown one orange, the others green, white under the mouse; the
mouse clicks them; Left / Right from the keyboard unless the focused row is a cycler or slider, LB / RB from the pad,
Page Up / Down too), no "Options" title (user decision, 2026-10-24: cleaner); Back at (50, 520) leaves from any tab. **General**
(user decision 2026-10-26: the launcher's Video Setup rows in it): Renderer, Resolution (greyed while the Fullscreen
row is On: the display's size then), Aspect Ratio (Hanatoka's Widescreen, user 2026-10-26: 4:3 by default, 16:9,
Auto the window's shape; at once; id 24, settings.json Game.AspectRatio), Render Scale (Hanatoka's, user 2026-10-26: 50 … 100 % in tens, 100 by default,
at once: the image that share of the window's 4:3, scaled up; id 21, settings.json Game.RenderScale), "FPS Limit:" ("60 fps" …
"Unlocked"), Fullscreen, VSync, Brightness, Texture Filter (Bilinear / Trilinear / Anisotropic), Screen Filter (Pixel Art /
Nearest / Linear), Screen Shader (None / Scanlines / CRT / Scale2x), Sound / Music Volume, 3D Sound, Camera, System
Cursor, Show FPS: 20 apart from y 200 (the original's gaps gone; AirStrike 3D's 25 higher), **12 shown, the rest
scrolled** (`Menu::mScroll`, items' `mRow`; the rows outside not drawn and not under the mouse): a scroller (Hanatoka's
item type 10: a list's scrollbar alone, `drawScrollbar` shared with type 5, in each look) at the panel's right (II's and
Gulf Thunder's x 580 … 598, AirStrike 3D's its box's right less 6), its arrows a row, its track the rows from the
mouse; the keys' focus scrolls the focused row in (Tab / Up / Down step off a cycler there, unlike the original's
cyclers elsewhere); the wheel 3 rows a notch. The display rows and 3D Sound wait for Apply (620, 520); VSync, the
filters, the shader, System Cursor and Show FPS apply at once (Screen Filter Nearest also samples the 2D layer
nearest: rendering.md, the 2D layer). The mouse is mapped into 800 × 600 over the rectangle the presentation draws
the image in (`gpu::computeGameRect`: Fit, Integer's borders, Stretch), in the window's pixels. Ids: VSync 14, Texture Filter 15, Screen Filter 16,
Screen Shader 17, System Cursor 18, Show FPS 19, the display rows 40 … 44, the scroller 45. Their meanings (read
2026-10-26): **Texture Filter** config.ini's `[Graphics] TextureFilter`, 0 by default in all three: II's `R_DeviceDefaults`
(0x42f620) sets each stage's mip filter point for 0, linear for 1; AirStrike 3D's `R_UploadTexture` (0x418a20)
GL_LINEAR_MIPMAP_NEAREST for 0, GL_LINEAR_MIPMAP_LINEAR for 1 (0x1fa9254, read at 0x41cef0); Anisotropic is
Hanatoka's (trilinear at the backend's highest, 16 at most). **System Cursor** `[System] UseSystemMouse` (II 0x49f904,
AirStrike 3D 0x1fa9294): read only by the window's set-up (0x415a43) and `UI_Frame` (the OS's cursor over the menus,
the drawn one skipped). **Show FPS** `[Debug] ShowFPS` (II 0x49f8d8, AirStrike 3D 0x1fa9268): II's `HUD_DrawStats`
(0x40aa40, in G_Frame after the HUD and the fade, so the menus too) counts frames over half a second of frame time
(0x40a9e0: twice the count) and draws "FPS: %3i" at (20, 200) white; AirStrike 3D's (in `R_RenderView` 0x40e0d0,
not for a models-only view) the same count, "FPS:" at (20, 200) and the number at (150, 200). **VSync**
`[Display] WaitVSync` (0 by default; Hanatoka's settings.json `Window.VSync`, on by default). **Enhancements**: Button Labels (200), Trigger Fire
Rate (220: Off / Primary / Missile / Both), "Fix Missing HUD" (240, the sequels': Mirrored Panels, renamed by the user
2026-10-25; on by default, user 2026-10-25; the HUD's mirrored panels drawn, hud.md) or in AirStrike 3D Analog Movement (240, off by default; hud.md, its input), Mouse Movement (260: Original / the
other games' steering, AirStrike 3D's "AirStrike 3D II", the sequels' "AirStrike 3D"; user 2026-10-26; hud.md, its
input) and Weapon Switching (280: Hold to Scroll, the originals' (a held key sent each frame; Hanatoka's at 60 a second at
any frame rate, user 2026-10-26), or Press to Switch, one weapon, missile or item per press; user 2026-10-26). **Controls**:
Configure Controls (below), its Device as a button at (400,
520). Mouse Control is gone: Configure Controls' Mouse & Keyboard device replaces it. Each tab is its own menu (`Kind::
Options`, `Enhancements`, `Controls`); a tab replaces the stack's top, already faded in.

## Configure Controls (0x423ac0)

The menu 0x2110698 (frame 0x423a00, key handler 0x423930; controlsh_0 … 2.tga registered, not drawn): "Controls Set:"
(type 6, id 2, (400, 180), "Player 1" / "Player 2"; handler 0x4238c0: Back pops, the set shows that player's bindings);
a row per entry of 0x49d080 (20 bytes: name, slot 1 … 10, the two keys shown, the item): Primary Attack, Switch Weapon,
-, Missile Attack, Switch Missiles, -, Use Item, Switch Item, -, Move Forward, Move Backward, Move Left, Move Right ("-"
leaves 20 pixels) from y 210, 20 apart: type 0, flags 0x22100, id the entry's index, x 400, the box x ± 180,
y − 2 … y + 18, handler 0x4236b0 (event 1: capture), draw 0x4236d0 (whatever the fade: grey disabled; focused on a
0x80006000 fill (left − 2, top, w + 4, h) in orange; else green; the name right-aligned at x − 8 (flags 0x2100), the
first key's name at x + 8 (0x1100), " or " and the second after it when both are set; capturing, "=" at x − 5 every
other quarter second); " Back " (type 9, id 1, (50, 520)). Frame: `UI_DrawMenu`, the panel (190, 165, 420 × 320,
"Configure Controls"), an outline (200, 205, 400 × 270, 0x5000ff00), the main backdrop. Capture (0x423630): every row
and Back disabled but the focused row. Keys (0x423930): not capturing, Backspace and Delete clear the focused row (its
first key −1), the rest go to the default handler; capturing, Escape stops; another key is cleared from every row
**shown** (the bindings keep it until the set is shown again: a quirk) and becomes the focused row's first key, the old
first its second, in the bindings too (the focused item's id picks the row: Back's 1 is Switch Weapon's, a quirk). Key
names (0x423560): "???" none, digits and letters, NumPad%i, F%i, Joy%i (0xcf …), the table 0x49d198 (BACKSPACE, TAB,
ENTER, SHIFT, CTRL, …, Mouse 1 … 3 at 200 … 202, joy1 … joy4, joyLeft …), else 0x%x. The bindings (0x20c5ad4, per
player 0x164 apart): 11 slots of {key, key, action bit}. config.ini's fallbacks (0x401b90) for both players: Forward
38 243, Backward 40 244, Left 37 241, Right 39 242, Primary Attack 17 200, Switch Weapon 50 206, Missile Attack
16 201, Switch Missiles 49 211, Use Power-up 32 202, Switch Power-up 50 212; an installed config.ini has Z / X / C (90,
88, 67) for the switches and player 2 on Q A W S E D T G F H (Hanatoka's defaults). Mouse Control (0x42c690): its
button added to player 1's row of that action (as the second key when there's a first) and cleared from every other
row (player 2's first keys taking player 1's second of that row: a quirk).

**Built (2026-10-24)**: Options with the user's mapping (Renderer in Color Depth's row, for the next start; Brightness
(applied the same day, docs/game/rendering.md "Brightness") and 3D Sound kept, not applied: no 3D sound yet), the slider with its drag, Configure Controls with the
capture; the bindings drive both players' input (virtual keys; the gamepads their own: Input below); F5 … F9 in play; the camera modes
(0x49db28) and MouseControl in the world; the game's options in settings.json's "Game".

## The pause menu (0x42aa20)

Escape in a level (0x4110f0, no menu open): 0x54329b and 0x543298 set (the game paused: G_Frame winds its clocks back;
the HUD, 0x40ac80, hidden while 0x54329a or 0x54329b), the menu 0x21123a8 built and pushed (frame 0x42a9e0: white,
`UI_DrawMenu`, the main backdrop; key handler 0x42a9a0: Escape and the right button clear the pause, then the default
pops). Items (type 9, centred at x 400, at least 160 wide, handler 0x42a8c0): " Resume " (1, y 250: pops, the pause
and both players' p_action, +0x8c, cleared), " Options " (2, 295: Options, its display rows disabled as 0x54329a is
clear; Hanatoka's not: user decision 2026-10-25, the renderer switched there too, re-prepared behind a loading screen,
rendering.md), " Restart " (4, 340: the level ended, popped, G_StartingUpgrades 0x4138f0, G_RestartLevel 0x410cd0), " Quit "
(3, 385: the level ended, the menus' background level 0x22191e8 loaded, the main menu rebuilt and opened; no
confirmation). P and Pause toggle the pause without the menu (0x410cb0). Built (2026-10-24).

## Mission Complete (0x427f40, 0x427db0)

At the level's end (after its radio talk, 0x4234b0, below, when the level has one): the level's
`enable_helic` (+0x110, 0 … 5) opens that helicopter, the next level ((0x2219140 + 1) mod 18) opens, the game paused;
after the last level (0x2219140 = 17) the game's end (0x4289c0, below), else the menu 0x21110a0 (frame 0x427b60, key handler 0x427b30: Escape and the right button ignored,
handler 0x427a20). Items, centred: " Choose Helicopter " (4, (400, 440): Choose Helicopter in a game, AL 1: " Accept "
(id 8) pops, no Back), " Restart " (2, (120, 520): as the pause menu's), "  Quit  " (1, (400, 520): to the main menu),
"  Next  " (3, (680, 520): every menu popped, the level ended, 0x414540 (per player: the saved score + the score, the
saved rating + the stars' share + half the score's share, the saved lives = the lives), the next level, G_RestartLevel
with the upgrades kept). Frame, white; single player only, by the menu's clock: from 1 s "Enemies destroyed:" at
(240, 220) and the kills (+0x148) × 100 / the level's enemies (0x5432c0; none: no number) "%i%%" right-aligned at 560;
past 1.4 s "Stars collected:" (240, 250) and "%i/%i" (+0xa0, the map's 0x543294); past 1.8 s "Your current rank:"
(240, 280) and the rank (0x4145d0 of (the score / the level's score × 0.5 + the saved rating + the stars' share) × the
difficulty's fourth factor 0x49dee4: the cheat flag 0x2219146 gives 0, else the first of the thresholds 0x49e654
(0, 3, 7.5, 14, 22, 30) above it, 1 … 5, else 6; the names 0x49cba4); all orange; "New helicopter is available." white
centred at (400, 400) with an `enable_helic`; `UI_DrawMenu`; the panel (180, 160, 440 × 200, "Mission Complete"); the
main backdrop. Built (2026-10-24; the progress is written at once too).

## The game's end (0x4289c0)

Built and pushed by 0x427f40 after the last level (its closing radio talk first), the game paused. Textures
`gfx\ui\comix\gamedone_1_1.tga` … `gamedone_3_2.tga` (one level, 0x211184c …), `sounds\type.wav` registered
(0x2110c7c). The menu 0x2111868 (frame 0x428430, key handler 0x428190: Escape and the right button ignored, else the
default): " Continue " (type 9, id 1, centred at (400, 520), handler 0x428140: the level ended, 0x414540, the background
level, popped, the main menu, then the top scores' check 0x414610; as Game Over's Quit). Frame by the menu's clock c:
under 2 s a fill (0, 0, 800 × 600) black with alpha (int)(c × 0.5 × 255), blend 1, nothing else (the paused level shows
through); to 4 s a black fill, blend 0, then the colour white with alpha 255 − (int)((1 − (c − 2) × 0.5) × 255) and the
six panels, blend 1, 267 wide at x 0 / 267 / 534: the top ones (`_1`) at y 80, 267 high, UVs 1/512 … 511/512 both
ways; the bottom ones (`_2`) at y 347, 133 high, V 1/256 … 255/256; from 4 s opaque (blend 0, white) and `UI_DrawMenu`
(so Continue is hidden for 4 s but can be pointed at and clicked: a quirk). No panel, no backdrop. Then the text
(0x4281c0): under 4 s its line, clock and last character zeroed (0x2219468, 0x221946c, 0x2219470), nothing drawn. From
4 s, eleven lines (the executable's, " " the blank ones: "Congratulations!", " ", three lines, " ", three lines, " ",
"We are proud of you!"): those done drawn centred (flags 0x4000) at x 400 from y 160, 18 apart, white, after a shadow
(0x426230) at (402, y + 2) in 0xff000000; the current one's clock + the frame time; while below its length × 0.125 the
characters shown are (int)(clock × 8) + 1 (a new one plays type.wav unless a space), else the line is done (the next,
the clock 0); the part shown drawn without flags at x 400 − (the whole line's width) / 2 (the shadow + 2, + 2).

**Built (2026-10-24)**, the text read from the player's executable (user decision, as the radio talk):
`Menus::openGameDone`, `AirStrikeGame::missionComplete` at the progress' level 17. Continue is QuitToMenu (shortcut:
no top scores' check yet).

## The radio talk (0x4234b0)

Called with (the start level 0x2219140, end) by `G_StartLevel`'s end (0x40e639, end 0, unless the menus' background
level 0x54329a) and by `EndLevel` (0x40e7c6, end 1, after setting 0x54329b). The list is the table 0x49d530's entry
level × 2 + end (0x2219170): 36 pointers, each null (no talk) or a list of 8-byte pairs (speaker, text), ended by a
null text; speaker 0 is Snake (the commander), 1 the pilot. 26 of the 36 have one. No list: at an end, the game paused
and Mission Complete's 0x427f40 at once; at a start, nothing. Else the game paused (0x543298), `gfx\ui\portraits2.tga`
registered (one level, 0x21104c8), the clocks and counters zeroed (0x21104cc, 0x2219174, 0x21105fc, 0x21105f8,
0x20fedb5) and the menu 0x21104d0 (no items; frame 0x4231b0, keys 0x423050) pushed.

**Frame** (0x4231b0): closing (0x20fedb5): while the fade (0x2219174) is above 0 it drops by 4 × the frame time (the
panel drawn); at 0 the menu pops and, at an end, 0x427f40 (Mission Complete), at a start the pause and both players'
`p_action` (0x20c5b5c, 0x20c5cc0) cleared, nothing drawn. Opening: below 1 the fade rises by 4 × the frame time (not
clamped; the panel clamps it). Then, the colour white (0x417970): the line's speaker's portrait at (120, 420) 80 × 120,
blend 1, UVs (0, 0, 0.3125, 0.9375) for Snake, (0.3125, 0, 0.625, 0.9375) for the pilot; the clock (0x21104cc) + the
frame time; the text not all shown: past 0.05 s one more character (0x21105f8) and the clock 0; all shown: past 3 s the
next line (0x21105fc), the clock and characters 0, after the last line closing set. The characters shown are drawn a
row at a time: each copied to a buffer, and where the next character is `\n` or the end the buffer is drawn (0x425d50,
no flags, white) at (220, y) from 430, y + 20; the `\n` then starts the next row's buffer (drawn as a glyph, blank in
font.tga); the rest drawn at the end. The fade set to 1. Last: the panel (0x426ae0: (100, 400) 600 × 160, no title) and
`UI_DrawMenu`.

**Keys** (0x423050): Return, Escape, Space, 200 and 201 (both buttons): unless closing, the line shown at once (the
characters to its length) or, shown, its hold ended (the clock to 4); every other key to the default handler.

**Built (2026-10-24)**, the text read from the player's executable (user decision): `Menus::openTalk`, the actions
`BriefingClosed` / `DebriefingClosed`. G_Frame paused still runs the camera and the 3D pass with its clocks held
(0x410ff2: only the two clocks wound back): ours keeps the camera and the view (`World::holdFrame`) so a level paused
from its start is drawn.

## Game Over (0x428db0)

Opened (0x410e70: the game paused, 0x422880, built, pushed; also from 0x413d47) when the players are out of lives. The
menu 0x2111ac0 (frame 0x428b90, key handler 0x428b60: Escape and the right button ignored, handler 0x428ac0):
" Restart " (1, centred at (550, 520): as the pause menu's), "  Quit  " (2, centred at (250, 520): the level ended,
0x414540, the background level, the main menu, then 0x414610: the top scores' check and name entry, below). Its
textures `gfx\ui\comix\gameover_1_1.tga` … `gameover_3_2.tga` and `gamov.tga` (one level). Frame by the menu's clock
c: under 1 s the panels in white with alpha 255 − (int)((1 − c) × 255), blend 1, at (16, 108), (16, 364), (272, 108),
(272, 364), (528, 108), (528, 364), and gamov.tga added at (144, 260) in grey by the same share; then opaque (blend 0)
and white; the panel (16, 108, 768 × 384, "Game Over") with the clock as its fade; from 2 s the two buttons' hidden and
disabled flags cleared; `UI_DrawMenu`. No backdrop. Built (2026-10-24; the name entry the same day).

## Choose Helicopter's preview (0x4079c0)

After the grid, with the 2D records drawn so far flushed (0x4309b0): the preview entity (0x2219178, spawned by 0x428f10
from the shown player's helicopter type) placed and turned (the frame: 5 sin(2 clock) + 100, and a turn 0x221917c
rising 60 a second), then its own view: the viewport (170, 160) 460 × 270 × the display's width / 800, fov 60, near /
far −100 / 100 (0x430e00), the entity and its attached ones drawn (0x407850 → 0x430740), the view ended (0x430a20).
The record (0x38 bytes): the viewport ints at +0, the field of view +0x10, position and angles 0, −100 and 100 at +0x2c /
+0x30 (not read by R_SetupScene), +0x34 = 1: **models only** (R_SetupScene skips the terrain, the frustum, the marks, the
skid marks, the shadows, the water and the particles; the depth cleared by 0x430e00, the model lists, the sprites and the
2D layer as ever). The caller (0x4291f0) passes the position (0, 0, −100) and the angles (5 sin(2 clock) + 100, the turn
− 120, 0) into the entity's +0x98 and +0xbc; 0x407850 places it (no parent: the axes from the angles, 0x416eb0) and adds
it and its attachments (0x430740). **Built (2026-10-24)**: `World::createPreview` (the entity outside the world's list,
its thread freed; the original's is spawned in the world at the origin, out of view, script-less) and `placePreview`;
`Menus::preview()` (the 2D records' split, the helicopter, the angles); `LevelRenderer::draw` with the preview: the
records before it, the depth cleared, the viewport per axis of the 800 × 600 layer (the original: × width / 800 on both),
fov 60, the camera at the origin, the model lists' draw for the entity and its attachments (the environment map by this
view), then the rest of the records.

**The sprites too** (2026-10-26, the user's shot: the original's helicopter with its red nose and tail glows, ours
without): `R_SetupScene` with +0x34 skips the terrain, frustum, marks, skid marks, shadows, water and particles, but
still runs `R_DrawSprites` (0x42fe80) after the model lists, with the sprites' axes from this view (0x20e4510). Built:
`drawPreview` draws the tree's sprites after its models, `drawSprite` faces the current view (the preview's in its
pass). **Unlit** (the user: still too dark after the sprites): 0x407850 ORs RF_NOLIGHTING (0x1) into the render
flags (+0x120) of the preview entity and of each attachment it submits, so `R_DrawModel` gives every vertex the
record's colour (+0x170 … from the entity's +0xf4) instead of `R_LightModel`'s night sun: the skin at full brightness.
Built: `World::placePreview` sets it in the sequels (AirStrike 3D's banner, 0x401b30, builds its own record through
0x4099f0: not read, left lit).

## Input (the window procedure 0x415d20)

**The mouse wheel** (Hanatoka's, user 2026-10-26; the originals take none, not checked in 0x415d20 yet): `Menus::wheel`,
3 rows a notch (`WHEEL_ROWS`), over a list's box (the sequels' mission list, AirStrike 3D's level list) its first row
shown, over General's rows its scroll; clamped, the selection left alone. From libhanahanu's `Input::getWheel` (SDL's
wheel events), whole notches (a precise wheel's parts carried over). **The mouse's place** (user 2026-10-26): the
window's position mapped over the image's 4:3 area centred in it (the presentation's Fit rectangle), so in a wider
window the pillarbox bars lie outside the 800 × 600 space, not stretched into it.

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

**The joystick** (`Joy_Frame` 0x416a80, `Joy_Pov` 0x416700): one WinMM joystick as keys: button i as 0xcb + i, from
the fifth 0xd3 + i − 4 (0xcf … 0xd2 never sent; `UI_KeyName` names 0xcb … 0xce joy1 … joy4, then Joy%i by key − 0xce,
so button 5 is "Joy5"), the POV's up, right, down, left as 0xeb … 0xee, the X / Y axes past 0.3 as 0xf1 … 0xf4
(joyLeft, joyRight, joyUp, joyDown). The installed defaults use 206, 211, 212 (buttons 4 … 6) and 241 … 244; Mouse
Control off binds buttons 1 … 3.

**Hanatoka's gamepads** (built 2026-10-24, user decisions): no WinMM joystick: SDL's gamepads with **their own
bindings**, the same ten rows per player, as codes: SDL's buttons 0 … 25, then LT / RT (26, 27), the left stick's
left / right / up / down (28 … 31), the right stick's (32 … 35). **Each player's device** (user, 2026-10-24): the
Controls tab's " Device: … " button (type 9, id 20, centred at (400, 520)) for the shown set's player, each press the
next of "Keyboard", "Mouse & Keyboard" (stored "Mouse"), the connected gamepads by name (the player's own kept in the
list while unplugged), past the other player's mouse or gamepad (the keyboard shared). Mouse & Keyboard: the mouse
steers, the movement rows are hidden and their keys do nothing, Mouse 1 … 3 put on the player's attacks (0x42c690's
rows, taken from the other player). The rows show and capture the device's bindings (a gamepad's: its presses, Escape
cancels, keys do nothing). A keyboard player's Mouse 1 … 3 bindings do nothing; a gamepad player reads no keys (the
game's own keys stay: Escape, P, F5 … F9); the world's mouse steering follows the Mouse player (`World::setMousePlayer`).
settings.json "Devices" (default from the old "MouseControl": "Mouse" / "Keyboard"). Shortcut: of two gamepads with
one name, the first. Defaults (user): RT Primary Attack, RB Switch Weapon, LT Missile Attack, LB Switch
Missiles, A / B Use Item, X / Y Switch Item, the d-pad and the left stick to move. **Movement**: the movement rows'
depths (a button 1, a stick direction past a 0.2 dead zone, rescaled) as right − left, ahead − back, at most length
1, the player's movement input when no direction key is held (before the mouse; `World::setPadMove`): 360°, slower
with less tilt. A trigger or stick direction counts as pressed from 0.5. **Trigger Fire Rate** (Options, off by
default): a trigger on Primary / Missile Attack pulled part way holds the bit through 40 % of each period of 0.1 s /
0.3 s ÷ the pull (the player's script fires every 0.1 s and more with the guns, 0.3 s and more with the missiles while
the bit is held: `s17 += frametime`, a shot once past its interval, the timer reset), from 0.95 held. **Button
Labels** (Options; Xbox by default, PlayStation, Nintendo): A, B, X, Y, LB, RB, LT, RT, Back, Start, LS, RS / Cross,
Circle, Square, Triangle, L1, R1, L2, R2, Share, Options, L3, R3 / B, A, Y, X (by position), L, R, ZL, ZR, Minus,
Plus; "D-Pad Up" …, "L Stick Left" …. **Shortcut**: names in the game's font, no button pictures. In the menus (every
gamepad): the d-pad and the left stick as the arrows (Up / Down step past a cycler or text field, which keep them
from the keyboard, a quirk), A as Return (the focused item, wherever the mouse is), B as Escape, Start as Escape in
the pause menu, LB / RB Options' tabs; in play Start opens the pause menu as Escape does. **Keys and pad** (user,
2026-10-24): the Back buttons (and the start-game menu's Next, Choose Helicopter's buttons, arrows and player cycler,
Options' tabs) are the mouse's alone: Tab / Up / Down and the pad never focus them (Escape / B go back). The start-game
menu: Down from the last open mission (the locked ones skipped) to Difficulty, then Game mode; Up back; Return / A
Next from anywhere. Choose Helicopter: nothing to focus; Left / Right the helicopter (the arrows' handlers), Up / Down
the shown player in co-op, Return / A Start (Accept in a game), Escape / B back. Mouse Control off no longer binds anything (the
original's joystick buttons 0xcb … 0xcd); the installed config's joystick codes are left out of the keyboard
defaults.

## Built (2026-10-24) and next

Later still (2026-10-24): the item types 2, 5 and 6; the start-game menu, Choose Helicopter (its 3D preview 0x4079c0 not
read: nothing drawn there for an open helicopter) and the credits; Start launches the chosen level, difficulty and
helicopters (co-op: one per player); `game/Progress` (the original's game.bin tables, kept as `progress.json` in the user
data folder; written on quitting, as G_SaveBin; **nothing updates it yet**: the level's end, which opens levels and
helicopters, comes with the end-of-level menu). `Layer2D::addFill` / `addOutline` (shortcut: an outline is four
one-pixel fills). Then Top Scores; Information left out (user; restored the same day, read from the executable with
the radio talk); the main menu's Credits and Quit a row up.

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
menu (Escape in play), end of level, game over; the tooltips; AirStrike 3D's menus (Gulf Thunder's: below).

## Gulf Thunder's menus

Read 2026-10-24 from `AirStrike3D II - Gulf.exe` 2.71 (SHA-1 `d503799a2f68570229d90510bca62cb29d452ad2`; its addresses
in [../re/airstrike-3d-ii-gulf-thunder.md](../re/airstrike-3d-ii-gulf-thunder.md), paired with II's). The same menu
code as II's; 97 of the 171 menu functions read are unchanged, the rest differ in their look and a few numbers. The
draw calls' arguments were taken by running Gulf's functions under an emulator with the 2D calls recorded (a reading
aid, as the decompiler's output).

**The colours** (0xAABBGGRR): focused red 0xff0000ff (II orange), idle light grey 0xffbfbfbf (II green), disabled
0xff404040; the panel's title red. (Both games' "white" label flag 0x10000 computes 0x000000ff: the original's sum
carries.)

**The sheet**: `gfx\ui\interface_gulf.tga` (256 × 256, laid out unlike II's), `gfx\logo\logo_gulf.tga`, and
`gfx\logo\lines_gulf.tga` loaded by `UI_Init` (0x4296d0) after the sheet.

**The text button** (setup 0x4228a0, draw 0x422950): the box is the label's width, or the minimum when larger (the
label's width then kept as the minimum), 37 high (no + 46); drawn: a left cap 17 × 37 from texel (9, 216), middles of
at most 77 from (25, 216) across the minimum − 68, a right cap 51 × 37 from (102, 216); the label centred between the
box's ends at y + 10; none of II's four 26 × 15 pieces. The slide as II's. The labels carry their own padding (e.g.
"   Back   ", "  Start  "; the main menu's and the pause menu's none).

**The dialog panel** (0x4252f0; the title on the stack, II in EDI): the snow and the frame's rise as II's; the frame
from x − 3: the top at top − 25 and the bottom at top + frame height − 6, each a left corner 67 × 31, middles of at
most 132 across width − 98 from x + 64, a right corner 37 × 31 at x + width − 34 (texels: top (4, 181), (72, 181),
(204, 181); bottom (4, 147), (72, 147), (204, 147)); rails 3 wide at x − 1 and x + width − 1 from top + 6 down
frame height − 11, in pieces of at most 50 (texels u 8 … 11, v up to 140); no cables. A title (only then): its tab at
top − 57, a start 45 × 40 at x + 17 from (4, 212), middles of at most 45 across the title's width from x + 62 from
(49, 212), an end 37 × 40 from (94, 212); the title red, centred at (x + 32 + (title width + 61) / 2, top − 45).

**The backdrop** (0x429b00, the colour and a band flag as arguments; II's frames call 0x42b610 instead): black bars
across the top (0, 0, 800 × 97) and the bottom (0, 543, 800 × 97), each with a grey 0x5f5f5f line 3 high next to it
(y 97 and 540); with the flag the band (0, 100, 800 × 440) tiled with `lines_gulf.tga` (UVs 0 … 200 × 0 … 110,
blend 1); the logo `logo_gulf.tga` with the clouds (as II's: the drift 0.1 of the half-speed clock, twice across) at
(144, 0) 512 × 256 in a colour easing toward the argument's at 3 a second. The main menu and the pause menu pass white
(−1), the other menus 0xb0808080.

**The main menu** (0x42a200): Start Game, Top Scores, Options, Information, Credits, Quit (ids 1, 2, 3, 4, 7, 5) at
x 400, y 250 … 475 45 apart, minimum width 180. **The pause menu** (0x428f00): Resume, Options, Restart, Quit (ids 1,
2, 4, 3) at y 300, 345, 390, 435, minimum width 160. **Mission Complete** (0x4263d0): "  Choose Helicopter  " (id 4,
(400, 440)), "   Restart   " (2, (120, 520)), "   Quit   " (1, (400, 520)), "   Next   " (3, (680, 520)). **Choose
Helicopter** (0x427b70): the arrows at (600, 278) and (180, 278), "  Start  " (id 1, (760, 520), right-aligned),
"   Back   " (2, (40, 520)); 3 helicopters (0x4275e0); the preview's numbers differ (to read). **Information**
(0x428c90): 7 pages (primary weapons on 2), "Page:" at (400, 520), "   Back   " at (50, 520). **Name entry**
(0x42a560): the field at (275, 285), "   Ok   " at (400, 520). **The quit confirmation** (0x4266c0): " YES " (300,
330), " NO " (500, 330). **The levels**: 24 (the start game's lists 0x18, II 0x12). **Credits** (0x4226e0): II's
names and Artyom Chernov under additional art.

**The slider** (0x422e80): II's, the track from texel (117, 121), the knob from (249, 119), no pulse. **The list**
(0x423430): II's, the scroll bar's texels 10 right and 35 down ((163, 148) the up arrow, (163, 173) the track, (163,
165) the thumb, (163, 189) the down arrow), grey 0xffbfbfbf with a hovered arrow red, the selected row on a fill of
112 / 255 (all four), a disabled row 0xff404040. **The cycler, the label, the image, `UI_DrawMenu`, the binding rows,
the pages' lines, the credits**: II's with the colours swapped. **Choose Helicopter's arrows**: the right one's UVs
(0.546875, 0.265625) … (0.609375, 0.421875), the left one's (0.46875, 0.265625) … (0.53125, 0.421875), sizes as II's.

**The frames** (0x42a160 main, 0x428ec0 pause, 0x4226e0 credits, 0x426620 the quit confirmation, 0x42c160 the start
game, 0x427820 Choose Helicopter, 0x42c7d0 top scores, 0x426180 Mission Complete, 0x42b0f0 Options, 0x422440 Configure
Controls, 0x428bb0 Information): II's, the backdrop first (white for the main and pause menus, 0x60808080 for the
credits, 0xb0808080 the others) instead of II's last; the name entry, Game Over, the game's end and the radio talk have
none, as in II.

**The executable's tables**: the progress' defaults (game.bin's: helicopters 0x49bc70 — player_1 open, player_2,
player_3 —, levels 0x49bd78 — mission1 … 24, the first two open —, top scores 0x49b9f0, II's names and numbers); the
helicopters' names 0x49abec (Red Hawk, Sky Keeper, Steel Falcon); the radio talk 0x49b378 (24 levels × 2: only
mission 10's start and end and mission 24's start); the pages (0x427ed0, 0x427f90, 0x428210, 0x428430, 0x4286b0,
0x4287b0, 0x428a20: the overview, primary weapons 1 … 2, missiles 1 … 2, items 1 … 2; their pictures II's without II's
third weapons page); the game's end 0x4267f0 (II's lines; blank 0x48a018).

**Built** (2026-10-24): `MenuLook` (`AirStrikeTitle::mMenuLook`, Gulf Thunder's repo on), the colours, the sheet,
`logo_gulf.tga` and `lines_gulf.tga` (`HudTexture::InterfaceGulf`, `LogoGulf`, `LinesGulf`), the text button, the
panel, the backdrop, the slider, the list, the arrows, the labels and rows above, the credits, the text tables, the
title's data. The top scores' header bar (0x80006000) and the Information hints (0x808080) are II's. Not read yet:
the radio talk's panel (0x421bf0: the title argument on the stack, II's otherwise). (Choose Helicopter's frame and its 3D
preview, 0x427820 / 0x407920, read 2026-10-26: II's numbers, the texts in the light grey Hanatoka already draws.)

## The tutorial tip (`ShowTutorialHint`, 0x42dd20)

The "?" help items' scripts (`scripts\items\help\*.scr`: their touch) call `ShowTutorialHint(text)` (0x4218b0, no
config.ini ShowHints check), all three games: the game paused, the text split at `^` into lines (16 of 63 characters at
most), a menu pushed. **II and Gulf Thunder** (0x42dc10 / 0x42db70): the "Tutorial Tip" panel max(widest + 40, 360) ×
max(18 lines + 60, 160) centred on the screen; once faded in, the lines centred at x 400 with the `{` `}` markup, 18
apart, the block centred in the panel, in the highlight colour (II's orange, Gulf Thunder's red); "  Ok  " centred at
(400, 520). (0x42dd20 also computes a per-line justification, which the build overwrites: never used.) **AirStrike 3D**
(the October build's 0x42c000 / 0x42bd40): a black box at alpha 0x50, its height max(18 lines + 80, 160), widening from
the centre over 0.3 s first (Ok hidden meanwhile); the lines orange from its top + 20; Ok its `apply_ok` picture at
(350, the bottom − 60). Return, Escape, Space or Ok close it (the pause off, both players' actions cleared). Hanatoka:
`World::showHint` / `takeHint`, `Menus::openHint` (`Action::HintClosed`), the game pausing while it's open.

## AirStrike 3D's menus

Read 2026-10-25 from AirStrike 3D's January 2007 build (`AirStrike3D.orig.exe`; addresses in
[../re/airstrike-3d.md](../re/airstrike-3d.md), "Menus"). **The same UI_ framework, an earlier version**: the menu
record without II's closing and fade fields (the frame handler at +0x118, the key handler at +0x11c), so **no fade**:
a menu is drawn whole as soon as it's pushed; the stack, focus, default keys, hover timer, tooltip, drawn cursor and
label call as II's (the same glyph table). The draw calls' arguments were taken by running the functions under an
emulator and reading the 2D record list they fill (a reading aid).

**The look**: pictures instead of the sheet and text buttons. The buttons are **type 1** (II has the type too, unused
there): an image at its place and size with a UV rectangle of a picture, white (0x808080 disabled), blended; focused,
a second picture (the same rectangle of its `_2` twin, a glow) added in a grey pulsing once a second with the menu's
clock c: (sin(2πc) × 0.5 + 0.5) × 255. Placed by its size (UI_AddItem). Item types otherwise numbered differently
from II's (2 a text field, 5 a cycler, 6 a slider, …: to read with the menus that use them).

**The bars** (the frames): black opaque bars (0, 0) and (0, 500) 800 × 100, then white `menu\corner.tga` lines 16 high
at y 487 and 97: the main menu's with a 128-wide corner (the bottom's at the left, the top's turned round at the right;
UVs in the address list), the other menus' the line alone across.

**The main menu** (0x4275e0): strips of `menu\mmenu_1.tga` (`mmenu_2.tga` focused), 320 wide at x 240: Start Game
(1, y 250, 33 high), Top Scores (2, 283), Options (3, 318), Information (4, 353), Exit (5, 388), 35 high. Escape and the
right button do nothing. Its frame (0x4272a0): the bars with corners; two grey corner texts and the extra images
(as II's, not built); **the banner** (0x401b30): the object `banner` (`models/banner/banner.mdl`, additive) at
(−34, 7, −30), turned (7 sin c + 95, 3 sin(0.7 c + 0.5), 0), in a view of its own on the screen's top 200 pixels (fov 60,
the camera at the origin, models only, the depth cleared), as Choose Helicopter's preview in II; then the buttons.

**The background level** (0x408ce0): i = (int)(rand() / 32767 × 4); from 3 intro4, else drawn again: intro1 … intro4
(the level list's names; their maps intro2.hsc, intro.hsc, intro4.hsc, intro3.hsc).

**The quit confirmation** (0x424340): YES (1, (250, 320) 95 × 64) and NO (2, (465, 320) 85 × 64), the halves of
`menu\yesno_1.tga`. Its frame (0x424120): the bars, a black box (210, 220) 380 × 160 at alpha 0x50, "Are you sure you
want to quit?" centred at (400, 240) in orange (additive), the buttons. YES ends a running level and closes the window,
NO pops.

**The pause menu** (0x426630, Escape in a level): Resume Game (1, (240, 270)), Options (2, 305), Quit Game (3, 340),
strips of `mmenu_1.tga`; no Restart. Escape and the right button resume; Quit Game ends the level, starts the background
level and opens the main menu. Its frame (0x4264a0): the bars, the buttons.

**The start-game menu** (0x428db0, read 2026-10-25): **one menu for the mission, the difficulty, the game mode and the
helicopters** (no Choose Helicopter after it). Its frame (0x428b10): the bars and lines across; the header 380 × 64 at
(210, 63), `starth_2` blended, `starth_0` added, `starth_1` blended; "Choose mission:" at (300, 140) in orange; the items:
- the mission list (AirStrike 3D's type 4, II's list in its own look) at (295, 160) 420 × 106 (5 rows): the levels in the
  level list, enabled when open, the first selected (not the last game's). A black box at alpha 0x50; `scroller_1.tga`'s
  arrows and thumb 22 from the right edge (`scroller_2` added in the pulsing grey over an arrow under the mouse); the
  selected row orange on a dark red fill, the others red (0xff0030c0), the locked grey. Its clicks as II's, by its own
  geometry (the address list);
- "Difficulty:" (Normal) at (160, 184) and "Game mode:" ("1 Player", "2 Players"; the last choice) at (160, 224): II's
  cyclers (type 5 here), red, focused orange on a dark red fill; Game mode sets co-op at once;
- **the helicopters' grid** (type 7) at (224, 304): 5 × 2 cells 72 apart, each a dark red outline 64 square; the icons
  85 square from `icons_1/2.tga` (the tenth from `icons_3.tga`), some 21 to the left (a table: 0, 1, 2, 5, 7, 8), the
  locked ones dark grey; `icon_border_2.tga` round the chosen one (both players' in co-op) and, pulsing, round an open one
  under the mouse; in co-op "P1" / "P2" in red on them (not on the tenth). A click on an open helicopter chooses it:
  player 1's, in co-op player 1's and player 2's in turn. The choice is the player record's (kept between games);
- Back (50, 450) and Start (605, 450), pictures (`back_1/2`, `start_1/2`): Back pops; Start keeps the difficulty, the
  level (the list's selection as an index into the levels' table) and co-op, ends the background level, pops every menu
  and starts a new game.

**Hanatoka's keys and pad** there (user decision 2026-10-25; the original has no key for the grid): **three sections**,
Difficulty / Game mode (Up / Down between the two, Left / Right the value), the missions (the list's keys: Up / Down,
Page Up / Down, Home / End) and the helicopters (Up / Down / Left / Right: along the row to the nearest open cell that
way, no wrap; up or down to the other row's open cell nearest the column), switched by **Tab** (on) and **LB / RB** (back /
on), the missions first; Return / A Start, Escape / B Back. The keys and pads move player 1's helicopter; **in 2 Players
player 2's device** (Configure Controls' Device) moves only player 2's: on the keyboard its Move Forward / Backward / Left
/ Right bindings, a gamepad its d-pad and left stick (its other buttons ignored); every other key and pad is player 1's.
The keys choose directly (the mouse's turns untouched; the mouse as the original). **The marks**: three orange outlines
fading outwards, pulsing with the menu clock (× 0.5 … 1), added round the focused section, "P1" (red on font_alpha) at
its bottom left; in co-op the grid's box too with "P2" at its bottom right. Boxes: (18, 176) 264 × 86, (289, 154) 442 ×
134, (197, 294) 404 × 188.

**Mission Complete** (0x423e50, read 2026-10-25; the address list has the numbers): opened at a level's end (0x424060:
the level's helicopter 0 … 9 and the next level opened), over the level still shown (no bars): the title from
`miscompl_1/2.tga` (the glow pulsing every 8 s), in single player a black box (210, 156) 380 × 120 darkening over a second
with the numbers appearing at 1, 1.4 and 1.8 s (as II's, 44 higher); **the helicopters' grid again**, to change the
helicopter for the next level; Restart (the level again from a new game), Quit (the main menu, no top scores' check),
Continue (the scores carried, the next level). Escape does nothing. **After mission20 the game's end** in its place
(0x424ba0): the same title, the box and numbers 140 lower, the five lines of 0x424520 typed from 1 s as II's game's end
(read from the player's AirStrike3D.exe: the October 2007 build with the startup fix), Continue (to the main menu, then
the top scores' check).

**Game Over** (0x424f50): over the level, the screen multiplied by a red deepening for 2 s (green and blue 255 − 64 ×
clock, then 128), `gameover_3.tga` at (230, 200) fading in with it and `gameover_0.tga` added over it pulsing every 8 s;
Restart (130, 450) and Quit (542, 450) hidden and disabled until 2 s. Restart: a new game at the same level; Quit: as the
game's end's Continue.

**Top Scores** (0x429d00, read 2026-10-25; Back (1) at (50, 450); Post Scores (2, `post_1/2`) only with the online
flag, left out as II's): its frame (0x429870) the bars and lines across, a black box (130, 140) 540 × 298 at alpha 0x50,
the header 350 × 64 at (225, 63) (`topscores_2` blended, `_0` added, `_1` blended, no mipmaps), II's table 40 higher: the
bar (130, 140) 540 × 20 dark red (0x80000060), "#", "Name", "Score", "Rank" orange at y 142; the 15 rows from 164, 18 apart:
the place orange at 138, the name red at 168, the score in the digits at 393, the rank's name (the record's +0x24, the
same Cheater … Elite) red at 533. The records (0x4563e8, 0x28 bytes: a 32-byte name, the score, the rank) are game.bin's;
here the progress' scores as II's.

**The name entry** (0x427c00; pushed by 0x40bde0 after Game Over's Quit or the game's end's Continue, single player, a
top-15 score, its field focused; the same check and insert as II's 0x414610 / 0x4146c0, then Top Scores): the text field
(its type 2, II's type 3) at (275, 285) 250 wide, Ok (1) a picture at (350, 320) 100 × 64, `apply_ok`'s right part (U
0.6094 … 1). Frame (0x4279e0): the bars and lines, a black box (210, 220) 380 × 160 at alpha 0x50, "Please enter your
name:" centred at (400, 240) in orange, the items; the field's fill dark red (0x423840: II's 0x427940 otherwise). Keys
(0x4279b0): Escape and the right button ignored. Handler (0x427980): Ok or Return pops, then the score inserted.

**Options** (0x428a30: the values 0x427d00, the menu 0x428520; frame 0x428230, handler 0x4280e0, Apply 0x427ec0, Apply's
state 0x427f60 as II's 0x42c560): one page in its box: Resolution (160), Refresh rate (180), Color Depth (200), Fullscreen
(220) (flags 0x2102 in a level), Brightness (240), Sound Volume (280), Music Volume (300) sliders, 3D Sound (320), Camera
(360), Mouse Control (400), all at x 400; Configure Controls a picture (230, 430) 340 × 32 (`confkeys_1/2`); Back (50,
450); Apply (600, 450) 160 × 64, `apply_ok`'s left part (U 0 … 0.625), hidden and disabled unless a display row changed.
Frame: the bars and lines, the header 256 × 64 at (272, 63) (`optionsh_*`), a black box (210, 140) 380 × 290 at alpha 0x50,
the items. Its slider (type 6, 0x420e30 / 0x4210d0): the label at x − 10 orange focused, else red; `slider.tga` 128 × 16 at
(x + 8, y − 2) in that colour; white, `slidebutt_1.tga` 16 × 32 at (x + 128 × the value's share, y − 10), focused
`slidebutt_2.tga` added over it in the pulsing grey; the mouse's box as II's.
**Hanatoka's** (user decision 2026-10-25): **II's three tabs** (General, Enhancements, Controls) in this look: the Options
header on every tab (Configure Controls' unused: user decision 2026-10-25, consistent), one black box (210, 140) 380 × 320, the tabs along its top (y 146,
from x 238: the shown one orange, the others red, white under the mouse), II's rows 25 higher (from 175), Back and Apply
its pictures.

**Configure Controls** (0x420bd0; frame 0x4208e0, keys 0x420810, handler 0x4207a0; the rows' handler 0x4205a0, their draw
0x4205c0): "Controls Set:" (2) at (400, 145), the ten rows at (400, 180 … 420) with II's gaps, Back (50, 450). Frame: the
bars and lines, the header 316 × 64 at (242, 63) (`controlsh_*`), a black box (210, 165) 380 × 280 at alpha 0x50. Its
rows as II's 0x4236d0 in red, focused orange on the dark red fill. Hanatoka's: the Controls tab, the set at 170 and the
rows from 200 (10 higher than II's, under the tabs), the Device a row of text centred at (400, 466) drawn as a cycler's
label (AirStrike 3D has no text buttons).

**Information** (0x4263b0, read 2026-10-25; frame 0x426060, keys 0x4250e0, handler 0x4250c0): "Page:" (a cycler, flags
0x2100) at (400, 440), "1 of 10" … "10 of 10"; Back (1) at (50, 450). Frame: the bars and lines; the page: its title white
at (60, 80), its lines orange from y 144, 18 apart (the story's two pages and the overview at x 60, the weapons', missiles'
and items' six at 140 with the markup), their pictures 66 × 35 at x 60 (white, `weapons.tga`, `missiles.tga`, `items.tga`
registered by the build; the places and UVs in `PAGE_ICONS_AIRSTRIKE3D`); the tenth page the credits (0x425f90: "CREDITS"
white centred at (400, 144), then two blank lines, PROGRAMMING Anton Petrov, ART & LEVEL DESIGN Dmitry Zakharov, SOUND
EFFECTS Konstantin Elgazin, MUSIC Alexander Matchugovsky, orange, centred, 18 apart); "PgUp - Previous Page" and "PgDown -
Next Page" grey at (570, 460) and (570, 480); the items. Keys: Page Up and Left a page back, Page Down and Right a page on
(round). The nine pages' text is read from the player's AirStrike3D.exe (the October build, as the game's end's; the
January build's addresses map one to one, but for one reworded line of the overview: "in the Game" for "in the Air Strike
3D"). Hanatoka's as II's (user decision 2026-10-24): Left / Right only, the hints "Left - Previous Page" / "Right - Next
Page"; the credits from our table.

**Built** (2026-10-25): `MenuLook::AirStrike3D` (AirStrike 3D's repo: `mMenus` on), type 1 (`Menus::addPicture`,
`drawPicture`), the bars (`drawAirStrike3DBars`), the main menu with the banner (`Menus::Preview`'s object, position and
viewport; the renderer's preview pass takes the viewport), the quit confirmation, the pause menu, the background level,
the progress' defaults (the helicopters and levels, game.bin's tables); the start-game menu
(`buildStartGameAirStrike3D`, `drawStartGameAirStrike3D`, the list's and cycler's AirStrike 3D branches, the grid as our
item type 8: `drawGrid`, `gridKey`, `chooseHelicopter`; `HudTexture::StartHeader0` … `Icons3`), its keys' and pad's
sections; Mission Complete, the game's end and Game Over (`openMissionComplete` / `openGameDone` / `openGameOver`'s
AirStrike 3D forms, `drawMissionCompleteAirStrike3D`, `drawGameOverAirStrike3D`, `drawDoneText` shared with II's;
the game's end's lines from the executable); Top Scores, the name entry, Options in II's tabs with Configure Controls, the
information pages and the credits (the builders' and frames' AirStrike 3D branches, `drawAirStrike3DHeader`, the
slider's, binding rows', text field's and Device's look; `HudTexture::TopScores0` … `SlideButton2`; the pages'
addresses `PAGE_TEXT_AIRSTRIKE3D`). **Shortcuts**: the next level carries II's upgrades (AirStrike 3D's `G_NewGame`
clears the 20 weapon slots each level: its player record, with its game); Mission Complete's grid only by the mouse (the
pad steps past it; the keyboard's Up / Down stop on it, the original's quirk). **The loading picture** (built
2026-10-25; `menu\loading.tga`, 0x404230, from G_StartLevel: a black screen, the picture 256 square at (272, 172) unless
0x4d4375, a line 780 × the progress wide at (10, 595)): a level the menus ask for (`AirStrikeGame::requestLevel`) waits
for one frame drawing the black screen and the picture (no progress line: the load is one step here), then loads.

**Next**: II's and Gulf Thunder's loading comics (per level, `gfx\ui\comix`), the corner texts and extra images
(Settings.xml's), the tooltips.
