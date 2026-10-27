/*
*	The AirStrike engine's menus (AirStrike 3D II's UI_ layer; docs/game/menus.md): a stack of menus of items, drawn on
*	the 2D layer over the scene (UI_Frame 0x42b3c0, after the HUD) and driven by the window's mouse and key messages
*	(0x415d20), in the original's 800 × 600 space.
*
*	  Menus menus(sound);
*	  menus.setContent(&progress, levelNames, helicopters);
*	  menus.openMain();
*	  menus.mouseMoved(x, y);  action = menus.leftClick();  action = menus.keyDown(VK_RETURN);
*	  menus.frame(seconds, layer);
*	  if (action == Menus::Action::StartGame) … menus.choices() …
*
*	Built: the stack; the item types 0 (a label), 2 (an image), 5 (a list), 6 (a cycler), 7 (a slider) and 9 (a text
*	button); the main menu with its backdrop, the quit confirmation and the dialog panel (0x426ae0), the start-game menu,
*	Choose Helicopter with its preview, the credits, the top scores (without Post Scores: the online service), Options
*	and Configure Controls, the pause menu, Mission Complete, Game Over, the game's end, the information pages and the
*	levels' radio talk (the three texts from the executable, when the player's copy could be read: setExecutableText). Not yet: the item types
*	1, 3 and 8, the tooltips (no item built has one), the main menu's extra images (0x422eb0) and its two corner texts
*	(0x22192b8 / 0x22192d4). Gulf Thunder's look (MenuLook::GulfThunder): its sheet, colours, button, panel, backdrop,
*	slider, list and labels on the same menus. AirStrike 3D's look (MenuLook::AirStrike3D, its own engine branch: docs/game/
*	menus.md "AirStrike 3D's menus"): the picture buttons (type 1), the main menu with its bars and the 3D banner, the quit
*	confirmation, the pause menu, the start-game menu with its helicopters' grid, Mission Complete, Game Over, the game's
*	end, Top Scores, the name entry, Options (II's three tabs in its box: user decision 2026-10-25) and the information
*	pages with its credits.
*/

#pragma once

#include "airstrike/game/Hud.h"
#include "airstrike/game/Progress.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Json.h"

#include <array>
#include <optional>
#include <string>
#include <vector>


namespace hanatoka::airstrike
{

	class Executable;
	class Sound;

	// Whose menus: AirStrike 3D II's, Gulf Thunder's (its own sheet, colours, backdrop and labels on the same code:
	// docs/game/menus.md "Gulf Thunder's menus") or AirStrike 3D's (the same framework with picture buttons, no fade)
	enum class MenuLook : uint8 { AirStrike3DII, GulfThunder, AirStrike3D };

	class Menus
	{
	public:
		// What an activated item asks of the game (the ones that end in the game)
		// (OptionsChanged: a live option changed, options() has it; ApplyDisplay: Options' Apply, the display rows to apply)
		// (Resume, Restart, QuitToMenu: the pause menu's)
		// (NextLevel: Mission Complete's Next)
		// (GameEnded: Game Over's Quit and the game's end's Continue: QuitToMenu, then the top scores' check, 0x414610)
		// (NameEntered: the name entry's Ok, enteredName() has it, for 0x4146c0)
		// (BriefingClosed, DebriefingClosed: a level's radio talk over, at its start or its end; from frame())
		enum class Action : uint8 { None, StartGame, Quit, OptionsChanged, ApplyDisplay, Resume, Restart, QuitToMenu, NextLevel,
			BriefingClosed, DebriefingClosed, GameEnded, NameEntered, HintClosed };

		// The text AirStrike 3D II keeps only in its executable, read from the player's copy (user decision 2026-10-24):
		// the levels' radio talk (0x49d530: per level, its start then its end, a list of speaker and text; Snake 0, the
		// pilot 1), the information pages (0x429890 … 0x42a550: a title and lines, " " the blank ones) and the game's end
		// (0x4281c0: "Congratulations!" and its lines)
		struct ExecutableText
		{
			struct Line
			{
				int mSpeaker = 0;
				std::string mText;
			};
			std::vector<std::vector<Line>> mTalk;	// level × 2 + (the end): empty, none
			struct Page
			{
				std::string mTitle;
				std::vector<std::string> mLines;
			};
			std::vector<Page> mPages;
			std::vector<std::string> mGameDone;

			// As the setup's dataexe.bin keeps it (docs/data-setup.md): "talk/count", "talk/<list>/<line>/speaker" and
			// ".../text", "pages/<page>/title", "pages/<page>/line/<line>", "gamedone/<line>"
			using Entries = std::vector<std::pair<std::string, std::string>>;
			Entries toEntries() const;
			static ExecutableText fromEntries(const Entries& entries);	// unknown keys skipped
		};
		// Read from AirStrike 3D II 2.51's or Gulf Thunder 2.71's executable, by the look (the caller checks it is that
		// one); empty where it reads nothing
		static ExecutableText readExecutableText(const Executable& executable, MenuLook look);

