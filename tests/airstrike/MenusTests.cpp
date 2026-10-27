/*
*	The menus: the main menu's buttons where the original puts them, focus by the mouse and by the keys (round the
*	ends), activation by Return and by a click over an item, the button rising from the screen's bottom; the quit
*	confirmation (its panel, NO back, YES quits); … the radio talk (typed, skipped, closed), the information pages, the
*	game's end.
*/

#include "framework/Test.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/game/Menus.h"
#include "airstrike/game/Sound.h"

#include <algorithm>
#include <cmath>
#include <string>


using namespace hanatoka::airstrike;
using namespace hanahanu;		// JsonValue, json::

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

	// Options opened: its panel's title " Options " at y 180 − 35 once faded in
	bool optionsShown(Fixture& f)
	{
		f.mLayer.clear();
		f.mMenus.frame(0.5f, f.mLayer);
		const auto& quads = f.mLayer.quads();
		const bool shown = std::any_of(quads.begin(), quads.end(), [](const Quad2D& quad) { return quad.mTexture == HudTexture::Font && quad.mY == 130.0f; });	// (the tabs' row)
		f.mMenus.keyDown(Menus::KEY_ESCAPE);
		return shown;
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
	HANATOKA_CHECK(nullptr != leftCap(f.mLayer, 410.0f));
}

HANATOKA_TEST(menus_focus_and_activation)
{
	Fixture f;
	// Nothing focused: Return does nothing; Down focuses the first item, Up from there wraps to the last (Quit)
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::None);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_DOWN) == Menus::Action::None);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::None);		// the start-game menu
	f.mMenus.keyDown(Menus::KEY_ESCAPE);
	// Quit opens its confirmation (no action yet); Escape closes it again
	f.mMenus.keyDown(Menus::KEY_UP);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::None);
	f.mMenus.keyDown(Menus::KEY_ESCAPE);
	HANATOKA_CHECK(f.mMenus.isOpen());
	// The mouse over Options (y 320 … 350) focuses it; a click there activates it; a click off every item does nothing
	f.mMenus.mouseMoved(400, 335);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None && optionsShown(f));
	f.mMenus.mouseMoved(50, 50);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None);
	// The edges count: x 277 and 523 are inside, 524 not
	f.mMenus.mouseMoved(277, 335);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None && optionsShown(f));
	f.mMenus.mouseMoved(524, 335);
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

HANATOKA_TEST(menus_quit_confirmation)
{
	Fixture f;
	f.mMenus.mouseMoved(400, 420);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None);
	// Faded in: the snow multiplied in over the frame's height (230 … 390), the title's tab 65 wide at (206, 183)
	f.mLayer.clear();
	f.mMenus.frame(0.5f, f.mLayer);
	const auto& quads = f.mLayer.quads();
	HANATOKA_CHECK(std::any_of(quads.begin(), quads.end(), [](const Quad2D& quad) {
		return quad.mTexture == HudTexture::Snow && quad.mBlend == BlendMode::Filter && quad.mY == 230.0f && quad.mHeight == 160.0f; }));
	HANATOKA_CHECK(std::any_of(quads.begin(), quads.end(), [](const Quad2D& quad) {
		return quad.mTexture == HudTexture::Interface && quad.mX == 206.0f && quad.mY == 183.0f && quad.mWidth == 65.0f; }));
	// NO (" NO ": 40 wide at 500, y 330 … 346) back to the main menu, where Options answers again
	f.mMenus.mouseMoved(500, 338);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None);
	f.mMenus.mouseMoved(400, 335);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None && optionsShown(f));
	// Again, and YES (300) quits
	f.mMenus.mouseMoved(400, 420);
	f.mMenus.leftClick();
	f.mMenus.mouseMoved(300, 338);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::Quit);
}

namespace
{
	// The progress as AirStrike 3D II starts it: two levels open, the first helicopter open
	Progress startProgress()
	{
		Progress progress;
		for (int level = 1; level <= 18; ++level)
			progress.mLevels.push_back({ "mission" + std::to_string(level), level <= 2 });
		progress.mHelicopters = { { "player_1", true }, { "player_2", false }, { "player_4", false }, { "player_6", false },
			{ "player_5", false }, { "player_3", false } };
		return progress;
	}

	std::vector<std::string> levelNames()
	{
		std::vector<std::string> names;
		for (int level = 1; level <= 18; ++level)
			names.push_back("Mission " + std::to_string(level));
		return names;
	}

	bool hasText(const Layer2D& layer, float y)
	{
		const auto& quads = layer.quads();
		return std::any_of(quads.begin(), quads.end(), [y](const Quad2D& quad) { return quad.mTexture == HudTexture::Font && quad.mY == y; });
	}
}

HANATOKA_TEST(menus_start_game_to_choose_helicopter)
{
	Fixture f;
	const Progress progress = startProgress();
	f.mMenus.setContent(&progress, levelNames(), { { "Green Viper", 0.75f, 400.0f } });
	f.mMenus.mouseMoved(400, 240);
	f.mMenus.leftClick();									// Start Game
	f.mLayer.clear();
	f.mMenus.frame(0.5f, f.mLayer);
	HANATOKA_CHECK(hasText(f.mLayer, 204.0f));				// the list's first row (y 200 + 4)
	// The list: Down to Mission 2; a third is locked, so Down again stays; End steps back to the last open one
	f.mMenus.keyDown(Menus::KEY_DOWN);						// the list focused
	f.mMenus.keyDown(Menus::KEY_DOWN);
	f.mMenus.keyDown(Menus::KEY_DOWN);
	f.mMenus.keyDown(Menus::KEY_END);
	// A click on the third row (locked) changes nothing; Next (645 … , y 520) opens Choose Helicopter
	f.mMenus.mouseMoved(300, 250);
	f.mMenus.leftClick();
	f.mMenus.mouseMoved(680, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None);
	HANATOKA_CHECK(f.mMenus.choices().mLevel == 1);
	HANATOKA_CHECK(f.mMenus.choices().mDifficulty == 2);
	HANATOKA_CHECK(!f.mMenus.choices().mCoop);
	// The right arrow (600, 278) to the second helicopter, locked: Start (right-aligned at 760, y 520) disabled, so the
	// mouse can't focus it; the left arrow back to the first, and Start starts
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(605, 290);
	f.mMenus.leftClick();
	HANATOKA_CHECK(f.mMenus.choices().mHelicopters[0] == 1);
	f.mLayer.clear();
	f.mMenus.frame(0.1f, f.mLayer);
	f.mMenus.mouseMoved(740, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None);
	f.mMenus.mouseMoved(185, 290);
	f.mMenus.leftClick();
	f.mMenus.frame(0.1f, f.mLayer);
	f.mMenus.mouseMoved(740, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::StartGame);
	HANATOKA_CHECK(f.mMenus.choices().mHelicopters[0] == 0);
}

HANATOKA_TEST(menus_cycler_keeps_the_keys)
{
	Fixture f;
	const Progress progress = startProgress();
	f.mMenus.setContent(&progress, levelNames(), {});
	f.mMenus.keyDown(Menus::KEY_DOWN);
	f.mMenus.keyDown(Menus::KEY_RETURN);					// Start Game
	f.mMenus.frame(0.5f, f.mLayer);
	// The mouse on Difficulty (its box from 16 before the label to 16 past "Very Easy", y 375 … 391): Right on, Left
	// back, round the ends (Normal − 3 = Nightmare); Down (Hanatoka's: the original's cycler keeps it) to Game mode,
	// Right there co-op; Return is Next
	f.mMenus.mouseMoved(380, 380);
	f.mMenus.keyDown(Menus::KEY_LEFT);
	f.mMenus.keyDown(Menus::KEY_LEFT);
	f.mMenus.keyDown(Menus::KEY_LEFT);
	f.mMenus.mouseMoved(0, 0);
	f.mMenus.keyDown(Menus::KEY_DOWN);
	f.mMenus.keyDown(Menus::KEY_RIGHT);
	f.mMenus.keyDown(Menus::KEY_RETURN);
	HANATOKA_CHECK(f.mMenus.choices().mDifficulty == 4 && f.mMenus.choices().mCoop);
}

HANATOKA_TEST(menus_start_keys)
{
	// (Hanatoka's) Down past the last open mission to Difficulty, then Game mode (and stays); Up back to Difficulty,
	// Right a step; Return is Next; Choose Helicopter: Right the next helicopter, Return Start
	Fixture f;
	const Progress progress = startProgress();
	f.mMenus.setContent(&progress, levelNames(), {});
	f.mMenus.keyDown(Menus::KEY_DOWN);
	f.mMenus.keyDown(Menus::KEY_RETURN);					// Start Game
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(0, 0);
	for (int i = 0; i < 20; ++i)
		f.mMenus.keyDown(Menus::KEY_DOWN);
	f.mMenus.keyDown(Menus::KEY_UP);
	f.mMenus.keyDown(Menus::KEY_RIGHT);
	f.mMenus.keyDown(Menus::KEY_RETURN);
	HANATOKA_CHECK(f.mMenus.choices().mDifficulty == 3);
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.keyDown(Menus::KEY_RIGHT);
	HANATOKA_CHECK(f.mMenus.choices().mHelicopters[0] == 1);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_ESCAPE) == Menus::Action::None);	// back to Start Game
}

