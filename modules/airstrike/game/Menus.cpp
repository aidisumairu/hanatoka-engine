#include "airstrike/game/Menus.h"

#include "airstrike/formats/Executable.h"
#include "airstrike/game/Sound.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <optional>
#include <span>
#include <tuple>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr uint32 FOCUSED = 0x1, DISABLED = 0x2, HIDDEN = 0x4, RIGHT = 0x2000, CENTRED = 0x4000, WHITE_LABEL = 0x10000,
			NO_HOVER_SOUND = 0x20000, NO_KEY_FOCUS = 0x40000000,	// (Hanatoka's: the mouse alone focuses it)
			SCROLLED_OUT = 0x20000000;							// (Hanatoka's: a scrolled row outside the rows shown)
		constexpr size_t MENU_STACK = 16;

		// The original's compare (1.0 < f != (f == 1.0)): true once the fade reaches 1
		bool fadedIn(float fade)							{ return fade >= 1.0f; }

		// UI_Init's sounds (0x42b1f0): menu1 for an activation (0x2111a24), menu2 when the mouse focuses an item (0x2111d2c)
		constexpr const char* CLICK_SOUND = "sounds\\menu1.wav";
		constexpr const char* FOCUS_SOUND = "sounds\\menu2.wav";

		// The disabled labels' colour (0xAABBGGRR; the others the look's: Menus::mHighlightColor, mLabelColor)
		constexpr uint32 GREY = 0x404040u;
		constexpr uint32 GULF_RED = 0xff0000ffu, GULF_GREY = 0xffbfbfbfu;	// Gulf Thunder's highlight and labels

		// The executable's tables for the start menus (0x49e6d8, 0x49e6f0, 0x49e678)
		constexpr const char* DIFFICULTIES[] = { "Very Easy", "Easy", "Normal", "Hard", "Nightmare" };
		constexpr const char* GAME_MODES[] = { "Single Player", "Cooperative" };
		constexpr const char* PLAYERS[] = { "Player 1", "Player 2" };
		// AirStrike 3D's (0x456e0c), and its grid's icons drawn 21 to the left (0x4559e4's flag 0x2000, per helicopter)
		constexpr const char* GAME_MODES_AIRSTRIKE3D[] = { "1 Player", "2 Players" };
		constexpr bool GRID_SHIFTED[] = { true, true, true, false, false, true, false, true, true, false };
		constexpr uint32 AIRSTRIKE3D_RED = 0xff0030c0u;		// AirStrike 3D's labels (its lists' and cyclers')
		constexpr uint32 AIRSTRIKE3D_FILL = 0x80000060u;	// its focused rows' fill, dark red (II's dark green 0x80006000)

		// Options' values (0x49e6a8, 0x49e6b4)
		constexpr const char* OFF_ON[] = { "Off", "On" };
		constexpr const char* CAMERAS[] = { "Low Pitch", "Default", "High Pitch", "Top-Down" };

		// The default bindings: the original's config.ini as installed (player 1: arrows, Ctrl / Mouse 1, Z, Shift /
		// Mouse 2, X, Space / Mouse 3, C, there the joystick second: left out, Hanatoka's gamepads have their own; player 2:
		// Q, A, W, S, E, D, T, G, F, H. The executable's own fallbacks, for a config.ini without them, differ: 2, 1 and 2
		// for the switches, player 2 as player 1)
		constexpr std::array<std::array<std::array<int, 2>, Menus::BINDINGS>, 2> DEFAULT_BINDINGS = { {
			{ { { 17, 200 }, { 90, -1 }, { 16, 201 }, { 88, -1 }, { 32, 202 }, { 67, -1 }, { 38, -1 }, { 40, -1 },
				{ 37, -1 }, { 39, -1 } } },
			{ { { 81, -1 }, { 65, -1 }, { 87, -1 }, { 83, -1 }, { 69, -1 }, { 68, -1 }, { 84, -1 }, { 71, -1 }, { 70, -1 },
				{ 72, -1 } } } } };

		// The gamepads' (user, 2026-10-24): RT fire, RB switch weapon, LT missile, LB switch missile, A / B use item, X / Y
		// switch item, the d-pad and the left stick to move
		constexpr std::array<std::array<int, 2>, Menus::BINDINGS> DEFAULT_PAD_BINDINGS = { { { Menus::PAD_RT, -1 },
			{ Menus::PAD_RB, -1 }, { Menus::PAD_LT, -1 }, { Menus::PAD_LB, -1 }, { Menus::PAD_A, Menus::PAD_B },
			{ Menus::PAD_X, Menus::PAD_Y }, { Menus::PAD_UP, Menus::PAD_LEFT_STICK + 2 }, { Menus::PAD_DOWN, Menus::PAD_LEFT_STICK + 3 },
			{ Menus::PAD_LEFT, Menus::PAD_LEFT_STICK }, { Menus::PAD_RIGHT, Menus::PAD_LEFT_STICK + 1 } } };

		// Configure Controls' rows (0x49d080): the name and the binding slot (1 … 10; 0 a gap, "-")
		struct ControlRow { const char* mName; int mSlot; };
		constexpr ControlRow CONTROL_ROWS[] = { { "Primary Attack", 1 }, { "Switch Weapon", 2 }, { "-", 0 }, { "Missile Attack", 3 },
			{ "Switch Missiles", 4 }, { "-", 0 }, { "Use Item", 5 }, { "Switch Item", 6 }, { "-", 0 }, { "Move Forward", 7 },
			{ "Move Backward", 8 }, { "Move Left", 9 }, { "Move Right", 10 } };

		// The key names (0x49d198) for the codes that aren't a digit, a letter, a numpad digit, F1 … F24 or a joystick button
		struct KeyName { int mKey; const char* mName; };
		constexpr KeyName KEY_NAMES[] = { { 8, "BACKSPACE" }, { 9, "TAB" }, { 12, "CLEAR" }, { 13, "ENTER" }, { 16, "SHIFT" },
			{ 17, "CTRL" }, { 18, "ALT" }, { 20, "CAPS LOCK" }, { 32, "SPACE" }, { 33, "PGUP" }, { 34, "PGDOWN" }, { 35, "End" },
			{ 36, "Home" }, { 37, "Left" }, { 38, "Up" }, { 39, "Right" }, { 40, "Down" }, { 45, "INS" }, { 46, "DEL" },
			{ 106, "*" }, { 107, "+" }, { 108, "SEPARATOR" }, { 109, "-" }, { 110, "-" }, { 111, "/" }, { 144, "NumLock" },
			{ 145, "Scroll Lock" }, { 186, ";" }, { 187, "=" }, { 188, "," }, { 189, "-" }, { 190, "." }, { 191, "/" },
			{ 219, "[" }, { 220, "\\" }, { 221, "]" }, { 222, "'" }, { 192, "~" }, { 200, "Mouse 1" }, { 201, "Mouse 2" },
			{ 202, "Mouse 3" }, { 203, "joy1" }, { 204, "joy2" }, { 205, "joy3" }, { 206, "joy4" }, { 241, "joyLeft" },
			{ 242, "joyRight" }, { 243, "joyUp" }, { 244, "joyDown" } };

		// A gamepad's names (Hanatoka's) per pad style: SDL's buttons 0 … 14 (the face buttons by position: Nintendo's
		// letters sit the other way round), then the triggers and the sticks' directions
		constexpr const char* PAD_NAMES[][15] = {
			{ "A", "B", "X", "Y", "Back", "Guide", "Start", "LS", "RS", "LB", "RB", "D-Pad Up", "D-Pad Down", "D-Pad Left", "D-Pad Right" },
			{ "Cross", "Circle", "Square", "Triangle", "Share", "PS", "Options", "L3", "R3", "L1", "R1", "D-Pad Up", "D-Pad Down",
				"D-Pad Left", "D-Pad Right" },
			{ "B", "A", "Y", "X", "Minus", "Home", "Plus", "LS", "RS", "L", "R", "D-Pad Up", "D-Pad Down", "D-Pad Left", "D-Pad Right" } };
		constexpr const char* PAD_TRIGGERS[][2] = { { "LT", "RT" }, { "L2", "R2" }, { "ZL", "ZR" } };
		constexpr const char* STICK_DIRECTIONS[] = { "Left", "Right", "Up", "Down" };
		constexpr const char* PAD_STYLES[] = { "Xbox", "PlayStation", "Nintendo" };
		constexpr const char* TRIGGER_FIRE[] = { "Off", "Primary", "Missile", "Both" };

		// General's rows from the originals' Video Setup dialog and Hanatoka's presentation (their ids 14 … 19); the display
		// rows Apply keeps (40 … 44), the scroller (45)
		constexpr const char* TEXTURE_FILTERS[] = { "Bilinear", "Trilinear", "Anisotropic" };
		constexpr const char* SCREEN_FILTERS[] = { "Pixel Art", "Nearest", "Linear" };
		constexpr const char* SCREEN_SHADERS[] = { "None", "Scanlines", "CRT", "Scale2x" };
		constexpr const char* RENDER_SCALES[] = { "50%", "60%", "70%", "80%", "90%", "100%" };	// (index × 10 + 50)
		constexpr const char* ASPECT_RATIOS[] = { "4:3", "16:9", "Auto" };
		constexpr int VSYNC_ID = 14, TEXTURE_FILTER_ID = 15, SCREEN_FILTER_ID = 16, SCREEN_SHADER_ID = 17, SYSTEM_CURSOR_ID = 18,
			SHOW_FPS_ID = 19, RENDER_SCALE_ID = 21, RENDERER_ID = 40, RESOLUTION_ID = 41, FRAME_RATE_ID = 42, FULLSCREEN_ID = 43, SOUND3D_ID = 44,
			SCROLLER_ID = 45, MOUSE_MOVEMENT_ID = 22, WEAPON_SWITCH_ID = 23, ASPECT_RATIO_ID = 24;
		constexpr int ROW_HEIGHT = 20, GENERAL_ROWS_SHOWN = 12;
		constexpr int TOUCH_SLOP = 10;			// (Hanatoka's) a finger moved this far up or down: a swipe, not a tap	// (General's rows from y 200: to 420 shown, in the panel)

		constexpr int DEVICE_ROW = 20;			// Configure Controls' Device (an id past the rows' table: Backspace there does nothing)
		// Its Touchscreen rows (Hanatoka's): Size (50 … 150 %), Opacity (20 … 100 %), Edit Layout; a value's index × 10 + the
		// first
		constexpr int TOUCH_SIZE_ID = 25, TOUCH_OPACITY_ID = 26, TOUCH_EDIT_ID = 27;
		constexpr int TOUCH_SIZE_FIRST = 50, TOUCH_OPACITY_FIRST = 20;
		std::vector<std::string> percents(int first, int last)
		{
			std::vector<std::string> values;
			for (int percent = first; percent <= last; percent += 10)
				values.push_back(std::to_string(percent) + "%");
			return values;
		}
		constexpr const char* TABS[] = { "General", "Enhancements", "Controls" };
		constexpr int TAB_ID = 30;				// the tabs' items: 30 … 32
		constexpr int OPTIONS_X = 190, OPTIONS_Y = 165, OPTIONS_WIDTH = 420, OPTIONS_HEIGHT = 320;	// the tabs' panel
		// AirStrike 3D's: its Options' box (0x428230: (210, 140) 380 × 290) made 30 taller for Configure Controls' rows
		// under the tabs
		constexpr int AIRSTRIKE3D_OPTIONS_X = 210, AIRSTRIKE3D_OPTIONS_Y = 140, AIRSTRIKE3D_OPTIONS_WIDTH = 380,
			AIRSTRIKE3D_OPTIONS_HEIGHT = 320;
		std::string deviceLabel(const std::string& device)	{ return (device == "Mouse") ? "Mouse & Keyboard" : device; }

		// The top scores' ranks by the level reached (0x49cba4)
		constexpr const char* RANKS[] = { "Cheater", "Rookie", "Junior Pilot", "Pilot", "Master Pilot", "Berserker", "Elite" };

		// The credits' frame (0x423ca0): the blank lines are a space
		constexpr const char* CREDITS[] = { "PROJECT LEADER", "{Dmitry Zakharov}", " ", "PROGRAMMING", "{Anton Petrov}", " ",
			"3D MODELING & LEVEL DESIGN", "{Evgeny Yakhin}", "{Anton Vakhlachev}", " ", "2D ART & TEXTURING", "{Ilya Borisov}",
			" ", "ADDITIONAL ART", "{Evgeny Khlunev}", " ", "MUSIC", "{Alexander Khomutovskiy}", " ", "SOUND EFFECTS",
			"{Konstantin Elgazin}" };
		// Gulf Thunder's (0x4226e0): Artyom Chernov added under the additional art
		constexpr const char* CREDITS_GULF[] = { "PROJECT LEADER", "{Dmitry Zakharov}", " ", "PROGRAMMING", "{Anton Petrov}",
			"{Alexey Trusov}", " ", "3D MODELING & LEVEL DESIGN", "{Evgeny Yakhin}", "{Anton Vakhlachev}", " ",
			"2D ART & TEXTURING", "{Ilya Borisov}", " ", "ADDITIONAL ART", "{Evgeny Khlunev}", "{Artyom Chernov}", " ", "MUSIC",
			"{Alexander Khomutovskiy}", " ", "SOUND EFFECTS", "{Konstantin Elgazin}" };

		// The executable's text (AirStrike 3D II 2.51), by address: the radio talk's table (0x49d530: per level, its start
		// then its end, a list of (speaker, text) pairs ended by a null text, or null for none) and the information pages'
		// title and lines (0x48b728 is the blank lines' " "), as each page's draw (0x429890 … 0x42a550) lists them
		constexpr uint32 TALK_TABLE = 0x49d530;
		constexpr size_t TALK_LISTS = 18 * 2;
		struct PageText { uint32 mTitle; std::array<uint32, 16> mLines; };	// the lines up to the first 0
		constexpr uint32 BLANK = 0x48b728;
		constexpr PageText PAGE_TEXT[] = {
			{ 0x48e150, { 0x48df18, 0x48df60, 0x48dfa0, 0x48dfe0, BLANK, 0x48dff0, 0x48e020, BLANK, 0x48e068, 0x48e0b0, 0x48e0f8,
				0x48e13c } },
			{ 0x48e340, { 0x48e15c, 0x48e16c, 0x48e1a8, 0x48e1e4, BLANK, 0x48e200, 0x48e210, 0x48e24c, BLANK, 0x48e260, 0x48e270,
				0x48e2a4, BLANK, 0x48e2e0, 0x48e2f0, 0x48e328 } },
			{ 0x48e50c, { 0x48e360, 0x48e36c, 0x48e3ac, 0x48e3e8, 0x48e420, BLANK, 0x48e440, 0x48e450, 0x48e48c, BLANK, 0x48e4bc,
				0x48e4c8, 0x48e4f8 } },
			{ 0x48e5d0, { 0x48e52c, 0x48e53c, 0x48e578, BLANK, 0x48e5ac, 0x48e5bc } },
			{ 0x48e828, { 0x48e5f0, 0x48e604, 0x48e640, BLANK, 0x48e680, 0x48e690, BLANK, 0x48e6c8, 0x48e6e8, 0x48e728, 0x48e764,
				BLANK, 0x48e76c, 0x48e788, 0x48e7c4, 0x48e7fc } },
			{ 0x48e8c0, { 0x48e840, 0x48e854, 0x48e88c } },
			{ 0x48ea84, { 0x48e8d8, 0x48e8e8, 0x48e924, BLANK, 0x48e950, 0x48e960, BLANK, 0x48e98c, 0x48e99c, BLANK, 0x48e9d8,
				0x48e9ec, 0x48ea24, 0x48ea5c } },
			{ 0x48eb70, { 0x48ea98, 0x48eaac, 0x48eae0, BLANK, 0x48eb10, 0x48eb20, 0x48eb4c } } };
		// The game's end's lines, as 0x4281c0 lists them
		constexpr uint32 GAME_DONE_TEXT[] = { 0x48db10, BLANK, 0x48db24, 0x48db60, 0x48db9c, BLANK, 0x48dbd0, 0x48dc14, 0x48dc50,
			BLANK, 0x48dc68 };

		// Gulf Thunder 2.71's: the talk's table 0x49b378 (24 levels: only missions 10 and 24 have talk), the seven pages
		// (0x427ed0 … 0x428a20: the primary weapons on two), the game's end (0x4267f0); 0x48a018 the blank lines
		constexpr uint32 TALK_TABLE_GULF = 0x49b378;
		constexpr size_t TALK_LISTS_GULF = 24 * 2;
		constexpr uint32 BLANK_GULF = 0x48a018;
		constexpr PageText PAGE_TEXT_GULF[] = {
			{ 0x48c0d0, { 0x48be88, 0x48bed0, 0x48bf10, 0x48bf50, BLANK_GULF, 0x48bf60, 0x48bfa0, BLANK_GULF, 0x48bfe8, 0x48c030,
				0x48c078, 0x48c0bc } },
			{ 0x48c2c0, { 0x48c0dc, 0x48c0ec, 0x48c128, 0x48c164, BLANK_GULF, 0x48c180, 0x48c190, 0x48c1cc, BLANK_GULF, 0x48c1e0,
				0x48c1f0, 0x48c224, BLANK_GULF, 0x48c260, 0x48c270, 0x48c2a8 } },
			{ 0x48c48c, { 0x48c2e0, 0x48c2ec, 0x48c32c, 0x48c368, 0x48c3a0, BLANK_GULF, 0x48c3c0, 0x48c3d0, 0x48c40c, BLANK_GULF,
				0x48c43c, 0x48c448, 0x48c478 } },
			{ 0x48c6e4, { 0x48c4ac, 0x48c4c0, 0x48c4fc, BLANK_GULF, 0x48c53c, 0x48c54c, BLANK_GULF, 0x48c584, 0x48c5a4, 0x48c5e4,
				0x48c620, BLANK_GULF, 0x48c628, 0x48c644, 0x48c680, 0x48c6b8 } },
			{ 0x48c77c, { 0x48c6fc, 0x48c710, 0x48c748 } },
			{ 0x48c940, { 0x48c794, 0x48c7a4, 0x48c7e0, BLANK_GULF, 0x48c80c, 0x48c81c, BLANK_GULF, 0x48c848, 0x48c858, BLANK_GULF,
				0x48c894, 0x48c8a8, 0x48c8e0, 0x48c918 } },
			{ 0x48ca2c, { 0x48c954, 0x48c968, 0x48c99c, BLANK_GULF, 0x48c9cc, 0x48c9dc, 0x48ca08 } } };
		constexpr uint32 GAME_DONE_TEXT_GULF[] = { 0x48ba68, BLANK_GULF, 0x48ba7c, 0x48bab8, 0x48baf4, BLANK_GULF, 0x48bb28,
			0x48bb6c, 0x48bba8, BLANK_GULF, 0x48bbc0 };

		// AirStrike 3D's game's end (0x424520's lines; the October 2007 build's addresses, AirStrike3D.exe with the startup
		// fix: the January build's are 0x4486c0, 0x446abc, 0x4486d4, 0x448710, 0x448744)
		constexpr uint32 GAME_DONE_TEXT_AIRSTRIKE3D[] = { 0x449d6c, 0x447abc, 0x449d80, 0x449dbc, 0x449df0 };
		// Its information pages (0x426060's nine, the October build's addresses as above; 0x447abc the blank lines). The
		// October build reworded one line of the overview (0x44a518: "in the Game" for "in the Air Strike 3D")
		constexpr uint32 BLANK_AIRSTRIKE3D = 0x447abc;
		constexpr PageText PAGE_TEXT_AIRSTRIKE3D[] = {
			{ 0x44a1f8, { 0x449ea4, 0x449ed8, 0x449f20, 0x449f68, 0x449fb4, BLANK_AIRSTRIKE3D, 0x449fd0, 0x44a01c, BLANK_AIRSTRIKE3D,
				0x44a048, 0x44a090, 0x44a0d8, 0x44a120, 0x44a170, 0x44a1bc } },
			{ 0x44a430, { 0x44a210, 0x44a258, 0x44a2a0, 0x44a2e8, 0x44a330, 0x44a370, 0x44a3b8, 0x44a400, BLANK_AIRSTRIKE3D,
				0x44a410 } },
			{ 0x44a688, { 0x44a448, 0x44a488, 0x44a4c8, 0x44a508, BLANK_AIRSTRIKE3D, 0x44a518, 0x44a558, BLANK_AIRSTRIKE3D,
				0x44a5a0, 0x44a5e8, 0x44a630, 0x44a674 } },
			{ 0x44a850, { 0x44a694, 0x44a6a4, 0x44a6e0, BLANK_AIRSTRIKE3D, 0x44a71c, 0x44a72c, 0x44a768, BLANK_AIRSTRIKE3D,
				0x44a77c, 0x44a78c, 0x44a7c8, BLANK_AIRSTRIKE3D, 0x44a7fc, 0x44a808, 0x44a840, BLANK_AIRSTRIKE3D } },
			{ 0x44aa94, { 0x44a870, 0x44a884, 0x44a8c0, BLANK_AIRSTRIKE3D, 0x44a904, 0x44a914, BLANK_AIRSTRIKE3D, 0x44a954,
				0x44a95c, 0x44a99c, 0x44a9d8, 0x44aa18, BLANK_AIRSTRIKE3D, 0x44aa30, 0x44aa3c, 0x44aa7c } },
			{ 0x44ab3c, { 0x44aab4, 0x44aac4, 0x44ab00, BLANK_AIRSTRIKE3D, 0x44ab18, 0x44ab28 } },
			{ 0x44ad90, { 0x44ab5c, 0x44ab70, 0x44abac, BLANK_AIRSTRIKE3D, 0x44abec, 0x44abfc, BLANK_AIRSTRIKE3D, 0x44ac34,
				0x44ac54, 0x44ac90, 0x44accc, BLANK_AIRSTRIKE3D, 0x44acd4, 0x44acf0, 0x44ad2c, 0x44ad64 } },
			{ 0x44ae28, { 0x44ada8, 0x44adbc, 0x44adf4 } },
			{ 0x44aff0, { 0x44ae40, 0x44ae50, 0x44ae8c, BLANK_AIRSTRIKE3D, 0x44aecc, 0x44aedc, BLANK_AIRSTRIKE3D, 0x44af04,
				0x44af14, BLANK_AIRSTRIKE3D, 0x44af50, 0x44af64, 0x44afa0, 0x44afd8 } } };
		// Its credits, the information's last page (0x425f90; two blank lines first, under "CREDITS")
		constexpr const char* CREDITS_AIRSTRIKE3D[] = { " ", " ", "PROGRAMMING", "Anton Petrov", " ", "ART & LEVEL DESIGN",
			"Dmitry Zakharov", " ", "SOUND EFFECTS", "Konstantin Elgazin", " ", "MUSIC", "Alexander Matchugovsky" };

		// The information pages' pictures (0x4179f0, white, 66 × 35 at x 60): the page, the sheet, y, the UVs, the blend
		struct PageIcon { int mPage; HudTexture mTexture; int mY; std::array<float, 4> mUv; BlendMode mBlend; };
		constexpr HudTexture W = HudTexture::Weapons, M = HudTexture::Missiles, I = HudTexture::Items;
		constexpr BlendMode ALPHA = BlendMode::Alpha, ADD = BlendMode::Add;
		constexpr PageIcon PAGE_ICONS[] = {
			{ 1, W, 194, { 0.0f, 0.727f, 0.258f, 1.0f }, ADD }, { 1, W, 286, { 0.516f, 0.727f, 0.774f, 1.0f }, ADD },
			{ 1, W, 358, { 0.774f, 0.453f, 1.0f, 0.727f }, ADD }, { 1, W, 430, { 0.0f, 0.453f, 0.258f, 0.727f }, ADD },
			{ 2, W, 194, { 0.258f, 0.453f, 0.516f, 0.727f }, ADD }, { 2, W, 295, { 0.516f, 0.453f, 0.774f, 0.727f }, ADD },
			{ 2, W, 365, { 0.258f, 0.727f, 0.516f, 1.0f }, ADD },
			{ 3, W, 194, { 0.774f, 0.727f, 1.0f, 1.0f }, ADD }, { 3, W, 260, { 0.0f, 0.18f, 0.258f, 0.453f }, ADD },
			{ 4, M, 194, { 0.0f, 0.727f, 0.258f, 1.0f }, ALPHA }, { 4, M, 260, { 0.516f, 0.727f, 0.774f, 1.0f }, ALPHA },
			{ 4, M, 328, { 0.258f, 0.727f, 0.516f, 1.0f }, ALPHA }, { 4, M, 418, { 0.774f, 0.727f, 0.998f, 1.0f }, ALPHA },
			{ 5, M, 194, { 0.0f, 0.501f, 0.258f, 0.727f }, ALPHA },
			{ 6, I, 194, { 0.258f, 0.453f, 0.516f, 0.727f }, ALPHA }, { 6, I, 256, { 0.774f, 0.727f, 0.998f, 1.0f }, ALPHA },
			{ 6, I, 310, { 0.258f, 0.727f, 0.516f, 1.0f }, ALPHA }, { 6, I, 378, { 0.0f, 0.453f, 0.258f, 0.727f }, ADD },
			{ 7, I, 194, { 0.516f, 0.453f, 0.774f, 0.727f }, ALPHA }, { 7, I, 256, { 0.774f, 0.453f, 0.998f, 0.727f }, ALPHA } };
		// AirStrike 3D's (0x426060's pages)
		constexpr PageIcon PAGE_ICONS_AIRSTRIKE3D[] = {
			{ 3, W, 154, { 0.0f, 0.727f, 0.258f, 1.0f }, ADD }, { 3, W, 226, { 0.258f, 0.727f, 0.516f, 1.0f }, ADD },
			{ 3, W, 298, { 0.516f, 0.727f, 0.774f, 1.0f }, ADD }, { 3, W, 370, { 0.774f, 0.727f, 0.998f, 1.0f }, ADD },
			{ 4, W, 154, { 0.516f, 0.453f, 0.774f, 0.727f }, ADD }, { 4, W, 220, { 0.774f, 0.453f, 0.998f, 0.727f }, ADD },
			{ 4, W, 298, { 0.0f, 0.18f, 0.258f, 0.453f }, ADD }, { 4, W, 380, { 0.258f, 0.453f, 0.516f, 0.727f }, ADD },
			{ 5, W, 154, { 0.0f, 0.453f, 0.258f, 0.727f }, ADD }, { 5, W, 220, { 0.258f, 0.18f, 0.516f, 0.453f }, ADD },
			{ 6, M, 154, { 0.0f, 0.727f, 0.258f, 1.0f }, ALPHA }, { 6, M, 220, { 0.516f, 0.727f, 0.774f, 1.0f }, ALPHA },
			{ 6, M, 288, { 0.258f, 0.727f, 0.516f, 1.0f }, ALPHA }, { 6, M, 378, { 0.774f, 0.727f, 0.998f, 1.0f }, ALPHA },
			{ 7, M, 154, { 0.0f, 0.501f, 0.258f, 0.727f }, ALPHA },
			{ 8, I, 154, { 0.516f, 0.727f, 0.774f, 1.0f }, ALPHA }, { 8, I, 216, { 0.774f, 0.727f, 0.998f, 1.0f }, ALPHA },
			{ 8, I, 270, { 0.258f, 0.727f, 0.516f, 1.0f }, ALPHA }, { 8, I, 348, { 0.0f, 0.453f, 0.258f, 0.727f }, ADD } };
	}

	Menus::Menus(Sound& sound, MenuLook look) : mSound(sound), mLook(look)
	{
		if (isGulf())
		{
			mHighlightColor = GULF_RED;
			mLabelColor = GULF_GREY;
			mInterface = HudTexture::InterfaceGulf;
		}
		if (isAirStrike3D())
			mLabelColor = AIRSTRIKE3D_RED;
		mMain.mKind = Kind::Main;
		mQuitConfirm.mKind = Kind::QuitConfirm;
		if (isAirStrike3D())
			buildAirStrike3D();
		else
			buildConfirmLabels();

		mStartGame.mKind = Kind::StartGame;
		mChooseHelicopter.mKind = Kind::ChooseHelicopter;
		mCredits.mKind = Kind::Credits;
		mTopScores.mKind = Kind::TopScores;
		mOptionsMenu.mKind = Kind::Options;
		mControls.mKind = Kind::Controls;
		mPause.mKind = Kind::Pause;
		mMissionComplete.mKind = Kind::MissionComplete;
		mGameOver.mKind = Kind::GameOver;
		mGameDone.mKind = Kind::GameDone;
		mNameEntry.mKind = Kind::NameEntry;
		mEnhancements.mKind = Kind::Enhancements;
		mInformation.mKind = Kind::Information;
		mTalk.mKind = Kind::Talk;
		mHint.mKind = Kind::Hint;
		// (Hanatoka's) the touch controls' edit view: Reset (2) and Done (1) in the middle, the controls round them
		mTouchLayout.mKind = Kind::TouchLayout;
		for (const auto& [id, text, x] : { std::tuple(2, " Reset ", 340), std::tuple(1, " Done ", 460) })
		{
			Item& button = mTouchLayout.mItems.emplace_back();
			button.mId = id;
			button.mFlags = CENTRED;
			button.mLabel = text;
			button.mX = x;
			button.mY = 300;
			setUpButton(button);
		}
	}

	void Menus::buildConfirmLabels()
	{
		buildMain(false);
		// 0x428090: the quit confirmation's two labels, centred, YES (1) at x 300 and NO (2) at x 500, y 330
		struct Label { int mId; const char* mLabel; int mX; };
		static constexpr Label LABELS[] = { { 1, " YES ", 300 }, { 2, " NO ", 500 } };
		for (const Label& label : LABELS)
		{
			Item& item = mQuitConfirm.mItems.emplace_back();
			item.mType = 0;
			item.mId = label.mId;
			item.mFlags = CENTRED;
			item.mLabel = label.mLabel;
			item.mX = label.mX;
			item.mY = 330;
			setUpLabel(item);
		}
	}

	Menus::Item& Menus::addPicture(Menu& menu, int id, int x, int y, int width, int height, HudTexture texture,
		HudTexture focused, const std::array<float, 4>& uv)
	{
		Item& item = menu.mItems.emplace_back();
		item.mType = 1;
		item.mId = id;
		item.mX = x;
		item.mY = y;
		item.mImageWidth = width;
		item.mImageHeight = height;
		item.mTexture = texture;
		item.mTexture2 = focused;
		item.mUv = uv;
		setUpImage(item);			// (UI_AddItem 0x426b20, type 1: placed by its size)
		return item;
	}

	void Menus::buildAirStrike3D()
	{
		// 0x4275e0: the main menu's picture buttons, strips of mmenu_1.tga (mmenu_2.tga added when focused) 320 wide at x
		// 240, the handler 0x4271b0: Start Game, Top Scores, Options, Information, Exit
		struct Strip { int mId; int mY; int mHeight; float mV0, mV1; };
		static constexpr Strip MAIN[] = { { 1, 250, 33, 0.8711f, 1.0f }, { 2, 283, 35, 0.7344f, 0.8711f },
			{ 3, 318, 35, 0.5977f, 0.7344f }, { 4, 353, 35, 0.461f, 0.5977f }, { 5, 388, 35, 0.3242f, 0.461f } };
		for (const Strip& strip : MAIN)
			addPicture(mMain, strip.mId, 240, strip.mY, 320, strip.mHeight, HudTexture::MainMenu1, HudTexture::MainMenu2,
				{ 0.0f, strip.mV0, 1.0f, strip.mV1 });
		// 0x424340: YES (1) and NO (2), the halves of yesno_1.tga (yesno_2.tga focused), the handler 0x4240d0
		addPicture(mQuitConfirm, 1, 250, 320, 95, 64, HudTexture::YesNo1, HudTexture::YesNo2, { 0.0f, 0.0f, 0.5278f, 1.0f });
		addPicture(mQuitConfirm, 2, 465, 320, 85, 64, HudTexture::YesNo1, HudTexture::YesNo2, { 0.5278f, 0.0f, 1.0f, 1.0f });
	}

	void Menus::buildMain(bool information)
	{
		// UI_BuildMenus (0x42b950): the main menu's text buttons, white, at least 200 wide, centred at x 400, 45 apart.
		// " Information " (id 4, y 365) only with the executable's pages (user decision 2026-10-24: read from the player's
		// copy); without them Credits and Quit move up a row into its place. (Gulf Thunder's 0x42a200: the labels unpadded,
		// 20 lower, at least 180 wide)
		struct Button { int mId; const char* mLabel; const char* mGulfLabel; int mY; };
		static constexpr Button BUTTONS[] = { { 1, " Start Game ", "Start Game", 230 }, { 2, " Top Scores ", "Top Scores", 275 },
			{ 3, " Options ", "Options", 320 }, { 4, " Information ", "Information", 365 }, { 7, " Credits ", "Credits", 410 },
			{ 5, " Quit ", "Quit", 455 } };
		mMain.mItems.clear();
		for (const Button& button : BUTTONS)
		{
			if (button.mId == 4 && !information)
				continue;
			Item& item = mMain.mItems.emplace_back();
			item.mId = button.mId;
			item.mFlags = CENTRED;
			item.mLabel = label(button.mLabel, button.mGulfLabel);
			item.mX = 400;
			item.mY = ((button.mY > 365 && !information) ? button.mY - 45 : button.mY) + (isGulf() ? 20 : 0);
			item.mMinWidth = isGulf() ? 180 : 200;
			setUpButton(item);
		}
		mMain.mFocused = -1;
		mMain.mHovered = -1;
	}

	void Menus::readOptions(const JsonValue& game, Options& options)
	{
		// The game's own: config.ini's names and defaults (Brightness 0.6, the volumes 0.5, Sound3D off, Camera 1,
		// MouseControl on), the bindings as Controls and Controls2
		options.mBrightness = float(std::clamp(game.getNumber("Brightness", 0.6), 0.0, 1.0));
		options.mSfxVolume = float(std::clamp(game.getNumber("SfxVolume", 0.5), 0.0, 1.0));
		options.mMusicVolume = float(std::clamp(game.getNumber("MusicVolume", 0.5), 0.0, 1.0));
		options.mSound3D = game.getBool("Sound3D", false);
		options.mCamera = int(std::clamp<int64>(game.getInt("Camera", 1), 0, 3));
		options.mTextureFilter = int(std::clamp<int64>(game.getInt("TextureFilter", 0), 0, 2));
		options.mRenderScale = int(std::clamp<int64>(game.getInt("RenderScale", 100), 50, 100)) / 10 * 10;
		options.mAspectRatio = int(std::clamp<int64>(game.getInt("AspectRatio", DEFAULT_ASPECT_RATIO), 0, 2));
		options.mSystemCursor = game.getBool("SystemCursor", false);
		options.mShowFps = game.getBool("ShowFPS", false);
		options.mBindings = DEFAULT_BINDINGS;
		static constexpr const char* SECTIONS[] = { "Controls", "Controls2" };
		for (size_t player = 0; player < 2; ++player)
		{
			const JsonValue* rows = game.find(SECTIONS[player]);
			if (nullptr == rows || !rows->isArray() || rows->getArray().size() != BINDINGS)
				continue;
			for (size_t row = 0; row < BINDINGS; ++row)
			{
				const JsonValue& keys = rows->getArray()[row];
				if (keys.isArray() && keys.getArray().size() == 2)
					options.mBindings[player][row] = { int(keys.getArray()[0].asInt(-1)), int(keys.getArray()[1].asInt(-1)) };
			}
		}
		// Hanatoka's: the gamepads' bindings as PadControls and PadControls2, ButtonLabels (0 Xbox, 1 PlayStation, 2
		// Nintendo), TriggerFireRate (0 off, 1 Primary Attack, 2 Missile Attack, 3 both)
		static constexpr const char* PAD_SECTIONS[] = { "PadControls", "PadControls2" };
		for (size_t player = 0; player < 2; ++player)
		{
			options.mPadBindings[player] = DEFAULT_PAD_BINDINGS;
			const JsonValue* rows = game.find(PAD_SECTIONS[player]);
			if (nullptr == rows || !rows->isArray() || rows->getArray().size() != BINDINGS)
				continue;
			for (size_t row = 0; row < BINDINGS; ++row)
			{
				const JsonValue& codes = rows->getArray()[row];
				if (codes.isArray() && codes.getArray().size() == 2)
					options.mPadBindings[player][row] = { int(codes.getArray()[0].asInt(-1)), int(codes.getArray()[1].asInt(-1)) };
			}
		}
		options.mPadLabels = PadStyle(std::clamp<int64>(game.getInt("ButtonLabels", 0), 0, 2));
		// Devices: each player's (player 1's mouse as MouseControl says when unset)
		options.mDevices = { game.getBool("MouseControl", true) ? DEVICE_MOUSE : DEVICE_KEYBOARD, DEVICE_KEYBOARD };
		if (const JsonValue* devices = game.find("Devices"); nullptr != devices && devices->isArray() && devices->getArray().size() == 2)
		{
			for (size_t player = 0; player < 2; ++player)
			{
				if (const std::string& device = devices->getArray()[player].asString(); !device.empty())
					options.mDevices[player] = device;
			}
		}
		if (options.mDevices[1] != DEVICE_KEYBOARD && options.mDevices[1] == options.mDevices[0])
			options.mDevices[1] = DEVICE_KEYBOARD;
		options.mTriggerFire = int(std::clamp<int64>(game.getInt("TriggerFireRate", 0), 0, 3));
		options.mMirroredPanels = game.getBool("MirroredPanels", true);
		options.mAnalogMovement = game.getBool("AnalogMovement", false);
		options.mMouseMovement = int(std::clamp<int64>(game.getInt("MouseMovement", 0), 0, 1));
		options.mWeaponSwitchPress = game.getBool("WeaponSwitchPress", false);
		options.mTouchSize = int(std::clamp<int64>(game.getInt("TouchSize", 100), 50, 150)) / 10 * 10;
		options.mTouchOpacity = int(std::clamp<int64>(game.getInt("TouchOpacity", 80), 20, 100)) / 10 * 10;
		options.mTouchOffsets = {};
		if (const JsonValue* places = game.find("TouchPlaces"); nullptr != places && places->isArray()
			&& places->getArray().size() == TOUCH_CONTROLS)
		{
			for (size_t i = 0; i < TOUCH_CONTROLS; ++i)
			{
				const JsonValue& place = places->getArray()[i];
				if (place.isArray() && place.getArray().size() == 2)
					options.mTouchOffsets[i] = { float(place.getArray()[0].asNumber()), float(place.getArray()[1].asNumber()) };
			}
		}
	}

	std::array<std::string, 2> Menus::devicesInUse(const std::array<std::string, 2>& chosen, bool mouse, bool keyboard,
		bool touchscreen, const std::vector<std::string>& pads)
	{
		std::array<std::string, 2> inUse;
		for (size_t player = 0; player < 2; ++player)
		{
			const std::string& device = chosen[player];
			const bool present = (device == DEVICE_KEYBOARD) ? keyboard : (device == DEVICE_MOUSE) ? mouse
				: (device == DEVICE_TOUCH) ? touchscreen : std::find(pads.begin(), pads.end(), device) != pads.end();
			inUse[player] = (present || !touchscreen) ? device : std::string(DEVICE_TOUCH);
		}
		if (inUse[0] == DEVICE_TOUCH && inUse[1] == DEVICE_TOUCH)
		{
			const size_t back = (chosen[1] == DEVICE_TOUCH) ? 0 : 1;
			inUse[back] = chosen[back];
		}
		return inUse;
	}

	void Menus::writeOptions(const Options& options, JsonValue& game)
	{
		game["Brightness"] = double(options.mBrightness);
		game["SfxVolume"] = double(options.mSfxVolume);
		game["MusicVolume"] = double(options.mMusicVolume);
		game["Sound3D"] = options.mSound3D;
		game["Camera"] = int64(options.mCamera);
		game["TextureFilter"] = int64(options.mTextureFilter);
		game["RenderScale"] = int64(options.mRenderScale);
		game["AspectRatio"] = int64(options.mAspectRatio);
		game["SystemCursor"] = options.mSystemCursor;
		game["ShowFPS"] = options.mShowFps;
		game["ButtonLabels"] = int64(options.mPadLabels);
		JsonValue devices = JsonValue::makeArray();
		for (const std::string& device : options.mDevices)
			devices.push(device);
		game["Devices"] = devices;
		game["TriggerFireRate"] = int64(options.mTriggerFire);
		game["MirroredPanels"] = options.mMirroredPanels;
		game["AnalogMovement"] = options.mAnalogMovement;
		game["MouseMovement"] = int64(options.mMouseMovement);
		game["WeaponSwitchPress"] = options.mWeaponSwitchPress;
		game["TouchSize"] = int64(options.mTouchSize);
		game["TouchOpacity"] = int64(options.mTouchOpacity);
		JsonValue places = JsonValue::makeArray();
		for (const std::array<float, 2>& offset : options.mTouchOffsets)
		{
			JsonValue place = JsonValue::makeArray();
			place.push(double(offset[0]));
			place.push(double(offset[1]));
			places.push(place);
		}
		game["TouchPlaces"] = places;
		static constexpr const char* SECTIONS[] = { "Controls", "Controls2", "PadControls", "PadControls2" };
		for (size_t set = 0; set < 4; ++set)
		{
			JsonValue rows = JsonValue::makeArray();
			for (const std::array<int, 2>& keys : (set < 2) ? options.mBindings[set] : options.mPadBindings[set - 2])
			{
				JsonValue pair = JsonValue::makeArray();
				pair.push(int64(keys[0]));
				pair.push(int64(keys[1]));
				rows.push(pair);
			}
			game[SECTIONS[set]] = rows;
		}
	}

	void Menus::setContent(const Progress* progress, std::vector<std::string> levelNames, std::vector<Helicopter> helicopters)
	{
		mProgress = progress;
		mLevelNames = std::move(levelNames);
		mHelicopters = std::move(helicopters);
	}

	Menus::ExecutableText Menus::readExecutableText(const Executable& executable, MenuLook look)
	{
		// (AirStrike 3D has no radio talk)
		const bool gulf = look == MenuLook::GulfThunder, as3 = look == MenuLook::AirStrike3D;
		const uint32 table = gulf ? TALK_TABLE_GULF : TALK_TABLE;
		const std::span<const PageText> pages = as3 ? std::span<const PageText>(PAGE_TEXT_AIRSTRIKE3D)
			: gulf ? std::span<const PageText>(PAGE_TEXT_GULF) : std::span<const PageText>(PAGE_TEXT);
		const std::span<const uint32> gameDone = as3 ? std::span<const uint32>(GAME_DONE_TEXT_AIRSTRIKE3D)
			: gulf ? std::span<const uint32>(GAME_DONE_TEXT_GULF) : std::span<const uint32>(GAME_DONE_TEXT);
		ExecutableText text;
		for (size_t i = 0; i < (as3 ? 0 : gulf ? TALK_LISTS_GULF : TALK_LISTS); ++i)
		{
			std::vector<ExecutableText::Line>& lines = text.mTalk.emplace_back();
			for (uint32 entry = executable.word(table + uint32(i) * 4).value_or(0); entry != 0; entry += 8)
			{
				const uint32 address = executable.word(entry + 4).value_or(0);
				if (address == 0)
					break;
				lines.push_back({ int(executable.word(entry).value_or(0)), executable.string(address) });
			}
		}
		for (const PageText& page : pages)
		{
			ExecutableText::Page& out = text.mPages.emplace_back();
			out.mTitle = executable.string(page.mTitle);
			for (size_t i = 0; i < page.mLines.size() && page.mLines[i] != 0; ++i)
				out.mLines.push_back(executable.string(page.mLines[i]));
		}
		for (uint32 address : gameDone)
			text.mGameDone.push_back(executable.string(address));
		return text;
	}

	Menus::ExecutableText::Entries Menus::ExecutableText::toEntries() const
	{
		Entries entries;
		entries.emplace_back("talk/count", std::to_string(mTalk.size()));
		for (size_t i = 0; i < mTalk.size(); ++i)
		{
			for (size_t j = 0; j < mTalk[i].size(); ++j)
			{
				entries.emplace_back(std::format("talk/{}/{}/speaker", i, j), std::to_string(mTalk[i][j].mSpeaker));
				entries.emplace_back(std::format("talk/{}/{}/text", i, j), mTalk[i][j].mText);
			}
		}
		for (size_t i = 0; i < mPages.size(); ++i)
		{
			entries.emplace_back(std::format("pages/{}/title", i), mPages[i].mTitle);
			for (size_t j = 0; j < mPages[i].mLines.size(); ++j)
				entries.emplace_back(std::format("pages/{}/line/{}", i, j), mPages[i].mLines[j]);
		}
		for (size_t i = 0; i < mGameDone.size(); ++i)
			entries.emplace_back(std::format("gamedone/{}", i), mGameDone[i]);
		return entries;
	}

	Menus::ExecutableText Menus::ExecutableText::fromEntries(const Entries& entries)
	{
		constexpr size_t MAX_INDEX = 1000;		// (the user folder's file: a damaged index doesn't grow a list unbounded)
		auto number = [](std::string_view text) -> std::optional<size_t>
		{
			size_t value = 0;
			const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
			return (error == std::errc() && end == text.data() + text.size() && value < MAX_INDEX) ? std::optional(value) : std::nullopt;
		};
		auto at = []<typename T>(std::vector<T>& list, size_t index) -> T&
		{
			if (list.size() <= index)
				list.resize(index + 1);
			return list[index];
		};
		ExecutableText text;
		for (const auto& [key, value] : entries)
		{
			std::vector<std::string_view> parts;
			for (size_t start = 0; start <= key.size();)
			{
				const size_t end = std::min(key.find('/', start), key.size());
				parts.push_back(std::string_view(key).substr(start, end - start));
				start = end + 1;
			}
			const std::optional<size_t> a = (parts.size() > 1) ? number(parts[1]) : std::nullopt;
			const std::optional<size_t> b = (parts.size() > 2) ? number(parts[2]) : std::nullopt;
			if (parts.size() == 2 && parts[0] == "talk" && parts[1] == "count" && number(value))
				text.mTalk.resize(*number(value));
			else if (parts.size() == 4 && parts[0] == "talk" && a && b && parts[3] == "speaker")
				at(at(text.mTalk, *a), *b).mSpeaker = int(number(value).value_or(0));
			else if (parts.size() == 4 && parts[0] == "talk" && a && b && parts[3] == "text")
				at(at(text.mTalk, *a), *b).mText = value;
			else if (parts.size() == 3 && parts[0] == "pages" && a && parts[2] == "title")
				at(text.mPages, *a).mTitle = value;
			else if (parts.size() == 4 && parts[0] == "pages" && a && parts[2] == "line" && number(parts[3]))
				at(at(text.mPages, *a).mLines, *number(parts[3])) = value;
			else if (parts.size() == 2 && parts[0] == "gamedone" && a)
				at(text.mGameDone, *a) = value;
		}
		return text;
	}

	void Menus::setExecutableText(ExecutableText text)
	{
		mText = std::move(text);
		if (!isAirStrike3D())
			buildMain(!mText.mPages.empty());
	}

	uint32 Menus::labelColor(uint32 flags) const
	{
		return (flags & DISABLED) ? GREY : (flags & FOCUSED) ? mHighlightColor : mLabelColor;
	}

	void Menus::setUpButton(Item& item) const
	{
		// 0x423e40: the label's width (at least the minimum), the caps 23 each side, 30 high; never a focus sound; then
		// placed by 0x42ad40
		const int label = textWidth(item.mLabel);
		item.mFlags |= NO_HOVER_SOUND;
		item.mWidth = float(label);
		item.mSlide = 0.0f;
		if (isAirStrike3D())
		{
			// (Hanatoka's: AirStrike 3D has no text buttons; Configure Controls' Device is a row of text, 16 high)
			place(item, label, 16);
			return;
		}
		if (isGulf())
		{
			// Gulf Thunder's 0x4228a0: the box the label's width (or the minimum, else the label's width kept as it), 37
			// high, the caps inside it
			if (item.mMinWidth > label)
				item.mWidth = float(item.mMinWidth);
			else
				item.mMinWidth = label;
			place(item, item.mMinWidth, 37);
			return;
		}
		int width = label + 46;
		if (float(item.mMinWidth) > float(label))
		{
			width = item.mMinWidth + 46;
			item.mWidth = float(item.mMinWidth);
		}
		place(item, width, 30);
	}

	void Menus::setUpLabel(Item& item)
	{
		// UI_AddItem (0x42adb0), type 0: 10 a character (the label's length, not its glyphs), 16 high
		place(item, int(item.mLabel.size()) * 10, 16);
	}

	void Menus::setUpImage(Item& item)
	{
		// UI_AddItem, type 2: its own size
		place(item, item.mImageWidth, item.mImageHeight);
	}

	void Menus::setUpList(Item& item)
	{
		// 0x424800: never a focus sound; the rows that fit 20 high in the box less 4; the selection and the first row
		// shown at 0; the mouse finds the whole box
		item.mFlags |= NO_HOVER_SOUND;
		item.mRows = (item.mBoxHeight - 4) / 20;
		item.mValue = 0;
		item.mFirst = 0;
		item.mTop = item.mY;
		item.mBottom = item.mY + item.mBoxHeight;
		item.mLeft = item.mX;
		item.mRight = item.mX + item.mBoxWidth;
	}

	void Menus::setUpCycler(Item& item)
	{
		// 0x425020: never a focus sound; the value at 0; the box from 16 before the label to 16 past the widest value,
		// 16 high
		item.mFlags |= NO_HOVER_SOUND;
		item.mValue = 0;
		int widest = 0;
		for (const std::string& value : item.mValues)
			widest = std::max(widest, textWidth(value));
		item.mLeft = item.mX - textWidth(item.mLabel) - 16;
		item.mTop = item.mY;
		item.mRight = item.mX + 16 + widest;
		item.mBottom = item.mY + 16;
	}

	void Menus::place(Item& item, int width, int height)
	{
		// 0x42ad40: centred (0x4000) x ± half the width, right-aligned (0x2000) ending at x, else from x
		item.mTop = item.mY;
		item.mBottom = item.mY + height;
		if (item.mFlags & CENTRED)
		{
			item.mLeft = item.mX - width / 2;
			item.mRight = item.mX + width / 2;
		}
		else if (item.mFlags & RIGHT)
		{
			item.mLeft = item.mX - width;
			item.mRight = item.mX;
		}
		else
		{
			item.mLeft = item.mX;
			item.mRight = item.mX + width;
		}
	}

	void Menus::buildStartGame()
	{
		// 0x42d8b0: the levels found in the level list (0x40d410 on each id; the others left out), enabled when open; the
		// last game's level selected when it's 1 … 17; Difficulty at Normal, Game mode from the last choice; Back, Next
		Menu& menu = mStartGame;
		menu.mItems.clear();
		Item list;
		list.mType = 5;
		list.mX = 190;
		list.mY = 200;
		list.mBoxWidth = 420;
		list.mBoxHeight = 144;
		if (nullptr != mProgress)
		{
			for (size_t i = 0; i < mProgress->mLevels.size(); ++i)
			{
				if (i < mLevelNames.size() && !mLevelNames[i].empty())
				{
					list.mValues.push_back(mLevelNames[i]);
					list.mEnabled.push_back(mProgress->mLevels[i].mOpen);
				}
			}
		}
		setUpList(list);
		if (nullptr != mProgress && mProgress->mLastLevel >= 1 && mProgress->mLastLevel <= 17)
			list.mValue = mProgress->mLastLevel;
		menu.mItems.push_back(list);

		struct Cycler { int mId; const char* mLabel; int mY; const char* const* mValues; size_t mCount; };
		const Cycler cyclers[] = { { 3, "Difficulty:", 375, DIFFICULTIES, std::size(DIFFICULTIES) },
			{ 4, "Game mode:", 405, GAME_MODES, std::size(GAME_MODES) } };
		for (const Cycler& cycler : cyclers)
		{
			Item& item = menu.mItems.emplace_back();
			item.mType = 6;
			item.mId = cycler.mId;
			item.mFlags = 0x2100;
			item.mLabel = cycler.mLabel;
			item.mX = 400;
			item.mY = cycler.mY;
			item.mValues.assign(cycler.mValues, cycler.mValues + cycler.mCount);
			setUpCycler(item);
		}
		menu.mItems[1].mValue = 2;
		menu.mItems[2].mValue = mChoices.mCoop ? 1 : 0;

		struct Button { int mId; const char* mLabel; const char* mGulfLabel; int mX; };
		static constexpr Button BUTTONS[] = { { 1, " Back ", "   Back   ", 40 }, { 2, " Next ", "   Next   ", 645 } };
		for (const Button& button : BUTTONS)
		{
			Item& item = menu.mItems.emplace_back();
			item.mId = button.mId;
			item.mFlags = NO_KEY_FOCUS;			// (Hanatoka's: Escape and Return for the keys and the pad)
			item.mLabel = label(button.mLabel, button.mGulfLabel);
			item.mX = button.mX;
			item.mY = 520;
			setUpButton(item);
		}
		menu.mFocused = -1;
		menu.mHovered = -1;
	}

	void Menus::buildStartGameAirStrike3D()
	{
		// AirStrike 3D's 0x428db0: the mission list (its type 4) of the levels found in the level list (0x4062c0), enabled
		// when open, the first selected; Difficulty (Normal) and Game mode (the last choice, 0x1fda333) (its type 5, the
		// handler 0x428a50 for Game mode); the helicopters' grid (type 7, 0x421e70: each player's choice, the locked ones
		// from the progress); Back (1) and Start (2), back_1 / start_1 (back_2 / start_2 focused), the handler 0x428a50
		Menu& menu = mStartGame;
		menu.mItems.clear();
		Item list;
		list.mType = 5;
		list.mX = 295;
		list.mY = 160;
		list.mBoxWidth = 420;
		list.mBoxHeight = 106;
		if (nullptr != mProgress)
		{
			for (size_t i = 0; i < mProgress->mLevels.size(); ++i)
			{
				if (i < mLevelNames.size() && !mLevelNames[i].empty())
				{
					list.mValues.push_back(mLevelNames[i]);
					list.mEnabled.push_back(mProgress->mLevels[i].mOpen);
				}
			}
		}
		setUpList(list);
		menu.mItems.push_back(list);

		struct Cycler { int mId; const char* mLabel; int mY; const char* const* mValues; size_t mCount; };
		const Cycler cyclers[] = { { 3, "Difficulty:", 184, DIFFICULTIES, std::size(DIFFICULTIES) },
			{ 4, "Game mode:", 224, GAME_MODES_AIRSTRIKE3D, std::size(GAME_MODES_AIRSTRIKE3D) } };
		for (const Cycler& cycler : cyclers)
		{
			Item& item = menu.mItems.emplace_back();
			item.mType = 6;
			item.mId = cycler.mId;
			item.mFlags = 0x2100;
			item.mLabel = cycler.mLabel;
			item.mX = 160;
			item.mY = cycler.mY;
			item.mValues.assign(cycler.mValues, cycler.mValues + cycler.mCount);
			setUpCycler(item);
		}
		menu.mItems[1].mValue = 2;
		menu.mItems[2].mValue = mChoices.mCoop ? 1 : 0;

		// The grid: 5 × 2 cells 72 apart, the mouse finds it 352 × 136
		Item& grid = menu.mItems.emplace_back();
		grid.mType = 8;
		grid.mX = 224;
		grid.mY = 304;
		place(grid, 352, 136);

		addPicture(menu, 1, 50, 450, 128, 64, HudTexture::Back1, HudTexture::Back2, { 0.0f, 0.0f, 1.0f, 1.0f });
		addPicture(menu, 2, 605, 450, 150, 64, HudTexture::Start1, HudTexture::Start2, { 0.0f, 0.0f, 1.0f, 1.0f });
		menu.mFocused = -1;
		menu.mHovered = -1;
		mSection = 1;								// (Hanatoka's keys and pad: the missions first)
	}

	bool Menus::helicopterLocked(int helicopter) const
	{
		return nullptr == mProgress || size_t(helicopter) >= mProgress->mHelicopters.size()
			|| !mProgress->mHelicopters[size_t(helicopter)].mOpen;
	}

	void Menus::gridKey(Menu& menu, int key)
	{
		// AirStrike 3D's 0x421fb0: Tab the first item focused (0x426bf0); the left button over a cell (64 square, edges
		// in) of an open helicopter chooses it: player 1's, in co-op player 1's and player 2's in turn (+0x40)
		const Item& grid = menu.mItems[size_t(menu.mFocused)];
		if (key == KEY_TAB)
		{
			if (const int first = nextKeyFocus(menu, -1, 1); first >= 0)
				setFocus(menu, first);
			return;
		}
		if (key != MOUSE_LEFT)
			return;
		for (int i = 0; i < 10; ++i)
		{
			const int x = grid.mX + (i % 5) * 72, y = grid.mY + (i / 5) * 72;
			if (x <= mMouseX && mMouseX <= x + 64 && y <= mMouseY && mMouseY <= y + 64)
			{
				chooseHelicopter(i);
				return;
			}
		}
	}

	void Menus::chooseHelicopter(int helicopter)
	{
		if (helicopterLocked(helicopter))
			return;
		if (!mChoices.mCoop)
		{
			mChoices.mHelicopters[0] = helicopter;
			return;
		}
		mChoices.mHelicopters[mGridSecond ? 1 : 0] = helicopter;
		mGridSecond = !mGridSecond;
	}

	void Menus::drawGrid(const Item& grid, Layer2D& layer) const
	{
		// AirStrike 3D's 0x4220a0: per cell (5 × 2, 72 apart) a dark red outline 64 square (opaque); white, the chosen
		// one's icon_border_2 added round it 72 square (player 2's too in co-op, unless the same); under the mouse, an open
		// one's added in the pulsing grey ((sin(2πc) × 0.5 + 0.5) × 255, as the picture buttons')
		const int pulse = int(pulseGrey());
		const int first = mChoices.mHelicopters[0], second = mChoices.mHelicopters[1];
		const auto cell = [&grid](int i) { return std::array<int, 2>{ grid.mX + (i % 5) * 72, grid.mY + (i / 5) * 72 }; };
		for (int i = 0; i < 10; ++i)
		{
			const auto [x, y] = cell(i);
			const float fx = float(x), fy = float(y);
			const bool hovered = x <= mMouseX && mMouseX <= x + 64 && y <= mMouseY && mMouseY <= y + 64;
			layer.addOutline(fx, fy, 64.0f, 64.0f, 0x64u, BlendMode::None);
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			if (i == first)
				layer.addQuad(HudTexture::IconBorder, fx - 4.0f, fy - 4.0f, 72.0f, 72.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Add);
			if (mChoices.mCoop && i == second && first != second)
				layer.addQuad(HudTexture::IconBorder, fx - 4.0f, fy - 4.0f, 72.0f, 72.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Add);
			if (hovered && !helicopterLocked(i))
			{
				const float grey = float(pulse) / 255.0f;
				layer.setColor(grey, grey, grey, 1.0f);
				layer.addQuad(HudTexture::IconBorder, fx - 4.0f, fy - 4.0f, 72.0f, 72.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Add);
			}
		}

		// The icons 85 square (some 21 left), white or locked 0x40 grey: from icons_2 added (twice when player 1's), then
		// icons_1 blended, a third of the sheets each; in co-op "P1" / "P2" in red on font_alpha at (+3 / +35, +48). The
		// tenth from icons_3's own halves, without the labels
		constexpr float GREY_40 = float(64.0 / 255.0);
		for (int i = 0; i < 10; ++i)
		{
			const auto [x, y] = cell(i);
			const float fx = float(x - (GRID_SHIFTED[i] ? 21 : 0)), fy = float(y);
			const float shade = helicopterLocked(i) ? GREY_40 : 1.0f;
			layer.setColor(shade, shade, shade, 1.0f);
			if (i < 9)
			{
				const float u = float(i % 3) * 0.332f, v = 0.668f - float(i / 3) * 0.332f;
				const std::array<float, 4> uv = { u, v, u + 0.332f, v + 0.332f };
				layer.addQuad(HudTexture::Icons2, fx, fy, 85.0f, 85.0f, uv, BlendMode::Add);
				if (i == first)
					layer.addQuad(HudTexture::Icons2, fx, fy, 85.0f, 85.0f, uv, BlendMode::Add);
				layer.addQuad(HudTexture::Icons1, fx, fy, 85.0f, 85.0f, uv, BlendMode::Alpha);
				if (mChoices.mCoop)
				{
					if (i == first)
						layer.addTextShadow("P1", x + 3, y + 48, 0xff0000ffu);
					if (i == second)
						layer.addTextShadow("P2", x + 35, y + 48, 0xff0000ffu);
				}
			}
			else
			{
				layer.addQuad(HudTexture::Icons3, fx, fy, 85.0f, 85.0f, { 0.332f, 0.336f, 0.664f, 1.0f }, BlendMode::Add);
				if (i == first)
					layer.addQuad(HudTexture::Icons3, fx, fy, 85.0f, 85.0f, { 0.332f, 0.336f, 0.664f, 1.0f }, BlendMode::Add);
				layer.addQuad(HudTexture::Icons3, fx, fy, 85.0f, 85.0f, { 0.0f, 0.336f, 0.332f, 1.0f }, BlendMode::Alpha);
			}
		}
	}

	void Menus::buildChooseHelicopter(bool inGame)
	{
		// 0x429530: the arrows, Start or Continue (in a game: Accept, id 8), Back (not in a game), the player cycler in
		// co-op. The shown player is the cycler's last value, and the cycler itself starts again at Player 1 (its setup; a
		// quirk, kept)
		Menu& menu = mChooseHelicopter;
		menu.mItems.clear();
		struct Arrow { int mId; int mX, mWidth, mHeight; std::array<float, 4> mUv; };
		const Arrow arrows[] = { { 6, 600, 16, 40, { 0.5078125f, 0.40234375f, 0.5703125f, 0.55859375f } },
			{ 7, 180, 20, 44, { 0.4296875f, 0.40234375f, 0.4921875f, 0.55859375f } } };
		const Arrow gulfArrows[] = { { 6, 600, 16, 40, { 0.546875f, 0.265625f, 0.609375f, 0.421875f } },
			{ 7, 180, 20, 44, { 0.46875f, 0.265625f, 0.53125f, 0.421875f } } };	// (Gulf Thunder's 0x427b70)
		for (const Arrow& arrow : isGulf() ? gulfArrows : arrows)
		{
			Item& item = menu.mItems.emplace_back();
			item.mType = 2;
			item.mId = arrow.mId;
			item.mX = arrow.mX;
			item.mY = 278;
			item.mTexture = mInterface;
			item.mFlags = NO_KEY_FOCUS;			// (Hanatoka's: Left / Right for the keys and the pad)
			item.mImageWidth = arrow.mWidth;
			item.mImageHeight = arrow.mHeight;
			item.mUv = arrow.mUv;
			setUpImage(item);
		}
		const bool resume = nullptr != mProgress && mChoices.mLevel >= 1 && mChoices.mLevel == mProgress->mLastLevel;
		Item& start = menu.mItems.emplace_back();
		start.mId = inGame ? 8 : 1;
		start.mFlags = RIGHT | NO_KEY_FOCUS;	// (Hanatoka's: Return for the keys and the pad)
		start.mLabel = inGame ? label(" Accept ", "  Accept  ") : resume ? " Continue " : label(" Start ", "  Start  ");
		start.mX = 760;
		start.mY = 520;
		setUpButton(start);
		if (!inGame)
		{
			Item& back = menu.mItems.emplace_back();
			back.mId = 2;
			back.mFlags |= NO_KEY_FOCUS;			// (Hanatoka's: Escape for the keys and the pad)
		back.mLabel = label(" Back ", "   Back   ");
			back.mX = 40;
			back.mY = 520;
			setUpButton(back);
		}
		if (mChoices.mCoop)
		{
			Item& player = menu.mItems.emplace_back();
			player.mType = 6;
			player.mId = 5;
			player.mFlags = 0x2100 | NO_KEY_FOCUS;	// (Hanatoka's: Up / Down for the keys and the pad)
			player.mLabel = "Player:";
			player.mX = 400;
			player.mY = 435;
			player.mValues.assign(std::begin(PLAYERS), std::end(PLAYERS));
			setUpCycler(player);
		}
		updateLocks();
		menu.mFocused = -1;
		menu.mHovered = -1;
	}

	void Menus::buildCredits()
	{
		// 0x423d90: " Back " (label "  Back  ") at (50, 520)
		Menu& menu = mCredits;
		menu.mItems.clear();
		Item& back = menu.mItems.emplace_back();
		back.mId = 1;
		back.mFlags |= NO_KEY_FOCUS;			// (Hanatoka's: Escape for the keys and the pad)
		back.mLabel = label("  Back  ", "   Back   ");
		back.mX = 50;
		back.mY = 520;
		setUpButton(back);
		menu.mFocused = -1;
		menu.mHovered = -1;
	}

	void Menus::buildInformation()
	{
		// 0x42a7b0: "Page:" (a cycler, flags 0x2100, at (400, 520): "1 of 8" … "8 of 8"), "  Back  " (id 1) at (50, 520).
		// (0x42a880 then registers weapons.tga, missiles.tga, items.tga: the HUD's sheets)
		// AirStrike 3D's 0x4263b0: "Page:" at (400, 440), "1 of 10" …: its nine pages and the credits; Back (1) a picture at
		// (50, 450)
		Menu& menu = mInformation;
		menu.mItems.clear();
		Item& page = menu.mItems.emplace_back();
		page.mType = 6;
		page.mFlags = 0x2100;
		page.mLabel = "Page:";
		page.mX = 400;
		page.mY = isAirStrike3D() ? 440 : 520;
		const size_t pages = mText.mPages.size() + (isAirStrike3D() ? 1 : 0);
		for (size_t i = 0; i < pages; ++i)
			page.mValues.push_back(std::to_string(i + 1) + " of " + std::to_string(pages));
		setUpCycler(page);
		if (isAirStrike3D())
		{
			addPicture(menu, 1, 50, 450, 128, 64, HudTexture::Back1, HudTexture::Back2, { 0.0f, 0.0f, 1.0f, 1.0f }).mFlags |= NO_KEY_FOCUS;
			menu.mFocused = -1;
			menu.mHovered = -1;
			return;
		}
		Item& back = menu.mItems.emplace_back();
		back.mId = 1;
		back.mFlags |= NO_KEY_FOCUS;			// (Hanatoka's: Escape for the keys and the pad)
		back.mLabel = label("  Back  ", "   Back   ");
		back.mX = 50;
		back.mY = 520;
		setUpButton(back);
		menu.mFocused = -1;
		menu.mHovered = -1;
	}

	void Menus::drawInformationPage(int page, Layer2D& layer) const
	{
		// The page's title white at (60, 120); its lines orange from y 184, 18 apart (the overview's at x 60, the others'
		// at 140 with the markup); its pictures, white
		// (AirStrike 3D's 0x426060: the title at (60, 80), the lines from 144, the story's and overview's three pages at x 60;
		// after its nine pages the credits, 0x425f90: "CREDITS" white centred at (400, 144), the lines orange centred from
		// 144)
		const bool as3 = isAirStrike3D();
		if (as3 && size_t(page) == mText.mPages.size())
		{
			layer.addText("CREDITS", 400, 144, 0xffffffu, Layer2D::TEXT_CENTRED);
			for (size_t i = 0; i < std::size(CREDITS_AIRSTRIKE3D); ++i)
				layer.addText(CREDITS_AIRSTRIKE3D[i], 400, 144 + int(i) * 18, mHighlightColor, Layer2D::TEXT_CENTRED);
			return;
		}
		if (page < 0 || size_t(page) >= mText.mPages.size())
			return;
		const ExecutableText::Page& text = mText.mPages[size_t(page)];
		layer.addText(text.mTitle, 60, as3 ? 80 : 120, 0xffffffu);
		const bool plain = page < (as3 ? 3 : 1);
		for (size_t i = 0; i < text.mLines.size(); ++i)
			layer.addText(text.mLines[i], plain ? 60 : 140, (as3 ? 144 : 184) + int(i) * 18, mHighlightColor,
				plain ? 0 : Layer2D::TEXT_MARKUP);
		// (Gulf Thunder's pages: II's pictures without II's third weapons page, 0x427ed0 … 0x428a20)
		const int iconPage = (isGulf() && page >= 3) ? page + 1 : page;
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		for (const PageIcon& icon : as3 ? std::span<const PageIcon>(PAGE_ICONS_AIRSTRIKE3D) : std::span<const PageIcon>(PAGE_ICONS))
		{
			if (icon.mPage == iconPage)
				layer.addQuad(icon.mTexture, 60.0f, float(icon.mY), 66.0f, 35.0f, icon.mUv, icon.mBlend);
		}
	}

	bool Menus::openTalk(int level, bool end)
	{
		// 0x4234b0: the list for the level's start or end; none: nothing (the caller goes on to Mission Complete at an
		// end). Else the talk (no items) pushed with its state cleared
		const int index = level * 2 + (end ? 1 : 0);
		if (level < 0 || size_t(index) >= mText.mTalk.size() || mText.mTalk[size_t(index)].empty())
			return false;
		mTalkIndex = index;
		mTalkLine = 0;
		mTalkChars = 0;
		mTalkTimer = 0.0f;
		mTalkFade = 0.0f;
		mTalkClosing = false;
		mTalk.mFocused = -1;
		mTalk.mHovered = -1;
		push(mTalk);
		return true;
	}

	Menus::Action Menus::talkKey(Menu& menu, int key)
	{
		// 0x423050: Return, Escape, Space and both buttons show the line at once, or, shown, end its hold (the clock to 4);
		// nothing while closing. The other keys: the default
		if (key != KEY_RETURN && key != KEY_ESCAPE && key != ' ' && key != MOUSE_LEFT && key != MOUSE_RIGHT)
			return defaultKey(menu, key);
		if (!mTalkClosing)
		{
			const std::string& text = mText.mTalk[size_t(mTalkIndex)][mTalkLine].mText;
			if (mTalkChars >= text.size())
				mTalkTimer = 4.0f;
			else
				mTalkChars = text.size();
		}
		return Action::None;
	}

	Menus::Action Menus::drawTalk(Menu& menu, float seconds, Layer2D& layer)
	{
		// 0x4231b0: the panel fades in at 4 a second; then, white, the speaker's portrait (portraits2.tga: Snake's left
		// third, the pilot's middle) at (120, 420) 80 × 120 and the line typed a character per 0.05 s (one a frame at
		// most), held 3 s once typed, then the next; after the last the panel fades out, the talk pops and the game goes on
		const std::vector<ExecutableText::Line>& lines = mText.mTalk[size_t(mTalkIndex)];
		if (mTalkClosing)
		{
			if (!(mTalkFade > 0.0f))
			{
				pop();
				return (mTalkIndex & 1) ? Action::DebriefingClosed : Action::BriefingClosed;
			}
			mTalkFade -= seconds * 4.0f;
		}
		else if (mTalkFade < 1.0f)
			mTalkFade += seconds * 4.0f;
		else
		{
			layer.setColor(0xffffffu, false);
			const ExecutableText::Line& line = lines[mTalkLine];
			if (line.mSpeaker == 0 || line.mSpeaker == 1)
			{
				const float u = (line.mSpeaker == 0) ? 0.0f : 0.3125f;
				layer.addQuad(HudTexture::Portraits, 120.0f, 420.0f, 80.0f, 120.0f, { u, 0.0f, u + 0.3125f, 0.9375f }, BlendMode::Alpha);
			}
			mTalkTimer += seconds;
			std::string_view text = line.mText;
			if (mTalkChars < text.size())
			{
				if (mTalkTimer > 0.05f)
				{
					++mTalkChars;
					mTalkTimer = 0.0f;
				}
			}
			else if (mTalkTimer > 3.0f)
			{
				mTalkTimer = 0.0f;
				mTalkChars = 0;
				mTalkClosing = ++mTalkLine >= lines.size();
				text = mTalkClosing ? std::string_view() : std::string_view(lines[mTalkLine].mText);
			}
			// The characters shown, a row drawn before each '\n' (which then starts the next row's text, as the original
			// copies it), white from (220, 430), 20 apart
			std::string row;
			int y = 430;
			for (size_t i = 0; i < mTalkChars; ++i)
			{
				row.push_back(text[i]);
				const char next = (i + 1 < text.size()) ? text[i + 1] : '\0';
				if (next == '\n' || next == '\0')
				{
					layer.addText(row, 220, y, 0xffffffu);
					y += 20;
					row.clear();
				}
			}
			layer.addText(row, 220, y, 0xffffffu);
			mTalkFade = 1.0f;
		}
		drawPanel(100, 400, 600, 160, mTalkFade, nullptr, layer);
		drawItems(menu, seconds, layer);
		return Action::None;
	}

	void Menus::buildTopScores()
	{
		// 0x42e0d0: " Back " at (30, 520). (" Post Scores " (id 2, centred at (400, 520), sent to DivoGames' server by
		// 0x414080) is added only with the online flag 0x2219248, which nothing sets: left out)
		// AirStrike 3D's 0x429d00: Back (1) a picture at (50, 450) (Post Scores the same way left out)
		Menu& menu = mTopScores;
		menu.mItems.clear();
		if (isAirStrike3D())
			addPicture(menu, 1, 50, 450, 128, 64, HudTexture::Back1, HudTexture::Back2, { 0.0f, 0.0f, 1.0f, 1.0f }).mFlags |= NO_KEY_FOCUS;
		else
		{
			Item& back = menu.mItems.emplace_back();
			back.mId = 1;
			back.mFlags |= NO_KEY_FOCUS;			// (Hanatoka's: Escape for the keys and the pad)
			back.mLabel = label(" Back ", "   Back   ");
			back.mX = 30;
			back.mY = 520;
			setUpButton(back);
		}
		menu.mFocused = -1;
		menu.mHovered = -1;
	}

	void Menus::updateLocks()
	{
		for (size_t player = 0; player < mLocked.size(); ++player)
		{
			const size_t helicopter = size_t(mChoices.mHelicopters[player]);
			mLocked[player] = nullptr == mProgress || helicopter >= mProgress->mHelicopters.size()
				|| !mProgress->mHelicopters[helicopter].mOpen;
		}
	}

	void Menus::openMain()
	{
		closeAll();
		mInLevel = false;
		push(mMain);
	}

	void Menus::openPause()
	{
		// 0x42aa20: Resume (1), Options (2), Restart (4), Quit (3), centred at x 400 from y 250, 45 apart, at least 160
		// wide, the handler 0x42a8c0
		Menu& menu = mPause;
		menu.mItems.clear();
		if (isAirStrike3D())
		{
			// AirStrike 3D's 0x426630: Resume Game (1), Options (2), Quit Game (3), strips of mmenu_1.tga at x 240 from y
			// 270, 35 apart, the handler 0x4263f0 (no Restart)
			addPicture(menu, 1, 240, 270, 320, 35, HudTexture::MainMenu1, HudTexture::MainMenu2, { 0.0f, 0.1874f, 1.0f, 0.3242f });
			addPicture(menu, 2, 240, 305, 320, 35, HudTexture::MainMenu1, HudTexture::MainMenu2, { 0.0f, 0.5977f, 1.0f, 0.7344f });
			addPicture(menu, 3, 240, 340, 320, 35, HudTexture::MainMenu1, HudTexture::MainMenu2, { 0.0f, 0.0506f, 1.0f, 0.1874f });
			menu.mFocused = -1;
			menu.mHovered = -1;
			mInLevel = true;
			push(menu);
			return;
		}
		struct Button { int mId; const char* mLabel; const char* mGulfLabel; int mY; };
		// (Gulf Thunder's 0x428f00: unpadded, 50 lower)
		static constexpr Button BUTTONS[] = { { 1, " Resume ", "Resume", 250 }, { 2, " Options ", "Options", 295 },
			{ 4, " Restart ", "Restart", 340 }, { 3, " Quit ", "Quit", 385 } };
		for (const Button& button : BUTTONS)
		{
			Item& item = menu.mItems.emplace_back();
			item.mId = button.mId;
			item.mFlags = CENTRED;
			item.mLabel = label(button.mLabel, button.mGulfLabel);
			item.mX = 400;
			item.mY = button.mY + (isGulf() ? 50 : 0);
			item.mMinWidth = 160;
			setUpButton(item);
		}
		menu.mFocused = -1;
		menu.mHovered = -1;
		mInLevel = true;
		push(menu);
	}

	void Menus::openMissionComplete(const MissionStats& stats)
	{
		// 0x427db0: Choose Helicopter (4) centred at (400, 440); Restart (2) at (120, 520), Quit (1) at (400, 520), Next
		// (3) at (680, 520), all centred; the handler 0x427a20
		mStats = stats;
		Menu& menu = mMissionComplete;
		menu.mItems.clear();
		if (isAirStrike3D())
		{
			// AirStrike 3D's 0x423e50: the helicopters' grid (another helicopter for the next level), Restart (2) at (64,
			// 470), Quit (1) at (332, 470), Continue (3) at (482, 470), the handler 0x423920
			Item& grid = menu.mItems.emplace_back();
			grid.mType = 8;
			grid.mX = 224;
			grid.mY = 304;
			place(grid, 352, 136);
			addPicture(menu, 2, 64, 470, 210, 64, HudTexture::Restart1, HudTexture::Restart2, { 0.0f, 0.0f, 0.8203125f, 1.0f });
			addPicture(menu, 1, 332, 470, 128, 64, HudTexture::Quit1, HudTexture::Quit2, { 0.0f, 0.0f, 1.0f, 1.0f });
			addPicture(menu, 3, 482, 470, 256, 64, HudTexture::Continue1, HudTexture::Continue2, { 0.0f, 0.0f, 1.0f, 1.0f });
			menu.mFocused = -1;
			menu.mHovered = -1;
			mInLevel = true;
			push(menu);
			return;
		}
		struct Button { int mId; const char* mLabel; const char* mGulfLabel; int mX, mY; };
		static constexpr Button BUTTONS[] = { { 4, " Choose Helicopter ", "  Choose Helicopter  ", 400, 440 },
			{ 2, " Restart ", "   Restart   ", 120, 520 }, { 1, "  Quit  ", "   Quit   ", 400, 520 },
			{ 3, "  Next  ", "   Next   ", 680, 520 } };
		for (const Button& button : BUTTONS)
		{
			Item& item = menu.mItems.emplace_back();
			item.mId = button.mId;
			item.mFlags = CENTRED;
			item.mLabel = label(button.mLabel, button.mGulfLabel);
			item.mX = button.mX;
			item.mY = button.mY;
			setUpButton(item);
		}
		menu.mFocused = -1;
		menu.mHovered = -1;
		mInLevel = true;
		push(menu);
	}

	void Menus::openGameOver()
	{
		// 0x428db0: Restart (1) centred at (550, 520), Quit (2) at (250, 520); the handler 0x428ac0
		Menu& menu = mGameOver;
		menu.mItems.clear();
		if (isAirStrike3D())
		{
			// AirStrike 3D's 0x424f50: Restart (1) at (130, 450), Quit (2) at (542, 450), hidden and disabled until the
			// frame shows them (past 2 s); the handler 0x424c90
			addPicture(menu, 1, 130, 450, 210, 64, HudTexture::Restart1, HudTexture::Restart2, { 0.0f, 0.0f, 0.8203125f, 1.0f }).mFlags
				|= DISABLED | HIDDEN;
			addPicture(menu, 2, 542, 450, 128, 64, HudTexture::Quit1, HudTexture::Quit2, { 0.0f, 0.0f, 1.0f, 1.0f }).mFlags
				|= DISABLED | HIDDEN;
			menu.mFocused = -1;
			menu.mHovered = -1;
			mInLevel = true;
			push(menu);
			return;
		}
		struct Button { int mId; const char* mLabel; const char* mGulfLabel; int mX; };
		static constexpr Button BUTTONS[] = { { 1, " Restart ", "  Restart  ", 550 }, { 2, "  Quit  ", "   Quit   ", 250 } };
		for (const Button& button : BUTTONS)
		{
			Item& item = menu.mItems.emplace_back();
			item.mId = button.mId;
			item.mFlags = CENTRED;
			item.mLabel = label(button.mLabel, button.mGulfLabel);
			item.mX = button.mX;
			item.mY = 520;
			setUpButton(item);
		}
		menu.mFocused = -1;
		menu.mHovered = -1;
		mInLevel = true;
		push(menu);
	}

	void Menus::openGameDone(const MissionStats& stats)
	{
		// 0x4289c0: the comic's six panels (gamedone_*.tga) registered; " Continue " (1) centred at (400, 520); the
		// handler 0x428140. AirStrike 3D's 0x424ba0: Mission Complete's title and numbers with the text typed, Continue
		// (1) at (272, 470), the handler 0x4244a0
		mStats = stats;
		Menu& menu = mGameDone;
		menu.mItems.clear();
		if (isAirStrike3D())
		{
			addPicture(menu, 1, 272, 470, 256, 64, HudTexture::Continue1, HudTexture::Continue2, { 0.0f, 0.0f, 1.0f, 1.0f });
			menu.mFocused = -1;
			menu.mHovered = -1;
			mInLevel = true;
			push(menu);
			return;
		}
		Item& item = menu.mItems.emplace_back();
		item.mId = 1;
		item.mFlags = CENTRED;
		item.mLabel = label(" Continue ", "  Continue  ");
		item.mX = 400;
		item.mY = 520;
		setUpButton(item);
		menu.mFocused = -1;
		menu.mHovered = -1;
		mInLevel = true;
		push(menu);
	}

	void Menus::openHint(std::string_view text)
	{
		// 0x42dd20: the lines split at '^' (16 of 64 bytes; the justification it measures is overwritten by the menu's
		// build, so the lines are drawn centred), the widest's width w; 0x42dc10: the panel max(w + 40, 360) wide,
		// max(18 lines + 60, 160) high (AirStrike 3D's box + 80), centred on the screen; Ok (id 1) centred at (400, 520)
		// (AirStrike 3D 0x42beb0: apply_ok's Ok part, as the name entry's, at (350, the box's bottom − 60), 100 × 64)
		mHintLines.clear();
		int widest = 0;
		size_t at = 0;
		while (at < text.size() && mHintLines.size() < 16)
		{
			const size_t end = std::min(text.find('^', at), text.size());
			std::string line(text.substr(at, std::min<size_t>(end - at, 63)));
			widest = std::max(widest, textWidth(line));
			mHintLines.push_back(std::move(line));
			at = end + 1;
		}
		const int width = std::max(widest + 40, 360);
		const int height = std::max(int(mHintLines.size()) * 18 + (isAirStrike3D() ? 80 : 60), 160);
		mHintBox = { int(float(800 - width) * 0.5f), int(float(600 - height) * 0.5f), width, height };
		Menu& menu = mHint;
		menu.mItems.clear();
		if (isAirStrike3D())
			addPicture(menu, 1, 350, mHintBox[1] + height - 60, 100, 64, HudTexture::ApplyOk1, HudTexture::ApplyOk2, { 0.6094f, 0.0f, 1.0f, 1.0f });
		else
		{
			Item& ok = menu.mItems.emplace_back();
			ok.mId = 1;
			ok.mFlags = CENTRED;
			ok.mLabel = label("  Ok  ", "   Ok   ");
			ok.mX = 400;
			ok.mY = 520;
			setUpButton(ok);
		}
		menu.mFocused = -1;
		menu.mHovered = -1;
		mHintClock = 0.0f;
		push(menu);
	}

	void Menus::openNameEntry()
	{
		// 0x42bcd0: the menu 0x2112cf0 (frame 0x42bc70, keys 0x42bc40, both items' handler 0x42bc10): a text field (type 3,
		// id 2) at (275, 285), 250 wide, then "  Ok  " (id 1) centred at (400, 520); 0x414610 focuses the field
		Menu& menu = mNameEntry;
		menu.mItems.clear();
		Item& field = menu.mItems.emplace_back();
		field.mType = 3;
		field.mId = 2;
		field.mX = 275;
		field.mY = 285;
		field.mBoxWidth = 250;
		// UI_AddItem's type 3: the box x … x + width, y … y + 16, the text empty, the cursor at 0
		field.mLeft = field.mX;
		field.mTop = field.mY;
		field.mRight = field.mX + field.mBoxWidth;
		field.mBottom = field.mY + 16;
		// (AirStrike 3D's 0x427c00: the same field (its type 2), Ok a picture at (350, 320), apply_ok's right part)
		if (isAirStrike3D())
			addPicture(menu, 1, 350, 320, 100, 64, HudTexture::ApplyOk1, HudTexture::ApplyOk2, { 0.6094f, 0.0f, 1.0f, 1.0f });
		else
		{
			Item& ok = menu.mItems.emplace_back();
			ok.mId = 1;
			ok.mFlags = CENTRED;
			ok.mLabel = label("  Ok  ", "   Ok   ");
			ok.mX = 400;
			ok.mY = 520;
			setUpButton(ok);
		}
		menu.mFocused = -1;
		menu.mHovered = -1;
		push(menu);
		menu.mItems[0].mFlags |= FOCUSED;		// (after the push, as 0x414610: UI_PushMenu clears a focus)
		menu.mFocused = 0;
	}

	void Menus::openTopScores()
	{
		buildTopScores();
		push(mTopScores);
	}

	void Menus::charTyped(char c)
	{
		// 0x427860: 0x20 … 0x7f, while the text is under 63 characters and narrower than the field's width − 20; at the end
		// appended, else overwriting or inserted at the cursor, which moves on
		if (mStack.empty())
			return;
		Menu& menu = *mStack.back();
		if (menu.mFocused < 0 || menu.mItems[size_t(menu.mFocused)].mType != 3)
			return;
		Item& item = menu.mItems[size_t(menu.mFocused)];
		if (uint8(c) < 0x20 || uint8(c) > 0x7f || item.mCursor >= 63 || textWidth(item.mText) >= item.mBoxWidth - 20)
			return;
		const size_t cursor = size_t(item.mCursor);
		if (cursor < item.mText.size() && item.mOverwrite)
			item.mText[cursor] = c;
		else
			item.mText.insert(cursor, 1, c);
		++item.mCursor;
	}

	void Menus::textKey(Item& item, int key)
	{
		// 0x427630: Backspace the character before the cursor, Delete the one at it; Home, End, Left, Right the cursor;
		// Insert overwrite on / off; Return the item's handler
		const int length = int(item.mText.size());
		switch (key)
		{
		case 0x08:
			if (item.mCursor > 0)
				item.mText.erase(size_t(--item.mCursor), 1);
			break;
		case 0x2e:
			if (item.mCursor < length)
				item.mText.erase(size_t(item.mCursor), 1);
			break;
		case KEY_HOME:		item.mCursor = 0;		break;
		case KEY_END:		item.mCursor = length;	break;
		case KEY_LEFT:		if (item.mCursor > 0) --item.mCursor;	break;
		case KEY_RIGHT:		if (item.mCursor < length) ++item.mCursor;	break;
		case 0x2d:			item.mOverwrite = !item.mOverwrite;	break;
		default:			break;
		}
	}

	void Menus::drawTextField(const Item& item, Layer2D& layer) const
	{
		// 0x427940: a dark green fill (left − 2, top, width + 4, height), the text white at (x, y); focused and not disabled,
		// every other quarter second the cursor, "_" in the digits, after the text before it. (AirStrike 3D's 0x423840: the
		// fill dark red)
		layer.addFill(float(item.mLeft - 2), float(item.mTop), float(item.mRight - item.mLeft + 4), float(item.mBottom - item.mTop),
			isAirStrike3D() ? AIRSTRIKE3D_FILL : 0x80006000u, BlendMode::Alpha);
		layer.addText(item.mText, item.mX, item.mY, 0xffffffu);
		if ((item.mFlags & FOCUSED) && (int64(mTimeMs) / 250) % 2 == 1 && !(item.mFlags & DISABLED))
			layer.addDigits("_", item.mX + textWidth(std::string_view(item.mText).substr(0, size_t(item.mCursor))), item.mY, 1.0f);
	}

	int Menus::rank(float rating)
	{
		// 0x4145d0 (the cheat flag 0x2219146 would give 0: no cheats here): the first of the thresholds 0x49e654 above the
		// rating, 1 … 5, else 6
		static constexpr float THRESHOLDS[] = { 0.0f, 3.0f, 7.5f, 14.0f, 22.0f, 30.0f };
		int index = 1;
		while (index < 6 && !(THRESHOLDS[index] > rating))
			++index;
		return index;
	}

	void Menus::closeAll()
	{
		while (!mStack.empty())
			pop();
	}

	void Menus::push(Menu& menu)
	{
		if (mStack.size() >= MENU_STACK)
			return;				// "UI_PushMenu: Menu stack overflowm"
		mClock = 0.0f;
		if (!mStack.empty())
			mStack.back()->mFade = 0.0f;
		mStack.push_back(&menu);
		if (menu.mFocused >= 0)
		{
			menu.mItems[size_t(menu.mFocused)].mFlags &= ~FOCUSED;
			menu.mFade = 0.0f;
			menu.mFocused = -1;
			menu.mHovered = -1;
			updateFocus();
		}
	}

	void Menus::pop()
	{
		if (mStack.empty())
			return;				// "UI_PopMenu: Menu stack underflow."
		mClock = 0.0f;
		mStack.back()->mFade = 0.0f;
		mStack.pop_back();
		if (mStack.empty())
			return;
		Menu& below = *mStack.back();
		if (below.mFocused >= 0)
		{
			below.mItems[size_t(below.mFocused)].mFlags &= ~FOCUSED;
			below.mFocused = -1;
			updateFocus();
		}
	}

	int Menus::itemAtMouse(const Menu& menu) const
	{
		for (size_t i = 0; i < menu.mItems.size(); ++i)
		{
			const Item& item = menu.mItems[i];
			if (!(item.mFlags & (DISABLED | SCROLLED_OUT)) && item.mLeft <= mMouseX && mMouseX <= item.mRight && item.mTop <= mMouseY && mMouseY <= item.mBottom)
				return int(i);
		}
		return -1;
	}

	Menus::Action Menus::mouseMoved(int x, int y)
	{
		mMouseX = x;
		mMouseY = y;
		return updateFocus();
	}

	void Menus::leftReleased()
	{
		// 0x415d20, the left button up: the focused slider no longer dragged
		if (mStack.empty())
			return;
		Menu& menu = *mStack.back();
		if (menu.mFocused >= 0 && menu.mItems[size_t(menu.mFocused)].mType == 7)
			menu.mItems[size_t(menu.mFocused)].mDragged = false;
	}

	Menus::Action Menus::updateFocus()
	{
		if (mStack.empty())
			return Action::None;
		Menu& menu = *mStack.back();
		const int under = itemAtMouse(menu);
		if (under < 0)
		{
			menu.mHovered = -1;			// (the focus stays)
			return Action::None;
		}
		if (under != menu.mHovered)
		{
			menu.mHovered = under;
			menu.mHoverTime = 0.0f;
		}
		if (under != menu.mFocused && !(menu.mItems[size_t(under)].mFlags & NO_HOVER_SOUND))
			mSound.play(mSound.registerSound(FOCUS_SOUND, true));
		Action action = Action::None;
		if (menu.mFocused >= 0)
		{
			Item& old = menu.mItems[size_t(menu.mFocused)];
			old.mFlags &= ~FOCUSED;						// (event 3 to its handler: none built uses it)
			// A focused slider: dragged, it follows the mouse while the mouse stays on it; off it, the drag ends
			if (old.mType == 7)
			{
				if (under != menu.mFocused)
					old.mDragged = false;
				else if (old.mDragged)
				{
					sliderKey(old, MOUSE_LEFT, mMouseX);
					action = activate(menu, old);
				}
			}
		}
		menu.mFocused = under;
		menu.mItems[size_t(under)].mFlags |= FOCUSED;					// (event 2: ignored)
		return action;
	}

	Menus::Action Menus::keyDown(int key)
	{
		if (mStack.empty())
			return Action::None;
		Menu& menu = *mStack.back();
		// The main menu's key handler (0x42b890) ignores Escape and the right button; the others go to the default
		if (menu.mKind == Kind::Main && (key == KEY_ESCAPE || key == MOUSE_RIGHT))
			return Action::None;
		// (Hanatoka's) Options' tabs: Left / Right the tab before / after, unless the focused row takes them (a cycler, a
		// slider); the pad's LB / RB as Page Up / Page Down
		if (currentTab() >= 0 && !mCapturing)
		{
			const bool rowKeys = menu.mFocused >= 0 && (menu.mItems[size_t(menu.mFocused)].mType == 6
				|| menu.mItems[size_t(menu.mFocused)].mType == 7);
			const bool back = key == KEY_PAGE_UP || (key == KEY_LEFT && !rowKeys);
			if (back || key == KEY_PAGE_DOWN || (key == KEY_RIGHT && !rowKeys))
			{
				showTab((currentTab() + (back ? 2 : 1)) % 3);
				return Action::None;
			}
		}
		if (isAirStrike3D() && menu.mKind == Kind::StartGame && mChoices.mCoop && key < MOUSE_LEFT && playerTwoKey(key))
			return Action::None;
		if (menu.mKind == Kind::StartGame || menu.mKind == Kind::ChooseHelicopter)
		{
			if (const Action action = startKey(menu, key); action != Action::None || key != KEY_ESCAPE)
				return action;
		}
		if (menu.mKind == Kind::Controls)
			return controlsKey(menu, key);
		if (menu.mKind == Kind::Talk)
			return talkKey(menu, key);
		// The tutorial tip's keys (0x42db30, AirStrike 3D 0x42bd00): Return, Escape and Space close it (the pause and both
		// players' p_action cleared, by the game), the rest to the default
		if (menu.mKind == Kind::Hint && (key == KEY_RETURN || key == KEY_ESCAPE || key == ' '))
		{
			pop();
			return Action::HintClosed;
		}
		// The information's key handler (0x429820): Page Up and Left a page back, Page Down and Right a page on (round:
		// the cycler's value), the rest to the default. (Hanatoka's: Left / Right only, the pad's d-pad and stick as
		// those; user decision 2026-10-24)
		if (menu.mKind == Kind::Information && (key == KEY_PAGE_UP || key == KEY_PAGE_DOWN))
			return Action::None;
		if (menu.mKind == Kind::Information && (key == KEY_LEFT || key == KEY_RIGHT))
		{
			Item& page = menu.mItems[0];
			const int count = int(page.mValues.size());
			if (count > 0)
				page.mValue = (key == KEY_LEFT) ? (page.mValue + count - 1) % count : (page.mValue + 1) % count;
			return Action::None;
		}
		// Mission Complete's, Game Over's and the game's end's key handlers (0x427b30, 0x428b60, 0x428190) ignore Escape
		// and the right button
		if ((menu.mKind == Kind::MissionComplete || menu.mKind == Kind::GameOver || menu.mKind == Kind::GameDone
			|| menu.mKind == Kind::NameEntry)
			&& (key == KEY_ESCAPE || key == MOUSE_RIGHT))
			return Action::None;
		// The pause menu's key handler (0x42a9a0): Escape and the right button resume (the pause cleared), then the default
		if (menu.mKind == Kind::Pause && (key == KEY_ESCAPE || key == MOUSE_RIGHT))
		{
			defaultKey(menu, key);
			return Action::Resume;
		}
		return defaultKey(menu, key);
	}

	Menus::Action Menus::defaultKey(Menu& menu, int key)
	{
		// 0x42af60
		if (key == KEY_ESCAPE || key == MOUSE_RIGHT)
		{
			pop();
			return Action::None;
		}
		const auto focusFirst = [this, &menu]()
		{
			// 0x42ae90: the first enabled item focused (Hanatoka's: not one the mouse alone focuses)
			if (const int first = nextKeyFocus(menu, -1, 1); first >= 0)
				setFocus(menu, first);
		};
		const bool step = key == KEY_TAB || key == KEY_UP || key == KEY_DOWN || key == 0xf3 || key == 0xf4;
		if (menu.mFocused < 0)
		{
			if (step)
				focusFirst();
			return Action::None;
		}
		Item& focused = menu.mItems[size_t(menu.mFocused)];
		// (Hanatoka's) the scroller: its arrows a row up / down, its track the rows from the mouse; in the scrolled rows
		// Tab / Up / Down step the focus off a cycler too (scrolling the next in)
		if (focused.mType == 10)
		{
			if (key == MOUSE_LEFT)
			{
				const int part = scrollbarPart(focused);
				if (part == -1 || part == 1)
					scrollTo(menu, menu.mScroll + part);
				else if (const std::optional<int> first = (part == 2) ? trackFirst(focused, menu.mRowCount) : std::nullopt)
					scrollTo(menu, *first);
				return Action::None;
			}
			return defaultKeyCommon(menu, key);
		}
		if (step && focused.mRow >= 0 && menu.mScrollRows > 0 && focused.mType == 6)
			return defaultKeyCommon(menu, key);
		// The focused item's own keys, unless disabled: a list's (nothing activates it), a cycler's (every key, then its
		// handler: a focused cycler keeps Tab / Up / Down, a quirk, kept outside the scrolled rows)
		if (!(focused.mFlags & DISABLED))
		{
			if (focused.mType == 3)
			{
				// (0x42afcd: a text field takes every key; Return calls its handler)
				textKey(focused, key);
				return (key == KEY_RETURN) ? activate(menu, focused) : Action::None;
			}
			if (focused.mType == 5)
			{
				if (key == KEY_TAB)
					focusFirst();
				else
					listKey(focused, key);
				return Action::None;
			}
			if (focused.mType == 6)
			{
				cyclerKey(focused, key);
				return activate(menu, focused);
			}
			if (focused.mType == 8)
			{
				gridKey(menu, key);
				return Action::None;
			}
			if (focused.mType == 7)
			{
				// 0x424370: its keys, its handler; then the default keys too
				sliderKey(focused, key, mMouseX);
				const Action action = activate(menu, focused);
				const Action next = defaultKeyCommon(menu, key);
				return (next != Action::None) ? next : action;
			}
		}
		return defaultKeyCommon(menu, key);
	}

	int Menus::nextKeyFocus(const Menu& menu, int from, int step)
	{
		const int count = int(menu.mItems.size());
		int index = from;
		for (int i = 0; i < count; ++i)
		{
			index = ((index + step) % count + count) % count;
			if (!(menu.mItems[size_t(index)].mFlags & (DISABLED | NO_KEY_FOCUS)))
				return index;
		}
		return -1;
	}

	void Menus::setFocus(Menu& menu, int index)
	{
		if (menu.mFocused >= 0)
			menu.mItems[size_t(menu.mFocused)].mFlags &= ~FOCUSED;
		menu.mFocused = index;
		if (index >= 0)
			menu.mItems[size_t(index)].mFlags |= FOCUSED;
		scrollIntoView(menu, index);
	}

	Menus::Action Menus::defaultKeyCommon(Menu& menu, int key)
	{
		// 0x42af60's keys for any focused item: step the focus, activate
		const bool step = key == KEY_TAB || key == KEY_UP || key == KEY_DOWN || key == 0xf3 || key == 0xf4;
		Item& focused = menu.mItems[size_t(menu.mFocused)];
		if (step)
		{
			// Up (0xf3) back, the others on, round the ends, past disabled items (Hanatoka's: and the mouse's alone)
			if (const int next = nextKeyFocus(menu, menu.mFocused, (key == KEY_UP || key == 0xf3) ? -1 : 1); next >= 0)
				setFocus(menu, next);
			return Action::None;
		}
		// Return, or the left button (200 / 0xcb) with the mouse over any item: the focused item activated, with the click
		if (key == KEY_RETURN || ((key == MOUSE_LEFT || key == 0xcb) && itemAtMouse(menu) >= 0))
		{
			mSound.play(mSound.registerSound(CLICK_SOUND, true));
			return activate(menu, focused);
		}
		return Action::None;
	}

	void Menus::listKey(Item& item, int key)
	{
		// 0x4248a0 (Tab handled by the caller)
		const int count = int(item.mValues.size());
		if (count == 0)
			return;
		const int right = item.mRight;
		switch (key)
		{
		case KEY_PAGE_UP:
			item.mValue = std::max(item.mValue - item.mRows + 1, 0);
			break;
		case KEY_PAGE_DOWN:
			item.mValue = std::min(item.mRows - 1 + item.mValue, count - 1);
			break;
		case KEY_END:
			item.mValue = count - 1;
			break;
		case KEY_HOME:
			item.mValue = 0;
			break;
		case KEY_UP:
		case 0xf3:
			if (item.mValue != 0)
				--item.mValue;
			break;
		case KEY_DOWN:
		case 0xf4:
			if (item.mValue != count - 1)
				++item.mValue;
			break;
		case MOUSE_LEFT:
		{
			const int part = scrollbarPart(item);
			if (part == 0)
			{
				// A row: the entry under the mouse, if enabled (AirStrike 3D's rows to 30 before the right)
				for (int row = 0; row < item.mRows; ++row)
				{
					const int top = item.mY + 4 + row * 20;
					if (item.mX + 4 <= mMouseX && mMouseX <= right - (isAirStrike3D() ? 30 : 23) && top <= mMouseY && mMouseY <= top + 18)
					{
						const int entry = std::min(item.mFirst + row, count - 1);
						if (item.mEnabled[size_t(entry)])
							item.mValue = entry;
						break;
					}
				}
			}
			else if (part == -1)
			{
				if (item.mValue != 0)
					--item.mValue;
			}
			else if (part == 1)
			{
				if (item.mValue != count - 1)
					++item.mValue;
			}
			else
			{
				// The track: the first row from the mouse; the selection stays
				if (const std::optional<int> first = trackFirst(item, count))
					item.mFirst = *first;
				return;
			}
			break;
		}
		default:
			break;
		}
		// Back past disabled entries (shortcut: stops at the first, where the original would read before the list); the
		// first row shown follows the selection
		while (item.mValue > 0 && !item.mEnabled[size_t(item.mValue)])
			--item.mValue;
		if (item.mValue < item.mFirst)
			item.mFirst = item.mValue;
		else if (item.mValue >= item.mFirst + item.mRows)
			item.mFirst = item.mValue - item.mRows + 1;
	}

	int Menus::scrollbarPart(const Item& item) const
	{
		// (AirStrike 3D's 0x4213e0: its scroller 22 wide at the right edge, arrows 26 high; II's 18 wide, 3 from the right,
		// arrows 15 high, 3 in)
		const bool as3 = isAirStrike3D();
		const int arrow = as3 ? 26 : 15, arrowEnd = as3 ? 0 : 3;
		if (mMouseX < item.mRight - (as3 ? 22 : 18) || item.mRight - arrowEnd < mMouseX)
			return 0;
		if (item.mTop + arrowEnd <= mMouseY && mMouseY <= item.mTop + arrowEnd + arrow)
			return -1;
		if (item.mBottom - arrowEnd - arrow <= mMouseY && mMouseY <= item.mBottom - arrowEnd)
			return 1;
		return 2;
	}

	std::optional<int> Menus::trackFirst(const Item& item, int count) const
	{
		// The track (0x424870, AirStrike 3D's 0x4213b0): from 21 (32) past the top to as far before the bottom, the first
		// row by the mouse's share of the box's height less 48 (68) from 21 (28) down, no further than the last page
		const bool as3 = isAirStrike3D();
		const int edge = as3 ? 32 : 21, track = as3 ? 28 : 21, trackShort = as3 ? 68 : 48;
		if (mMouseY < item.mTop + edge || item.mBottom - edge < mMouseY)
			return std::nullopt;
		const int last = count - item.mRows;
		const int first = int(float(mMouseY - item.mY - track) / float(item.mBoxHeight - trackShort) * float(last));
		return std::min(first, last);
	}

	void Menus::scrollTo(Menu& menu, int first)
	{
		// (Hanatoka's) the scrolled rows mRowTop + (row − first) × 20 down, their boxes with them; the ones outside the rows
		// shown left out (not drawn, not under the mouse, still focused by the keys, which scroll them in)
		menu.mScroll = std::clamp(first, 0, std::max(menu.mRowCount - menu.mScrollRows, 0));
		for (Item& item : menu.mItems)
		{
			if (item.mType == 10)
				item.mFirst = menu.mScroll;
			if (item.mRow < 0)
				continue;
			const int delta = menu.mRowTop + (item.mRow - menu.mScroll) * ROW_HEIGHT - item.mY;
			item.mY += delta;
			item.mTop += delta;
			item.mBottom += delta;
			const bool shown = item.mRow >= menu.mScroll && item.mRow < menu.mScroll + menu.mScrollRows;
			item.mFlags = shown ? (item.mFlags & ~SCROLLED_OUT) : (item.mFlags | SCROLLED_OUT);
		}
	}

	void Menus::scrollIntoView(Menu& menu, int index)
	{
		if (menu.mScrollRows <= 0 || index < 0)
			return;
		const int row = menu.mItems[size_t(index)].mRow;
		if (row >= 0 && row < menu.mScroll)
			scrollTo(menu, row);
		else if (row >= menu.mScroll + menu.mScrollRows)
			scrollTo(menu, row - menu.mScrollRows + 1);
	}

	void Menus::wheel(int notches)
	{
		// Over a list (its box: the start-game menus' missions) its first row shown, over the scrolled rows or their
		// scroller the rows: WHEEL_ROWS a notch, up for a positive count, clamped; the selection stays
		scrollRows(-notches * WHEEL_ROWS);
	}

	void Menus::scrollRows(int step)
	{
		// (the wheel's and a swipe's: what is under the mouse's place, step rows on)
		if (mStack.empty() || step == 0)
			return;
		Menu& menu = *mStack.back();
		for (Item& item : menu.mItems)
		{
			const bool over = item.mLeft <= mMouseX && mMouseX <= item.mRight && item.mTop <= mMouseY && mMouseY <= item.mBottom;
			if (item.mType == 5 && over && !(item.mFlags & (HIDDEN | DISABLED)))
			{
				item.mFirst = std::clamp(item.mFirst + step, 0, std::max(int(item.mValues.size()) - item.mRows, 0));
				return;
			}
		}
		if (menu.mScrollRows > 0)
		{
			const auto scroller = std::find_if(menu.mItems.begin(), menu.mItems.end(), [](const Item& i) { return i.mType == 10; });
			const bool overRows = scroller != menu.mItems.end() && mMouseY >= scroller->mTop && mMouseY <= scroller->mBottom
				&& mMouseX <= scroller->mRight;
			if (overRows)
			{
				scrollTo(menu, menu.mScroll + step);
				updateFocus();
			}
		}
	}

	Menus::Action Menus::touchDown(int x, int y)
	{
		// The finger's item; a slider set under it and dragged from now on
		mFinger = {};
		if (mStack.empty())
			return Action::None;
		Menu& menu = *mStack.back();
		mMouseX = x;
		mMouseY = y;
		mFinger = { true, x, y, itemAtMouse(menu), &menu };
		if (mFinger.mItem < 0 || menu.mItems[size_t(mFinger.mItem)].mType != 7)
			return Action::None;
		mFinger.mSlider = true;
		setFocus(menu, mFinger.mItem);
		return touchMoved(x, y);
	}

	Menus::Action Menus::touchMoved(int x, int y)
	{
		// A slider follows the finger (anywhere: no knob to hit, no letting go off it); else past TOUCH_SLOP up or down it's
		// a swipe, scrolling what it started on a row each ROW_HEIGHT
		if (!mFinger.mDown || mStack.empty() || mStack.back() != mFinger.mMenu)
			return Action::None;
		Menu& menu = *mStack.back();
		if (mFinger.mSlider)
		{
			Item& slider = menu.mItems[size_t(mFinger.mItem)];
			sliderKey(slider, MOUSE_LEFT, x);
			slider.mDragged = false;
			return activate(menu, slider);
		}
		if (!mFinger.mSwiping && std::abs(y - mFinger.mY) <= TOUCH_SLOP)
			return Action::None;
		mFinger.mSwiping = true;
		const int rows = (mFinger.mY - y) / ROW_HEIGHT;
		mMouseX = mFinger.mX;
		mMouseY = mFinger.mY;
		scrollRows(rows - mFinger.mRows);
		mFinger.mRows = rows;
		return Action::None;
	}

	Menus::Action Menus::touchUp(int x, int y)
	{
		// A tap (not a swipe, lifted on the item it landed on, or on none): a click there, the item focused only for it;
		// then no highlight left (but a binding row's capture, which works on its focus)
		const Finger finger = mFinger;
		mFinger = {};
		if (!finger.mDown || mStack.empty() || mStack.back() != finger.mMenu)
			return Action::None;
		Menu& menu = *mStack.back();
		mMouseX = x;
		mMouseY = y;
		Action action = Action::None;
		if (!finger.mSlider && !finger.mSwiping && itemAtMouse(menu) == finger.mItem)
		{
			setFocus(menu, finger.mItem);
			action = keyDown(MOUSE_LEFT);
		}
		if (!mCapturing)
		{
			for (Menu* open : mStack)
			{
				setFocus(*open, -1);
				open->mHovered = -1;
			}
		}
		return action;
	}

	void Menus::cyclerKey(Item& item, int key)
	{
		// 0x425100: Return, Right, the left button and 0xf0 on; Left, 0xef and 0xf1 back; round the ends
		const int count = int(item.mValues.size());
		if (key == KEY_RETURN || key == KEY_RIGHT || key == MOUSE_LEFT || key == 0xcb || key == 0xf0)
		{
			if (++item.mValue >= count)
				item.mValue -= count;
		}
		else if (key == KEY_LEFT || key == 0xef || key == 0xf1)
		{
			if (--item.mValue < 0)
				item.mValue += count;
		}
	}

	Menus::Action Menus::activate(Menu& menu, Item& item)
	{
		switch (menu.mKind)
		{
		case Kind::Main:
			// AirStrike 3D's 0x4271b0: Start Game (1) the start-game menu (0x428db0), Top Scores (2: 0x429d00), Options (3:
			// 0x428a30), Information (4: 0x4263b0), Exit (5) the quit confirmation (0x424340)
			if (isAirStrike3D())
			{
				switch (item.mId)
				{
				case 1:		buildStartGameAirStrike3D();	push(mStartGame);	return Action::None;
				case 2:		buildTopScores();	push(mTopScores);	return Action::None;
				case 3:		openOptions();	return Action::None;
				case 4:		buildInformation();	push(mInformation);	return Action::None;
				case 5:		push(mQuitConfirm);	return Action::None;
				default:	return Action::None;
				}
			}
			// M_MainMenuEvent (0x42b7c0): each opens its menu; the ones not built yet ask the game instead
			switch (item.mId)
			{
			case 1:		buildStartGame();	push(mStartGame);	return Action::None;
			case 2:		buildTopScores();	push(mTopScores);	return Action::None;
			case 3:		openOptions();	return Action::None;
			case 4:		buildInformation();	push(mInformation);	return Action::None;
			case 5:		push(mQuitConfirm);	return Action::None;
			case 7:		buildCredits();		push(mCredits);		return Action::None;
			default:	return Action::None;
			}
		case Kind::QuitConfirm:
			// 0x427fb0: YES quits (the original first ends a running level, 0x40e660 and 0x421ce0, writes game.bin,
			// 0x406c70, then posts WM_CLOSE: here the game is asked), NO pops the confirmation
			if (item.mId == 1)
				return Action::Quit;
			if (item.mId == 2)
				pop();
			return Action::None;
		case Kind::StartGame:
			// 0x42d7b0: Back pops; Game mode sets co-op; Next keeps the difficulty, the level and co-op, then opens Choose
			// Helicopter (0x4297d0). Difficulty and the list have no handler
			// AirStrike 3D's 0x428a50 the same, but Start (2) starts the game at once (the background level ended, every
			// menu popped, G_NewGame: the helicopters are the grid's)
			if (item.mId == 1)
				pop();
			else if (item.mId == 4)
				mChoices.mCoop = item.mValue != 0;
			else if (item.mId == 2 && isAirStrike3D())
			{
				mChoices.mDifficulty = menu.mItems[1].mValue;
				mChoices.mLevel = menu.mItems[0].mValue;
				mChoices.mCoop = menu.mItems[2].mValue != 0;
				return Action::StartGame;
			}
			else if (item.mId == 2)
			{
				mChoices.mDifficulty = menu.mItems[1].mValue;
				mChoices.mLevel = menu.mItems[0].mValue;
				mChoices.mCoop = menu.mItems[2].mValue != 0;
				buildChooseHelicopter(false);
				push(mChooseHelicopter);
			}
			return Action::None;
		case Kind::ChooseHelicopter:
			// 0x428fb0: Start; Back; the shown player; the shown player's helicopter on or back, of 6
			switch (item.mId)
			{
			case 1:
				return Action::StartGame;
			case 2:
			case 8:
				pop();
				break;
			case 5:
				mShownPlayer = item.mValue;
				break;
			case 6:
			case 7:
			{
				int& helicopter = mChoices.mHelicopters[size_t(mShownPlayer)];
				helicopter = (helicopter + ((item.mId == 6) ? 1 : 5)) % 6;
				updateLocks();
				break;
			}
			default:
				break;
			}
			return Action::None;
		case Kind::Credits:
		case Kind::TopScores:
		case Kind::Information:
			// 0x429800 (the credits' and the information's) and 0x42de60: Back (id 1) pops
			if (item.mId == 1)
				pop();
			return Action::None;
		case Kind::Talk:
			return Action::None;
		case Kind::Hint:
			// 0x42daf0 (AirStrike 3D 0x42bcc0): Ok (1) as the keys
			if (item.mId != 1)
				return Action::None;
			pop();
			return Action::HintClosed;
		case Kind::Options:
		case Kind::Enhancements:
		{
			// 0x42c700 by id (and Apply's own 0x42c4a0, our id 9; Hanatoka's tabs and Enhancements' rows)
			if (item.mTab >= 0)
			{
				showTab(item.mTab);
				return Action::None;
			}
			const float range = float(item.mMaximum - item.mMinimum);
			switch (item.mId)
			{
			case 1:
				pop();
				return Action::None;
			case 3:
				mOptions.mBrightness = float(double(item.mSlider) / 10.0);
				return Action::OptionsChanged;
			case 4:
				mOptions.mSfxVolume = (item.mSlider - float(item.mMinimum)) / range;
				return Action::OptionsChanged;
			case 5:
				mOptions.mMusicVolume = (item.mSlider - float(item.mMinimum)) / range;
				return Action::OptionsChanged;
			case 6:
				mOptions.mCamera = item.mValue;
				return Action::OptionsChanged;
			case 10:
				mOptions.mPadLabels = PadStyle(item.mValue);
				return Action::OptionsChanged;
			case 11:
				mOptions.mTriggerFire = item.mValue;
				return Action::OptionsChanged;
			case 12:
				mOptions.mMirroredPanels = item.mValue != 0;
				return Action::OptionsChanged;
			case 13:
				mOptions.mAnalogMovement = item.mValue != 0;
				return Action::OptionsChanged;
			// (the Video Setup dialog's rows and the presentation's: at once, Hanatoka's)
			case VSYNC_ID:			mOptions.mVSync = item.mValue != 0;			return Action::OptionsChanged;
			case TEXTURE_FILTER_ID:	mOptions.mTextureFilter = item.mValue;		return Action::OptionsChanged;
			case SCREEN_FILTER_ID:	mOptions.mScreenFilter = item.mValue;		return Action::OptionsChanged;
			case SCREEN_SHADER_ID:	mOptions.mScreenShader = item.mValue;		return Action::OptionsChanged;
			case SYSTEM_CURSOR_ID:	mOptions.mSystemCursor = item.mValue != 0;	return Action::OptionsChanged;
			case SHOW_FPS_ID:		mOptions.mShowFps = item.mValue != 0;		return Action::OptionsChanged;
			case MOUSE_MOVEMENT_ID:	mOptions.mMouseMovement = item.mValue;		return Action::OptionsChanged;
			case WEAPON_SWITCH_ID:	mOptions.mWeaponSwitchPress = item.mValue != 0;	return Action::OptionsChanged;
			case RENDER_SCALE_ID:	mOptions.mRenderScale = item.mValue * 10 + 50;	return Action::OptionsChanged;
			case ASPECT_RATIO_ID:	mOptions.mAspectRatio = item.mValue;		return Action::OptionsChanged;
			case 9:
				// Apply: the display rows kept (the original then restarts its video: here the game applies them)
				mOptions.mRenderer = rowValue(menu, RENDERER_ID);
				mOptions.mFrameRate = rowValue(menu, FRAME_RATE_ID);
				if (DISPLAY_SIZE_ROWS)
				{
					mOptions.mResolution = rowValue(menu, RESOLUTION_ID);
					mOptions.mFullscreen = rowValue(menu, FULLSCREEN_ID) != 0;
				}
				mOptions.mSound3D = rowValue(menu, SOUND3D_ID) != 0;
				return Action::ApplyDisplay;
			default:
				return Action::None;
			}
		}
		case Kind::Pause:
			// 0x42a8c0: Resume pops (the pause cleared); Options opens Options; Quit ends the level, loads the menus'
			// background level and opens the main menu; Restart ends the level and starts it again from the starting
			// upgrades (0x4138f0, 0x410cd0). AirStrike 3D's 0x4263f0: Resume, Options, Quit Game (3: the level ended, the
			// background level, the main menu: 0x4278e0); no Restart
			switch (item.mId)
			{
			case 1:		pop();	return Action::Resume;
			case 2:		openOptions();	return Action::None;
			case 3:		return Action::QuitToMenu;
			case 4:		pop();	return Action::Restart;
			default:	return Action::None;
			}
		case Kind::MissionComplete:
			// 0x427a20: Quit to the main menu (0x427af1); Restart (0x427a7d); Next (0x427a95: every menu popped, the
			// scores carried over, the next level); Choose Helicopter in its in-game form (0x427a55)
			switch (item.mId)
			{
			case 1:		return Action::QuitToMenu;
			case 2:		pop();	return Action::Restart;
			case 3:		closeAll();	return Action::NextLevel;
			case 4:		buildChooseHelicopter(true);	push(mChooseHelicopter);	return Action::None;
			default:	return Action::None;
			}
		case Kind::GameOver:
			// 0x428ac0: Restart (1); Quit (2: the scores carried over, the main menu, the top scores' check)
			if (item.mId == 1)
			{
				pop();
				return Action::Restart;
			}
			return (item.mId == 2) ? Action::GameEnded : Action::None;
		case Kind::GameDone:
			// 0x428140: Continue (1) as Game Over's Quit
			return (item.mId == 1) ? Action::GameEnded : Action::None;
		case Kind::NameEntry:
			// 0x42bc10: Ok (1) or Return in the field (2) pops it, then the score is inserted (0x4146c0, by the game)
			if (item.mId != 1 && item.mId != 2)
				return Action::None;
			pop();
			return Action::NameEntered;
		case Kind::Controls:
			// A row (0x4236b0): its key captured next. 0x4238c0: Back (1) pops; the set (2) shows that player's bindings
			if (item.mTab >= 0)
				showTab(item.mTab);
			else if (item.mBindingRow)
				setCapturing(true);
			else if (item.mId == 1)
				pop();
			else if (item.mId == 2)
			{
				mControlsSet = item.mValue;
				mShownBindings = shownSet();
				updateControlRows();
			}
			else if (item.mId == TOUCH_SIZE_ID)
			{
				mOptions.mTouchSize = item.mValue * 10 + TOUCH_SIZE_FIRST;
				return Action::OptionsChanged;
			}
			else if (item.mId == TOUCH_OPACITY_ID)
			{
				mOptions.mTouchOpacity = item.mValue * 10 + TOUCH_OPACITY_FIRST;
				return Action::OptionsChanged;
			}
			else if (item.mId == TOUCH_EDIT_ID)
				push(mTouchLayout);
			else if (item.mId == DEVICE_ROW)
			{
				// (Hanatoka's) the next device of those present: Keyboard, Mouse & Keyboard, Touchscreen, the gamepads (the
				// player's own while unplugged), past the other player's mouse, touchscreen or gamepad; Mouse & Keyboard puts
				// the mouse's buttons on this player's attacks
				std::vector<std::string> devices;
				if (mKeyboard)
					devices.push_back(DEVICE_KEYBOARD);
				if (mMouse)
					devices.push_back(DEVICE_MOUSE);
				if (mTouchscreen)
					devices.push_back(DEVICE_TOUCH);
				devices.insert(devices.end(), mPadNames.begin(), mPadNames.end());
				std::string& device = mOptions.mDevices[size_t(mControlsSet)];
				if (std::find(devices.begin(), devices.end(), device) == devices.end())
					devices.push_back(device);
				const size_t count = devices.size();
				size_t index = size_t(std::find(devices.begin(), devices.end(), device) - devices.begin());
				do
					index = (index + 1) % count;
				while (devices[index] != DEVICE_KEYBOARD && devices[index] == mOptions.mDevices[size_t(1 - mControlsSet)]);
				device = devices[index];
				if (device == DEVICE_MOUSE)
					bindMouseButtons(mControlsSet);
				mShownBindings = shownSet();
				updateControlRows();
				return Action::OptionsChanged;
			}
			return Action::None;
		case Kind::TouchLayout:
			// (Hanatoka's) Done (1) closes the edit view (the places already kept); Reset (2) puts the controls back: their
			// places, size and opacity
			if (item.mId == 1)
				pop();
			else if (item.mId == 2)
			{
				const Options defaults;
				mOptions.mTouchSize = defaults.mTouchSize;
				mOptions.mTouchOpacity = defaults.mTouchOpacity;
				mOptions.mTouchOffsets = defaults.mTouchOffsets;
				updateControlRows();
				return Action::OptionsChanged;
			}
			return Action::None;
		}
		return Action::None;
	}

	Menus::Action Menus::frame(float seconds, Layer2D& layer)
	{
		// UI_Frame (0x42b3c0)
		mTimeMs += double(seconds) * 1000.0;
		mPreview.mActive = false;
		if (mStack.empty())
			return Action::None;
		Action action = Action::None;
		Menu& menu = *mStack.back();
		mClock += seconds;
		// (AirStrike 3D's UI_Frame 0x427080 has no fade: its menus are drawn whole at once)
		if (isAirStrike3D())
			menu.mFade = 1.0f;
		// The fade: up at 4 a second, and again unless closing (8 a second, the original's double step, kept), down at 4
		// when closing
		if (menu.mFade < 1.0f)
			menu.mFade = std::min(menu.mFade + seconds * 4.0f, 1.0f);
		if (menu.mClosing)
		{
			if (menu.mFade > 0.0f)
				menu.mFade = std::max(menu.mFade - seconds * 4.0f, 0.0f);
		}
		else if (menu.mFade < 1.0f)
			menu.mFade = std::min(menu.mFade + seconds * 4.0f, 1.0f);
		// The hover timer: on while the mouse rests; once past a second it holds until it rests again
		if (mMouseX == menu.mHoverX && mMouseY == menu.mHoverY)
			menu.mHoverTime += seconds;
		else if (menu.mHoverTime < 1.0f)
		{
			menu.mHoverTime = 0.0f;
			menu.mHoverX = mMouseX;
			menu.mHoverY = mMouseY;
		}

		// Gulf Thunder's frames start with its backdrop: white under the main and pause menus, 0x60808080 under the
		// credits, 0xb0808080 under the others that have one (II's frames draw II's instead)
		if (isGulf())
		{
			switch (menu.mKind)
			{
			case Kind::Main:
			case Kind::Pause:				drawGulfBackdrop(seconds, 0xffffffffu, layer);	break;
			case Kind::Credits:				drawGulfBackdrop(seconds, 0x60808080u, layer);	break;
			case Kind::QuitConfirm:
			case Kind::StartGame:
			case Kind::ChooseHelicopter:
			case Kind::TopScores:
			case Kind::MissionComplete:
			case Kind::Options:
			case Kind::Enhancements:
			case Kind::Controls:
			case Kind::Information:			drawGulfBackdrop(seconds, 0xb0808080u, layer);	break;
			default:						break;
			}
		}

		// The menu's frame handler (AirStrike 3D's: its main menu 0x4272a0, the quit confirmation 0x424120, the pause menu
		// 0x4264a0; its others aren't built)
		if (isAirStrike3D())
		{
			switch (menu.mKind)
			{
			case Kind::Main:
				// The bars and lines; the banner (0x401b30): the object "banner" at (−34, 7, −30), turned (7 sin c + 95,
				// 3 sin(0.7 c + 0.5), 0) by the menu's clock c, in a view of its own on the screen's top 200 pixels (fov
				// 60); then the buttons
				drawAirStrike3DBars(true, layer);
				mPreview.mActive = true;
				mPreview.mSplit = layer.quads().size();
				mPreview.mObject = "banner";
				mPreview.mPosition = { -34.0f, 7.0f, -30.0f };
				mPreview.mAngles = { float(std::sin(double(mClock)) * 7.0 + 95.0),
					float(std::sin(double(mClock) * 0.7 + 0.5) * 3.0), 0.0f };
				mPreview.mViewport = { 0, 0, 800, 200 };
				drawItems(menu, seconds, layer);
				drawInfoText(layer);			// (0x429ec0)
				break;
			case Kind::QuitConfirm:
				// The bars and lines, a black box (210, 220) 380 × 160 at alpha 0x50, the question centred at (400, 240) in
				// orange, the buttons
				drawAirStrike3DBars(false, layer);
				layer.addFill(210.0f, 220.0f, 380.0f, 160.0f, 0x50000000u, BlendMode::Alpha);
				layer.addText("Are you sure you want to quit?", 400, 240, 0xff00a0ffu, Layer2D::TEXT_CENTRED);
				drawItems(menu, seconds, layer);
				break;
			case Kind::Pause:
				drawAirStrike3DBars(false, layer);
				drawItems(menu, seconds, layer);
				break;
			case Kind::StartGame:
				drawStartGameAirStrike3D(layer);
				drawItems(menu, seconds, layer);
				drawSectionMarks(layer);
				break;
			case Kind::MissionComplete:
				drawMissionCompleteAirStrike3D(176, layer);
				drawItems(menu, seconds, layer);
				break;
			case Kind::GameDone:
				// 0x424750: the title, the numbers lower, the text typed from 1 s (0x424520), Continue
				drawMissionCompleteAirStrike3D(316, layer);
				drawDoneText(1.0f, seconds, layer);
				drawItems(menu, seconds, layer);
				break;
			case Kind::GameOver:
				drawGameOverAirStrike3D(menu, layer);
				drawItems(menu, seconds, layer);
				break;
			case Kind::TopScores:
				// 0x429870: the bars and lines, a black box (130, 140) 540 × 298 at alpha 0x50, the header, the table
				drawAirStrike3DBars(false, layer);
				layer.addFill(130.0f, 140.0f, 540.0f, 298.0f, 0x50000000u, BlendMode::Alpha);
				drawAirStrike3DHeader(HudTexture::TopScores0, 225.0f, 350.0f, layer);
				drawTopScores(menu, layer);
				drawItems(menu, seconds, layer);
				break;
			case Kind::Options:
			case Kind::Enhancements:
			case Kind::Controls:
				// 0x428230 (Options' header) and 0x4208e0 (Configure Controls'): the bars and lines, the header, the black box
				// at alpha 0x50 (Hanatoka's: one box for the three tabs, the tabs along its top, Options' header on each: user
				// decision, Configure Controls' own unused)
				if (menu.mKind == Kind::Options)
					updateOptions(menu);
				drawAirStrike3DBars(false, layer);
				drawAirStrike3DHeader(HudTexture::OptionsHeader0, 272.0f, 256.0f, layer);
				layer.addFill(float(AIRSTRIKE3D_OPTIONS_X), float(AIRSTRIKE3D_OPTIONS_Y), float(AIRSTRIKE3D_OPTIONS_WIDTH),
					float(AIRSTRIKE3D_OPTIONS_HEIGHT), 0x50000000u, BlendMode::Alpha);
				drawItems(menu, seconds, layer);
				drawTabs(menu, layer);
				break;
			case Kind::Information:
				// 0x426060: the bars and lines, the page, the two hints grey at (570, 460) and (570, 480) (Left / Right as
				// II's, user decision 2026-10-24), the items
				drawAirStrike3DBars(false, layer);
				drawInformationPage(menu.mItems[0].mValue, layer);
				layer.addText("Left - Previous Page", 570, 460, 0x808080u);
				layer.addText("Right - Next Page", 570, 480, 0x808080u);
				drawItems(menu, seconds, layer);
				break;
			case Kind::NameEntry:
				// 0x4279e0: the bars and lines, a black box (210, 220) 380 × 160 at alpha 0x50, the question centred at (400,
				// 240) in orange, the items
				drawAirStrike3DBars(false, layer);
				layer.addFill(210.0f, 220.0f, 380.0f, 160.0f, 0x50000000u, BlendMode::Alpha);
				layer.addText("Please enter your name:", 400, 240, mHighlightColor, Layer2D::TEXT_CENTRED);
				drawItems(menu, seconds, layer);
				break;
			case Kind::Hint:
			{
				// 0x42bd40: the menu's clock; for 0.3 s the box widening from the centre, its alpha rising to 0x50, Ok
				// hidden; then the box at 0x50, the lines centred at x 400 from 20 below its top, 18 apart, orange with
				// the markup, the items. (No bars: the level shows round it)
				mHintClock += seconds;
				const auto [x, y, width, height] = mHintBox;
				Item& ok = menu.mItems[0];
				if (mHintClock < 0.3f)
				{
					const float f = mHintClock / 0.3f;
					ok.mFlags |= HIDDEN;
					layer.addFill(400.0f - float(400 - x) * f, float(y), float(width) * f, float(height),
						uint32(int(f * 80.0f) & 0xff) << 24, BlendMode::Alpha);
					break;
				}
				ok.mFlags &= ~(HIDDEN | DISABLED);
				layer.addFill(float(x), float(y), float(width), float(height), 0x50000000u, BlendMode::Alpha);
				for (size_t i = 0; i < mHintLines.size(); ++i)
					layer.addText(mHintLines[i], 400, y + 20 + int(i) * 18, 0xff00a0ffu, Layer2D::TEXT_CENTRED | Layer2D::TEXT_MARKUP);
				drawItems(menu, seconds, layer);
				break;
			}
			case Kind::TouchLayout:
				layer.addText("Drag a control to move it", 400, 260, mHighlightColor, Layer2D::TEXT_CENTRED);
				drawItems(menu, seconds, layer);
				break;
			default:
				drawItems(menu, seconds, layer);
				break;
			}
		}
		else switch (menu.mKind)
		{
		case Kind::Main:
			// 0x42b8c0 (Gulf Thunder's 0x42a180): its backdrop, the items, Settings.xml's version and copyright
			drawMainBackdrop(seconds, layer);
			drawItems(menu, seconds, layer);
			drawInfoText(layer);
			break;
		case Kind::QuitConfirm:
			// 0x428000: white, the question once faded in (green, centred at (400, 250)), the items, the "Confirm Exit"
			// panel at (210, 230) 380 × 160, then the main menu's backdrop over it all
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			if (fadedIn(menu.mFade))
				layer.addText("Are you sure you want to quit?", 400, 250, mLabelColor, Layer2D::TEXT_CENTRED);
			drawItems(menu, seconds, layer);
			drawPanel(210, 230, 380, 160, menu.mFade, "Confirm Exit", layer);
			drawMainBackdrop(seconds, layer);
			break;
		case Kind::StartGame:
			// 0x42d840: white, the items, the "Start Game" panel at (150, 180) 500 × 270, the backdrop
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			drawItems(menu, seconds, layer);
			drawPanel(150, 180, 500, 270, menu.mFade, "Start Game", layer);
			drawMainBackdrop(seconds, layer);
			break;
		case Kind::ChooseHelicopter:
			drawChooseHelicopter(menu, seconds, layer);
			break;
		case Kind::Credits:
		{
			// 0x423ca0: the lines, orange with the markup, centred at x 400 from y 120, 18 apart; the items; the backdrop
			const std::span<const char* const> credits = isGulf() ? std::span<const char* const>(CREDITS_GULF)
				: std::span<const char* const>(CREDITS);
			for (size_t i = 0; i < credits.size(); ++i)
				layer.addText(credits[i], 400, 120 + int(i) * 18, mHighlightColor, Layer2D::TEXT_CENTRED | Layer2D::TEXT_MARKUP);
			drawItems(menu, seconds, layer);
			drawMainBackdrop(seconds, layer);
			break;
		}
		case Kind::TopScores:
			// 0x42deb0: white; the table once faded in; the items; the "Top Scores" panel at (120, 170) 560 × 318; the
			// backdrop
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			if (fadedIn(menu.mFade))
				drawTopScores(menu, layer);
			drawItems(menu, seconds, layer);
			drawPanel(120, 170, 560, 318, menu.mFade, "Top Scores", layer);
			drawMainBackdrop(seconds, layer);
			break;
		case Kind::MissionComplete:
			// 0x427b60: white; the numbers (single player); the new helicopter's line; the items; the "Mission Complete"
			// panel at (180, 160) 440 × 200; the backdrop
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			if (!mStats.mCoop)
				drawMissionStats(layer, 220);
			if (mStats.mNewHelicopter)
				layer.addText("New helicopter is available.", 400, 400, 0xffffffu, Layer2D::TEXT_CENTRED);
			drawItems(menu, seconds, layer);
			drawPanel(180, 160, 440, 200, menu.mFade, "Mission Complete", layer);
			drawMainBackdrop(seconds, layer);
			break;
		case Kind::GameOver:
			// 0x428b90: the comic; the "Game Over" panel at (16, 108) 768 × 384, faded by the menu's clock; the items
			drawGameOver(layer);
			drawPanel(16, 108, 768, 384, mClock, "Game Over", layer);
			drawItems(menu, seconds, layer);
			break;
		case Kind::GameDone:
			drawGameDone(menu, seconds, layer);
			break;
		case Kind::Pause:
			// 0x42a9e0: white, the items, the main backdrop
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			drawItems(menu, seconds, layer);
			drawMainBackdrop(seconds, layer);
			break;
		case Kind::Options:
		case Kind::Enhancements:
		case Kind::Controls:
			// 0x42c860 / 0x423a00: (General: Apply's state) white, the items, the panel (Hanatoka's: one for the three
			// tabs, at (190, 165) 420 × 320, the tabs on its title's tab, no title: user decision), (Controls: the outline
			// round the rows, 200, 205, 400 × 270), the backdrop
			if (menu.mKind == Kind::Options)
				updateOptions(menu);
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			drawItems(menu, seconds, layer);
			drawPanel(OPTIONS_X, OPTIONS_Y, OPTIONS_WIDTH, OPTIONS_HEIGHT, menu.mFade, "General      Enhancements      Controls", layer,
				false);
			drawTabs(menu, layer);
			if (menu.mKind == Kind::Controls)
				layer.addOutline(200.0f, 205.0f, 400.0f, 270.0f, 0x5000ff00u, BlendMode::Alpha);
			drawMainBackdrop(seconds, layer);
			break;
		case Kind::Information:
			// 0x42a6e0: white, the page shown (the cycler's value), the two hints grey at (570, 520) and (570, 540), the
			// items, the main backdrop
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			drawInformationPage(menu.mItems[0].mValue, layer);
			layer.addText("Left - Previous Page", 570, 520, 0x808080u);
			layer.addText("Right - Next Page", 570, 540, 0x808080u);
			drawItems(menu, seconds, layer);
			drawMainBackdrop(seconds, layer);
			break;
		case Kind::Talk:
			action = drawTalk(menu, seconds, layer);
			break;
		case Kind::NameEntry:
			// 0x42bc70: white, the "Enter Your Name" panel at (210, 220) 380 × 160, the items
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			drawPanel(210, 220, 380, 160, menu.mFade, "Enter Your Name", layer);
			drawItems(menu, seconds, layer);
			break;
		case Kind::Hint:
		{
			// 0x42db70 (Gulf Thunder 0x42c470): once faded in, the lines centred at x 400 with the markup, 18 apart, the
			// block centred in the panel, in the highlight colour (II's orange, Gulf Thunder's red); the "Tutorial Tip"
			// panel; the items
			const auto [x, y, width, height] = mHintBox;
			if (fadedIn(menu.mFade))
			{
				int lineY = y + (height - int(mHintLines.size()) * 18) / 2;
				for (const std::string& line : mHintLines)
				{
					layer.addText(line, 400, lineY, mHighlightColor, Layer2D::TEXT_CENTRED | Layer2D::TEXT_MARKUP);
					lineY += 18;
				}
			}
			drawPanel(x, y, width, height, menu.mFade, "Tutorial Tip", layer);
			drawItems(menu, seconds, layer);
			break;
		}
		case Kind::TouchLayout:
			// (Hanatoka's) the edit view: a hint over its buttons, the touch controls (the game's) round them
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			layer.addText("Drag a control to move it", 400, 260, mHighlightColor, Layer2D::TEXT_CENTRED);
			drawItems(menu, seconds, layer);
			break;
		}

		// The drawn cursor (the system cursor setting 0x49f904 off; on, UI_Frame shows the OS's and draws none): white,
		// menu\cursor_1 blended then cursor_2 added. (Hanatoka's: none without a mouse)
		if (mOptions.mSystemCursor || !mMouse)
			return action;
		layer.setColor(0xffffffu, false);
		layer.addPicture(HudTexture::Cursor1, mMouseX - 4, mMouseY - 2, BlendMode::Alpha);
		layer.addPicture(HudTexture::Cursor2, mMouseX - 4, mMouseY - 2, BlendMode::Add);
		return action;
	}

	void Menus::drawItems(Menu& menu, float seconds, Layer2D& layer)
	{
		// UI_DrawMenu (0x426570): each item not hidden (a button also while hidden, to sink), by type; the labels, lists
		// and cyclers once the menu has faded in
		for (Item& item : menu.mItems)
		{
			if (((item.mFlags & HIDDEN) && item.mType != 9) || (item.mFlags & SCROLLED_OUT))
				continue;
			switch (item.mType)
			{
			case 0:		if (item.mBindingRow) drawBindingRow(item, layer); else if (item.mTab < 0) drawLabel(menu, item, layer);	break;
			case 1:		drawPicture(item, layer);		break;
			case 2:		drawImage(item, layer);			break;
			case 3:		if (fadedIn(menu.mFade)) drawTextField(item, layer);	break;
			case 5:		if (fadedIn(menu.mFade)) drawList(item, layer);		break;
			case 6:		if (fadedIn(menu.mFade)) drawCycler(item, layer);	break;
			case 7:		if (fadedIn(menu.mFade)) drawSlider(item, layer);	break;
			case 8:		drawGrid(item, layer);			break;
			case 9:		drawButton(item, seconds, layer);	break;
			case 10:	if (fadedIn(menu.mFade)) drawScrollbar(item, menu.mRowCount, layer);	break;
			default:	break;
			}
		}
	}

	void Menus::drawButton(Item& item, float seconds, Layer2D& layer)
	{
		// (AirStrike 3D's look: the label as its cyclers draw theirs, no rise)
		if (isAirStrike3D())
		{
			if (item.mFlags & HIDDEN)
				return;
			if (item.mFlags & FOCUSED)
				layer.addFill(float(item.mLeft - 2), float(item.mTop - 1), float(item.mRight - item.mLeft + 4),
					float(item.mBottom - item.mTop + 2), AIRSTRIKE3D_FILL, BlendMode::Alpha);
			layer.addText(item.mLabel, item.mLeft, item.mTop, labelColor(item.mFlags));
			return;
		}
		// 0x423f00: rises from the screen's bottom at 4 a second while shown (sinks while hidden)
		if (!(item.mFlags & HIDDEN))
		{
			if (item.mSlide < 1.0f)
				item.mSlide = std::min(item.mSlide + seconds * 4.0f, 1.0f);
		}
		else if (item.mSlide > 0.0f)
			item.mSlide = std::max(item.mSlide - seconds * 4.0f, 0.0f);
		const float y = 600.0f - float(600 - item.mY) * item.mSlide;

		if (isGulf())
		{
			// Gulf Thunder's 0x422950: a cap 17 wide, middles at most 77 wide across the box less 68, a cap 51 wide, all 37
			// high; the label centred, 10 down
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			float x = float(item.mLeft);
			layer.addTexels(mInterface, x, y, 17.0f, 37.0f, 9.0f, 216.0f, BlendMode::Alpha);
			x += 17.0f;
			for (float left = float(item.mMinWidth - 68); left > 0.0f; )
			{
				const float piece = (left > 77.0f) ? 77.0f : left;
				layer.addTexels(mInterface, x, y, piece, 37.0f, 25.0f, 216.0f, BlendMode::Alpha);
				x += piece;
				left -= piece;
			}
			layer.addTexels(mInterface, x, y, 51.0f, 37.0f, 102.0f, 216.0f, BlendMode::Alpha);
			layer.addText(item.mLabel, int(float(item.mLeft + item.mRight) * 0.5f), int(y + 10.0f), labelColor(item.mFlags),
				Layer2D::TEXT_CENTRED);
			return;
		}

		// The frame from gfx\ui\interface.tga: a cap, middles at most 40 wide across the width, a cap
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		float x = float(item.mLeft);
		layer.addTexels(mInterface, x, y, 23.0f, 30.0f, 18.0f, 79.0f, BlendMode::Alpha);
		x += 23.0f;
		for (float left = item.mWidth; left > 0.0f; )
		{
			const float piece = (left > 40.0f) ? 40.0f : left;
			layer.addTexels(mInterface, x, y, piece, 30.0f, 41.0f, 79.0f, BlendMode::Alpha);
			x += piece;
			left -= piece;
		}
		layer.addTexels(mInterface, x, y, 23.0f, 30.0f, 80.0f, 79.0f, BlendMode::Alpha);

		// The label centred, 7 down: grey when disabled, orange when focused, else green (white with 0x10000)
		const uint32 color = (item.mFlags & DISABLED) ? GREY : (item.mFlags & FOCUSED) ? mHighlightColor
			: (item.mFlags & WHITE_LABEL) ? 0xffffffffu : mLabelColor;
		layer.addText(item.mLabel, int(float(item.mLeft + item.mRight) * 0.5f), int(y + 7.0f), color, Layer2D::TEXT_CENTRED);

		// Four 26 × 15 pieces at the ends, below and above
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		const float right = float(item.mLeft) + item.mWidth - 6.0f;
		layer.addTexels(mInterface, float(item.mLeft + 25), y + 21.0f, 26.0f, 15.0f, 0.0f, 230.0f, BlendMode::Alpha);
		layer.addTexels(mInterface, right, y + 21.0f, 26.0f, 15.0f, 0.0f, 230.0f, BlendMode::Alpha);
		layer.addTexels(mInterface, float(item.mLeft + 25), y - 5.0f, 26.0f, 15.0f, 0.0f, 215.0f, BlendMode::Alpha);
		layer.addTexels(mInterface, right, y - 5.0f, 26.0f, 15.0f, 0.0f, 215.0f, BlendMode::Alpha);
	}

	void Menus::drawScrollbar(const Item& item, int count, Layer2D& layer) const
	{
		if (isAirStrike3D())
		{
			// AirStrike 3D's 0x4216e0: white, scroller_1.tga's arrows (32 × 37 at the top, 32 × 39 at the bottom) and thumb
			// (32 × 24, from 28 down over the box's height less 68) 22 from the right edge; under the mouse (26 high) an
			// arrow's scroller_2 added in the pulsing grey
			const float barX = float(item.mRight - 22);
			const uint32 grey = pulseGrey();
			const auto arrow = [&](float y, float height, const std::array<float, 4>& uv, int top)
			{
				layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
				layer.addQuad(HudTexture::Scroller1, barX, y, 32.0f, height, uv, BlendMode::Alpha);
				if (item.mRight - 22 <= mMouseX && mMouseX <= item.mRight && top <= mMouseY && mMouseY <= top + 26)
				{
					layer.setColor(grey * 0x10101u, false);
					layer.addQuad(HudTexture::Scroller2, barX, y, 32.0f, height, uv, BlendMode::Add);
				}
			};
			arrow(float(item.mY), 37.0f, { 0.0f, 0.711f, 1.0f, 1.0f }, item.mTop);
			// (shortcut: the thumb not drawn when the entries fit, where the original divides by zero)
			layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
			if (const int pages = count - item.mRows; pages > 0)
			{
				const int thumb = int(float(item.mBoxHeight - 68) * float(item.mFirst) / float(pages));
				layer.addQuad(HudTexture::Scroller1, barX, float(thumb + item.mY + 28), 32.0f, 24.0f, { 0.0f, 0.5234f, 1.0f, 0.711f },
					BlendMode::Alpha);
			}
			arrow(float(item.mBottom - 32), 39.0f, { 0.0f, 0.2187f, 1.0f, 0.5234f }, item.mBottom - 26);
			return;
		}
		// 0x424bb0's scrollbar (green, a hovered arrow orange) from interface.tga at the box's right. (Gulf Thunder's
		// 0x423430: its texels 10 right and 35 down on its sheet, the colours its own)
		const float barX = float(item.mRight - 18);
		const float du = isGulf() ? 10.0f : 0.0f, dv = isGulf() ? 35.0f : 0.0f;
		const auto green = [this, &layer]() { layer.setColor(mLabelColor, false); };
		const auto hovered = [this, &item](int top) {
			return item.mRight - 18 <= mMouseX && mMouseX <= item.mRight - 3 && top <= mMouseY && mMouseY <= top + 15; };
		green();
		if (hovered(item.mTop + 3))
			layer.setColor(mHighlightColor, false);
		layer.addTexels(mInterface, barX, float(item.mY + 3), 15.0f, 15.0f, 153.0f + du, 113.0f + dv, BlendMode::Alpha);
		green();
		int pieceY = item.mTop + 21;
		for (float rest = float(item.mBoxHeight - 42); rest > 0.0f; )
		{
			const float piece = std::min(rest, 15.0f);
			layer.addTexels(mInterface, barX, float(pieceY), 15.0f, piece, 153.0f + du, 138.0f + dv, BlendMode::Alpha);
			rest -= piece;
			pieceY = int(piece + float(pieceY));
		}
		// The thumb at the first row's share of the track (shortcut: not drawn when the entries fit, where the original
		// divides by zero and draws it off the screen)
		green();
		if (const int pages = count - item.mRows; pages > 0)
		{
			const int thumb = int(float(item.mBoxHeight - 48) * float(item.mFirst) / float(pages));
			layer.addTexels(mInterface, barX, float(thumb + item.mY + 21), 15.0f, 6.0f, 153.0f + du, 130.0f + dv, BlendMode::Alpha);
		}
		green();
		if (hovered(item.mBottom - 18))
			layer.setColor(mHighlightColor, false);
		layer.addTexels(mInterface, barX, float(item.mBottom - 19), 15.0f, 15.0f, 153.0f + du, 154.0f + dv, BlendMode::Alpha);
	}

	void Menus::drawList(const Item& item, Layer2D& layer) const
	{
		if (isAirStrike3D())
		{
			// AirStrike 3D's 0x4216e0: a black box at alpha 0x50, the scrollbar; the rows: the selected one orange on a dark
			// red fill, a disabled one 0x808080, the others red
			layer.addFill(float(item.mX), float(item.mY), float(item.mBoxWidth), float(item.mBoxHeight), 0x50000000u, BlendMode::Alpha);
			drawScrollbar(item, int(item.mValues.size()), layer);
			const int end = std::min(item.mFirst + item.mRows, int(item.mValues.size()));
			for (int entry = item.mFirst, row = 0; entry < end; ++entry, ++row)
			{
				const int y = item.mY + 4 + row * 20;
				uint32 color = item.mEnabled[size_t(entry)] ? AIRSTRIKE3D_RED : 0x808080u;
				if (entry == item.mValue)
				{
					layer.setColor(float(96.0 / 255.0), 0.0f, 0.0f, float(128.0 / 255.0));
					layer.addQuad(HudTexture::None, float(item.mX + 4), float(y), float(item.mBoxWidth - 30), 18.0f, {}, BlendMode::Alpha);
					color = mHighlightColor;
				}
				layer.addText(item.mValues[size_t(entry)], item.mX + 10, y, color);
			}
			return;
		}
		// 0x424bb0: the outline, the scrollbar at the box's right
		layer.addOutline(float(item.mX), float(item.mY), float(item.mBoxWidth), float(item.mBoxHeight), 0x5000ff00u, BlendMode::Alpha);
		drawScrollbar(item, int(item.mValues.size()), layer);

		// The rows shown: the selected one orange on a dark green fill, a disabled one grey, the others green (Gulf
		// Thunder: red on grey 112 / 255, translucent the same, the disabled 0x404040)
		const int end = std::min(item.mFirst + item.mRows, int(item.mValues.size()));
		for (int entry = item.mFirst, row = 0; entry < end; ++entry, ++row)
		{
			const int y = item.mY + 4 + row * 20;
			uint32 color = item.mEnabled[size_t(entry)] ? mLabelColor : isGulf() ? GREY : 0x808080u;
			if (entry == item.mValue)
			{
				constexpr float GULF_FILL = float(112.0 / 255.0);
				if (isGulf())
					layer.setColor(GULF_FILL, GULF_FILL, GULF_FILL, GULF_FILL);
				else
					layer.setColor(0.0f, float(96.0 / 255.0), 0.0f, float(128.0 / 255.0));
				layer.addQuad(HudTexture::None, float(item.mX + 4), float(y - 1), float(item.mBoxWidth - 25), 18.0f, {}, BlendMode::Alpha);
				color = mHighlightColor;
			}
			layer.addText(item.mValues[size_t(entry)], item.mX + 10, y, color);
		}
	}

	void Menus::drawTopScores(const Menu& /*menu*/, Layer2D& layer) const
	{
		// The header on a dark green bar (130, 180, 540 × 20; 0x80006000), orange: #, Name, Score, Rank at y 182; then the
		// 15 scores from y 204, 18 apart: the place orange, the name green, the score in digits (0x4263e0), the rank by
		// the level reached green. (AirStrike 3D's 0x429870: 40 higher, the bar dark red, the names and ranks red)
		const int top = isAirStrike3D() ? 140 : 180;
		layer.addFill(130.0f, float(top), 540.0f, 20.0f, isAirStrike3D() ? AIRSTRIKE3D_FILL : 0x80006000u, BlendMode::Alpha);
		layer.addText("#", 138, top + 2, mHighlightColor);
		layer.addText("Name", 168, top + 2, mHighlightColor);
		layer.addText("Score", 393, top + 2, mHighlightColor);
		layer.addText("Rank", 533, top + 2, mHighlightColor);
		if (nullptr == mProgress)
			return;
		const size_t count = std::min<size_t>(mProgress->mScores.size(), 15);
		for (size_t i = 0; i < count; ++i)
		{
			const Progress::Score& score = mProgress->mScores[i];
			const int y = top + 24 + int(i) * 18;
			layer.addText(std::to_string(i + 1), 138, y, mHighlightColor);
			layer.addText(score.mName, 168, y, mLabelColor);
			layer.addDigits(std::to_string(score.mScore), 393, y, 1.0f);
			const size_t rank = size_t(std::clamp<int32>(score.mLevel, 0, int32(std::size(RANKS)) - 1));
			layer.addText(RANKS[rank], 533, y, mLabelColor);
		}
	}

	std::string Menus::keyName(int key)
	{
		// 0x423560
		if (key == -1)
			return "???";
		if ((key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z'))
			return std::string(1, char(key));
		if (key >= 0x60 && key <= 0x69)
			return "NumPad" + std::to_string(key - 0x60);
		if (key >= 0x70 && key <= 0x87)
			return "F" + std::to_string(key - 0x6f);
		if (key >= 0xcf && key <= 0xee)
			return "Joy" + std::to_string(key - 0xce);
		for (const KeyName& name : KEY_NAMES)
		{
			if (name.mKey == key)
				return name.mName;
		}
		char text[16];
		std::snprintf(text, sizeof(text), "0x%x", unsigned(key));
		return text;
	}

	std::string Menus::padName(int code, PadStyle style)
	{
		const size_t s = size_t(style);
		if (code == -1)
			return "???";
		if (code >= 0 && code < int(std::size(PAD_NAMES[0])))
			return PAD_NAMES[s][size_t(code)];
		if (code == PAD_LT || code == PAD_RT)
			return PAD_TRIGGERS[s][size_t(code - PAD_LT)];
		if (code >= PAD_LEFT_STICK && code < PAD_CODES)
			return std::string((code < PAD_RIGHT_STICK) ? "L Stick " : "R Stick ") + STICK_DIRECTIONS[size_t((code - PAD_LEFT_STICK) % 4)];
		return "Button " + std::to_string(code);
	}

	void Menus::openOptions()
	{
		// (Hanatoka's: Options in three tabs, one panel; General first)
		buildOptions();
		buildEnhancements();
		buildControls();
		push(mOptionsMenu);
	}

	void Menus::buildOptions()
	{
		// 0x42c8d0 with the user's mapping (2026-10-24): Hanatoka's renderer first, Resolution the window size presets,
		// Refresh rate the frame-rate cap ("FPS Limit"), Color Depth gone, Fullscreen borderless; then the values (0x42c3d0).
		// Mouse Control is Configure Controls' Device now, Configure Controls a tab; Back and Apply as the original's
		// (AirStrike 3D's look: the rows 25 higher, in its box under the header, as its own Options 0x428520; Apply its
		// picture at (600, 450))
		// (Hanatoka's, user decision 2026-10-26: the Video Setup dialog's rows and the screen filter and shader too, VSync
		// after Fullscreen, the filters and shader after Brightness, System Cursor and Show FPS last; the rows 20 apart
		// from y 200 (the original's gaps gone), 12 shown, the rest scrolled in: the scroller at the panel's right, the
		// wheel, the keys' focus)
		Menu& menu = mOptionsMenu;
		menu.mItems.clear();
		const int dy = isAirStrike3D() ? -25 : 0;
		int row = 0;
		const auto cycler = [&](int id, const char* label, std::vector<std::string> values, int value)
		{
			Item& item = menu.mItems.emplace_back();
			item.mType = 6;
			item.mId = id;
			item.mFlags = 0x2100;
			item.mLabel = label;
			item.mX = 400;
			item.mY = 200 + dy + row * ROW_HEIGHT;
			item.mRow = row++;
			item.mValues = std::move(values);
			setUpCycler(item);
			item.mValue = value;
		};
		const auto slider = [&](int id, const char* label, float value)
		{
			Item& item = menu.mItems.emplace_back();
			item.mType = 7;
			item.mId = id;
			item.mFlags = 0x2100;
			item.mLabel = label;
			item.mX = 400;
			item.mY = 200 + dy + row * ROW_HEIGHT;
			item.mRow = row++;
			setUpSlider(item);
			item.mSlider = value;
		};
		const auto names = [](const auto& list) { return std::vector<std::string>(std::begin(list), std::end(list)); };
		const std::vector<std::string> offOn = names(OFF_ON);
		cycler(RENDERER_ID, "Renderer:", mOptions.mRenderers, mOptions.mRenderer);
		if (DISPLAY_SIZE_ROWS)
			cycler(RESOLUTION_ID, "Resolution:", mOptions.mResolutions, mOptions.mResolution);
		cycler(ASPECT_RATIO_ID, "Aspect Ratio:", names(ASPECT_RATIOS), mOptions.mAspectRatio);
		cycler(RENDER_SCALE_ID, "Render Scale:", names(RENDER_SCALES), std::clamp((mOptions.mRenderScale - 50) / 10, 0, 5));
		cycler(FRAME_RATE_ID, "FPS Limit:", mOptions.mFrameRates, mOptions.mFrameRate);
		if (DISPLAY_SIZE_ROWS)
			cycler(FULLSCREEN_ID, "Fullscreen:", offOn, mOptions.mFullscreen ? 1 : 0);
		cycler(VSYNC_ID, "VSync:", offOn, mOptions.mVSync ? 1 : 0);
		slider(3, "Brightness:", float(double(mOptions.mBrightness) * 10.0));
		cycler(TEXTURE_FILTER_ID, "Texture Filter:", names(TEXTURE_FILTERS), mOptions.mTextureFilter);
		cycler(SCREEN_FILTER_ID, "Screen Filter:", names(SCREEN_FILTERS), mOptions.mScreenFilter);
		cycler(SCREEN_SHADER_ID, "Screen Shader:", names(SCREEN_SHADERS), mOptions.mScreenShader);
		slider(4, "Sound Volume:", mOptions.mSfxVolume * 10.0f);
		slider(5, "Music Volume:", mOptions.mMusicVolume * 10.0f);
		cycler(SOUND3D_ID, "3D Sound:", offOn, mOptions.mSound3D ? 1 : 0);
		cycler(6, "Camera:", names(CAMERAS), mOptions.mCamera);
		cycler(SYSTEM_CURSOR_ID, "System Cursor:", offOn, mOptions.mSystemCursor ? 1 : 0);
		cycler(SHOW_FPS_ID, "Show FPS:", offOn, mOptions.mShowFps ? 1 : 0);
		menu.mRowCount = row;
		menu.mScrollRows = GENERAL_ROWS_SHOWN;
		menu.mRowTop = 200 + dy;
		// The scroller: a list's scrollbar alone over the rows shown, at the panel's right (AirStrike 3D's box's)
		Item& scroller = menu.mItems.emplace_back();
		scroller.mType = 10;
		scroller.mId = SCROLLER_ID;
		scroller.mFlags = NO_KEY_FOCUS | NO_HOVER_SOUND;
		scroller.mRight = isAirStrike3D() ? AIRSTRIKE3D_OPTIONS_X + AIRSTRIKE3D_OPTIONS_WIDTH - 6 : OPTIONS_X + OPTIONS_WIDTH - 12;
		scroller.mLeft = scroller.mRight - (isAirStrike3D() ? 22 : 18);
		scroller.mX = scroller.mLeft;
		scroller.mY = scroller.mTop = menu.mRowTop - 4;
		scroller.mBoxHeight = GENERAL_ROWS_SHOWN * ROW_HEIGHT;
		scroller.mBottom = scroller.mTop + scroller.mBoxHeight;
		scroller.mRows = GENERAL_ROWS_SHOWN;
		scrollTo(menu, 0);
		if (isAirStrike3D())
			addPicture(menu, 9, 600, 450, 160, 64, HudTexture::ApplyOk1, HudTexture::ApplyOk2, { 0.0f, 0.0f, 0.625f, 1.0f });
		else
		{
			Item& apply = menu.mItems.emplace_back();
			apply.mId = 9;
			apply.mLabel = label(" Apply ", "   Apply   ");
			apply.mX = 620;
			apply.mY = 520;
			setUpButton(apply);
		}
		// (The original disables the renderer, Resolution, Refresh rate, Fullscreen and 3D Sound from a level, 0x54329a
		// clear, flags 0x2102; Hanatoka's change them there too: user decision, a backend switch re-prepares behind a
		// loading screen)
		addTabs(menu, 0);
	}

	void Menus::drawInfoText(Layer2D& layer)
	{
		// 0x42b8c0's (AirStrike 3D 0x429ec0, Gulf Thunder 0x42a180): the version at (20, 580), the copyright right-aligned
		// at (780, 580), grey 0x808080; Hanatoka's lines below the original's, the column moved up 16 a line
		constexpr int LINE = 16;
		const auto column = [&](const std::vector<std::string>& lines, int x, uint32 flags)
		{
			int y = 580 - LINE * (int(lines.size()) - 1);
			for (const std::string& line : lines)
			{
				layer.addText(line, x, y, 0x808080u, flags);
				y += LINE;
			}
		};
		// (Hanatoka's, user 2026-10-28: at a wider image's bottom left and right corners)
		layer.setAnchor(Anchor::Left);
		column(mVersionLines, 20, 0);
		layer.setAnchor(Anchor::Right);
		column(mCopyrightLines, 780, Layer2D::TEXT_RIGHT);
		layer.setAnchor(Anchor::Centre);
	}

	void Menus::buildEnhancements()
	{
		// (Hanatoka's) Button Labels, Trigger Fire Rate, Analog Movement or Fix Missing HUD, Mouse Movement,
		// Weapon Switching
		Menu& menu = mEnhancements;
		menu.mItems.clear();
		const int dy = isAirStrike3D() ? -25 : 0;
		const auto cycler = [&menu, dy](int id, const char* label, int y, std::vector<std::string> values, int value)
		{
			Item& item = menu.mItems.emplace_back();
			item.mType = 6;
			item.mId = id;
			item.mFlags = 0x2100;
			item.mLabel = label;
			item.mX = 400;
			item.mY = y + dy;
			item.mValues = std::move(values);
			setUpCycler(item);
			item.mValue = value;
		};
		cycler(10, "Button Labels:", 200, std::vector<std::string>(std::begin(PAD_STYLES), std::end(PAD_STYLES)),
			int(mOptions.mPadLabels));
		cycler(11, "Trigger Fire Rate:", 220, std::vector<std::string>(std::begin(TRIGGER_FIRE), std::end(TRIGGER_FIRE)),
			mOptions.mTriggerFire);
		const std::vector<std::string> offOn(std::begin(OFF_ON), std::end(OFF_ON));
		if (isAirStrike3D())
			cycler(13, "Analog Movement:", 240, offOn, mOptions.mAnalogMovement ? 1 : 0);
		else
			cycler(12, "Fix Missing HUD:", 240, offOn, mOptions.mMirroredPanels ? 1 : 0);		// (Mirrored Panels; the name: user decision)
		cycler(MOUSE_MOVEMENT_ID, "Mouse Movement:", 260, { "Original", isAirStrike3D() ? "AirStrike 3D II" : "AirStrike 3D" }, mOptions.mMouseMovement);
		cycler(WEAPON_SWITCH_ID, "Weapon Switching:", 280, { "Hold to Scroll", "Press to Switch" }, mOptions.mWeaponSwitchPress ? 1 : 0);
		addTabs(menu, 1);
	}

	void Menus::addTabs(Menu& menu, int tab)
	{
		// The tabs on the panel's title tab (drawn by drawTabs), the mouse's alone; Back at (50, 520), Escape's for the
		// keys and the pad. (Gulf Thunder's title over its tab's middles: from x + 62, at top − 45)
		// (AirStrike 3D's: along its box's top, Back its picture at (50, 450))
		int x = isAirStrike3D() ? AIRSTRIKE3D_OPTIONS_X + 28 : OPTIONS_X + (isGulf() ? 62 : 28);
		for (int i = 0; i < int(std::size(TABS)); ++i)
		{
			Item& item = menu.mItems.emplace_back();
			item.mType = 0;
			item.mId = TAB_ID + i;
			item.mTab = i;
			item.mFlags = NO_KEY_FOCUS | ((i == tab) ? DISABLED : 0u);
			item.mLabel = TABS[i];
			item.mX = x;
			item.mY = isAirStrike3D() ? AIRSTRIKE3D_OPTIONS_Y + 6 : OPTIONS_Y - (isGulf() ? 45 : 35);
			item.mLeft = x - 4;
			item.mRight = x + textWidth(TABS[i]) + 4;
			item.mTop = item.mY - 4;
			item.mBottom = item.mY + 18;
			x += textWidth(TABS[i]) + 24;
		}
		if (isAirStrike3D())
			addPicture(menu, 1, 50, 450, 128, 64, HudTexture::Back1, HudTexture::Back2, { 0.0f, 0.0f, 1.0f, 1.0f }).mFlags |= NO_KEY_FOCUS;
		else
		{
			Item& back = menu.mItems.emplace_back();
			back.mId = 1;
			back.mFlags = NO_KEY_FOCUS;
			back.mLabel = label("  Back  ", "   Back   ");
			back.mX = 50;
			back.mY = 520;
			setUpButton(back);
		}
		menu.mFocused = -1;
		menu.mHovered = -1;
	}

	int Menus::currentTab() const
	{
		if (mStack.empty())
			return -1;
		const Menu* top = mStack.back();
		return (top == &mOptionsMenu) ? 0 : (top == &mEnhancements) ? 1 : (top == &mControls) ? 2 : -1;
	}

	void Menus::showTab(int tab)
	{
		// The top replaced, faded in already (the panel stays); a capture ends
		Menu* menus[] = { &mOptionsMenu, &mEnhancements, &mControls };
		if (currentTab() < 0 || tab < 0 || tab >= int(std::size(menus)))
			return;
		if (mCapturing)
			setCapturing(false);
		Menu& menu = *menus[tab];
		if (menu.mFocused >= 0)
			menu.mItems[size_t(menu.mFocused)].mFlags &= ~FOCUSED;
		menu.mFocused = -1;
		menu.mHovered = -1;
		menu.mFade = 1.0f;
		for (Item& item : menu.mItems)
		{
			if (item.mType == 9)
				item.mSlide = 1.0f;
		}
		mStack.back() = &menu;
		updateFocus();
	}

	void Menus::drawTabs(const Menu& menu, Layer2D& layer) const
	{
		// On the title's tab, which rises with the panel: the shown tab orange, the others green (white under the mouse)
		const int rise = int(float(OPTIONS_Y) * std::clamp(menu.mFade, 0.0f, 1.0f)) - OPTIONS_Y;
		for (const Item& item : menu.mItems)
		{
			if (item.mTab < 0)
				continue;
			const uint32 color = (item.mFlags & DISABLED) ? mHighlightColor : (item.mFlags & FOCUSED) ? 0xffffffu : mLabelColor;
			layer.addText(item.mLabel, item.mX, item.mY + rise, color);
		}
	}

	int Menus::rowValue(const Menu& menu, int id)
	{
		const auto it = std::find_if(menu.mItems.begin(), menu.mItems.end(), [id](const Item& i) { return i.mId == id; });
		return (it != menu.mItems.end()) ? it->mValue : 0;
	}

	void Menus::updateOptions(Menu& menu)
	{
		// 0x42c560: Apply hidden and disabled (it sinks away) unless a display row differs from what's applied
		// (Hanatoka's, user 2026-10-26: Resolution greyed while Fullscreen is On, the display's size then: Render Scale lowers it)
		if (DISPLAY_SIZE_ROWS)
		{
			Item& resolution = *std::find_if(menu.mItems.begin(), menu.mItems.end(), [](const Item& i) { return i.mId == RESOLUTION_ID; });
			resolution.mFlags = (rowValue(menu, FULLSCREEN_ID) != 0) ? (resolution.mFlags | DISABLED) : (resolution.mFlags & ~DISABLED);
		}
		Item& apply = *std::find_if(menu.mItems.begin(), menu.mItems.end(), [](const Item& i) { return i.mId == 9; });
		apply.mFlags |= HIDDEN | DISABLED;
		if (rowValue(menu, RENDERER_ID) != mOptions.mRenderer || rowValue(menu, FRAME_RATE_ID) != mOptions.mFrameRate
			|| (DISPLAY_SIZE_ROWS && (rowValue(menu, RESOLUTION_ID) != mOptions.mResolution
				|| (rowValue(menu, FULLSCREEN_ID) != 0) != mOptions.mFullscreen))
			|| (rowValue(menu, SOUND3D_ID) != 0) != mOptions.mSound3D)
			apply.mFlags &= ~(HIDDEN | DISABLED);
	}

	void Menus::buildControls()
	{
		// 0x423ac0: "Controls Set:" (Player 1 at first), a row per binding from y 210, 20 apart (a gap for each "-"), Back;
		// (Hanatoka's) the shown player's device as a button at (400, 520), the original's Configure Controls' place
		Menu& menu = mControls;
		menu.mItems.clear();
		mCapturing = false;
		mControlsSet = 0;
		mShownBindings = shownSet();
		Item& set = menu.mItems.emplace_back();
		set.mType = 6;
		set.mId = 2;
		set.mFlags = 0x2100;
		set.mLabel = "Controls Set:";
		set.mX = 400;
		set.mY = isAirStrike3D() ? 170 : 180;		// (AirStrike 3D's look: in its box under the tabs, 10 higher)
		set.mValues.assign(std::begin(PLAYERS), std::end(PLAYERS));
		setUpCycler(set);
		int y = isAirStrike3D() ? 200 : 210;
		for (size_t i = 0; i < std::size(CONTROL_ROWS); ++i)
		{
			if (CONTROL_ROWS[i].mSlot == 0)
			{
				y += 20;
				continue;
			}
			Item& row = menu.mItems.emplace_back();
			row.mType = 0;
			row.mId = int(i);
			row.mFlags = 0x22100;
			row.mBindingRow = true;
			row.mX = 400;
			row.mY = y;
			row.mLeft = 400 - 180;
			row.mRight = 400 + 180;
			row.mTop = y - 2;
			row.mBottom = y + 18;
			y += 20;
		}
		// (Hanatoka's) Touchscreen's rows in the binding rows' place, shown for it alone
		const int touchY = isAirStrike3D() ? 220 : 230;
		for (const auto& [id, text, values] : { std::tuple(TOUCH_SIZE_ID, "Size:", percents(TOUCH_SIZE_FIRST, 150)),
			std::tuple(TOUCH_OPACITY_ID, "Opacity:", percents(TOUCH_OPACITY_FIRST, 100)) })
		{
			Item& item = menu.mItems.emplace_back();
			item.mType = 6;
			item.mId = id;
			item.mFlags = 0x2100;
			item.mLabel = text;
			item.mX = 400;
			item.mY = touchY + ((id == TOUCH_SIZE_ID) ? 0 : 20);
			item.mValues = values;
			setUpCycler(item);
		}
		Item& edit = menu.mItems.emplace_back();
		edit.mId = TOUCH_EDIT_ID;
		edit.mFlags = CENTRED;
		edit.mLabel = " Edit Layout ";
		edit.mX = 400;
		edit.mY = touchY + 60;
		setUpButton(edit);
		Item& device = menu.mItems.emplace_back();
		device.mId = DEVICE_ROW;
		device.mFlags = CENTRED;
		device.mX = 400;
		device.mY = isAirStrike3D() ? 466 : 520;		// (AirStrike 3D's: under its box)
		addTabs(menu, 2);
		updateControlRows();
	}

	void Menus::updateControlRows()
	{
		// The device button's label (its width again); Mouse & Keyboard: the movement rows (slots 7 … 10) hidden, the mouse
		// steering
		const std::string& device = mOptions.mDevices[size_t(mControlsSet)];
		for (Item& item : mControls.mItems)
		{
			if (item.mId == DEVICE_ROW && item.mType == 9)
			{
				item.mLabel = " Device: " + deviceLabel(device) + " ";
				const float slide = item.mSlide;
				setUpButton(item);
				item.mSlide = slide;
			}
			else if (item.mBindingRow || item.mId == TOUCH_SIZE_ID || item.mId == TOUCH_OPACITY_ID || item.mId == TOUCH_EDIT_ID)
			{
				const bool shown = item.mBindingRow
					? device != DEVICE_TOUCH && !(device == DEVICE_MOUSE && CONTROL_ROWS[size_t(item.mId)].mSlot >= 7)
					: device == DEVICE_TOUCH;
				if (!shown)
					item.mFlags |= HIDDEN | DISABLED;
				else if (item.mFlags & HIDDEN)
					item.mFlags &= ~(HIDDEN | DISABLED);
				if (item.mId == TOUCH_SIZE_ID)
					item.mValue = (mOptions.mTouchSize - TOUCH_SIZE_FIRST) / 10;
				else if (item.mId == TOUCH_OPACITY_ID)
					item.mValue = (mOptions.mTouchOpacity - TOUCH_OPACITY_FIRST) / 10;
			}
		}
	}

	void Menus::setCapturing(bool capturing)
	{
		// 0x423630: while capturing, every row and Back disabled but the focused row
		mCapturing = capturing;
		Menu& menu = mControls;
		for (Item& item : menu.mItems)
		{
			if (item.mBindingRow || (item.mType == 9 && (item.mId == 1 || item.mId == DEVICE_ROW)))
			{
				if (capturing)
					item.mFlags |= DISABLED;
				else
					item.mFlags &= ~DISABLED;
				updateControlRows();
	}
		}
		if (capturing && menu.mFocused >= 0)
			menu.mItems[size_t(menu.mFocused)].mFlags &= ~DISABLED;
	}

	Menus::Action Menus::controlsKey(Menu& menu, int key)
	{
		// 0x423930. Not capturing: Backspace and Delete clear the focused row, the rest is the default handler's.
		// Capturing: Escape stops; any other key leaves the other rows shown (a quirk: their bindings keep it until
		// the set is shown again) and becomes the focused row's first key, its old first key the second. (A gamepad set
		// captures the gamepad's presses: keys other than Escape do nothing)
		if (!mCapturing)
			return (key == 0x08 || key == 0x2e) ? bindFocused(menu, -1) : defaultKey(menu, key);
		if (key == KEY_ESCAPE)
		{
			setCapturing(false);
			return Action::None;
		}
		return !showingPad() ? bindFocused(menu, key) : Action::None;
	}

	Menus::Action Menus::bindFocused(Menu& menu, int code)
	{
		if (code != -1)
		{
			for (std::array<int, 2>& keys : mShownBindings)
			{
				if (keys[0] == code)
					keys[0] = -1;
				if (keys[1] == code)
					keys[1] = -1;
			}
		}
		// The focused item's table row (by its id: Back's id 1 is Switch Weapon's row, the set's 2 a gap; quirks, kept;
		// shortcut: nothing focused or a gap does nothing, where the original writes past its table)
		Action action = Action::None;
		if (menu.mFocused >= 0)
		{
			const size_t row = size_t(menu.mItems[size_t(menu.mFocused)].mId);
			const int slot = (row < std::size(CONTROL_ROWS)) ? CONTROL_ROWS[row].mSlot : 0;
			if (slot > 0)
			{
				std::array<int, 2>& shown = mShownBindings[size_t(slot - 1)];
				shown[1] = shown[0];
				shown[0] = code;
				shownSet()[size_t(slot - 1)] = shown;
				action = Action::OptionsChanged;
			}
		}
		setCapturing(false);
		return action;
	}

	std::array<std::array<int, 2>, Menus::BINDINGS>& Menus::shownSet()
	{
		return showingPad() ? mOptions.mPadBindings[size_t(mControlsSet)] : mOptions.mBindings[size_t(mControlsSet)];
	}

	Menus::Action Menus::startKey(Menu& menu, int key)
	{
		// (Hanatoka's, for the keys and the pad) Return starts: the start-game menu's Next, Choose Helicopter's Start /
		// Accept; Escape goes back (the default); the left button and the mouse's keys as the original's
		const auto press = [&](int id) -> Action
		{
			for (Item& item : menu.mItems)
			{
				if (item.mId == id && !(item.mFlags & DISABLED))
				{
					mSound.play(mSound.registerSound(CLICK_SOUND, true));
					return activate(menu, item);
				}
			}
			return Action::None;
		};
		if (key == MOUSE_LEFT || key == MOUSE_RIGHT || key == KEY_ESCAPE)
			return (key == KEY_ESCAPE) ? Action::None : defaultKey(menu, key);
		if (isAirStrike3D())
			return (key == KEY_RETURN) ? press(2) : startKeyAirStrike3D(menu, key);
		if (menu.mKind == Kind::ChooseHelicopter)
		{
			// Left / Right the helicopter (the arrows), Up / Down the shown player in co-op; nothing is focused
			if (key == KEY_RETURN)
				return press(menu.mItems[2].mId);
			if (key == KEY_LEFT || key == KEY_RIGHT)
				return press((key == KEY_RIGHT) ? 6 : 7);
			if ((key == KEY_UP || key == KEY_DOWN) && mChoices.mCoop)
			{
				for (Item& item : menu.mItems)
				{
					if (item.mId == 5)
					{
						item.mValue = 1 - item.mValue;
						return activate(menu, item);
					}
				}
			}
			return Action::None;
		}
		// The start-game menu: Return Next; Down from the last open mission to Difficulty, then Game mode; Up back
		if (key == KEY_RETURN)
			return press(2);
		if (key != KEY_UP && key != KEY_DOWN)
			return defaultKey(menu, key);
		const int focused = menu.mFocused;
		if (focused == 0)
		{
			const Item& list = menu.mItems[0];
			int last = int(list.mValues.size()) - 1;
			while (last > 0 && !list.mEnabled[size_t(last)])
				--last;
			if (key == KEY_DOWN && list.mValue >= last)
			{
				setFocus(menu, 1);
				return Action::None;
			}
			return defaultKey(menu, key);
		}
		if (focused == 1 || focused == 2)
			setFocus(menu, (key == KEY_UP) ? focused - 1 : 2);
		else
			setFocus(menu, 0);
		return Action::None;
	}

	Menus::Action Menus::startKeyAirStrike3D(Menu& menu, int key)
	{
		// (Hanatoka's, user decision 2026-10-25) Tab the next section; in Difficulty / Game mode, Up / Down between the two
		// and Left / Right the value; in the missions the list's keys; in the helicopters the arrows move player 1's
		if (key == KEY_TAB)
		{
			setSection(menu, (mSection + 1) % 3);
			return Action::None;
		}
		const bool arrow = key == KEY_UP || key == KEY_DOWN || key == KEY_LEFT || key == KEY_RIGHT;
		switch (mSection)
		{
		case 0:
		{
			const int focused = (menu.mFocused == 2) ? 2 : 1;
			if (key == KEY_UP || key == KEY_DOWN)
				setFocus(menu, 3 - focused);
			else if (key == KEY_LEFT || key == KEY_RIGHT)
			{
				setFocus(menu, focused);
				cyclerKey(menu.mItems[size_t(focused)], key);
				return activate(menu, menu.mItems[size_t(focused)]);
			}
			break;
		}
		case 1:
			if (key == KEY_UP || key == KEY_DOWN || key == KEY_PAGE_UP || key == KEY_PAGE_DOWN || key == KEY_HOME || key == KEY_END)
			{
				setFocus(menu, 0);
				listKey(menu.mItems[0], key);
			}
			break;
		default:
			if (arrow)
				moveHelicopter(0, key);
			break;
		}
		return Action::None;
	}

	void Menus::setSection(Menu& menu, int section)
	{
		// The section's item focused (Difficulty for the first; the grid's own focus draws nothing)
		mSection = section;
		setFocus(menu, (section == 0) ? 1 : (section == 1) ? 0 : 3);
	}

	void Menus::moveHelicopter(int player, int key)
	{
		// Left / Right along the row to the nearest open cell that way (no wrap); Up / Down to the other row, its open
		// cell nearest the column. The choice itself is the cursor (the mouse's turns untouched)
		int& choice = mChoices.mHelicopters[size_t(player)];
		const int row = choice / 5, column = choice % 5;
		if (key == KEY_LEFT || key == KEY_RIGHT)
		{
			const int step = (key == KEY_RIGHT) ? 1 : -1;
			for (int c = column + step; c >= 0 && c < 5; c += step)
			{
				if (!helicopterLocked(row * 5 + c))
				{
					choice = row * 5 + c;
					return;
				}
			}
			return;
		}
		const int other = (key == KEY_DOWN) ? 1 : 0;
		if (other == row)
			return;
		for (int distance = 0; distance < 5; ++distance)
		{
			for (const int c : { column - distance, column + distance })
			{
				if (c >= 0 && c < 5 && !helicopterLocked(other * 5 + c))
				{
					choice = other * 5 + c;
					return;
				}
			}
		}
	}

	bool Menus::playerTwoKey(int key)
	{
		// Player 2 on the keyboard (Configure Controls' Device): its Move Forward / Backward / Left / Right (rows 6 … 9,
		// either key) in the grid; its other keys left to the menus
		if (mOptions.mDevices[1] != DEVICE_KEYBOARD)
			return false;
		static constexpr int ARROWS[] = { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT };
		for (size_t row = 0; row < 4; ++row)
		{
			const std::array<int, 2>& keys = mOptions.mBindings[1][6 + row];
			if (key >= 0 && (keys[0] == key || keys[1] == key))
			{
				moveHelicopter(1, ARROWS[row]);
				return true;
			}
		}
		return false;
	}

	void Menus::drawSectionMarks(Layer2D& layer) const
	{
		// (Hanatoka's) a rectangle glowing in the orange round the keys' section, three outlines fading outwards, pulsing
		// with the menu's clock; "P1" in its bottom left; in co-op the grid's too, "P2" in its bottom right
		struct Box { int mX, mY, mWidth, mHeight; };
		static constexpr Box BOXES[] = { { 18, 176, 264, 86 }, { 289, 154, 442, 134 }, { 197, 294, 404, 188 } };
		const float pulse = float(std::sin(double(mClock + mClock) * 3.141592653589793) * 0.25 + 0.75);
		const auto mark = [&](const Box& box)
		{
			static constexpr float SHADES[] = { 1.0f, 0.55f, 0.25f };
			for (int ring = 0; ring < 3; ++ring)
			{
				const uint32 shade = uint32(255.0f * SHADES[ring] * pulse);
				const uint32 color = 0xff000000u | ((shade * 0xa0u / 0xffu) << 8) | shade;	// the orange 0x00a0ff, scaled
				layer.addOutline(float(box.mX - ring), float(box.mY - ring), float(box.mWidth + ring * 2),
					float(box.mHeight + ring * 2), color, BlendMode::Add);
			}
		};
		const Box& own = BOXES[size_t(mSection)];
		mark(own);
		if (mChoices.mCoop && mSection != 2)
			mark(BOXES[2]);
		layer.addTextShadow("P1", own.mX + 4, own.mY + own.mHeight - 18, 0xff0000ffu);
		if (mChoices.mCoop)
		{
			const Box& grid = BOXES[2];
			layer.addTextShadow("P2", grid.mX + grid.mWidth - 4 - textWidth("P2"), grid.mY + grid.mHeight - 18, 0xff0000ffu);
		}
	}

	Menus::Action Menus::padDown(int code, const std::string& pad)
	{
		if (mStack.empty())
			return Action::None;
		Menu& menu = *mStack.back();
		// AirStrike 3D's start-game menu: in co-op player 2's gamepad moves only player 2's helicopter (the d-pad and the
		// left stick); LB / RB step the sections
		if (isAirStrike3D() && menu.mKind == Kind::StartGame)
		{
			if (mChoices.mCoop && !pad.empty() && pad == mOptions.mDevices[1])
			{
				switch (code)
				{
				case PAD_UP:	case PAD_LEFT_STICK + 2:	moveHelicopter(1, KEY_UP);		break;
				case PAD_DOWN:	case PAD_LEFT_STICK + 3:	moveHelicopter(1, KEY_DOWN);	break;
				case PAD_LEFT:	case PAD_LEFT_STICK:		moveHelicopter(1, KEY_LEFT);	break;
				case PAD_RIGHT:	case PAD_LEFT_STICK + 1:	moveHelicopter(1, KEY_RIGHT);	break;
				default:	break;
				}
				return Action::None;
			}
			if (code == PAD_LB || code == PAD_RB)
			{
				setSection(menu, (mSection + ((code == PAD_RB) ? 1 : 2)) % 3);
				return Action::None;
			}
		}
		if (menu.mKind == Kind::Controls && mCapturing)
			return showingPad() ? bindFocused(menu, code) : Action::None;
		int key = 0;
		switch (code)
		{
		case PAD_UP:	case PAD_LEFT_STICK + 2:	key = KEY_UP;		break;
		case PAD_DOWN:	case PAD_LEFT_STICK + 3:	key = KEY_DOWN;		break;
		case PAD_LEFT:	case PAD_LEFT_STICK:		key = KEY_LEFT;		break;
		case PAD_RIGHT:	case PAD_LEFT_STICK + 1:	key = KEY_RIGHT;	break;
		case PAD_A:		key = KEY_RETURN;	break;
		case PAD_B:		key = KEY_ESCAPE;	break;
		case PAD_START:	key = (menu.mKind == Kind::Pause) ? KEY_ESCAPE : 0;	break;
		case PAD_LB:	key = KEY_PAGE_UP;	break;
		case PAD_RB:	key = KEY_PAGE_DOWN;	break;
		default:		break;
		}
		// (Options' tabs: the pad's LB / RB, not its d-pad's Left / Right)
		if (currentTab() >= 0 && (key == KEY_LEFT || key == KEY_RIGHT) && (menu.mFocused < 0
			|| (menu.mItems[size_t(menu.mFocused)].mType != 6 && menu.mItems[size_t(menu.mFocused)].mType != 7)))
			return Action::None;
		// (A focused cycler or text field keeps Up / Down, the original's quirk: a gamepad steps past it, else it couldn't
		// leave it)
		if ((key == KEY_UP || key == KEY_DOWN) && menu.mFocused >= 0 && menu.mKind != Kind::StartGame
			&& menu.mKind != Kind::ChooseHelicopter && (menu.mItems[size_t(menu.mFocused)].mType == 6 || menu.mItems[size_t(menu.mFocused)].mType == 3
			|| menu.mItems[size_t(menu.mFocused)].mType == 8))
			return defaultKeyCommon(menu, key);
		return (key != 0) ? keyDown(key) : Action::None;
	}

	void Menus::bindMouseButtons(int player)
	{
		// 0x42c690 for the fire, missile and power-up actions (rows 0, 2, 4) with Mouse 1, 2, 3: the button added to the
		// player's row (as its second key when it has a first) and cleared from every other row. (The original: player 1's,
		// with Mouse Control on, else its joystick's buttons; player 2's first keys taking player 1's second, a quirk. Here
		// the Mouse & Keyboard player's)
		static constexpr size_t ROWS[] = { 0, 2, 4 };
		for (size_t i = 0; i < std::size(ROWS); ++i)
		{
			const int key = MOUSE_LEFT + int(i);
			for (size_t p = 0; p < 2; ++p)
			{
				for (size_t row = 0; row < BINDINGS; ++row)
				{
					std::array<int, 2>& keys = mOptions.mBindings[p][row];
					if (int(p) == player && row == ROWS[i])
					{
						if (keys[0] != key && keys[1] != key)
							keys[(keys[0] == -1) ? 0 : 1] = key;
						continue;
					}
					for (int& k : keys)
					{
						if (k == key)
							k = -1;
					}
				}
			}
		}
	}

	void Menus::setUpSlider(Item& item)
	{
		// 0x424300: a step of 1 when none; the value at the minimum; never a focus sound; the box from 10 a character
		// (and 10) before x to 138 after it, 16 high
		if (item.mStep == 0)
			item.mStep = 1;
		item.mFlags |= NO_HOVER_SOUND;
		item.mSlider = float(item.mMinimum);
		item.mDragged = false;
		item.mLeft = item.mX - (int(item.mLabel.size()) * 5 + 5) * 2;
		item.mTop = item.mY;
		item.mRight = item.mX + 0x8a;
		item.mBottom = item.mY + 16;
	}

	void Menus::sliderKey(Item& item, int key, int mouseX)
	{
		// 0x424370: Return, Right and 0xf2 a step up, Left and 0xf1 a step down, within the range; the left button the
		// value under the mouse (past either end: that end), dragged when it hits the knob (16 wide from its position)
		const float minimum = float(item.mMinimum);
		const float range = float(item.mMaximum - item.mMinimum);
		const int knob = int((item.mSlider - minimum) * 128.0f / range);
		if (key == KEY_RETURN || key == KEY_RIGHT || key == 0xf2)
			item.mSlider = std::min(item.mSlider + float(item.mStep), float(item.mMaximum));
		else if (key == KEY_LEFT || key == 0xf1)
			item.mSlider = std::max(item.mSlider - float(item.mStep), minimum);
		else if (key == MOUSE_LEFT)
		{
			if (mouseX >= item.mX + 0x88)
				item.mSlider = float(item.mMaximum);
			else if (mouseX <= item.mX + 8)
				item.mSlider = minimum;
			else
			{
				if (item.mX + knob <= mouseX && mouseX <= item.mX + knob + 16)
					item.mDragged = true;
				item.mSlider = float(double(mouseX - item.mX - 8) * 0.0078125) * range + minimum;
			}
		}
	}

	void Menus::drawSlider(Item& item, Layer2D& layer) const
	{
		// 0x4245a0: the label before x (orange focused, else green; never grey), the track from interface.tga texels
		// (107, 156) 128 × 11 at (x + 8, y + 3) in that colour; the value clamped; the knob (239, 154) 6 × 15 at its
		// position (x + 5 + 128 × the value's share, y + 1). (Its focused frame leaves the colour pulsing for the next
		// draw: every draw after it sets its own)
		constexpr float TEXEL = 1.0f / 256.0f;
		const uint32 color = (item.mFlags & FOCUSED) ? mHighlightColor : mLabelColor;
		layer.addText(item.mLabel, item.mX - 10, item.mY, color, item.mFlags);
		if (isAirStrike3D())
		{
			// AirStrike 3D's 0x4210d0: slider.tga 128 × 16 at (x + 8, y − 2) in the label's colour; the value clamped; white,
			// slidebutt_1 16 × 32 at (x + 128 × the value's share, y − 10), focused slidebutt_2 added over it in the pulsing
			// grey
			layer.setColor(color, false);
			layer.addQuad(HudTexture::Slider, float(item.mX + 8), float(item.mY - 2), 128.0f, 16.0f, { 0.0f, 0.0f, 1.0f, 1.0f },
				BlendMode::Alpha);
			item.mSlider = std::clamp(item.mSlider, float(item.mMinimum), float(item.mMaximum));
			const float x = float(item.mX + int((item.mSlider - float(item.mMinimum)) * 128.0f / float(item.mMaximum - item.mMinimum)));
			layer.setColor(0xffffffu, false);
			layer.addQuad(HudTexture::SlideButton1, x, float(item.mY - 10), 16.0f, 32.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Alpha);
			if (item.mFlags & FOCUSED)
			{
				layer.setColor(pulseGrey() * 0x10101u, false);
				layer.addQuad(HudTexture::SlideButton2, x, float(item.mY - 10), 16.0f, 32.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Add);
			}
			return;
		}
		// (Gulf Thunder's 0x422e80: the track from (117, 121), the knob from (249, 119))
		const float tu = isGulf() ? 117.0f : 107.0f, tv = isGulf() ? 121.0f : 156.0f;
		const float ku = isGulf() ? 249.0f : 239.0f, kv = isGulf() ? 119.0f : 154.0f;
		layer.addQuad(mInterface, float(item.mX + 8), float(item.mY + 3), 128.0f, 11.0f,
			{ tu * TEXEL, tv * TEXEL, (tu + 128.0f) * TEXEL, (tv + 11.0f) * TEXEL }, BlendMode::Alpha);
		item.mSlider = std::clamp(item.mSlider, float(item.mMinimum), float(item.mMaximum));
		const int knob = int((item.mSlider - float(item.mMinimum)) * 128.0f / float(item.mMaximum - item.mMinimum));
		layer.setColor(color, false);
		layer.addQuad(mInterface, float(item.mX + knob + 5), float(item.mY + 1), 6.0f, 15.0f,
			{ ku * TEXEL, kv * TEXEL, (ku + 6.0f) * TEXEL, (kv + 15.0f) * TEXEL }, BlendMode::Alpha);
	}

	void Menus::drawBindingRow(const Item& item, Layer2D& layer) const
	{
		// 0x4236d0 (drawn whatever the fade): grey disabled; focused on a dark green fill, orange; else green. The name
		// right-aligned before x, the first key after it, " or " the second when both are set; while capturing, a
		// blinking "=" (every quarter second) on the row that isn't disabled
		uint32 color = mLabelColor;
		if (item.mFlags & DISABLED)
			color = GREY;
		else if (item.mFlags & FOCUSED)
		{
			// (AirStrike 3D's 0x4205c0: dark red, its rows red)
			layer.addFill(float(item.mLeft - 2), float(item.mTop), float(item.mRight - item.mLeft + 4), float(item.mBottom - item.mTop),
				isAirStrike3D() ? AIRSTRIKE3D_FILL : 0x80006000u, BlendMode::Alpha);
			color = mHighlightColor;
		}
		const ControlRow& row = CONTROL_ROWS[size_t(item.mId)];
		layer.addText(row.mName, item.mX - 8, item.mY, color, 0x2100);
		const std::array<int, 2>& keys = mShownBindings[size_t(row.mSlot - 1)];
		const auto name = [this](int key) { return showingPad() ? padName(key, mOptions.mPadLabels) : keyName(key); };
		const std::string first = name(keys[0]);
		layer.addText(first, item.mX + 8, item.mY, color, 0x1100);
		if (keys[0] != -1 && keys[1] != -1)
			layer.addText(" or " + name(keys[1]), item.mX + 8 + textWidth(first), item.mY, color, 0x1100);
		if (mCapturing && (int64(mTimeMs) / 250) % 2 == 1 && !(item.mFlags & DISABLED))
			layer.addText("=", item.mX - 5, item.mY, color, 0x1100);
	}

	void Menus::drawMissionStats(Layer2D& layer, int top) const
	{
		// 0x427b60 by the menu's clock: from 1 s "Enemies destroyed:" (240, 220) and the kills' share in % right-aligned
		// at 560 (none without enemies); past 1.4 s "Stars collected:" (240, 250) and n/total; past 1.8 s "Your current
		// rank:" (240, 280) and the rank's name; all orange. (AirStrike 3D's 0x423a10 / 0x424750: the rows from 176 or
		// 316, the first past 1 s)
		if (isAirStrike3D() ? mClock > 1.0f : mClock >= 1.0f)
		{
			layer.addText("Enemies destroyed:", 240, top, mHighlightColor);
			if (mStats.mEnemies != 0)
				layer.addText(std::to_string(mStats.mKills * 100 / mStats.mEnemies) + "%", 560, top, mHighlightColor, Layer2D::TEXT_RIGHT);
		}
		if (double(mClock) > 1.4)
		{
			layer.addText("Stars collected:", 240, top + 30, mHighlightColor);
			layer.addText(std::to_string(mStats.mStars) + "/" + std::to_string(mStats.mStarsTotal), 560, top + 30, mHighlightColor,
				Layer2D::TEXT_RIGHT);
		}
		if (double(mClock) > 1.8)
		{
			layer.addText("Your current rank:", 240, top + 60, mHighlightColor);
			layer.addText(RANKS[size_t(rank(mStats.mRating))], 560, top + 60, mHighlightColor, Layer2D::TEXT_RIGHT);
		}
	}

	void Menus::drawMissionCompleteAirStrike3D(int top, Layer2D& layer) const
	{
		// AirStrike 3D's 0x423a10 / 0x424750: white, miscompl_1.tga's halves at (124, 64) 245 × 64 and (369, 64) 320 ×
		// 64, then miscompl_2.tga's added in a grey pulsing every 8 s ((sin(π clock / 4) × 0.5 + 0.5) × 255);
		// single player: a black box (210, top − 20) 380 × 120 darkening to alpha 80 over a second (both truncated), the numbers in it
		static constexpr std::array<float, 4> LEFT_HALF = { 0.0f, 0.5f, 0.765625f, 1.0f }, RIGHT_HALF = { 0.0f, 0.0f, 1.0f, 0.5f };
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		layer.addQuad(HudTexture::MissionComplete1, 124.0f, 64.0f, 245.0f, 64.0f, LEFT_HALF, BlendMode::Alpha);
		layer.addQuad(HudTexture::MissionComplete1, 369.0f, 64.0f, 320.0f, 64.0f, RIGHT_HALF, BlendMode::Alpha);
		const float grey = float(int((std::sin(double(mClock) * 0.25 * 3.141592653589793) * 0.5 + 0.5) * 255.0) & 0xff) / 255.0f;
		layer.setColor(grey, grey, grey, 1.0f);
		layer.addQuad(HudTexture::MissionComplete2, 124.0f, 64.0f, 245.0f, 64.0f, LEFT_HALF, BlendMode::Add);
		layer.addQuad(HudTexture::MissionComplete2, 369.0f, 64.0f, 320.0f, 64.0f, RIGHT_HALF, BlendMode::Add);
		if (mStats.mCoop)
			return;
		const uint32 alpha = uint32(int(std::min(double(mClock) * 80.0, 80.0)));
		layer.addFill(210.0f, float(top - 20), 380.0f, 120.0f, alpha << 24, BlendMode::Alpha);
		drawMissionStats(layer, top);
	}

	void Menus::drawGameOverAirStrike3D(Menu& menu, Layer2D& layer) const
	{
		// AirStrike 3D's 0x424d20: the scene multiplied by a red turning deeper for 2 s (green and blue 255 − 64 × clock,
		// then 0x80); gameover_3.tga at (230, 200) 340 × 64 blended, fading in with it (alpha 128 × clock); past 2 s the
		// buttons shown and enabled; gameover_0.tga over it added in a grey pulsing every 8 s ((sin(π clock / 4 − π / 2) ×
		// 0.5 + 0.5) × 255)
		const bool fading = mClock < 2.0f;
		const uint32 shade = fading ? uint32(int(255.0 - double(mClock) * 64.0)) : 0x80u;
		layer.setAnchor(Anchor::Across);			// (Hanatoka's: the whole of a wider image)
		layer.addFill(0.0f, 0.0f, 800.0f, 600.0f, (shade << 16) | (shade << 8) | 0xffu, BlendMode::Filter);
		layer.setAnchor(Anchor::Centre);
		layer.setColor(fading ? ((uint32(int(double(mClock) * 128.0)) << 24) | 0xffffffu) : 0xffffffu, fading);
		layer.addQuad(HudTexture::GameOver3, 230.0f, 200.0f, 340.0f, 64.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Alpha);
		if (mClock > 2.0f)
			for (Item& item : menu.mItems)
				item.mFlags &= ~(DISABLED | HIDDEN);
		const uint32 grey = uint32(int((std::sin(double(mClock) * 0.25 * 3.141592653589793 - 1.5707963267948966) * 0.5 + 0.5) * 255.0));
		layer.setColor(grey * 0x10101u, false);
		layer.addQuad(HudTexture::GameOver0, 230.0f, 200.0f, 340.0f, 64.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Add);
	}

	void Menus::drawGameOver(Layer2D& layer) const
	{
		// 0x428b90: the six panels (blended, at 16 / 272 / 528 across, 108 / 364 down) and gamov.tga added at (144, 260):
		// for the first second fading in (alpha the clock's share, gamov's colour grey by it), then opaque and white
		static constexpr struct { HudTexture mTexture; int mX, mY; } PANELS[] = { { HudTexture::GameOver11, 16, 108 },
			{ HudTexture::GameOver12, 16, 364 }, { HudTexture::GameOver21, 272, 108 }, { HudTexture::GameOver22, 272, 364 },
			{ HudTexture::GameOver31, 528, 108 }, { HudTexture::GameOver32, 528, 364 } };
		const bool fading = mClock < 1.0f;
		const uint32 shade = fading ? uint32(int((1.0f - mClock) * 255.0f)) : 0u;
		layer.setColor(fading ? (((255u - shade) << 24) | 0xffffffu) : 0xffffffu, fading);
		for (const auto& panel : PANELS)
			layer.addPicture(panel.mTexture, panel.mX, panel.mY, fading ? BlendMode::Alpha : BlendMode::None);
		if (fading)
			layer.setColor((255u - shade) * 0x10101u, true);
		layer.addPicture(HudTexture::GameOverTitle, 144, 260, BlendMode::Add);
	}

	void Menus::drawGameDone(Menu& menu, float seconds, Layer2D& layer)
	{
		// 0x428430, by the menu's clock: for 2 s the scene darkens to black (alpha half the clock); then over black the
		// comic's six panels (267 wide at 0 / 267 / 534 across, 80 down 267 high and 347 down 133 high, half a texel in)
		// fade in to 4 s, then opaque with the items (Continue is hidden till then, not disabled: a quirk)
		struct Panel { HudTexture mTexture; float mX, mY, mHeight; std::array<float, 4> mUv; };
		static constexpr std::array<float, 4> TOP = { 0.001953125f, 0.001953125f, 0.998046875f, 0.998046875f };
		static constexpr std::array<float, 4> BOTTOM = { 0.001953125f, 0.00390625f, 0.998046875f, 0.99609375f };
		static constexpr Panel PANELS[] = { { HudTexture::GameDone11, 0.0f, 80.0f, 267.0f, TOP },
			{ HudTexture::GameDone12, 0.0f, 347.0f, 133.0f, BOTTOM }, { HudTexture::GameDone21, 267.0f, 80.0f, 267.0f, TOP },
			{ HudTexture::GameDone22, 267.0f, 347.0f, 133.0f, BOTTOM }, { HudTexture::GameDone31, 534.0f, 80.0f, 267.0f, TOP },
			{ HudTexture::GameDone32, 534.0f, 347.0f, 133.0f, BOTTOM } };
		if (mClock < 2.0f)
		{
			layer.setAnchor(Anchor::Across);			// (Hanatoka's: the whole of a wider image)
			layer.addFill(0.0f, 0.0f, 800.0f, 600.0f, uint32(int(mClock * 0.5f * 255.0f)) << 24, BlendMode::Alpha);
			layer.setAnchor(Anchor::Centre);
		}
		else
		{
			const bool fading = mClock < 4.0f;
			layer.setAnchor(Anchor::Across);			// (Hanatoka's: the whole of a wider image)
			layer.addFill(0.0f, 0.0f, 800.0f, 600.0f, 0u, BlendMode::None);
			layer.setAnchor(Anchor::Centre);
			const uint32 shade = fading ? uint32(int((1.0f - (mClock - 2.0f) * 0.5f) * 255.0f)) : 0u;
			layer.setColor(fading ? (((255u - shade) << 24) | 0xffffffu) : 0xffffffu, fading);
			for (const Panel& panel : PANELS)
				layer.addQuad(panel.mTexture, panel.mX, panel.mY, 267.0f, panel.mHeight, panel.mUv, fading ? BlendMode::Alpha : BlendMode::None);
			if (!fading)
				drawItems(menu, seconds, layer);
		}

		drawDoneText(4.0f, seconds, layer);
	}

	void Menus::drawDoneText(float start, float seconds, Layer2D& layer)
	{
		// 0x4281c0 (AirStrike 3D's 0x424520 the same from 1 s): from 4 s the lines typed in turn, 8 characters a second
		// (type.wav for each but a space), white with a shadow 2 pixels down and right, centred at x 400 from y 160, 18
		// apart; the line being typed starts where the whole line would, centred
		if (mClock < start)
		{
			mDoneLine = 0;
			mDoneTimer = 0.0f;
			mDoneTyped = 0;
			return;
		}
		const auto draw = [&](std::string_view text, int width, int y)
		{
			layer.addTextShadow(text, 402 - width / 2, y + 2, 0xff000000u);
			layer.addText(text, 400 - width / 2, y, 0xffffffu);
		};
		const std::vector<std::string>& lines = mText.mGameDone;
		int y = 160;
		for (size_t i = 0; i < mDoneLine && i < lines.size(); ++i, y += 18)
			draw(lines[i], textWidth(lines[i]), y);
		if (mDoneLine >= lines.size())
			return;
		const std::string& line = lines[mDoneLine];
		std::string_view shown = line;
		mDoneTimer += seconds;
		if (float(line.size()) * 0.125f > mDoneTimer)
		{
			const int typed = int(mDoneTimer * 8.0f);
			if (typed != mDoneTyped)
			{
				mDoneTyped = typed;
				if (line[size_t(typed)] != ' ')
					mSound.play(mSound.registerSound("sounds\\type.wav", true));
			}
			shown = shown.substr(0, size_t(typed) + 1);
		}
		else
		{
			++mDoneLine;
			mDoneTimer = 0.0f;
		}
		draw(shown, textWidth(line), y);
	}

	void Menus::drawCycler(Item& item, Layer2D& layer) const
	{
		// 0x425250: the value clamped; the label before x (its flags: right-aligned), the value after it (flags 0x100)
		item.mValue = std::clamp(item.mValue, 0, std::max(int(item.mValues.size()) - 1, 0));
		const uint32 color = labelColor(item.mFlags);
		// AirStrike 3D's 0x421d90: its red, focused orange on a dark red fill (0x80000060) round its box
		if (isAirStrike3D() && (item.mFlags & FOCUSED))
			layer.addFill(float(item.mLeft - 2), float(item.mTop - 1), float(item.mRight - item.mLeft + 4),
				float(item.mBottom - item.mTop + 2), AIRSTRIKE3D_FILL, BlendMode::Alpha);
		layer.addText(item.mLabel, item.mX - 10, item.mY, color, item.mFlags);
		if (!item.mValues.empty())
			layer.addText(item.mValues[size_t(item.mValue)], item.mX + 10, item.mY, color, 0x100);
	}

	void Menus::drawImage(const Item& item, Layer2D& layer) const
	{
		// UI_DrawMenu, type 2: tinted as a label (disabled 0x808080), alpha 1, its texture's rectangle
		layer.setColor((item.mFlags & DISABLED) ? 0x808080u : (item.mFlags & FOCUSED) ? mHighlightColor : mLabelColor, false);
		layer.addQuad(item.mTexture, float(item.mX), float(item.mY), float(item.mImageWidth), float(item.mImageHeight), item.mUv,
			BlendMode::Alpha);
	}

	void Menus::drawPicture(const Item& item, Layer2D& layer) const
	{
		// AirStrike 3D's UI_DrawMenu, type 1: white (0x808080 disabled), its texture blended; focused, its second texture
		// added in a grey pulsing once a second with the menu's clock c: (sin(2πc) × 0.5 + 0.5) × 255
		layer.setColor((item.mFlags & DISABLED) ? 0x808080u : 0xffffffu, false);
		const float x = float(item.mX), y = float(item.mY), w = float(item.mImageWidth), h = float(item.mImageHeight);
		layer.addQuad(item.mTexture, x, y, w, h, item.mUv, BlendMode::Alpha);
		if (item.mFlags & FOCUSED)
		{
			layer.setColor(pulseGrey() * 0x10101u, false);
			layer.addQuad(item.mTexture2, x, y, w, h, item.mUv, BlendMode::Add);
		}
	}

	uint32 Menus::pulseGrey() const
	{
		return uint32(int((std::sin(double(mClock + mClock) * 3.141592653589793) * 0.5 + 0.5) * 255.0));
	}

	void Menus::drawAirStrike3DBars(bool corners, Layer2D& layer) const
	{
		// Black, opaque (blend 0); then white, corner.tga blended: the main menu's lines with their 128-pixel corners (the
		// bottom's at the left, the top's turned round at the right), the other menus' the stretch alone across. (Hanatoka's:
		// across a wider image, the corners at its edges)
		layer.setAnchor(Anchor::Across);
		layer.addFill(0.0f, 0.0f, 800.0f, 100.0f, 0u, BlendMode::None);
		layer.addFill(0.0f, 500.0f, 800.0f, 100.0f, 0u, BlendMode::None);
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		if (corners)
		{
			layer.setAnchor(Anchor::Left);
			layer.addQuad(HudTexture::Corner, 0.0f, 487.0f, 128.0f, 16.0f, { 0.0f, 0.0f, 0.99f, 0.97f }, BlendMode::Alpha);
			layer.setAnchor(Anchor::Across);
			layer.addQuad(HudTexture::Corner, 128.0f, 487.0f, 672.0f, 16.0f, { 0.97f, 0.0f, 0.99f, 0.97f }, BlendMode::Alpha);
			layer.setAnchor(Anchor::Right);
			layer.addQuad(HudTexture::Corner, 672.0f, 97.0f, 128.0f, 16.0f, { 0.99f, 0.97f, 0.0f, 0.0f }, BlendMode::Alpha);
			layer.setAnchor(Anchor::Across);
			layer.addQuad(HudTexture::Corner, 0.0f, 97.0f, 672.0f, 16.0f, { 0.99f, 0.97f, 0.97f, 0.0f }, BlendMode::Alpha);
		}
		else
		{
			layer.addQuad(HudTexture::Corner, 0.0f, 487.0f, 800.0f, 16.0f, { 0.97f, 0.0f, 0.99f, 0.97f }, BlendMode::Alpha);
			layer.addQuad(HudTexture::Corner, 0.0f, 97.0f, 800.0f, 16.0f, { 0.99f, 0.97f, 0.97f, 0.0f }, BlendMode::Alpha);
		}
		layer.setAnchor(Anchor::Centre);
	}

	void Menus::drawAirStrike3DHeader(HudTexture first, float x, float width, Layer2D& layer) const
	{
		const HudTexture second = HudTexture(uint8(first) + 1), third = HudTexture(uint8(first) + 2);
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		layer.addQuad(third, x, 63.0f, width, 64.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Alpha);
		layer.addQuad(first, x, 63.0f, width, 64.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Add);
		layer.addQuad(second, x, 63.0f, width, 64.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Alpha);
	}

	void Menus::drawStartGameAirStrike3D(Layer2D& layer) const
	{
		// 0x428b10: the bars and lines across (the bottom bar 600 high, off the screen); white, the header 380 × 64 at (210,
		// 63): starth_2 blended, starth_0 added, starth_1 blended; "Choose mission:" at (300, 140) in orange
		drawAirStrike3DBars(false, layer);
		drawAirStrike3DHeader(HudTexture::StartHeader0, 210.0f, 380.0f, layer);
		layer.addText("Choose mission:", 300, 140, mHighlightColor);
	}

	void Menus::drawChooseHelicopter(Menu& menu, float seconds, Layer2D& layer)
	{
		// 0x4291f0: the preview's angles (pitch 5 sin(2 clock) + 100, the turn − 120, 0), the turn on 60 a second; once
		// faded in: the grid; the helicopter (locked: helicna.tga and NOT AVAILABLE; else its 3D preview, 0x4079c0, after
		// the 2D records so far); its name, the speed and armour bars; Start disabled while a shown helicopter is locked;
		// the items. Always the panel and the backdrop
		const std::array<float, 3> angles = { float(double(std::sin(double(mClock + mClock))) * 5.0 + 100.0),
			float(double(mPreviewTurn) - 120.0), 0.0f };
		mPreviewTurn = float(double(mPreviewTurn) + double(seconds) * 60.0);
		if (fadedIn(menu.mFade))
		{
			// 0x4290c0: grid.tga added in 120 × 120 tiles over x 210 … 591, y 190 … 421, tinted dark green
			layer.setColor(0.0f, float(96.0 / 255.0), 0.0f, 1.0f);
			for (float restY = 231.0f; restY > 0.0f; )
			{
				const float tileHeight = std::min(restY, 120.0f);
				for (float restX = 381.0f; restX > 0.0f; )
				{
					const float tileWidth = std::min(restX, 120.0f);
					layer.addTexels(HudTexture::Grid, 591.0f - restX, 421.0f - restY, tileWidth, tileHeight, 0.0f, 0.0f, BlendMode::Add);
					restX -= tileWidth;
				}
				restY -= tileHeight;
			}
			// (the original flushes the 2D records here so that the 3D preview draws over them)
			const size_t shown = size_t(mChoices.mHelicopters[size_t(mShownPlayer)]);
			if (mLocked[size_t(mShownPlayer)])
			{
				// In the grid's colour still
				layer.addPicture(HudTexture::HelicNa, 272, 241, BlendMode::Alpha);
				layer.addText("NOT AVAILABLE", 400, 300, 0x000000ffu, Layer2D::TEXT_CENTRED);
			}
			else
				mPreview = { true, layer.quads().size(), int(shown), angles };
			const Helicopter helicopter = (shown < mHelicopters.size()) ? mHelicopters[shown] : Helicopter {};
			layer.addText(helicopter.mName, 220, 200, mLabelColor);
			layer.addText("Speed:", 220, 378, mLabelColor);
			layer.addText("Armor:", 220, 398, mLabelColor);
			layer.addOutline(300.0f, 381.0f, 280.0f, 10.0f, 0x6000ff00u, BlendMode::Alpha);
			layer.addOutline(300.0f, 401.0f, 280.0f, 10.0f, 0x6000ff00u, BlendMode::Alpha);
			layer.addFill(300.0f, 381.0f, float(double(helicopter.mSpeed) * 280.0 / 1.5), 10.0f, 0x6000ff00u, BlendMode::Alpha);
			layer.addFill(300.0f, 401.0f, float(double(helicopter.mHealth) * 280.0 / 800.0), 10.0f, 0x6000ff00u, BlendMode::Alpha);
			Item& start = menu.mItems[2];
			start.mFlags &= ~DISABLED;
			if (mLocked[0] || (mChoices.mCoop && mLocked[1]))
				start.mFlags |= DISABLED;
			layer.setColor(0xffffffu, false);
			drawItems(menu, seconds, layer);
		}
		drawPanel(160, 160, 480, mChoices.mCoop ? 310 : 290, menu.mFade, "Choose Helicopter", layer);
		drawMainBackdrop(seconds, layer);
	}

	void Menus::drawLabel(const Menu& menu, const Item& item, Layer2D& layer) const
	{
		// 0x423e00, once the menu has faded in: the label at its x, y with the item's flags (centred, right, markup), grey
		// when disabled, orange when focused, else green
		if (!fadedIn(menu.mFade))
			return;
		layer.addText(item.mLabel, item.mX, item.mY, labelColor(item.mFlags), item.mFlags);
	}

	void Menus::drawPanel(int x, int y, int width, int height, float fade, const char* title, Layer2D& layer, bool titleText) const
	{
		// 0x426ae0. Two random offsets into the snow (rand() / 32767, taken first); the fade clamped to 0 … 1; the
		// frame's top rises from 0 and its bottom from the screen's bottom (600) as the fade does
		constexpr float TEXEL = 1.0f / 256.0f;		// the UVs of interface.tga and snow.tga, as the original's (÷ 256)
		const float r1 = float(std::rand()) * float(1.0 / 32767.0);
		const float r2 = float(std::rand()) * float(1.0 / 32767.0);
		const float f = std::clamp(fade, 0.0f, 1.0f);
		const float bottom = float(y + height);
		const float centre = (bottom + float(y)) * 0.5f;
		const int top = int(float(y) * f);
		const int frameHeight = int(bottom + (1.0f - f) * (600.0f - bottom) - float(top));
		const auto piece = [this, &layer](float px, float py, float pw, float ph, float u0, float v0, float u1, float v1)
		{
			layer.addQuad(mInterface, px, py, pw, ph, { u0 * TEXEL, v0 * TEXEL, u1 * TEXEL, v1 * TEXEL },
				BlendMode::Alpha);
		};

		// The snow multiplied in, f × the frame's height about the centre, a repeat per 256 pixels
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		const float snow = f * float(frameHeight);
		layer.addQuad(HudTexture::Snow, float(x), centre - snow * 0.5f, float(width), snow,
			{ r1, r2, r1 + float(width) * TEXEL, r2 + snow * TEXEL }, BlendMode::Filter);

		if (isGulf())
		{
			// Gulf Thunder's frame (0x4252f0): its top and bottom from x − 3, each a corner 67 wide, middles at most 132
			// wide across the width less 98, a corner 37 wide, all 31 high; the rails 3 wide down both sides in pieces at
			// most 50 long (their texels end at v 140); no cables
			const float left = float(x - 3);
			const float upper = float(top - 25), lower = float(top + frameHeight - 6);
			const float middles = float(width - 98);
			for (const auto [rowY, v] : { std::pair{ upper, 181.0f }, std::pair{ lower, 147.0f } })
			{
				piece(left, rowY, 67.0f, 31.0f, 4.0f, v, 71.0f, v + 31.0f);
				for (float rest = middles; rest > 0.0f; )
				{
					const float pw = std::min(rest, 132.0f);
					piece(middles - rest + float(x + 64), rowY, pw, 31.0f, 72.0f, v, 72.0f + pw, v + 31.0f);
					rest -= pw;
				}
				piece(float(x + width - 34), rowY, 37.0f, 31.0f, 204.0f, v, 241.0f, v + 31.0f);
			}
			float railY = float(top + 6);
			for (float rest = float(frameHeight - 11); rest > 0.0f; )
			{
				const float length = std::min(rest, 50.0f);
				piece(float(x - 1), railY, 3.0f, length, 8.0f, 140.0f - length, 11.0f, 140.0f);
				piece(float(x + width - 1), railY, 3.0f, length, 8.0f, 140.0f - length, 11.0f, 140.0f);
				railY += length;
				rest -= length;
			}
			// The title's tab: a start 45 wide at x + 17, middles at most 45 wide across the title, an end 37 wide, all 40
			// high at top − 57; the title centred on it in the highlight at top − 45
			if (!title)
				return;
			const float tab = float(top - 57);
			piece(float(x + 17), tab, 45.0f, 40.0f, 4.0f, 212.0f, 49.0f, 252.0f);
			const int titleWidth = textWidth(title);
			float px = float(x + 62);
			for (float rest = float(titleWidth); rest > 0.0f; )
			{
				const float pw = std::min(rest, 45.0f);
				piece(px, tab, pw, 40.0f, 49.0f, 212.0f, 49.0f + pw, 252.0f);
				px += pw;
				rest -= pw;
			}
			piece(px, tab, 37.0f, 40.0f, 94.0f, 212.0f, 131.0f, 252.0f);
			if (titleText)
				layer.addText(title, int((float(titleWidth) + 61.0f) * 0.5f + float(x + 32)), top - 45, mHighlightColor,
					Layer2D::TEXT_CENTRED);
			layer.setColor(0xffffffu, false);
			return;
		}

		// The frame's top: a corner (wider under a title's tab), middles at most 111 wide, a corner
		const float left = float(x - 4);
		const float upper = float(top - 15);
		piece(left, upper, title ? 67.0f : 20.0f, 28.0f, 9.0f, 219.0f, title ? 76.0f : 29.0f, 247.0f);
		float px = left + (title ? 67.0f : 20.0f);
		for (float rest = float(width - 120) + (title ? 0.0f : 88.0f); rest > 0.0f; )
		{
			const float pw = std::min(rest, 111.0f);
			piece(px, upper, pw, 28.0f, 76.0f, 219.0f, 76.0f + pw, 247.0f);
			px += pw;
			rest -= pw;
		}
		piece(px, upper, title ? 61.0f : 20.0f, 28.0f, title ? 187.0f : 228.0f, 219.0f, 248.0f, 247.0f);

		// Its bottom: corners 67 and 61 wide, middles at most 111 wide between
		const float lower = float(top - 13 + frameHeight);
		piece(left, lower, 67.0f, 31.0f, 9.0f, 183.0f, 76.0f, 214.0f);
		piece(float(x - 57 + width), lower, 61.0f, 31.0f, 187.0f, 183.0f, 248.0f, 214.0f);
		const float middles = float(width - 120);
		for (float rest = middles; rest > 0.0f; )
		{
			const float pw = std::min(rest, 111.0f);
			piece(middles - rest + float(x + 63), lower, pw, 31.0f, 76.0f, 183.0f, 76.0f + pw, 214.0f);
			rest -= pw;
		}

		// The cables, 9 wide, in pieces at most 90 long (their texels end at v 174): up from the frame to the screen's
		// top with a title only (the left one from the tab's top), and down from it to the bottom
		const auto cable = [&piece](float cx, float cy, float length)
		{
			piece(cx, cy, 9.0f, length, 0.0f, 174.0f - length, 9.0f, 174.0f);
		};
		const float leftCable = float(x + 46), rightCable = float(x + width - 50);
		if (title)
		{
			for (float rest = float(top); rest > 0.0f; rest -= std::min(rest, 90.0f))
			{
				cable(leftCable, float(top - 40) - rest, std::min(rest, 90.0f));
				cable(rightCable, upper - rest, std::min(rest, 90.0f));
			}
		}
		for (float rest = float(582 - top - frameHeight); rest > 0.0f; rest -= std::min(rest, 90.0f))
		{
			cable(leftCable, 600.0f - rest, std::min(rest, 90.0f));
			cable(rightCable, 600.0f - rest, std::min(rest, 90.0f));
		}

		// The title's tab: a start 65 wide, middles at most 64 wide across the title, an end 15 wide; the title centred
		// on it in orange; then the colour back to white
		if (!title)
			return;
		const float tab = float(top - 47);
		piece(left, tab, 65.0f, 39.0f, 105.0f, 37.0f, 170.0f, 76.0f);
		const int titleWidth = textWidth(title);
		px = float(x + 61);
		for (float rest = float(titleWidth); rest > 0.0f; )
		{
			const float pw = std::min(rest, 64.0f);
			piece(px, tab, pw, 39.0f, 170.0f, 37.0f, 170.0f + pw, 76.0f);
			px += pw;
			rest -= pw;
		}
		piece(px, tab, 15.0f, 39.0f, 234.0f, 37.0f, 249.0f, 76.0f);
		const int titleX = int((float(titleWidth) + 65.0f) * 0.5f + float(x + 1));
		if (titleText)
			layer.addText(title, titleX, top - 35, mHighlightColor, Layer2D::TEXT_CENTRED);
		layer.setColor(0xffffffu, false);
	}

	void Menus::drawMainBackdrop(float seconds, Layer2D& layer)
	{
		// 0x42b610, its clock at half speed: the glow added at (124, 0); two3 pulsing (s = 15 + 15 sin(c + 0.2), 2s + 128
		// square, centred on (580 + 64, 64)) and swinging (sin 2c × 15 + 20 degrees); the logo with the clouds added and
		// drifting (0.1 a second of the clock, twice across). (Gulf Thunder's menus call their own instead, first)
		if (isGulf())
			return;
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		layer.addPicture(HudTexture::Glow, 124, 0, BlendMode::Add);
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		const float c = mBackdropClock;
		const float s = float(15.0 + double(std::sin(double(c + 0.2f))) * 15.0);
		const float size = float(double(s) * 2.0 + 128.0);
		const float angle = float(double(std::sin(double(c * 2.0f))) * 15.0 + 20.0);
		if (Quad2D* quad = layer.addQuad(HudTexture::Two3, float(580.0 - double(s)), float(0.0 - double(s)), size, size,
			{ 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Alpha))
			quad->mAngle = angle;
		mBackdropClock += float(double(seconds) * 0.5);
		const float drift = float(double(mBackdropClock) * 0.1);
		if (Quad2D* quad = layer.addQuad(HudTexture::Logo, 124.0f, 0.0f, 512.0f, 128.0f, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Alpha))
		{
			quad->mTexture2 = HudTexture::Clouds;
			quad->mTexRect2 = { float(double(drift) + 0.0), 0.0f, float(double(drift) + 2.0), 1.0f };
			quad->mStage2 = 2;
		}
	}

	void Menus::drawGulfBackdrop(float seconds, uint32 color, Layer2D& layer)
	{
		// 0x429b00: black bars 97 high across the top and the bottom, a grey line 3 high on each; between them the band
		// tiled with lines_gulf.tga (200 × 110 repeats), white. (Hanatoka's: across a wider image; the band's lines run
		// across, so its repeats stretched sideways look the same)
		layer.setAnchor(Anchor::Across);
		layer.addFill(0.0f, 0.0f, 800.0f, 97.0f, 0u, BlendMode::None);
		layer.addFill(0.0f, 97.0f, 800.0f, 3.0f, 0x5f5f5fu, BlendMode::None);
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		layer.addQuad(HudTexture::LinesGulf, 0.0f, 100.0f, 800.0f, 440.0f, { 0.0f, 0.0f, 200.0f, 110.0f }, BlendMode::Alpha);
		layer.addFill(0.0f, 540.0f, 800.0f, 3.0f, 0x5f5f5fu, BlendMode::None);
		layer.addFill(0.0f, 543.0f, 800.0f, 97.0f, 0u, BlendMode::None);
		layer.setAnchor(Anchor::Centre);

		// The logo's colour (0x49c4d8, white at the start) steps 3 a second toward the menu's: up when below, then down
		// when above (so it wavers within a step of it); taken to bytes and back
		const float step = float(double(seconds) * 3.0);
		for (size_t i = 0; i < 4; ++i)
		{
			const float target = float((color >> (8 * i)) & 0xffu) / 255.0f;
			float& value = mBackdropColor[i];
			if (target > value)
				value += step;
			if (target < value)
				value -= step;
		}
		uint32 shown = 0;
		for (size_t i = 0; i < 4; ++i)
			shown |= (uint32(int(mBackdropColor[i] * 255.0f)) & 0xffu) << (8 * i);
		layer.setColor(shown, false);

		// The logo (logo_gulf.tga) at (144, 0) 512 × 256 with the clouds as II's
		mBackdropClock += float(double(seconds) * 0.5);
		const float drift = float(double(mBackdropClock) * 0.1);
		if (Quad2D* quad = layer.addQuad(HudTexture::LogoGulf, 144.0f, 0.0f, 512.0f, 256.0f, { 0.0f, 0.0f, 1.0f, 1.0f },
			BlendMode::Alpha))
		{
			quad->mTexture2 = HudTexture::Clouds;
			quad->mTexRect2 = { float(double(drift) + 0.0), 0.0f, float(double(drift) + 2.0), 1.0f };
			quad->mStage2 = 2;
		}
	}

}