		// Mission Complete's numbers (0x427b60; player 1's): the kills of the level's enemies, the stars collected of the
		// map's, the rating (rank: 0x4145d0), co-op (no numbers then), a new helicopter open (the level's enable_helic)
		struct MissionStats
		{
			bool mCoop = false;
			int mKills = 0, mEnemies = 0;
			int mStars = 0, mStarsTotal = 0;
			float mRating = 0.0f;
			bool mNewHelicopter = false;
		};

		// The Options menu's values (docs/game/menus.md "Options"; user decision 2026-10-24: the display rows are
		// Hanatoka's). The game fills them before the menus open and reads them back on OptionsChanged / ApplyDisplay
		static constexpr size_t BINDINGS = 10;		// Configure Controls' rows: the settings' ten actions
		enum class PadStyle { Xbox, PlayStation, Nintendo };	// a gamepad's buttons named as on these (Options' Button Labels)
		static constexpr const char* DEVICE_KEYBOARD = "Keyboard";
		static constexpr const char* DEVICE_MOUSE = "Mouse";
		static constexpr const char* DEVICE_TOUCH = "Touchscreen";	// (Hanatoka's touch controls: no bindings)
		static bool isPadDevice(const std::string& device)
		{
			return device != DEVICE_KEYBOARD && device != DEVICE_MOUSE && device != DEVICE_TOUCH;
		}
		static constexpr size_t TOUCH_CONTROLS = 8;	// TouchPlay::COUNT
		// Aspect Ratio at the first start (user, 2026-10-26): 16:9 on Windows and Linux, Auto on Android, 4:3 elsewhere
#if defined(__ANDROID__)
		static constexpr int DEFAULT_ASPECT_RATIO = 2;
#elif defined(_WIN32) || defined(__linux__)
		static constexpr int DEFAULT_ASPECT_RATIO = 1;
#else
		static constexpr int DEFAULT_ASPECT_RATIO = 0;
#endif
		// Android has no Fullscreen or Resolution row: the game always fills the phone's screen (user, 2026-10-26)
#if defined(__ANDROID__)
		static constexpr bool DISPLAY_SIZE_ROWS = false;
#else
		static constexpr bool DISPLAY_SIZE_ROWS = true;
#endif
		struct Options
		{
			std::vector<std::string> mResolutions;	// "%dx%d": window size presets
			int mResolution = 0;
			std::vector<std::string> mFrameRates;	// "%d Hz" and "Unlocked": the frame-rate cap
			int mFrameRate = 0;
			std::vector<std::string> mRenderers;	// Hanatoka's own row, in Color Depth's place
			int mRenderer = 0;
			bool mFullscreen = false;				// borderless
			// The originals' Video Setup dialog's (config.ini's WaitVSync, TextureFilter, UseSystemMouse, ShowFPS; all off /
			// 0 by default) and Hanatoka's screen filter and shader (the presentation's), applied at once: VSync on, the
			// texture filter (0 Bilinear, 1 Trilinear, 2 Anisotropic: Hanatoka's), the screen filter (0 Pixel Art, 1
			// Nearest, 2 Linear) and shader (0 None, 1 Scanlines, 2 CRT, 3 Scale2x), the OS's cursor over the menus
			// instead of the drawn one, the original's FPS counter
			bool mVSync = true;
			int mRenderScale = 100;					// (Hanatoka's) the image's share of the window, 50 … 100 % in tens
			int mAspectRatio = DEFAULT_ASPECT_RATIO;	// (Hanatoka's Widescreen) the image's: 0 4:3, 1 16:9, 2 Auto (the window's)
			int mTextureFilter = 0;
			int mScreenFilter = 0;
			int mScreenShader = 0;
			bool mSystemCursor = false;
			bool mShowFps = false;
			float mBrightness = 0.6f;				// 0 … 1 (Brightness)
			float mSfxVolume = 0.5f, mMusicVolume = 0.5f;
			bool mSound3D = false;
			int mCamera = 1;						// 0 Low Pitch, 1 Default, 2 High Pitch, 3 Top-Down
			// Per player ([Controls], [Controls2]), per row (Primary Attack, Switch Weapon, Missile Attack, Switch
			// Missiles, Use Item, Switch Item, Move Forward, Move Backward, Move Left, Move Right): two key codes
			// (Windows' virtual keys, 200 … the mouse buttons, 203 … the original's joystick, unused; −1 none)
			std::array<std::array<std::array<int, 2>, BINDINGS>, 2> mBindings = {};
			// Hanatoka's: each player's device (Configure Controls' Device: "Keyboard", "Mouse" (Mouse & Keyboard: the mouse
			// steers, the movement rows unused; in place of the original's Mouse Control) or a gamepad's name; the mouse and a
			// gamepad for one player only), the same rows for a gamepad as pad codes
			// (PAD_…), the buttons' names, and the triggers setting the fire rate by their depth (0 off, 1 Primary Attack,
			// 2 Missile Attack, 3 both)
			std::array<std::string, 2> mDevices = { "Mouse", "Keyboard" };
			std::array<std::array<std::array<int, 2>, BINDINGS>, 2> mPadBindings = {};
			PadStyle mPadLabels = PadStyle::Xbox;
			int mTriggerFire = 0;
			// Enhancements: the HUD's mirrored panels drawn (the sequels' player 2 column and single-player power-ups, which
			// the original's 2D culling hides; user, 2026-10-25: on by default), AirStrike 3D's gamepad movement at any angle
			// and speed by the stick's depth (its script takes 8 directions), the mouse's movement (0 the game's own, 1 the
			// other's: AirStrike 3D's cursor the helicopter follows, the sequels' motion moving it), Switch Weapon on its
			// press alone (the originals': each frame while held, scrolling)
			bool mMirroredPanels = true;
			bool mAnalogMovement = false;
			int mMouseMovement = 0;
			bool mWeaponSwitchPress = false;
			// The touch controls (Configure Controls' Touchscreen): their size (50 … 150 %) and opacity (20 … 100 %), each
			// one's place moved from its own (in preview_ingame.png's pixels, TouchPlay::Custom)
			int mTouchSize = 100;
			int mTouchOpacity = 80;
			std::array<std::array<float, 2>, TOUCH_CONTROLS> mTouchOffsets = {};
		};