HANATOKA_TEST(menus_credits_and_back)
{
	Fixture f;
	f.mMenus.mouseMoved(400, 375);
	f.mMenus.leftClick();									// Credits
	f.mLayer.clear();
	f.mMenus.frame(0.5f, f.mLayer);
	HANATOKA_CHECK(hasText(f.mLayer, 120.0f));				// PROJECT LEADER
	HANATOKA_CHECK(hasText(f.mLayer, 480.0f));				// the last line, 20 × 18 further
	f.mMenus.mouseMoved(70, 530);
	f.mMenus.leftClick();									// Back
	f.mMenus.mouseMoved(400, 335);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None && optionsShown(f));
}

HANATOKA_TEST(menus_top_scores)
{
	Fixture f;
	Progress progress;
	progress.mScores = { { "Divo Master", 1000000, 6 }, { "Linda", 30000, 0 } };
	f.mMenus.setContent(&progress, {}, {});
	f.mMenus.mouseMoved(400, 290);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None);		// Top Scores opened
	f.mLayer.clear();
	f.mMenus.frame(0.5f, f.mLayer);
	// The header bar, then a row per score from y 204 (the second at 222), the scores in digits
	const auto& quads = f.mLayer.quads();
	HANATOKA_CHECK(std::any_of(quads.begin(), quads.end(), [](const Quad2D& quad) {
		return quad.mTexture == HudTexture::None && quad.mX == 130.0f && quad.mY == 180.0f && quad.mWidth == 540.0f; }));
	HANATOKA_CHECK(hasText(f.mLayer, 204.0f));
	HANATOKA_CHECK(hasText(f.mLayer, 222.0f));
	HANATOKA_CHECK(!hasText(f.mLayer, 240.0f));
	f.mMenus.keyDown(Menus::KEY_ESCAPE);
	f.mMenus.mouseMoved(400, 335);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None && optionsShown(f));
}

namespace
{
	Menus::Options testOptions()
	{
		Menus::Options options;
		options.mResolutions = { "800x600", "1024x768" };
		options.mFrameRates = { "60 fps", "Unlocked" };
		options.mRenderers = { "OpenGL" };
		options.mBindings[0] = { { { 17, 200 }, { 90, -1 }, { 16, 201 }, { 88, -1 }, { 32, 202 }, { 67, -1 }, { 38, -1 },
			{ 40, -1 }, { 37, -1 }, { 39, -1 } } };
		for (auto& set : options.mPadBindings)
			set.fill({ -1, -1 });
		return options;
	}

	void openOptions(Fixture& f)
	{
		f.mMenus.setOptions(testOptions());
		f.mMenus.mouseMoved(400, 335);
		f.mMenus.leftClick();
		f.mMenus.frame(0.5f, f.mLayer);
	}
}

HANATOKA_TEST(menus_options_slider_and_apply)
{
	Fixture f;
	openOptions(f);
	// Sound Volume (the twelfth row, y 420; its box from 400 − 140): Right a step up (0.5 → 0.6), at once
	f.mMenus.mouseMoved(300, 425);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) == Menus::Action::OptionsChanged);
	HANATOKA_CHECK(std::abs(f.mMenus.options().mSfxVolume - 0.6f) < 1e-5f);
	// A click on the track's middle (x 400 + 8 + 64): half
	f.mMenus.mouseMoved(472, 425);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::OptionsChanged);
	HANATOKA_CHECK(std::abs(f.mMenus.options().mSfxVolume - 0.5f) < 1e-5f);
	// Apply (620, 520) hidden and disabled until a display row changes (a click there goes to the focused slider, as the
	// original's does): the Resolution's Right (y 220, under the renderer), then Apply applies it
	f.mMenus.mouseMoved(640, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() != Menus::Action::ApplyDisplay);
	f.mMenus.mouseMoved(390, 225);
	f.mMenus.keyDown(Menus::KEY_RIGHT);
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(640, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::ApplyDisplay);
	HANATOKA_CHECK(f.mMenus.options().mResolution == 1);
}

HANATOKA_TEST(menus_by_touch)
{
	Fixture f;
	openOptions(f);
	// A slider follows the finger from where it lands (no knob to hit): Sound Volume (y 420) to its middle, then its end
	HANATOKA_CHECK(f.mMenus.touchDown(420, 425) == Menus::Action::OptionsChanged);
	HANATOKA_CHECK(f.mMenus.touchMoved(472, 425) == Menus::Action::OptionsChanged);
	HANATOKA_CHECK(std::abs(f.mMenus.options().mSfxVolume - 0.5f) < 1e-5f);
	f.mMenus.touchMoved(700, 300);
	HANATOKA_CHECK_EQUAL(f.mMenus.options().mSfxVolume, 1.0f);
	f.mMenus.touchUp(700, 300);
	// A swipe up over General's rows: two rows scrolled, no click (Render Scale, the fourth row at y 260, now at y 220)
	HANATOKA_CHECK(f.mMenus.touchDown(390, 265) == Menus::Action::None);
	f.mMenus.touchMoved(390, 260);								// within the slop: still a tap
	f.mMenus.touchMoved(390, 225);								// two rows
	HANATOKA_CHECK(f.mMenus.touchUp(390, 225) == Menus::Action::None);
	HANATOKA_CHECK(f.mMenus.options().mRenderScale == 100);
	// A tap there clicks Render Scale (100 % round to 50 %); nothing left highlighted, so Return then does nothing
	f.mMenus.touchDown(390, 225);
	HANATOKA_CHECK(f.mMenus.touchUp(390, 225) == Menus::Action::OptionsChanged);
	HANATOKA_CHECK(f.mMenus.options().mRenderScale == 50);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::None);
	// Lifted off the item it landed on: nothing
	f.mMenus.touchDown(390, 225);
	HANATOKA_CHECK(f.mMenus.touchUp(100, 100) == Menus::Action::None);
	HANATOKA_CHECK(f.mMenus.options().mRenderScale == 50 && !f.mMenus.isTouching());
}

HANATOKA_TEST(menus_options_general_scrolls)
{
	// General's 17 rows (user decisions 2026-10-26), 12 shown from y 200: Up from the first row focuses the last, Show FPS,
	// and scrolls it in (y 420), its value at once; two notches scroll back to the top (Render Scale, the fourth row, under
	// the mouse at y 260: 100 % round to 50 %) and on to the end (3, then 5 clamped); the scroller's up arrow (590, 205)
	// a row back: System Cursor at y 420. Fullscreen On greys Resolution (y 220: no longer under the mouse)
	Fixture f;
	openOptions(f);
	f.mMenus.mouseMoved(390, 205);
	f.mMenus.keyDown(Menus::KEY_UP);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) == Menus::Action::OptionsChanged && f.mMenus.options().mShowFps);
	f.mMenus.mouseMoved(390, 425);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::OptionsChanged && !f.mMenus.options().mShowFps);
	f.mMenus.mouseMoved(390, 265);
	f.mMenus.wheel(2);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) == Menus::Action::OptionsChanged && f.mMenus.options().mRenderScale == 50);
	f.mMenus.mouseMoved(390, 425);
	f.mMenus.wheel(-1);
	f.mMenus.wheel(-1);
	f.mMenus.mouseMoved(590, 205);
	f.mMenus.leftClick();
	f.mMenus.mouseMoved(390, 425);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) == Menus::Action::OptionsChanged && f.mMenus.options().mSystemCursor);
	f.mMenus.wheel(10);
	f.mMenus.mouseMoved(390, 305);							// Fullscreen (y 300): On
	f.mMenus.keyDown(Menus::KEY_RIGHT);
	f.mMenus.frame(0.1f, f.mLayer);
	f.mMenus.keyDown(Menus::KEY_UP);						// past FPS Limit and the greyed Resolution? FPS Limit first
	f.mMenus.keyDown(Menus::KEY_UP);						// then Render Scale
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) == Menus::Action::OptionsChanged && f.mMenus.options().mRenderScale == 60);
	f.mMenus.keyDown(Menus::KEY_UP);						// then Aspect Ratio, one step on from its default
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) == Menus::Action::OptionsChanged && f.mMenus.options().mAspectRatio == Menus::DEFAULT_ASPECT_RATIO + 1);
}

