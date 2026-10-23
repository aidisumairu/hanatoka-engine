/*
*	The menus: the main menu's buttons where the original puts them, focus by the mouse and by the keys (round the
*	ends), activation by Return and by a click over an item, the button rising from the screen's bottom.
*/

#include "framework/Test.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/game/Menus.h"
#include "airstrike/game/Sound.h"

#include <algorithm>


using namespace hanatoka::airstrike;

namespace
{
	struct Fixture
	{
		FileSystem mFiles;			// nothing mounted: the menu sounds play nothing
		Sound mSound{ mFiles };
		Menus mMenus{ mSound };
		Layer2D mLayer;

		Fixture()					{ mMenus.openMain(); }
	};

	const Quad2D* leftCap(const Layer2D& layer, float y)
	{
		for (const Quad2D& quad : layer.quads())
		{
			if (quad.mTexture == HudTexture::Interface && quad.mTexelRect && quad.mTexRect[0] == 18.0f && quad.mY == y)
				return &quad;
		}
		return nullptr;
	}
}

HANATOKA_TEST(menus_main_buttons_rise_into_place)
{
	Fixture f;
	// 246 wide (the 200 minimum and two 23-pixel caps), centred at 400: the left cap at 277; at the start each sits at
	// the screen's bottom, after a quarter of a second at its row
	f.mLayer.clear();
	f.mMenus.frame(0.0f, f.mLayer);
	HANATOKA_CHECK(nullptr != leftCap(f.mLayer, 600.0f));
	f.mLayer.clear();
	f.mMenus.frame(0.25f, f.mLayer);
	const Quad2D* start = leftCap(f.mLayer, 230.0f);
	HANATOKA_CHECK(nullptr != start);
	HANATOKA_CHECK(start->mX == 277.0f);
	HANATOKA_CHECK(nullptr != leftCap(f.mLayer, 455.0f));
}

HANATOKA_TEST(menus_focus_and_activation)
{
	Fixture f;
	// Nothing focused: Return does nothing; Down focuses the first item, Up from there wraps to the last (Quit)
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::None);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_DOWN) == Menus::Action::None);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::StartGame);
	f.mMenus.keyDown(Menus::KEY_UP);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::Quit);
	// The mouse over Options (y 320 … 350) focuses it; a click there activates it; a click off every item does nothing
	f.mMenus.mouseMoved(400, 335);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::Options);
	f.mMenus.mouseMoved(50, 50);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None);
	// The edges count: x 277 and 523 are inside, 524 not
	f.mMenus.mouseMoved(277, 230);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::StartGame);
	f.mMenus.mouseMoved(524, 290);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None);
	// Escape and the right button don't close the main menu
	f.mMenus.keyDown(Menus::KEY_ESCAPE);
	f.mMenus.rightClick();
	HANATOKA_CHECK(f.mMenus.isOpen());
}

HANATOKA_TEST(menus_focused_label_is_orange)
{
	Fixture f;
	f.mMenus.keyDown(Menus::KEY_DOWN);
	f.mLayer.clear();
	f.mMenus.frame(0.5f, f.mLayer);
	// The first label's glyphs (row 230 + 7) orange (0xff00a0ff: red 1, green 0.627), the second's (275 + 7) green
	bool orange = false, green = false;
	for (const Quad2D& quad : f.mLayer.quads())
	{
		if (quad.mTexture != HudTexture::Font)
			continue;
		if (quad.mY == 237.0f)
			orange = orange || (quad.mColor[0] == 1.0f && quad.mColor[1] > 0.62f && quad.mColor[1] < 0.63f);
		if (quad.mY == 282.0f)
			green = green || (quad.mColor[0] == 0.0f && quad.mColor[1] > 0.68f && quad.mColor[1] < 0.70f);
	}
	HANATOKA_CHECK(orange);
	HANATOKA_CHECK(green);
}