		// A helicopter as Choose Helicopter shows it: its name (0x49cbec) and its definition's speed and health (the
		// preview entity's +0xe0 and +0x70)
		struct Helicopter
		{
			std::string mName;
			float mSpeed = 0.0f;
			float mHealth = 0.0f;
		};

		// What the start-game menu and Choose Helicopter chose (0x2219140, 0x49ded4, 0x2219145, 0x20c5b58 per player)
		struct GameChoices
		{
			int mLevel = 0;							// an index into the progress' levels
			int mDifficulty = 2;					// 0 Very Easy … 4 Nightmare
			bool mCoop = false;
			std::array<int, 2> mHelicopters = {};	// per player, an index into the progress' helicopters
		};

		// The window's key codes the menus read (Windows' virtual keys)
		static constexpr int KEY_TAB = 0x09, KEY_RETURN = 0x0d, KEY_ESCAPE = 0x1b, KEY_PAGE_UP = 0x21, KEY_PAGE_DOWN = 0x22,
			KEY_END = 0x23, KEY_HOME = 0x24, KEY_LEFT = 0x25, KEY_UP = 0x26, KEY_RIGHT = 0x27, KEY_DOWN = 0x28;
		static constexpr int MOUSE_LEFT = 200, MOUSE_RIGHT = 201;	// the mouse buttons as keys (0x415d20)
		// A gamepad's codes (Hanatoka's, through SDL): its buttons as SDL_GamepadButton (0 … 25: A, B, X, Y by position,
		// Back, Guide, Start, the sticks' clicks, LB, RB, the d-pad's up, down, left, right, …), then the triggers and the
		// sticks' directions (left, right, up, down)
		static constexpr int PAD_A = 0, PAD_B = 1, PAD_X = 2, PAD_Y = 3, PAD_START = 6, PAD_LB = 9, PAD_RB = 10, PAD_UP = 11,
			PAD_DOWN = 12, PAD_LEFT = 13, PAD_RIGHT = 14, PAD_LT = 26, PAD_RT = 27, PAD_LEFT_STICK = 28, PAD_RIGHT_STICK = 32,
			PAD_CODES = 36;

		explicit Menus(Sound& sound, MenuLook look = MenuLook::AirStrike3DII);