HANATOKA_TEST(menus_configure_controls)
{
	Fixture f;
	openOptions(f);
	f.mMenus.mouseMoved(0, 0);
	f.mMenus.keyDown(Menus::KEY_LEFT);						// the Controls tab (Left from General, nothing focused)
	f.mMenus.frame(0.5f, f.mLayer);
	// Primary Attack's row (y 210): a click starts the capture, Q (0x51) becomes its first key, Ctrl its second
	f.mMenus.mouseMoved(400, 215);
	f.mMenus.leftClick();
	HANATOKA_CHECK(f.mMenus.keyDown(0x51) == Menus::Action::OptionsChanged);
	HANATOKA_CHECK((f.mMenus.options().mBindings[0][0] == std::array<int, 2> { 0x51, 17 }));
	// Backspace (not capturing) clears the focused row's first key, the old one shifting to second
	f.mMenus.keyDown(0x08);
	HANATOKA_CHECK((f.mMenus.options().mBindings[0][0] == std::array<int, 2> { -1, 0x51 }));
	HANATOKA_CHECK(Menus::keyName(-1) == "???" && Menus::keyName(0x51) == "Q" && Menus::keyName(200) == "Mouse 1"
		&& Menus::keyName(0x70) == "F1");
	// The gamepads' names by Button Labels (the face buttons by position)
	using Style = Menus::PadStyle;
	HANATOKA_CHECK(Menus::padName(Menus::PAD_A, Style::Xbox) == "A" && Menus::padName(Menus::PAD_A, Style::PlayStation) == "Cross"
		&& Menus::padName(Menus::PAD_A, Style::Nintendo) == "B" && Menus::padName(Menus::PAD_RT, Style::PlayStation) == "R2"
		&& Menus::padName(Menus::PAD_LEFT_STICK + 2, Style::Xbox) == "L Stick Up" && Menus::padName(-1, Style::Xbox) == "???");
}

HANATOKA_TEST(menus_gamepad)
{
	Fixture f;
	Menus::Options options = testOptions();
	options.mDevices = { "Pad", "Keyboard" };				// player 1 on the gamepad "Pad"
	f.mMenus.setPadNames({ "Pad" });
	f.mMenus.setOptions(options);
	f.mMenus.mouseMoved(400, 335);
	f.mMenus.leftClick();
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(0, 0);
	f.mMenus.keyDown(Menus::KEY_LEFT);						// the Controls tab (Left from General, nothing focused)
	f.mMenus.frame(0.5f, f.mLayer);
	// The d-pad's Down: the set first, again Primary Attack (past the cycler); A captures, RT binds it (a key doesn't)
	f.mMenus.mouseMoved(0, 0);
	f.mMenus.padDown(Menus::PAD_DOWN);
	f.mMenus.padDown(Menus::PAD_DOWN);
	f.mMenus.padDown(Menus::PAD_A);
	HANATOKA_CHECK(f.mMenus.keyDown(0x51) == Menus::Action::None);
	HANATOKA_CHECK(f.mMenus.padDown(Menus::PAD_RT) == Menus::Action::OptionsChanged);
	HANATOKA_CHECK((f.mMenus.options().mPadBindings[0][0] == std::array<int, 2> { Menus::PAD_RT, -1 }));
	HANATOKA_CHECK((f.mMenus.options().mBindings[0][0] == std::array<int, 2> { 17, 200 }));
	// Player 2 (the set's Right): the Device button (400, 520) Keyboard → Mouse & Keyboard (the mouse's buttons moved to
	// player 2's attacks) → past player 1's "Pad" → Keyboard
	f.mMenus.mouseMoved(400, 185);
	f.mMenus.keyDown(Menus::KEY_RIGHT);
	f.mMenus.mouseMoved(400, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::OptionsChanged);
	HANATOKA_CHECK(f.mMenus.options().mDevices[1] == "Mouse");
	HANATOKA_CHECK((f.mMenus.options().mBindings[0][0] == std::array<int, 2> { 17, -1 }));
	f.mMenus.leftClick();
	HANATOKA_CHECK(f.mMenus.options().mDevices[1] == "Keyboard");
	// RB: the next tab, General
	f.mMenus.padDown(Menus::PAD_RB);
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(300, 405);							// Sound Volume: the d-pad's Right a step up
	HANATOKA_CHECK(f.mMenus.padDown(Menus::PAD_RIGHT) == Menus::Action::OptionsChanged);
}

HANATOKA_TEST(menus_touchscreen_device)
{
	Fixture f;
	Menus::Options options = testOptions();
	options.mDevices = { "Mouse", "Keyboard" };
	f.mMenus.setOptions(options);
	f.mMenus.setDevicesPresent(true, true, true);
	f.mMenus.mouseMoved(400, 335);
	f.mMenus.leftClick();
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(0, 0);
	f.mMenus.keyDown(Menus::KEY_LEFT);						// the Controls tab
	f.mMenus.frame(0.5f, f.mLayer);
	// Device: Mouse & Keyboard → Touchscreen, its rows in the binding rows' place: Size (y 230) a step up, Edit Layout
	f.mMenus.mouseMoved(400, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::OptionsChanged);
	HANATOKA_CHECK(f.mMenus.options().mDevices[0] == Menus::DEVICE_TOUCH);
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(390, 235);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) == Menus::Action::OptionsChanged);
	HANATOKA_CHECK_EQUAL(f.mMenus.options().mTouchSize, 110);
	f.mMenus.mouseMoved(400, 300);
	f.mMenus.leftClick();
	HANATOKA_CHECK(f.mMenus.editingTouch());
	// The edit view: a place kept, Reset puts everything back, Escape returns to the page
	f.mMenus.setTouchOffset(1, { 5.0f, 5.0f });
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(340, 310);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::OptionsChanged);
	HANATOKA_CHECK_EQUAL(f.mMenus.options().mTouchSize, 100);
	HANATOKA_CHECK((f.mMenus.options().mTouchOffsets[1] == std::array<float, 2> {}));
	f.mMenus.keyDown(Menus::KEY_ESCAPE);
	HANATOKA_CHECK(!f.mMenus.editingTouch() && f.mMenus.isOpen());
	// Without a touchscreen it's kept while chosen, then not offered: Touchscreen → Keyboard
	f.mMenus.setDevicesPresent(true, true, false);
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(400, 530);
	f.mMenus.leftClick();
	HANATOKA_CHECK(f.mMenus.options().mDevices[0] == Menus::DEVICE_KEYBOARD);
	// A phone (no mouse or keyboard): Keyboard kept while chosen → Touchscreen, which stays (nothing else present); the
	// menus' cursor not drawn
	f.mMenus.setDevicesPresent(false, false, true);
	f.mMenus.leftClick();
	HANATOKA_CHECK(f.mMenus.options().mDevices[0] == Menus::DEVICE_TOUCH);
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.leftClick();
	HANATOKA_CHECK(f.mMenus.options().mDevices[0] == Menus::DEVICE_TOUCH);
	f.mLayer.clear();
	f.mMenus.frame(0.5f, f.mLayer);
	HANATOKA_CHECK(std::none_of(f.mLayer.quads().begin(), f.mLayer.quads().end(),
		[](const Quad2D& quad) { return quad.mTexture == HudTexture::Cursor1; }));
}

HANATOKA_TEST(menus_devices_in_use_fall_back_to_the_touchscreen)
{
	using Devices = std::array<std::string, 2>;
	const std::vector<std::string> pads = { "Pad" };
	// Everything present: as chosen; on a desktop without a touchscreen an unplugged pad stays chosen
	HANATOKA_CHECK((Menus::devicesInUse({ "Mouse", "Pad" }, true, true, true, pads) == Devices { "Mouse", "Pad" }));
	HANATOKA_CHECK((Menus::devicesInUse({ "Mouse", "Gone" }, true, true, false, pads) == Devices { "Mouse", "Gone" }));
	// A phone: the mouse unplugged → Touchscreen; both unplugged → player 1's, player 2 keeping its own
	HANATOKA_CHECK((Menus::devicesInUse({ "Mouse", "Pad" }, false, false, true, pads) == Devices { "Touchscreen", "Pad" }));
	HANATOKA_CHECK((Menus::devicesInUse({ "Mouse", "Keyboard" }, false, false, true, pads) == Devices { "Touchscreen", "Keyboard" }));
	// Player 2 chose it: player 1's unplugged device stays
	HANATOKA_CHECK((Menus::devicesInUse({ "Gone", "Touchscreen" }, false, false, true, pads) == Devices { "Gone", "Touchscreen" }));
}

HANATOKA_TEST(menus_options_tabs)
{
	Fixture f;
	openOptions(f);
	// Right with nothing focused: Enhancements; Button Labels (y 200) focused, Right its next value; LB back to General;
	// Escape leaves Options from any tab
	f.mMenus.mouseMoved(0, 0);
	f.mMenus.keyDown(Menus::KEY_RIGHT);
	f.mMenus.mouseMoved(390, 205);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) == Menus::Action::OptionsChanged);
	HANATOKA_CHECK(f.mMenus.options().mPadLabels == Menus::PadStyle::PlayStation);
	f.mMenus.padDown(Menus::PAD_LB);
	f.mMenus.mouseMoved(300, 405);							// General's Sound Volume
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) == Menus::Action::OptionsChanged);
	f.mMenus.keyDown(Menus::KEY_ESCAPE);
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(300, 405);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) != Menus::Action::OptionsChanged);
}

