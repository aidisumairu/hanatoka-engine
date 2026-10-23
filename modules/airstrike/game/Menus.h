/*
*	The AirStrike engine's menus (AirStrike 3D II's UI_ layer; docs/game/menus.md): a stack of menus of items, drawn on
*	the 2D layer over the scene (UI_Frame 0x42b3c0, after the HUD) and driven by the window's mouse and key messages
*	(0x415d20), in the original's 800 × 600 space.
*
*	  Menus menus(sound);
*	  menus.openMain();
*	  menus.mouseMoved(x, y);  action = menus.leftClick();  action = menus.keyDown(VK_RETURN);
*	  menus.frame(seconds, layer);
*
*	Built: the stack, the text label (type 0), the text button (type 9), the main menu with its backdrop, the quit
*	confirmation and its panel (0x426ae0). Not yet: the other item types, the other submenus (an action is returned
*	instead), the tooltips (no item built has one), the main menu's extra images (0x422eb0) and its two corner texts
*	(0x22192b8 / 0x22192d4).
*/

#pragma once

#include "airstrike/game/Hud.h"
#include "hanatoka/Hanahanu.h"

#include <string>
#include <vector>


namespace hanatoka::airstrike
{

	class Sound;

	class Menus
	{
	public:
		// What an activated item asks of the game (M_MainMenuEvent 0x42b7c0's ids)
		enum class Action : uint8 { None, StartGame, TopScores, Options, Information, Credits, Quit };

		// The window's key codes the menus read (Windows' virtual keys)
		static constexpr int KEY_TAB = 0x09, KEY_RETURN = 0x0d, KEY_ESCAPE = 0x1b, KEY_UP = 0x26, KEY_DOWN = 0x28;
		static constexpr int MOUSE_LEFT = 200, MOUSE_RIGHT = 201;	// the mouse buttons as keys (0x415d20)

		explicit Menus(Sound& sound);

		// G_Init (0x410eb0): every open menu popped, the main menu (0x21128a0, built by UI_BuildMenus 0x42b950) pushed
		void openMain();
		void closeAll();
		bool isOpen() const								{ return !mStack.empty(); }

		// The window's messages: the mouse in the 800 × 600 space (0x411390, then UI_UpdateFocus), a left click
		// (0x415d20: the menu's key handler with 200), a right click (201), a key pressed (0x42ab90)
		void mouseMoved(int x, int y);
		Action leftClick()								{ return keyDown(MOUSE_LEFT); }
		Action rightClick()								{ return keyDown(MOUSE_RIGHT); }
		Action keyDown(int key);

		// UI_Frame: the clocks, fades and hover timer, the current menu drawn, the cursor
		void frame(float seconds, Layer2D& layer);

	private:
		struct Item
		{
			int mType = 9;							// +0x00: 0 a text label, 9 a text button
			int mId = 0;							// +0x04
			uint32 mFlags = 0;						// +0x08: 1 focused, 2 disabled, 4 hidden, 0x4000 centred, 0x10000, 0x20000 no hover sound
			std::string mLabel;						// +0x0c
			int mX = 0, mY = 0;						// +0x14
			int mTop = 0, mLeft = 0, mRight = 0, mBottom = 0;	// +0x28 … +0x34: where the mouse finds it
			float mWidth = 0.0f;					// +0x50: the label's width, at least the minimum
			float mSlide = 0.0f;					// +0x58: the button's rise, 0 … 1
			int mMinWidth = 0;						// +0x5c
		};

		// Which menu a record is (its handlers): the main menu (0x21128a0: frame 0x42b8c0, keys 0x42b890, items
		// M_MainMenuEvent 0x42b7c0), the quit confirmation (0x2111390, built by 0x428090: frame 0x428000, items 0x427fb0)
		enum class Kind : uint8 { Main, QuitConfirm };

		struct Menu
		{
			std::vector<Item> mItems;
			int mFocused = -1;						// +0x104
			int mHovered = -1;						// +0x108
			float mHoverTime = 0.0f;				// +0x10c
			int mHoverX = 0, mHoverY = 0;			// +0x110 / +0x114
			bool mClosing = false;					// +0x118
			float mFade = 0.0f;						// +0x11c
			Kind mKind = Kind::Main;				// its handlers: frame +0x120, key +0x124, the items' +0x44
		};

		static void setUpButton(Item& item);		// 0x423e40 and 0x42ad40
		static void setUpLabel(Item& item);			// UI_AddItem's type 0 and 0x42ad40
		static void place(Item& item, int width, int height);	// 0x42ad40
		void push(Menu& menu);						// UI_PushMenu 0x42b2c0
		void pop();									// UI_PopMenu 0x42b340
		void updateFocus();							// UI_UpdateFocus 0x42ac00
		int itemAtMouse(const Menu& menu) const;	// 0x42acf0
		Action defaultKey(Menu& menu, int key);		// 0x42af60
		Action activate(Menu& menu, Item& item);	// the item's handler, event 1
		void drawButton(Item& item, float seconds, Layer2D& layer);	// 0x423f00
		void drawMainBackdrop(float seconds, Layer2D& layer);			// 0x42b610
		static void drawLabel(const Menu& menu, const Item& item, Layer2D& layer);	// 0x423e00
		// 0x426ae0: a dialog's frame from interface.tga sliding in with the fade, over snow.tga, its cables to the screen's
		// edges, the title on a tab (title EDI: null, none)
		static void drawPanel(int x, int y, int width, int height, float fade, const char* title, Layer2D& layer);

	private:
		Sound& mSound;
		Menu mMain;
		Menu mQuitConfirm;
		std::vector<Menu*> mStack;					// 0x2112698 (at most 16)
		float mClock = 0.0f;						// 0x2111ef4
		float mBackdropClock = 0.0f;				// 0x2219184
		int mMouseX = 0, mMouseY = 0;				// 0x5432a4 / 0x5432a8
	};

}