		// The start menus' content: the progress (levels and helicopters open, the last game's level), the levels' names
		// (per progress level, empty for one the level list doesn't have) and the helicopters (per progress helicopter)
		void setContent(const Progress* progress, std::vector<std::string> levelNames, std::vector<Helicopter> helicopters);
		// The main menu's grey lines at its bottom corners (Settings.xml's Info: the version left, the copyright right;
		// Hanatoka's lines under them, the last at y 580 where the original's one line is)
		void setInfoText(std::vector<std::string> versionLines, std::vector<std::string> copyrightLines)
		{
			mVersionLines = std::move(versionLines);
			mCopyrightLines = std::move(copyrightLines);
		}
		// The executable's text: with its pages, the main menu has Information again (Credits and Quit back in their rows)
		void setExecutableText(ExecutableText text);
		const GameChoices& choices() const					{ return mChoices; }
		void setOptions(const Options& options)				{ mOptions = options; }
		// The gamepads connected, by name (Configure Controls' Device values)
		void setPadNames(std::vector<std::string> names)	{ mPadNames = std::move(names); }
		// The devices present (Hanatoka's, user 2026-10-27: only what is connected): Configure Controls offers Mouse &
		// Keyboard with a mouse, Keyboard with a physical keyboard, Touchscreen on one with the title's touch art (a
		// player's own kept while it's unplugged); no drawn cursor without a mouse
		// Each player's device in use: the chosen one, or Touchscreen while that's unplugged (one player's: the one who chose
		// it, else player 1)
		static std::array<std::string, 2> devicesInUse(const std::array<std::string, 2>& chosen, bool mouse, bool keyboard,
			bool touchscreen, const std::vector<std::string>& pads);
		void setDevicesPresent(bool mouse, bool keyboard, bool touchscreen)
		{
			mMouse = mouse;
			mKeyboard = keyboard;
			mTouchscreen = touchscreen;
		}
		// (Hanatoka's) the touch controls' edit view open (Configure Controls' Edit Layout): the game shows the controls and
		// drags them (setTouchOffset; OptionsChanged once let go), its Reset and Done buttons over them
		bool editingTouch() const							{ return !mStack.empty() && mStack.back()->mKind == Kind::TouchLayout; }
		void setTouchOffset(size_t control, const std::array<float, 2>& offset)	{ mOptions.mTouchOffsets[control] = offset; }
		const Options& options() const						{ return mOptions; }
		// The options in settings.json's "Game" (config.ini's names and defaults, Hanatoka's own beside them): read,
		// each value clamped and a missing one its default (the display rows left alone: the window's), and written back
		static void readOptions(const JsonValue& game, Options& options);
		static void writeOptions(const Options& options, JsonValue& game);
		// A 3D model in its own view this frame, Choose Helicopter's preview (0x4079c0) or AirStrike 3D's main menu banner
		// (0x401b30): where among this frame's 2D records it's drawn (the records before it first), the helicopter (an
		// index into the progress' helicopters) or else an object by name, its position and angles, the view's viewport
		// (in the 800 × 600 space, from the top left)
		struct Preview
		{
			bool mActive = false;
			size_t mSplit = 0;
			int mHelicopter = 0;
			std::array<float, 3> mAngles = {};
			std::string mObject;
			std::array<float, 3> mPosition = { 0.0f, 0.0f, -100.0f };
			std::array<int, 4> mViewport = { 170, 160, 460, 270 };
		};
		const Preview& preview() const						{ return mPreview; }
		// Gulf Thunder's loading screen's backdrop (0x40acb0: its menus' 0x429b00, white)
		void drawLoadingBackdrop(Layer2D& layer)			{ drawGulfBackdrop(0.0f, 0xffffffffu, layer); }
		// A key's name as Configure Controls shows it (0x423560: "???" for none), a pad code's (Hanatoka's)
		static std::string keyName(int key);
		static std::string padName(int code, PadStyle style);

		// G_Init (0x410eb0): every open menu popped, the main menu (0x21128a0, built by UI_BuildMenus 0x42b950) pushed
		void openMain();
		// Escape in a level (0x4110f0): the pause menu (0x42aa20) pushed; Options from it keeps the display rows
		void openPause();
		// A level's end (0x427f40): Mission Complete (0x427db0) pushed; the players out of lives: Game Over (0x428db0)
		void openMissionComplete(const MissionStats& stats);
		void openGameOver();
		// After the last level (0x427f40 with the level 17): the game's end (0x4289c0) pushed instead of Mission Complete
		void openGameDone(const MissionStats& stats);	// (the numbers: AirStrike 3D's shows them)
		// G_StartLevel's end and EndLevel (0x4234b0): the level's radio talk (level: the progress' index), the game paused
		// meanwhile; false if it has none (the game goes on: at the end, Mission Complete). Over: frame()'s Briefing- /
		// DebriefingClosed
		bool openTalk(int level, bool end);
		// ShowTutorialHint (0x42dd20, AirStrike 3D 0x42c000): "Tutorial Tip" pushed with the text's lines ('^' between them,
		// 16 of 63 characters at most), the game paused meanwhile; Ok, Return, Escape or Space close it: HintClosed
		void openHint(std::string_view text);
		// The rank's index (0x49cba4: Cheater … Elite) for a rating (0x4145d0)
		static int rank(float rating);
		void closeAll();
		bool isOpen() const									{ return !mStack.empty(); }

		// The window's messages: the mouse in the 800 × 600 space (0x411390, then UI_UpdateFocus), a left click
		// (0x415d20: the menu's key handler with 200), a right click (201), a key pressed (0x42ab90)
		Action mouseMoved(int x, int y);
		Action leftClick()									{ return keyDown(MOUSE_LEFT); }
		Action rightClick()									{ return keyDown(MOUSE_RIGHT); }
		void leftReleased();								// the left button up (0x415d20): a slider's drag ends
		// The mouse wheel (Hanatoka's: the originals' window procedure takes none), notches up positive: over a list or
		// Options' General rows, the first row shown moved by WHEEL_ROWS a notch (clamped; the selection left alone)
		static constexpr int WHEEL_ROWS = 3;
		void wheel(int notches);
		// A finger (Hanatoka's, user 2026-10-27: menus by touch; the game's free fingers, one at a time) in the 800 × 600
		// space: a tap (lifted on the item it landed on, not swiped) clicks it; a slider follows the finger from its
		// down; a swipe up or down over a list or the scrolled rows scrolls them a row a row's height. Touch never leaves
		// the keys' highlight (cleared after; not while a binding row captures)
		Action touchDown(int x, int y);
		Action touchMoved(int x, int y);
		Action touchUp(int x, int y);
		void touchCancel()									{ mFinger = {}; }
		bool isTouching() const								{ return mFinger.mDown; }
		Action keyDown(int key);
		// A typed character (WM_CHAR, 0x4110a0): to the top menu's focused text field (0x427860)
		void charTyped(char c);
		// The top scores' name entry (0x414610 after Game Over's Quit or the game's end; the game checks the place and
		// inserts the score, 0x4146c0): "Enter Your Name" pushed, its field focused; Ok or Return pop it with NameEntered
		void openNameEntry();
		const std::string& enteredName() const				{ return mNameEntry.mItems[0].mText; }
		// Top Scores pushed (0x4146c0's end)
		void openTopScores();
		// A gamepad's press (Hanatoka's): Configure Controls' capture for a gamepad set, else the menus' keys (the d-pad and
		// the left stick as the arrows, A as Return, B as Escape, Start as Escape in the pause menu)
		// (pad: its name; AirStrike 3D's start-game menu in co-op: player 2's device moves only player 2's helicopter)
		Action padDown(int code, const std::string& pad = {});