HANATOKA_TEST(menus_pause)
{
	Fixture f;
	f.mMenus.closeAll();
	f.mMenus.setOptions(testOptions());
	// Escape resumes; Restart (y 340) restarts; Options from a level keeps the display rows (Resolution can't take the
	// focus) but not the sliders
	f.mMenus.openPause();
	f.mMenus.frame(0.5f, f.mLayer);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_ESCAPE) == Menus::Action::Resume);
	HANATOKA_CHECK(!f.mMenus.isOpen());
	f.mMenus.openPause();
	f.mMenus.mouseMoved(400, 350);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::Restart);
	f.mMenus.openPause();
	f.mMenus.mouseMoved(400, 305);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None);	// Options
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(390, 225);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::None);
	f.mMenus.mouseMoved(300, 405);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RIGHT) == Menus::Action::OptionsChanged);
	// Back to the pause menu, Quit (y 385) to the main menu
	f.mMenus.keyDown(Menus::KEY_ESCAPE);
	f.mMenus.mouseMoved(400, 395);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::QuitToMenu);
}

HANATOKA_TEST(menus_rank)
{
	// 0x4145d0: the first threshold (0, 3, 7.5, 14, 22, 30) above the rating, else 6 (Elite)
	HANATOKA_CHECK(Menus::rank(0.0f) == 1);
	HANATOKA_CHECK(Menus::rank(3.0f) == 2);
	HANATOKA_CHECK(Menus::rank(21.9f) == 4 && Menus::rank(22.0f) == 5);
	HANATOKA_CHECK(Menus::rank(30.0f) == 6);
}

HANATOKA_TEST(menus_mission_complete)
{
	Fixture f;
	f.mMenus.closeAll();
	const Progress progress = startProgress();
	f.mMenus.setContent(&progress, levelNames(), {});
	Menus::MissionStats stats;
	stats.mKills = 3;
	stats.mEnemies = 4;
	stats.mStars = 2;
	stats.mStarsTotal = 5;
	stats.mRating = 8.0f;
	f.mMenus.openMissionComplete(stats);
	// The numbers by the menu's clock: none at 0.5 s, the three rows (y 220, 250, 280) by 2 s
	f.mLayer.clear();
	f.mMenus.frame(0.5f, f.mLayer);
	HANATOKA_CHECK(!hasText(f.mLayer, 220.0f));
	f.mLayer.clear();
	f.mMenus.frame(1.5f, f.mLayer);
	HANATOKA_CHECK(hasText(f.mLayer, 220.0f) && hasText(f.mLayer, 250.0f) && hasText(f.mLayer, 280.0f));
	// Escape stays; Choose Helicopter (400, 440) in its in-game form: Accept (right-aligned at 760) back
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_ESCAPE) == Menus::Action::None && f.mMenus.isOpen());
	f.mMenus.mouseMoved(400, 450);
	f.mMenus.leftClick();
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(740, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::None);
	// Next (680, 520) closes the menus
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(680, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::NextLevel);
	HANATOKA_CHECK(!f.mMenus.isOpen());
}

HANATOKA_TEST(menus_game_over)
{
	Fixture f;
	f.mMenus.closeAll();
	f.mMenus.openGameOver();
	f.mMenus.frame(0.5f, f.mLayer);
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_ESCAPE) == Menus::Action::None && f.mMenus.isOpen());
	f.mMenus.mouseMoved(250, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::GameEnded);
	f.mMenus.mouseMoved(550, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::Restart);
}

HANATOKA_TEST(menus_helicopter_preview)
{
	Fixture f;
	const Progress progress = startProgress();
	f.mMenus.setContent(&progress, levelNames(), { { "Green Viper", 0.75f, 400.0f } });
	f.mMenus.mouseMoved(400, 240);
	f.mMenus.leftClick();									// Start Game
	f.mMenus.frame(0.5f, f.mLayer);
	f.mMenus.mouseMoved(680, 530);
	f.mMenus.leftClick();									// Next: Choose Helicopter
	// Faded in, an open helicopter: the preview after the grid's records, pitched 5 sin(2 clock) + 100, turned
	// turn − 120; the turn on 60 a second
	f.mLayer.clear();
	f.mMenus.frame(0.5f, f.mLayer);
	const Menus::Preview first = f.mMenus.preview();
	HANATOKA_CHECK(first.mActive && first.mHelicopter == 0);
	HANATOKA_CHECK(first.mSplit > 0 && first.mSplit < f.mLayer.quads().size());
	HANATOKA_CHECK(f.mLayer.quads()[first.mSplit - 1].mTexture == HudTexture::Grid);
	HANATOKA_CHECK(std::abs(first.mAngles[0] - float(std::sin(1.0) * 5.0 + 100.0)) < 1e-4f);
	f.mLayer.clear();
	f.mMenus.frame(0.25f, f.mLayer);
	HANATOKA_CHECK(std::abs(f.mMenus.preview().mAngles[1] - first.mAngles[1] - 30.0f) < 1e-3f);
	// A locked one: no preview
	f.mMenus.mouseMoved(605, 290);
	f.mMenus.leftClick();
	f.mLayer.clear();
	f.mMenus.frame(0.1f, f.mLayer);
	HANATOKA_CHECK(!f.mMenus.preview().mActive);
}

namespace
{
	bool hasQuad(const Layer2D& layer, HudTexture texture, float x, float y)
	{
		const auto& quads = layer.quads();
		return std::any_of(quads.begin(), quads.end(), [&](const Quad2D& q) { return q.mTexture == texture && q.mX == x && q.mY == y; });
	}

	// The executable's text as a test makes it: level 1's start talks (two lines), the rest none; two pages
	Menus::ExecutableText testText()
	{
		Menus::ExecutableText text;
		text.mTalk.resize(36);
		text.mTalk[2] = { { 0, "Hi\nyo" }, { 1, "Ok" } };
		text.mPages = { { "T0", { "a", " ", "b" } }, { "T1", { "{c}" } } };
		return text;
	}
}

HANATOKA_TEST(menus_radio_talk_types_holds_and_closes)
{
	Fixture f;
	f.mMenus.setExecutableText(testText());
	HANATOKA_CHECK(!f.mMenus.openTalk(1, true));			// none at level 1's end
	HANATOKA_CHECK(!f.mMenus.openTalk(0, false));
	HANATOKA_CHECK(f.mMenus.openTalk(1, false));
	// The panel fades in (a quarter of a second), then Snake's portrait and the first character after 0.05 s
	f.mMenus.frame(0.25f, f.mLayer);
	f.mLayer.clear();
	f.mMenus.frame(0.06f, f.mLayer);
	HANATOKA_CHECK(hasQuad(f.mLayer, HudTexture::Portraits, 120.0f, 420.0f));
	HANATOKA_CHECK(hasQuad(f.mLayer, HudTexture::Font, 220.0f, 430.0f));
	HANATOKA_CHECK(!hasQuad(f.mLayer, HudTexture::Font, 220.0f, 450.0f));
	// Return shows the whole line: its second row 20 lower (the '\n' leading it, as the original draws it)
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::None);
	f.mLayer.clear();
	f.mMenus.frame(0.0f, f.mLayer);
	HANATOKA_CHECK(hasQuad(f.mLayer, HudTexture::Font, 220.0f, 450.0f));
	// Return again ends the hold: the next line (no rows yet); then the same twice more, and the panel fades out
	f.mMenus.keyDown(Menus::KEY_RETURN);
	f.mMenus.frame(0.0f, f.mLayer);
	f.mMenus.keyDown(' ');
	f.mMenus.keyDown(Menus::MOUSE_LEFT);
	HANATOKA_CHECK(f.mMenus.frame(0.0f, f.mLayer) == Menus::Action::None);
	HANATOKA_CHECK(f.mMenus.frame(0.25f, f.mLayer) == Menus::Action::None);
	HANATOKA_CHECK(f.mMenus.frame(0.0f, f.mLayer) == Menus::Action::BriefingClosed);
	HANATOKA_CHECK(f.mMenus.isOpen());						// the main menu under it
}

