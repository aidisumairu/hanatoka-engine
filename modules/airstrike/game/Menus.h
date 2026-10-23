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
*	Built: the stack; the item types 0 (a label), 2 (an image), 5 (a list), 6 (a cycler) and 9 (a text button); the main
*	menu with its backdrop, the quit confirmation and the dialog panel (0x426ae0), the start-game menu, Choose Helicopter
*	(without its 3D preview, 0x4079c0: not read), the credits and the top scores (without Post Scores: the online
*	service); the information (the game's manual) is left out (user decision). Not yet: the item types 1, 3, 7 and 8,
*	the options, the in-game menus (an action is returned instead), the tooltips (no item built has
*	one), the main menu's extra images (0x422eb0) and its two corner texts (0x22192b8 / 0x22192d4).
*/

#pragma once

#include "airstrike/game/Hud.h"
#include "airstrike/game/Progress.h"
#include "hanatoka/Hanahanu.h"

#include <array>
#include <string>
#include <vector>


namespace hanatoka::airstrike
{

	class Sound;

	class Menus
	{
	public:
		// What an activated item asks of the game (the menus not built yet, and the ones that end in the game)
		enum class Action : uint8 { None, StartGame, Options, Quit };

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

		explicit Menus(Sound& sound);

		// The start menus' content: the progress (levels and helicopters open, the last game's level), the levels' names
		// (per progress level, empty for one the level list doesn't have) and the helicopters (per progress helicopter)
		void setContent(const Progress* progress, std::vector<std::string> levelNames, std::vector<Helicopter> helicopters);
		const GameChoices& choices() const					{ return mChoices; }

		// G_Init (0x410eb0): every open menu popped, the main menu (0x21128a0, built by UI_BuildMenus 0x42b950) pushed
		void openMain();
		void closeAll();
		bool isOpen() const									{ return !mStack.empty(); }

		// The window's messages: the mouse in the 800 × 600 space (0x411390, then UI_UpdateFocus), a left click
		// (0x415d20: the menu's key handler with 200), a right click (201), a key pressed (0x42ab90)
		void mouseMoved(int x, int y);
		Action leftClick()									{ return keyDown(MOUSE_LEFT); }
		Action rightClick()									{ return keyDown(MOUSE_RIGHT); }
		Action keyDown(int key);

		// UI_Frame: the clocks, fades and hover timer, the current menu drawn, the cursor
		void frame(float seconds, Layer2D& layer);

	private:
		// Which menu a record is (its handlers: frame +0x120, keys +0x124, the items' +0x44): the main menu (0x21128a0),
		// the quit confirmation (0x2111390), the start-game menu (0x21137a0), Choose Helicopter (0x2111f90), the credits
		// (0x2110e48), the top scores (0x21141c8)
		enum class Kind : uint8 { Main, QuitConfirm, StartGame, ChooseHelicopter, Credits, TopScores };

		struct Item
		{
			int mType = 9;							// +0x00: 0 a label, 2 an image, 5 a list, 6 a cycler, 9 a text button
			int mId = 0;							// +0x04
			uint32 mFlags = 0;						// +0x08: 1 focused, 2 disabled, 4 hidden, 0x2000 right, 0x4000 centred, 0x20000 no hover sound
			std::string mLabel;						// +0x0c
			int mX = 0, mY = 0;						// +0x14
			int mBoxWidth = 0, mBoxHeight = 0;		// +0x1c, +0x20: a list's size
			int mTop = 0, mLeft = 0, mRight = 0, mBottom = 0;	// +0x28 … +0x34: where the mouse finds it
			float mWidth = 0.0f;					// +0x50: a button's label width, at least the minimum
			float mSlide = 0.0f;					// +0x58: a button's rise, 0 … 1
			int mMinWidth = 0;						// +0x5c: a button's
			// An image (type 2): its texture (+0x4c), size (+0x54, +0x58) and UVs (+0x5c)
			HudTexture mTexture = HudTexture::None;
			int mImageWidth = 0, mImageHeight = 0;
			std::array<float, 4> mUv = {};
			// A list's entries or a cycler's values (+0x4c), a list's enabled ones; the value or selection (+0x54 / +0x58),
			// a list's first row shown (+0x5c) and rows shown (+0x54)
			std::vector<std::string> mValues;
			std::vector<bool> mEnabled;
			int mValue = 0;
			int mFirst = 0, mRows = 0;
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
		};

		static void setUpButton(Item& item);		// 0x423e40 and 0x42ad40
		static void setUpLabel(Item& item);			// UI_AddItem's type 0 and 0x42ad40
		static void setUpImage(Item& item);			// UI_AddItem's type 2 and 0x42ad40
		static void setUpList(Item& item);			// 0x424800
		static void setUpCycler(Item& item);		// 0x425020
		static void place(Item& item, int width, int height);	// 0x42ad40
		void buildStartGame();						// 0x42d8b0
		void buildChooseHelicopter();				// 0x429530 (with 0x4297d0's grid.tga)
		void buildCredits();						// 0x423d90
		void buildTopScores();						// 0x42e0d0
		void drawTopScores(const Menu& menu, Layer2D& layer) const;	// 0x42deb0's table
		void updateLocks();							// 0x49cbe8 / 0x49cbe9: each player's helicopter locked
		void push(Menu& menu);						// UI_PushMenu 0x42b2c0
		void pop();									// UI_PopMenu 0x42b340
		void updateFocus();							// UI_UpdateFocus 0x42ac00
		int itemAtMouse(const Menu& menu) const;	// 0x42acf0
		Action defaultKey(Menu& menu, int key);		// 0x42af60
		void listKey(Item& item, int key);			// 0x4248a0
		static void cyclerKey(Item& item, int key);	// 0x425100
		Action activate(Menu& menu, Item& item);	// the item's handler, event 1
		void drawItems(Menu& menu, float seconds, Layer2D& layer);	// UI_DrawMenu 0x426570
		void drawButton(Item& item, float seconds, Layer2D& layer);	// 0x423f00
		void drawList(const Item& item, Layer2D& layer) const;		// 0x424bb0
		static void drawCycler(Item& item, Layer2D& layer);			// 0x425250
		static void drawImage(const Item& item, Layer2D& layer);	// UI_DrawMenu's type 2
		void drawMainBackdrop(float seconds, Layer2D& layer);		// 0x42b610
		void drawChooseHelicopter(Menu& menu, float seconds, Layer2D& layer);	// 0x4291f0
		static void drawLabel(const Menu& menu, const Item& item, Layer2D& layer);	// 0x423e00
		// 0x426ae0: a dialog's frame from interface.tga sliding in with the fade, over snow.tga, its cables to the screen's
		// edges, the title on a tab (title EDI: null, none)
		static void drawPanel(int x, int y, int width, int height, float fade, const char* title, Layer2D& layer);

	private:
		Sound& mSound;
		Menu mMain;
		Menu mQuitConfirm;
		Menu mStartGame;
		Menu mChooseHelicopter;
		Menu mCredits;
		Menu mTopScores;
		std::vector<Menu*> mStack;					// 0x2112698 (at most 16)
		float mClock = 0.0f;						// 0x2111ef4
		float mBackdropClock = 0.0f;				// 0x2219184
		int mMouseX = 0, mMouseY = 0;				// 0x5432a4 / 0x5432a8

		const Progress* mProgress = nullptr;
		std::vector<std::string> mLevelNames;
		std::vector<Helicopter> mHelicopters;
		GameChoices mChoices;
		int mShownPlayer = 0;						// 0x2110dac: whose helicopter Choose Helicopter shows
		std::array<bool, 2> mLocked = {};			// 0x49cbe8 / 0x49cbe9
	};

}