		// UI_Frame: the clocks, fades and hover timer, the current menu drawn, the cursor; the radio talk's end
		Action frame(float seconds, Layer2D& layer);

	private:
		// Which menu a record is (its handlers: frame +0x120, keys +0x124, the items' +0x44): the main menu (0x21128a0),
		// the quit confirmation (0x2111390), the start-game menu (0x21137a0), Choose Helicopter (0x2111f90), the credits
		// (0x2110e48), the top scores (0x21141c8), …, the information (0x21121e8), the radio talk (0x21104d0)
		enum class Kind : uint8 { Main, QuitConfirm, StartGame, ChooseHelicopter, Credits, TopScores, Options, Controls, Pause,
			MissionComplete, GameOver, GameDone, Information, Talk, NameEntry, Enhancements, Hint, TouchLayout };

		struct Item
		{
			int mType = 9;							// +0x00: 0 a label, 1 a picture, 2 an image, 3 a text field, 5 a list, 6 a cycler, 7 a slider, 8 AirStrike 3D's helicopters' grid, 9 a text button, 10 Hanatoka's scroller
			int mId = 0;							// +0x04
			uint32 mFlags = 0;						// +0x08: 1 focused, 2 disabled, 4 hidden, 0x2000 right, 0x4000 centred, 0x20000 no hover sound
			std::string mLabel;						// +0x0c
			int mX = 0, mY = 0;						// +0x14
			int mBoxWidth = 0, mBoxHeight = 0;		// +0x1c, +0x20: a list's size
			int mTop = 0, mLeft = 0, mRight = 0, mBottom = 0;	// +0x28 … +0x34: where the mouse finds it
			float mWidth = 0.0f;					// +0x50: a button's label width, at least the minimum
			float mSlide = 0.0f;					// +0x58: a button's rise, 0 … 1
			int mMinWidth = 0;						// +0x5c: a button's
			// An image (type 2) or a picture button (type 1): its texture (+0x4c), size (+0x54, +0x58) and UVs (+0x5c); a
			// picture button's focused texture (+0x50), added over it
			HudTexture mTexture = HudTexture::None;
			HudTexture mTexture2 = HudTexture::None;
			int mImageWidth = 0, mImageHeight = 0;
			std::array<float, 4> mUv = {};
			// A list's entries or a cycler's values (+0x4c), a list's enabled ones; the value or selection (+0x54 / +0x58),
			// a list's first row shown (+0x5c) and rows shown (+0x54)
			std::vector<std::string> mValues;
			std::vector<bool> mEnabled;
			int mValue = 0;
			int mFirst = 0, mRows = 0;
			// A slider (type 7): its value (+0x54), minimum (+0x4c), maximum (+0x50), step (+0x58), dragged (+0x5c)
			float mSlider = 0.0f;
			int mMinimum = 0, mMaximum = 10, mStep = 1;
			bool mDragged = false;
			bool mBindingRow = false;				// a Configure Controls row (its draw 0x4236d0, handler 0x4236b0)
			// A text field (type 3): its text (+0x4c, at most 63), the cursor (+0x8c) and overwrite (+0x90, Insert toggles)
			std::string mText;
			int mCursor = 0;
			bool mOverwrite = false;
			int mTab = -1;							// Options' tabs (Hanatoka's): 0 General, 1 Enhancements, 2 Controls
			int mRow = -1;							// a scrolled row's place (Hanatoka's: General's rows), its y from the menu's
		};

		struct Menu
		{
			std::vector<Item> mItems;
			int mFocused = -1;						// +0x104
			int mHovered = -1;						// +0x108
			float mHoverTime = 0.0f;				// +0x10c
			int mHoverX = 0, mHoverY = 0;			// +0x110 / +0x114
			bool mClosing = false;					// +0x118
			float mFade = 0.0f;						// +0x11c
			Kind mKind = Kind::Main;
			// (Hanatoka's) scrolled rows (items with mRow, 20 apart from mRowTop): the first shown, how many are shown (0:
			// none scroll), how many there are; its scroller an item of type 10 (a list's scrollbar alone, its mFirst)
			int mScroll = 0, mScrollRows = 0, mRowCount = 0, mRowTop = 0;
		};