HANATOKA_TEST(menus_information_pages)
{
	Fixture f;
	// With the pages the main menu has Information at 365, Credits and Quit back at 410 and 455
	f.mMenus.setExecutableText(testText());
	f.mMenus.openMain();
	f.mLayer.clear();
	f.mMenus.frame(0.25f, f.mLayer);
	HANATOKA_CHECK(nullptr != leftCap(f.mLayer, 365.0f) && nullptr != leftCap(f.mLayer, 455.0f));
	f.mMenus.mouseMoved(400, 380);
	f.mMenus.leftClick();
	// The first page's title at (60, 120), its lines from (60, 184) 18 apart; the pad's Right: the second's lines at x 140
	// with page 1's pictures; Page Down nothing; Right round to the first again, Left back to the second
	f.mLayer.clear();
	f.mMenus.frame(0.5f, f.mLayer);
	HANATOKA_CHECK(hasQuad(f.mLayer, HudTexture::Font, 60.0f, 120.0f) && hasQuad(f.mLayer, HudTexture::Font, 60.0f, 220.0f));
	f.mMenus.padDown(Menus::PAD_RIGHT);
	f.mMenus.keyDown(Menus::KEY_PAGE_DOWN);
	f.mLayer.clear();
	f.mMenus.frame(0.0f, f.mLayer);
	HANATOKA_CHECK(hasQuad(f.mLayer, HudTexture::Font, 140.0f, 184.0f) && hasQuad(f.mLayer, HudTexture::Weapons, 60.0f, 194.0f));
	f.mMenus.keyDown(Menus::KEY_RIGHT);
	f.mMenus.keyDown(Menus::KEY_LEFT);
	f.mLayer.clear();
	f.mMenus.frame(0.0f, f.mLayer);
	HANATOKA_CHECK(hasQuad(f.mLayer, HudTexture::Weapons, 60.0f, 194.0f));
	// Back (50, 520) pops to the main menu
	f.mMenus.mouseMoved(80, 530);
	f.mMenus.leftClick();
	f.mLayer.clear();
	f.mMenus.frame(0.25f, f.mLayer);
	HANATOKA_CHECK(nullptr != leftCap(f.mLayer, 455.0f));
}

HANATOKA_TEST(menus_game_done)
{
	Fixture f;
	Menus::ExecutableText text = testText();
	text.mGameDone = { "Ab", " " };
	f.mMenus.setExecutableText(text);
	f.mMenus.closeAll();
	f.mMenus.openGameDone({});
	// 1 s: only the black fill; 3.95 s: the panels fading in, Continue and the text not drawn yet
	f.mMenus.frame(1.0f, f.mLayer);
	HANATOKA_CHECK(!hasQuad(f.mLayer, HudTexture::GameDone11, 0.0f, 80.0f));
	f.mLayer.clear();
	f.mMenus.frame(2.95f, f.mLayer);
	HANATOKA_CHECK(hasQuad(f.mLayer, HudTexture::GameDone11, 0.0f, 80.0f) && hasQuad(f.mLayer, HudTexture::GameDone32, 534.0f, 347.0f));
	HANATOKA_CHECK(std::none_of(f.mLayer.quads().begin(), f.mLayer.quads().end(), [](const Quad2D& q) { return q.mTexture == HudTexture::Font; }));
	// From 4 s the first line typed from where the whole line, centred, starts: "A" at once (8 a second), all of it past 0.25 s
	const float x = float(400 - textWidth("Ab") / 2);
	const auto glyphsAt = [&](float y)
	{
		const auto& quads = f.mLayer.quads();
		return std::count_if(quads.begin(), quads.end(), [&](const Quad2D& q) { return q.mTexture == HudTexture::Font && q.mY == y; });
	};
	f.mLayer.clear();
	f.mMenus.frame(0.1f, f.mLayer);
	HANATOKA_CHECK(hasQuad(f.mLayer, HudTexture::Font, x, 160.0f) && glyphsAt(160.0f) == 1);
	f.mLayer.clear();
	f.mMenus.frame(0.2f, f.mLayer);
	HANATOKA_CHECK(glyphsAt(160.0f) == 2);
	// Escape is ignored; Continue (400, 520) ends the game (the main menu, the top scores' check)
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_ESCAPE) == Menus::Action::None && f.mMenus.isOpen());
	f.mMenus.mouseMoved(400, 530);
	HANATOKA_CHECK(f.mMenus.leftClick() == Menus::Action::GameEnded);
}

HANATOKA_TEST(menus_tutorial_hint)
{
	// ShowTutorialHint (0x42dd20 / 0x42dc10): three lines at '^', the panel max(w + 40, 360) × max(18 × 3 + 60, 160)
	// centred (y 220), the lines centred in it from 220 + (160 − 54) / 2 = 273, 18 apart; Return closes it
	Fixture f;
	f.mMenus.closeAll();
	f.mMenus.openHint("Pick up the {?} items^for tips.^Good luck!");
	f.mMenus.frame(0.5f, f.mLayer);
	HANATOKA_CHECK(hasText(f.mLayer, 273.0f) && hasText(f.mLayer, 291.0f) && hasText(f.mLayer, 309.0f));
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::HintClosed);
	HANATOKA_CHECK(!f.mMenus.isOpen());
	// AirStrike 3D's (0x42c000 / 0x42bd40): the box at 0x50 widening for 0.3 s, Ok hidden meanwhile; its Ok a picture
	FileSystem files;
	Sound sound{ files };
	Menus menus{ sound, MenuLook::AirStrike3D };
	Layer2D layer;
	menus.openHint("One line");
	menus.frame(0.15f, layer);
	const auto picture = [&]() { return std::any_of(layer.quads().begin(), layer.quads().end(),
		[](const Quad2D& q) { return q.mTexture == HudTexture::ApplyOk1; }); };
	HANATOKA_CHECK(!picture());
	layer.clear();
	menus.frame(0.2f, layer);
	HANATOKA_CHECK(picture() && hasText(layer, 240.0f));			// the box 160 high at y 220, the line 20 below
	HANATOKA_CHECK(menus.keyDown(' ') == Menus::Action::HintClosed);
}

HANATOKA_TEST(menus_name_entry)
{
	Fixture f;
	f.mMenus.closeAll();
	f.mMenus.openNameEntry();
	f.mMenus.frame(0.5f, f.mLayer);
	// Typed characters at the cursor; Left, Insert (overwrite), Backspace, Home, Delete; Escape ignored
	for (char c : std::string_view("Pilot"))
		f.mMenus.charTyped(c);
	f.mMenus.keyDown(Menus::KEY_LEFT);
	f.mMenus.charTyped('x');							// Pilox|t
	f.mMenus.keyDown(0x2d);
	f.mMenus.charTyped('!');							// Pilox!| (overwrote t)
	f.mMenus.keyDown(0x08);							// Pilox
	f.mMenus.keyDown(Menus::KEY_HOME);
	f.mMenus.keyDown(0x2e);							// ilox
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_ESCAPE) == Menus::Action::None && f.mMenus.isOpen());
	HANATOKA_CHECK(f.mMenus.enteredName() == "ilox");
	// Return in the field pops it with the name
	HANATOKA_CHECK(f.mMenus.keyDown(Menus::KEY_RETURN) == Menus::Action::NameEntered);
	HANATOKA_CHECK(!f.mMenus.isOpen() && f.mMenus.enteredName() == "ilox");
}

HANATOKA_TEST(progress_top_scores)
{
	// 0x414610 / 0x4146c0: the place before the first score not above it; 15 kept
	Progress progress;
	for (int i = 0; i < 15; ++i)
		progress.mScores.push_back({ "x", 1000 - i * 10, 1 });
	HANATOKA_CHECK(progress.scorePlace(2000) == 0 && progress.scorePlace(990) == 1 && progress.scorePlace(5) == 15);
	progress.insertScore({ "new", 995, 3 });
	HANATOKA_CHECK(progress.mScores.size() == 15 && progress.mScores[1].mName == "new" && progress.mScores[14].mScore == 870);
	progress.insertScore({ "low", 1, 1 });
	HANATOKA_CHECK(progress.mScores.size() == 15 && progress.mScores[14].mName != "low");
}

HANATOKA_TEST(menus_gulf_thunder_look)
{
	// Gulf Thunder's look (0x429b00, 0x422950, 0x4252f0): the backdrop first, its band of lines at (0, 100) 800 × 440;
	// Start Game 180 wide centred at 400 on row 250, its caps 17 and 51 wide from interface_gulf.tga
	FileSystem files;
	Sound sound{ files };
	Menus menus{ sound, MenuLook::GulfThunder };
	Layer2D layer;
	menus.openMain();
	menus.frame(0.25f, layer);
	const auto has = [&layer](HudTexture texture, float x, float y, float width, float u) {
		return std::any_of(layer.quads().begin(), layer.quads().end(), [&](const Quad2D& quad) {
			return quad.mTexture == texture && quad.mX == x && quad.mY == y && quad.mWidth == width
				&& (u < 0.0f || std::abs(quad.mTexRect[0] - u) < 0.001f); });
	};
	HANATOKA_CHECK(!layer.quads().empty() && layer.quads()[2].mTexture == HudTexture::LinesGulf);
	HANATOKA_CHECK(has(HudTexture::LinesGulf, 0.0f, 100.0f, 800.0f, -1.0f));
	HANATOKA_CHECK(has(HudTexture::InterfaceGulf, 310.0f, 250.0f, 17.0f, 9.0f));
	HANATOKA_CHECK(has(HudTexture::InterfaceGulf, 439.0f, 250.0f, 51.0f, 102.0f));
	HANATOKA_CHECK(!has(HudTexture::Interface, 310.0f, 250.0f, 23.0f, 18.0f));
	// Top Scores (row 295): its panel at (120, 170) 560 × 318, the top's corner at (117, 145) 67 wide from texel
	// (4, 181), the title's tab from (137, 113)
	menus.mouseMoved(400, 310);
	menus.leftClick();
	layer.clear();
	menus.frame(1.0f, layer);
	HANATOKA_CHECK(has(HudTexture::InterfaceGulf, 117.0f, 145.0f, 67.0f, 4.0f / 256.0f));
	HANATOKA_CHECK(has(HudTexture::InterfaceGulf, 137.0f, 113.0f, 45.0f, 4.0f / 256.0f));
}

HANATOKA_TEST(menus_airstrike3d_look)
{
	// AirStrike 3D's main menu (0x4272a0): the black bars first, the corner.tga lines; the banner's view after them on the
	// top 200 pixels; the five strips of mmenu_1.tga at x 240 from y 250, Top Scores' (283) with mmenu_2.tga added once
	// the mouse focuses it, in the pulse's grey (clock 0.25: sin(π / 2), white)
	FileSystem files;
	Sound sound{ files };
	Menus menus{ sound, MenuLook::AirStrike3D };
	Layer2D layer;
	menus.openMain();
	menus.mouseMoved(400, 290);
	menus.frame(0.25f, layer);
	const std::vector<Quad2D>& quads = layer.quads();
	const auto find = [&quads](HudTexture texture, float y) {
		return std::find_if(quads.begin(), quads.end(), [&](const Quad2D& q) { return q.mTexture == texture && q.mY == y; });
	};
	HANATOKA_CHECK(quads.size() >= 2 && quads[0].mTexture == HudTexture::None && quads[0].mHeight == 100.0f
		&& quads[1].mY == 500.0f);
	HANATOKA_CHECK(find(HudTexture::Corner, 487.0f) != quads.end() && find(HudTexture::Corner, 97.0f) != quads.end());
	const Menus::Preview& preview = menus.preview();
	HANATOKA_CHECK(preview.mActive && preview.mObject == "banner" && preview.mSplit == 6);
	HANATOKA_CHECK(preview.mViewport[1] == 0 && preview.mViewport[3] == 200 && preview.mPosition[0] == -34.0f);
	HANATOKA_CHECK(std::abs(preview.mAngles[0] - float(std::sin(0.25) * 7.0 + 95.0)) < 0.001f);
	const auto start = find(HudTexture::MainMenu1, 250.0f);
	HANATOKA_CHECK(start != quads.end() && start->mX == 240.0f && start->mWidth == 320.0f && start->mHeight == 33.0f
		&& start->mTexRect[1] == 0.8711f);
	const auto glow = find(HudTexture::MainMenu2, 283.0f);
	HANATOKA_CHECK(glow != quads.end() && glow->mBlend == BlendMode::Add && glow->mColor[0] == 1.0f);
	HANATOKA_CHECK(find(HudTexture::MainMenu2, 250.0f) == quads.end());
	// Exit (row 388): the quit confirmation, its box and YES / NO halves of yesno_1.tga; NO back to the main menu
	menus.mouseMoved(400, 400);
	HANATOKA_CHECK(menus.leftClick() == Menus::Action::None);
	layer.clear();
	menus.frame(0.1f, layer);
	HANATOKA_CHECK(find(HudTexture::YesNo1, 320.0f) != quads.end() && !menus.preview().mActive);
	menus.mouseMoved(500, 340);
	menus.leftClick();
	layer.clear();
	menus.frame(0.1f, layer);
	HANATOKA_CHECK(find(HudTexture::MainMenu1, 250.0f) != quads.end());
	// Options (row 318): its General tab under the Options header; the pause menu's Quit Game goes back to the main menu
	menus.mouseMoved(400, 330);
	HANATOKA_CHECK(menus.leftClick() == Menus::Action::None);
	layer.clear();
	menus.frame(0.1f, layer);
	HANATOKA_CHECK(find(HudTexture::OptionsHeader0, 63.0f) != quads.end());
	menus.openPause();
	menus.mouseMoved(400, 350);
	HANATOKA_CHECK(menus.leftClick() == Menus::Action::QuitToMenu);
}

HANATOKA_TEST(menus_airstrike3d_more_menus)
{
	// AirStrike 3D's Top Scores (0x429d00 / 0x429870: the header, the table 40 higher than II's), the information
	// (0x4263b0 / 0x426060: the title at y 80, the lines from 144, Right on to the last page, the credits), the name entry
	// (0x427c00 / 0x4279e0: Ok a picture) and Options (II's tabs in its box: the slider's slidebutt_1, Apply hidden until a
	// display row changes, Configure Controls under its own header)
	FileSystem files;
	Sound sound{ files };
	Menus menus{ sound, MenuLook::AirStrike3D };
	Progress progress;
	progress.mScores = { { "Divo Master", 50000, 6 } };
	menus.setContent(&progress, {}, {});
	Menus::ExecutableText text;
	text.mPages = { { "THE STORY (Page 1 of 2)", { "line" } }, { "PRIMARY WEAPONS", { "{Machine Gun}" } } };
	menus.setExecutableText(text);
	Layer2D layer;
	const std::vector<Quad2D>& quads = layer.quads();
	const auto find = [&quads](HudTexture texture, float x, float y) {
		return std::find_if(quads.begin(), quads.end(), [&](const Quad2D& q) { return q.mTexture == texture && q.mX == x && q.mY == y; });
	};
	menus.openMain();
	menus.mouseMoved(400, 290);
	menus.leftClick();									// Top Scores
	menus.frame(0.1f, layer);
	HANATOKA_CHECK(find(HudTexture::TopScores2, 225.0f, 63.0f) != quads.end() && find(HudTexture::Back1, 50.0f, 450.0f) != quads.end());
	HANATOKA_CHECK(hasText(layer, 142.0f) && hasText(layer, 164.0f) && !hasText(layer, 182.0f));
	menus.keyDown(Menus::KEY_ESCAPE);

	menus.mouseMoved(400, 360);
	menus.leftClick();									// Information: two pages and the credits
	layer.clear();
	menus.frame(0.1f, layer);
	HANATOKA_CHECK(hasText(layer, 80.0f) && hasText(layer, 144.0f) && hasText(layer, 440.0f) && hasText(layer, 460.0f));
	menus.keyDown(Menus::KEY_RIGHT);
	menus.keyDown(Menus::KEY_RIGHT);
	layer.clear();
	menus.frame(0.1f, layer);
	HANATOKA_CHECK(!hasText(layer, 80.0f) && hasText(layer, 144.0f) && hasText(layer, 180.0f));	// "CREDITS", "PROGRAMMING"
	menus.keyDown(Menus::KEY_ESCAPE);

	menus.openNameEntry();
	menus.charTyped('A');
	layer.clear();
	menus.frame(0.1f, layer);
	HANATOKA_CHECK(find(HudTexture::ApplyOk1, 350.0f, 320.0f) != quads.end() && hasText(layer, 240.0f));
	menus.mouseMoved(400, 350);
	HANATOKA_CHECK(menus.leftClick() == Menus::Action::NameEntered && menus.enteredName() == "A");

	menus.openMain();
	menus.mouseMoved(400, 330);
	menus.leftClick();									// Options
	layer.clear();
	menus.frame(0.1f, layer);
	// (Brightness 0.6, its row the eighth (y 340 − 25): the knob at x + int(6 × 12.8))
	HANATOKA_CHECK(find(HudTexture::SlideButton1, 476.0f, 305.0f) != quads.end() && find(HudTexture::Slider, 408.0f, 313.0f) != quads.end());
	HANATOKA_CHECK(find(HudTexture::ApplyOk1, 600.0f, 450.0f) == quads.end());
	for (int i = 0; i < 5; ++i)
		menus.keyDown(Menus::KEY_DOWN);					// Fullscreen focused, Right: On, Apply shown
	menus.keyDown(Menus::KEY_RIGHT);
	layer.clear();
	menus.frame(0.1f, layer);
	HANATOKA_CHECK(find(HudTexture::ApplyOk1, 600.0f, 450.0f) != quads.end());
	menus.keyDown(Menus::KEY_PAGE_UP);					// the Controls tab: still the Options header (user decision)
	layer.clear();
	menus.frame(0.1f, layer);
	HANATOKA_CHECK(find(HudTexture::OptionsHeader0, 272.0f, 63.0f) != quads.end() && hasText(layer, 170.0f));
	HANATOKA_CHECK(find(HudTexture::ControlsHeader0, 242.0f, 63.0f) == quads.end());
}