		void setUpButton(Item& item) const;			// 0x423e40 and 0x42ad40
		static void setUpLabel(Item& item);			// UI_AddItem's type 0 and 0x42ad40
		static void setUpImage(Item& item);			// UI_AddItem's type 2 and 0x42ad40
		static void setUpList(Item& item);			// 0x424800
		static void setUpCycler(Item& item);		// 0x425020
		static void textKey(Item& item, int key);	// 0x427630
		void drawTextField(const Item& item, Layer2D& layer) const;	// 0x427940
		static void place(Item& item, int width, int height);	// 0x42ad40
		void buildStartGame();						// 0x42d8b0
		void buildChooseHelicopter(bool inGame);	// 0x429530 (with 0x4297d0's grid.tga); in a game: Accept, no Back
		// AirStrike 3D's start-game menu (0x428db0): the mission list, Difficulty, Game mode, the helicopters' grid (its item
		// type 7, our 8), Back and Start
		void buildStartGameAirStrike3D();
		bool helicopterLocked(int helicopter) const;	// (0x4559e4's flag 2, from the progress)
		void gridKey(Menu& menu, int key);			// 0x421fb0
		void chooseHelicopter(int helicopter);		// a cell chosen: player 1's, in co-op each player's in turn
		void drawGrid(const Item& grid, Layer2D& layer) const;	// 0x4220a0
		void drawStartGameAirStrike3D(Layer2D& layer) const;	// 0x428b10 (without UI_DrawMenu)
		// (Hanatoka's keys and pad there, user decision 2026-10-25: three sections, Tab / LB / RB between them; the grid by
		// the arrows; player 2's own device in co-op the grid only; the focused sections marked)
		Action startKeyAirStrike3D(Menu& menu, int key);
		void setSection(Menu& menu, int section);	// 0 Difficulty / Game mode, 1 the missions, 2 the helicopters
		void moveHelicopter(int player, int key);	// an arrow in the grid: the next open cell that way
		bool playerTwoKey(int key);					// co-op, player 2 on the keyboard: its Move bindings in the grid
		void drawSectionMarks(Layer2D& layer) const;
		void buildMain(bool information);			// UI_BuildMenus' buttons (without Information: a row up)
		void buildConfirmLabels();					// the main menu (no Information yet), the quit confirmation (0x428090)
		// AirStrike 3D's picture buttons (type 1) from one of its menu pictures: id, place, size, the picture's v range
		static Item& addPicture(Menu& menu, int id, int x, int y, int width, int height, HudTexture texture,
			HudTexture focused, const std::array<float, 4>& uv);
		void buildAirStrike3D();					// AirStrike 3D's main menu (0x4275e0), quit confirmation (0x424340)
		void drawPicture(const Item& item, Layer2D& layer) const;	// AirStrike 3D's UI_DrawMenu type 1 (0x423135)
		// AirStrike 3D's frames' bars (0, 0) and (0, 500) 800 × 100 in black, the corner.tga lines at y 487 and 97 (the
		// main menu's with their corners, 0x4272a0; the others' across, 0x4264a0)
		void drawAirStrike3DBars(bool corners, Layer2D& layer) const;
		// Its menus' headers (the start game's 0x428b10, Top Scores', Options', Configure Controls'): white, three pictures
		// 64 high at (x, 63), their _2 blended, _0 added, _1 blended (first: the _0's; the enum has _1 and _2 after it)
		void drawAirStrike3DHeader(HudTexture first, float x, float width, Layer2D& layer) const;
		void buildCredits();						// 0x423d90
		void buildInformation();					// 0x42a7b0
		void drawInformationPage(int page, Layer2D& layer) const;	// 0x429890 … 0x42a550
		Action drawTalk(Menu& menu, float seconds, Layer2D& layer);	// 0x4231b0
		Action talkKey(Menu& menu, int key);		// 0x423050
		void buildTopScores();						// 0x42e0d0
		void openOptions();							// the three tabs built, General pushed
		void buildOptions();						// 0x42cd30 (0x42c8d0, 0x42c3d0): the General tab
		void buildEnhancements();					// (Hanatoka's tab)
		void buildControls();						// 0x423ac0: the Controls tab
		void addTabs(Menu& menu, int tab);			// the tabs' items on the panel's title tab, the Back button
		void showTab(int tab);						// the stack's top replaced by that tab's menu
		int currentTab() const;						// −1 when the top isn't an Options tab
		void drawTabs(const Menu& menu, Layer2D& layer) const;
		// The device button's label, the movement rows hidden for Mouse & Keyboard, the binding rows for Touchscreen (its
		// Size, Opacity and Edit Layout shown instead)
		void updateControlRows();
		static int nextKeyFocus(const Menu& menu, int from, int step);	// the next item keys and the pad may focus, or −1
		void setFocus(Menu& menu, int index);
		void updateOptions(Menu& menu);				// 0x42c560: Apply shown only when a display row changed
		static int rowValue(const Menu& menu, int id);	// the value of the menu's cycler with that id (0: none)
		void setCapturing(bool capturing);			// 0x423630: the other rows and Back disabled while capturing
		Action controlsKey(Menu& menu, int key);	// 0x423930
		Action startKey(Menu& menu, int key);		// (Hanatoka's) the start-game menu's and Choose Helicopter's keys
		Action bindFocused(Menu& menu, int code);	// the focused row's first key / code, its old one the second
		std::array<std::array<int, 2>, BINDINGS>& shownSet();	// the bindings of the set shown (its player's device's)
		bool showingPad() const						{ return isPadDevice(mOptions.mDevices[size_t(mControlsSet)]); }
		static void setUpSlider(Item& item);		// 0x424300
		static void sliderKey(Item& item, int key, int mouseX);	// 0x424370 (without the handler call)
		void drawSlider(Item& item, Layer2D& layer) const;		// 0x4245a0
		void drawBindingRow(const Item& item, Layer2D& layer) const;	// 0x4236d0
		void bindMouseButtons(int player);			// 0x42c690 × 3: Mouse Control's buttons (Hanatoka's: the mouse player's)
		void drawTopScores(const Menu& menu, Layer2D& layer) const;	// 0x42deb0's table
		void updateLocks();							// 0x49cbe8 / 0x49cbe9: each player's helicopter locked
		void push(Menu& menu);						// UI_PushMenu 0x42b2c0
		void pop();									// UI_PopMenu 0x42b340
		Action updateFocus();						// UI_UpdateFocus 0x42ac00 (a slider dragged: its handler's action)
		int itemAtMouse(const Menu& menu) const;	// 0x42acf0
		Action defaultKey(Menu& menu, int key);		// 0x42af60
		Action defaultKeyCommon(Menu& menu, int key);	// 0x42af60 past the focused item's own keys
		void listKey(Item& item, int key);			// 0x4248a0
		// A list's scrollbar under the mouse (0x4248a0's, AirStrike 3D's 0x4213e0): 0 not on it, −1 / 1 the up / down
		// arrow, 2 the track; the track's first row from the mouse (none off its middle)
		int scrollbarPart(const Item& item) const;
		std::optional<int> trackFirst(const Item& item, int count) const;
		void drawScrollbar(const Item& item, int count, Layer2D& layer) const;	// (0x424bb0's, 0x4216e0's: arrows, track, thumb)
		// (Hanatoka's) the scrolled rows from the first shown (clamped): their y, the ones outside left out, the scroller's
		// thumb; scrollIntoView for a row the keys focused
		void scrollTo(Menu& menu, int first);
		void scrollIntoView(Menu& menu, int index);
		static void cyclerKey(Item& item, int key);	// 0x425100
		Action activate(Menu& menu, Item& item);	// the item's handler, event 1
		void drawItems(Menu& menu, float seconds, Layer2D& layer);	// UI_DrawMenu 0x426570
		void drawButton(Item& item, float seconds, Layer2D& layer);	// 0x423f00
		void drawList(const Item& item, Layer2D& layer) const;		// 0x424bb0
		void drawCycler(Item& item, Layer2D& layer) const;			// 0x425250
		void drawImage(const Item& item, Layer2D& layer) const;	// UI_DrawMenu's type 2
		void drawMainBackdrop(float seconds, Layer2D& layer);		// 0x42b610 (Gulf Thunder: none)
		void drawInfoText(Layer2D& layer);		// the main menu's version and copyright lines (setInfoText)
		// Gulf Thunder's backdrop (0x429b00): the bars, the band, the logo in a colour easing toward this one
		void drawGulfBackdrop(float seconds, uint32 color, Layer2D& layer);
		void drawChooseHelicopter(Menu& menu, float seconds, Layer2D& layer);	// 0x4291f0
		void drawMissionStats(Layer2D& layer, int top) const;	// 0x427b60's numbers (rows from top, 30 apart)
		void drawMissionCompleteAirStrike3D(int top, Layer2D& layer) const;	// AirStrike 3D's 0x423a10 / 0x424750
		void drawGameOverAirStrike3D(Menu& menu, Layer2D& layer) const;		// AirStrike 3D's 0x424d20
		void drawDoneText(float start, float seconds, Layer2D& layer);	// 0x4281c0 / AirStrike 3D's 0x424520
		void drawGameOver(Layer2D& layer) const;		// 0x428b90's comic
		void drawGameDone(Menu& menu, float seconds, Layer2D& layer);	// 0x428430 and its text, 0x4281c0
		void drawLabel(const Menu& menu, const Item& item, Layer2D& layer) const;	// 0x423e00
		// 0x426ae0: a dialog's frame from interface.tga sliding in with the fade, over snow.tga, its cables to the screen's
		// edges, the title on a tab (title EDI: null, none)
		void drawPanel(int x, int y, int width, int height, float fade, const char* title, Layer2D& layer,
			bool titleText = true) const;			// (Hanatoka's: false sizes the tab by the title, the caller draws on it)
		// The labels' colours: grey disabled, the highlight focused, else the label colour
		uint32 labelColor(uint32 flags) const;
		// AirStrike 3D's focused pictures' grey, pulsing once a second with the menu's clock c: (sin(2πc) × 0.5 + 0.5) × 255
		uint32 pulseGrey() const;
		const char* label(const char* ii, const char* gulf) const	{ return isGulf() ? gulf : ii; }	// a button's, by the look
		bool isGulf() const							{ return mLook == MenuLook::GulfThunder; }
		bool isAirStrike3D() const					{ return mLook == MenuLook::AirStrike3D; }

	private:
		Sound& mSound;
		MenuLook mLook;
		// (0xAABBGGRR) AirStrike 3D II's orange and green, Gulf Thunder's red and light grey; the sheet
		uint32 mHighlightColor = 0xff00a0ffu, mLabelColor = 0xff00b000u;
		HudTexture mInterface = HudTexture::Interface;
		std::array<float, 4> mBackdropColor = { 1.0f, 1.0f, 1.0f, 1.0f };	// Gulf Thunder's logo colour (0x49c4d8)
		Menu mMain;
		Menu mQuitConfirm;
		Menu mStartGame;
		Menu mChooseHelicopter;
		Menu mCredits;
		Menu mTopScores;
		Menu mOptionsMenu;
		Menu mControls;
		Menu mPause;
		Menu mMissionComplete;
		Menu mGameOver;
		Menu mGameDone;
		Menu mNameEntry;
		Menu mEnhancements;
		Menu mInformation;
		Menu mTalk;
		Menu mTouchLayout;							// (Hanatoka's) the touch controls' edit view: Reset, Done
		Menu mHint;									// (0x2113bc8; AirStrike 3D 0x1fdaa80)
		std::vector<std::string> mHintLines;
		std::array<int, 4> mHintBox = {};			// x, y, width, height (0x2112564, 0x2112694, 0x21125fc, 0x21121e4)
		float mHintClock = 0.0f;					// (AirStrike 3D's opening, 0x1fd9b54)
		MissionStats mStats;
		ExecutableText mText;
		// The radio talk (0x4234b0): its list (level × 2 + end, 0x2219170), the line (0x21105fc), the characters shown
		// (0x21105f8), the typing / holding clock (0x21104cc), the panel's fade (0x2219174), closing (0x20fedb5)
		int mTalkIndex = 0;
		size_t mTalkLine = 0;
		size_t mTalkChars = 0;
		float mTalkTimer = 0.0f;
		float mTalkFade = 0.0f;
		bool mTalkClosing = false;
		// The game's end's text (0x4281c0): the line typed (0x2219468), its clock (0x221946c), its last character typed
		// (0x2219470)
		size_t mDoneLine = 0;
		float mDoneTimer = 0.0f;
		int mDoneTyped = 0;
		bool mInLevel = false;						// opened from a level (0x54329a clear): Options' display rows disabled
		std::vector<Menu*> mStack;					// 0x2112698 (at most 16)
		float mClock = 0.0f;						// 0x2111ef4
		float mBackdropClock = 0.0f;				// 0x2219184
		void scrollRows(int step);					// the wheel's and a swipe's, over what is under the mouse's place
		// The finger: down, where it landed, its item and menu, a slider dragged, swiping and the rows scrolled so far
		struct Finger
		{
			bool mDown = false;
			int mX = 0, mY = 0;
			int mItem = -1;
			const Menu* mMenu = nullptr;
			bool mSlider = false, mSwiping = false;
			int mRows = 0;
		};
		Finger mFinger;
		int mMouseX = 0, mMouseY = 0;				// 0x5432a4 / 0x5432a8