HANATOKA_TEST(menus_airstrike3d_start_game)
{
	// AirStrike 3D's start-game menu (0x428db0): the header, the mission list (the first selected, on its dark red fill),
	// the helicopters' grid (p_apache's border, the locked icons grey); a locked cell ignores the click, an open one is
	// chosen; in co-op the clicks go to player 1 then player 2 ("P1" / "P2"); Start starts with the choices
	FileSystem files;
	Sound sound{ files };
	Menus menus{ sound, MenuLook::AirStrike3D };
	Progress progress;
	for (int level = 1; level <= 20; ++level)
		progress.mLevels.push_back({ "mission" + std::to_string(level), level <= 2 });
	for (int helicopter = 0; helicopter < 10; ++helicopter)
		progress.mHelicopters.push_back({ "p_" + std::to_string(helicopter), helicopter < 2 });
	std::vector<std::string> names;
	for (int level = 1; level <= 20; ++level)
		names.push_back("Mission " + std::to_string(level));
	menus.setContent(&progress, names, {});
	Layer2D layer;
	menus.openMain();
	menus.mouseMoved(400, 260);
	HANATOKA_CHECK(menus.leftClick() == Menus::Action::None);
	menus.mouseMoved(0, 0);
	menus.frame(0.25f, layer);
	const std::vector<Quad2D>& quads = layer.quads();
	const auto find = [&quads](HudTexture texture, float x, float y) {
		return std::find_if(quads.begin(), quads.end(), [&](const Quad2D& q) { return q.mTexture == texture && q.mX == x && q.mY == y; });
	};
	HANATOKA_CHECK(find(HudTexture::StartHeader0, 210.0f, 63.0f) != quads.end());
	const auto fill = find(HudTexture::None, 299.0f, 164.0f);
	HANATOKA_CHECK(fill != quads.end() && fill->mWidth == 390.0f && std::abs(fill->mColor[0] - 96.0f / 255.0f) < 0.001f);
	HANATOKA_CHECK(find(HudTexture::Scroller1, 693.0f, 160.0f) != quads.end() && find(HudTexture::Scroller1, 693.0f, 234.0f) != quads.end());
	HANATOKA_CHECK(find(HudTexture::IconBorder, 220.0f, 300.0f) != quads.end());
	const auto locked = find(HudTexture::Icons1, 347.0f, 304.0f);
	HANATOKA_CHECK(locked != quads.end() && std::abs(locked->mColor[0] - 64.0f / 255.0f) < 0.001f);
	HANATOKA_CHECK(find(HudTexture::Icons3, 512.0f, 376.0f) != quads.end());

	menus.mouseMoved(400, 330);								// p_2, locked
	menus.leftClick();
	HANATOKA_CHECK(menus.choices().mHelicopters[0] == 0);
	menus.mouseMoved(330, 330);								// p_1
	menus.leftClick();
	HANATOKA_CHECK(menus.choices().mHelicopters[0] == 1);
	menus.mouseMoved(100, 230);								// Game mode: 2 Players
	menus.leftClick();
	HANATOKA_CHECK(menus.choices().mCoop);
	menus.mouseMoved(250, 330);								// p_0: player 1's, then player 2's
	menus.leftClick();
	menus.mouseMoved(330, 330);
	menus.leftClick();
	HANATOKA_CHECK(menus.choices().mHelicopters[0] == 0 && menus.choices().mHelicopters[1] == 1);
	layer.clear();
	menus.frame(0.1f, layer);
	HANATOKA_CHECK(find(HudTexture::FontAlpha, 227.0f, 352.0f) != quads.end() && find(HudTexture::FontAlpha, 331.0f, 352.0f) != quads.end());
	menus.mouseMoved(600, 200);								// Mission 2
	menus.leftClick();
	menus.mouseMoved(650, 480);								// Start
	HANATOKA_CHECK(menus.leftClick() == Menus::Action::StartGame);
	HANATOKA_CHECK(menus.choices().mLevel == 1 && menus.choices().mDifficulty == 2 && menus.choices().mCoop);
}

HANATOKA_TEST(menus_airstrike3d_end_menus)
{
	// AirStrike 3D's Mission Complete (0x423e50 / 0x423a10): the title, the numbers' box darkening and the first row past
	// 1 s, Continue the next level; Game Over (0x424f50 / 0x424d20): the red multiplied over the scene, the buttons
	// hidden until 2 s, then Restart; the game's end (0x424ba0 / 0x424750): the numbers lower, the text typed, Continue
	FileSystem files;
	Sound sound{ files };
	Menus menus{ sound, MenuLook::AirStrike3D };
	Menus::ExecutableText text;
	text.mGameDone = { "Congratulations!", " " };
	menus.setExecutableText(text);
	Layer2D layer;
	const std::vector<Quad2D>& quads = layer.quads();
	const auto find = [&quads](HudTexture texture, float x, float y) {
		return std::find_if(quads.begin(), quads.end(), [&](const Quad2D& q) { return q.mTexture == texture && q.mX == x && q.mY == y; });
	};
	Menus::MissionStats stats;
	stats.mKills = 30;
	stats.mEnemies = 40;
	stats.mStars = 7;
	stats.mStarsTotal = 10;
	menus.openMissionComplete(stats);
	menus.frame(1.5f, layer);
	HANATOKA_CHECK(find(HudTexture::MissionComplete1, 124.0f, 64.0f) != quads.end() && find(HudTexture::MissionComplete2, 369.0f, 64.0f) != quads.end());
	const auto box = find(HudTexture::None, 210.0f, 156.0f);
	HANATOKA_CHECK(box != quads.end() && box->mWidth == 380.0f && std::abs(box->mColor[3] - 80.0f / 255.0f) < 0.001f);
	HANATOKA_CHECK(hasText(layer, 176.0f) && hasText(layer, 206.0f) && !hasText(layer, 236.0f));
	HANATOKA_CHECK(find(HudTexture::IconBorder, 220.0f, 300.0f) != quads.end());
	menus.mouseMoved(600, 500);
	HANATOKA_CHECK(menus.leftClick() == Menus::Action::NextLevel);

	menus.openGameOver();
	layer.clear();
	menus.frame(0.5f, layer);
	HANATOKA_CHECK(!quads.empty() && quads[0].mBlend == BlendMode::Filter && std::abs(quads[0].mColor[1] - 223.0f / 255.0f) < 0.001f);
	HANATOKA_CHECK(find(HudTexture::GameOver3, 230.0f, 200.0f) != quads.end() && find(HudTexture::Restart1, 130.0f, 450.0f) == quads.end());
	menus.mouseMoved(200, 480);
	HANATOKA_CHECK(menus.leftClick() == Menus::Action::None);
	layer.clear();
	menus.frame(2.0f, layer);
	HANATOKA_CHECK(find(HudTexture::Restart1, 130.0f, 450.0f) != quads.end());
	menus.mouseMoved(201, 480);
	HANATOKA_CHECK(menus.leftClick() == Menus::Action::Restart);

	menus.openGameDone(stats);
	layer.clear();
	menus.frame(1.0f, layer);
	menus.frame(0.3f, layer);
	HANATOKA_CHECK(find(HudTexture::None, 210.0f, 296.0f) != quads.end() && hasText(layer, 160.0f) && hasText(layer, 316.0f));
	menus.mouseMoved(400, 500);
	HANATOKA_CHECK(menus.leftClick() == Menus::Action::GameEnded);
}