		const Progress* mProgress = nullptr;
		std::vector<std::string> mLevelNames;
		std::vector<std::string> mVersionLines;		// setInfoText's, top to bottom
		std::vector<std::string> mCopyrightLines;
		std::vector<Helicopter> mHelicopters;
		GameChoices mChoices;
		int mShownPlayer = 0;						// 0x2110dac: whose helicopter Choose Helicopter shows
		std::array<bool, 2> mLocked = {};			// 0x49cbe8 / 0x49cbe9
		bool mGridSecond = false;					// AirStrike 3D's grid's +0x40: the next co-op click chooses player 2's
		int mSection = 1;							// (Hanatoka's) the start-game menu's section the keys and pad are in
		Preview mPreview;
		float mPreviewTurn = 0.0f;					// 0x221917c: the preview's turn, 60 degrees a second
		Options mOptions;
		// Configure Controls: the rows shown (a copy of the shown set's bindings, 0x49d080), the set shown, capturing
		std::array<std::array<int, 2>, BINDINGS> mShownBindings = {};
		int mControlsSet = 0;						// 0x21108ac
		std::vector<std::string> mPadNames;
		bool mMouse = true, mKeyboard = true, mTouchscreen = false;
		bool mCapturing = false;					// 0x221915e
		double mTimeMs = 0.0;						// 0x49f91c: the clock the capture's marker blinks by
	};

}