HANATOKA_TEST(menus_airstrike3d_start_keys)
{
	// (Hanatoka's, user decision 2026-10-25) the start-game menu's sections by Tab / LB / RB: the missions first (Down the
	// next open one), the helicopters (the arrows, locked cells skipped), Difficulty / Game mode (Down Game mode, Right
	// 2 Players); in co-op player 2's keyboard bindings and player 2's gamepad move only player 2's helicopter; the
	// marks' "P1" / "P2"; Return starts
	FileSystem files;
	Sound sound{ files };
	Menus menus{ sound, MenuLook::AirStrike3D };
	Progress progress;
	for (int level = 1; level <= 20; ++level)
		progress.mLevels.push_back({ "mission" + std::to_string(level), level <= 2 });
	for (int helicopter = 0; helicopter < 10; ++helicopter)
		progress.mHelicopters.push_back({ "p_" + std::to_string(helicopter), helicopter < 2 || helicopter == 6 });
	std::vector<std::string> names(20, "Mission");
	menus.setContent(&progress, names, {});
	Menus::Options options;
	options.mDevices = { "Mouse", "Keyboard" };
	options.mBindings[1][9] = { 'H', -1 };					// player 2's Move Right
	menus.setOptions(options);
	menus.openMain();
	menus.mouseMoved(400, 260);
	menus.leftClick();
	menus.mouseMoved(0, 0);

	menus.keyDown(Menus::KEY_DOWN);							// the missions: Mission 2
	menus.keyDown(Menus::KEY_TAB);							// the helicopters
	menus.keyDown(Menus::KEY_RIGHT);
	HANATOKA_CHECK(menus.choices().mHelicopters[0] == 1);
	menus.keyDown(Menus::KEY_RIGHT);						// 2 … 4 locked: stays
	HANATOKA_CHECK(menus.choices().mHelicopters[0] == 1);
	menus.keyDown(Menus::KEY_DOWN);							// the open one nearest below: 6
	HANATOKA_CHECK(menus.choices().mHelicopters[0] == 6);
	menus.keyDown(Menus::KEY_UP);
	HANATOKA_CHECK(menus.choices().mHelicopters[0] == 1);
	menus.keyDown(Menus::KEY_TAB);							// Difficulty / Game mode
	menus.keyDown(Menus::KEY_DOWN);
	menus.keyDown(Menus::KEY_RIGHT);
	HANATOKA_CHECK(menus.choices().mCoop);

	menus.keyDown('H');										// player 2's keyboard
	HANATOKA_CHECK(menus.choices().mHelicopters[1] == 1 && menus.choices().mHelicopters[0] == 1);
	options.mDevices = { "Mouse", "Pad X" };
	menus.setOptions(options);
	menus.padDown(Menus::PAD_LEFT, "Pad X");				// player 2's gamepad
	HANATOKA_CHECK(menus.choices().mHelicopters[1] == 0 && menus.choices().mHelicopters[0] == 1);
	menus.padDown(Menus::PAD_RB, "Pad Y");					// another pad: player 1's, to the missions
	Layer2D layer;
	menus.frame(0.25f, layer);
	const auto has = [&layer](float x, float y) {
		return std::any_of(layer.quads().begin(), layer.quads().end(), [&](const Quad2D& q) {
			return q.mTexture == HudTexture::FontAlpha && q.mX == x && q.mY == y; });
	};
	HANATOKA_CHECK(has(293.0f, 270.0f));					// P1 in the missions' box
	HANATOKA_CHECK(has(float(197 + 404 - 4 - textWidth("P2")), 464.0f));	// P2 in the helicopters'
	HANATOKA_CHECK(menus.keyDown(Menus::KEY_RETURN) == Menus::Action::StartGame);
	HANATOKA_CHECK(menus.choices().mLevel == 1 && menus.choices().mCoop);
}

HANATOKA_TEST(menus_executable_text_survives_dataexe_entries)
{
	// The setup's dataexe.bin keeps the executable's text as entries: back as it was, the empty talk lists included
	Menus::ExecutableText text;
	text.mTalk = { { { 0, "Snake here." }, { 1, "Roger." } }, {}, { { 1, "Done." } }, {} };
	text.mPages = { { "WEAPONS", { "Line one", " ", "Line three" } }, { "ITEMS", {} } };
	text.mGameDone = { "Congratulations!", " " };
	const Menus::ExecutableText back = Menus::ExecutableText::fromEntries(text.toEntries());
	HANATOKA_CHECK_EQUAL(back.mTalk.size(), size_t(4));
	HANATOKA_CHECK_EQUAL(back.mTalk[0].size(), size_t(2));
	HANATOKA_CHECK_EQUAL(back.mTalk[0][1].mSpeaker, 1);
	HANATOKA_CHECK_EQUAL(back.mTalk[2][0].mText, std::string("Done."));
	HANATOKA_CHECK(back.mTalk[3].empty());
	HANATOKA_CHECK_EQUAL(back.mPages.size(), size_t(2));
	HANATOKA_CHECK_EQUAL(back.mPages[0].mLines[2], std::string("Line three"));
	HANATOKA_CHECK_EQUAL(back.mPages[1].mTitle, std::string("ITEMS"));
	HANATOKA_CHECK_EQUAL(back.mGameDone.size(), size_t(2));
	HANATOKA_CHECK(Menus::ExecutableText::fromEntries({ { "pages/99999/title", "x" }, { "odd", "y" } }).mPages.empty());
}

HANATOKA_TEST(menus_options_survive_settings_round_trip)
{
	// An empty "Game" section gives config.ini's defaults
	Menus::Options defaults;
	Menus::readOptions(JsonValue::makeObject(), defaults);
	HANATOKA_CHECK_EQUAL(defaults.mCamera, 1);
	HANATOKA_CHECK_EQUAL(defaults.mBindings[0][0][0], 17);
	HANATOKA_CHECK_EQUAL(defaults.mPadBindings[1][0][0], Menus::PAD_RT);
	HANATOKA_CHECK_EQUAL(defaults.mDevices[0], std::string(Menus::DEVICE_MOUSE));
	HANATOKA_CHECK(defaults.mMirroredPanels);
	HANATOKA_CHECK_EQUAL(defaults.mAspectRatio, Menus::DEFAULT_ASPECT_RATIO);

	// Every value off its default, written, through settings.json's text, and read back
	Menus::Options options = defaults;
	options.mBrightness = 0.25f;
	options.mSfxVolume = 0.75f;
	options.mMusicVolume = 0.0f;
	options.mSound3D = true;
	options.mCamera = 3;
	options.mTextureFilter = 2;
	options.mRenderScale = 70;
	options.mAspectRatio = 2;
	options.mSystemCursor = true;
	options.mShowFps = true;
	options.mBindings[0][3] = { 65, -1 };
	options.mBindings[1][9] = { -1, 202 };
	options.mPadBindings[0][4] = { Menus::PAD_Y, -1 };
	options.mPadBindings[1][6] = { Menus::PAD_RIGHT_STICK + 2, Menus::PAD_UP };
	options.mPadLabels = Menus::PadStyle::Nintendo;
	options.mDevices = { "Keyboard", "Xbox Controller" };
	options.mTriggerFire = 3;
	options.mMirroredPanels = false;
	options.mAnalogMovement = true;
	options.mMouseMovement = 1;
	options.mWeaponSwitchPress = true;
	options.mTouchSize = 130;
	options.mTouchOpacity = 40;
	options.mTouchOffsets[1] = { -20.5f, 12.0f };
	JsonValue game = JsonValue::makeObject();
	Menus::writeOptions(options, game);
	JsonValue parsed;
	HANATOKA_CHECK(json::parse(json::write(game), parsed));
	Menus::Options back;
	Menus::readOptions(parsed, back);
	HANATOKA_CHECK_EQUAL(back.mBrightness, 0.25f);
	HANATOKA_CHECK_EQUAL(back.mSfxVolume, 0.75f);
	HANATOKA_CHECK_EQUAL(back.mMusicVolume, 0.0f);
	HANATOKA_CHECK(back.mSound3D && back.mSystemCursor && back.mShowFps);
	HANATOKA_CHECK_EQUAL(back.mCamera, 3);
	HANATOKA_CHECK_EQUAL(back.mTextureFilter, 2);
	HANATOKA_CHECK_EQUAL(back.mRenderScale, 70);
	HANATOKA_CHECK_EQUAL(back.mAspectRatio, 2);
	HANATOKA_CHECK(back.mBindings == options.mBindings);
	HANATOKA_CHECK(back.mPadBindings == options.mPadBindings);
	HANATOKA_CHECK(back.mPadLabels == Menus::PadStyle::Nintendo);
	HANATOKA_CHECK(back.mDevices == options.mDevices);
	HANATOKA_CHECK_EQUAL(back.mTriggerFire, 3);
	HANATOKA_CHECK(!back.mMirroredPanels && back.mAnalogMovement && back.mWeaponSwitchPress);
	HANATOKA_CHECK_EQUAL(back.mMouseMovement, 1);
	HANATOKA_CHECK_EQUAL(back.mTouchSize, 130);
	HANATOKA_CHECK_EQUAL(back.mTouchOpacity, 40);
	HANATOKA_CHECK(back.mTouchOffsets == options.mTouchOffsets);

	// Out of range clamped, Render Scale to its tens, one device for both players: player 2 back to the keyboard
	JsonValue odd = JsonValue::makeObject();
	odd["Brightness"] = 4.0;
	odd["Camera"] = int64(9);
	odd["RenderScale"] = int64(77);
	odd["AspectRatio"] = int64(-3);
	JsonValue devices = JsonValue::makeArray();
	devices.push(std::string("Mouse"));
	devices.push(std::string("Mouse"));
	odd["Devices"] = devices;
	Menus::readOptions(odd, back);
	HANATOKA_CHECK_EQUAL(back.mBrightness, 1.0f);
	HANATOKA_CHECK_EQUAL(back.mCamera, 3);
	HANATOKA_CHECK_EQUAL(back.mRenderScale, 70);
	HANATOKA_CHECK_EQUAL(back.mAspectRatio, 0);
	HANATOKA_CHECK_EQUAL(back.mDevices[1], std::string(Menus::DEVICE_KEYBOARD));
}
