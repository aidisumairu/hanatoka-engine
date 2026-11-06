/*
*	The menus (docs/re/pizza-panic.md "Menus"): empty maps whose screens are Game_Tick's and Game_DrawHud's by the
*	state. The loading screen (Loading.gfx on a blue-grey), the title (Title.gfx: play, options, help, quit by the
*	mouse; a first run names the first profile), the profiles (Profiles.gfx: six players' names, stars, money and
*	score; play, clear, rename), the options (the music's and effects' volumes, full screen, joystick), the help and
*	the end (a click on). Names are typed into a panel (TitleSprites.gfx 32) as the original's text input: Enter keeps
*	the name, Escape leaves it. The screens act once the fade is over.
*/

#include "pizzapanic/game/Behaviours.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <vector>


namespace hanatoka::pizzapanic
{

	namespace
	{
		using namespace behaviour;

		constexpr const char* TITLE_SPRITES = "Graphics/TitleSprites.gfx";
		constexpr int NAME_FONT = 97;				// TitleSprites.gfx's name font (spacing −1)
		constexpr int NAME_LIMIT = 13;				// the typed text's buffer (12 characters)
		constexpr size_t WORD_PLAYER = 21;

		float mouseDistance(const ObjectWorld& world, float x, float y)
		{
			return std::hypot(world.getMouseX() - x, world.getMouseY() - y);
		}

		bool clicked(const ObjectWorld& world, float x, float y, float width, float height)
		{
			return world.isMousePressed() && world.isMouseIn(x, y, width, height);
		}

		// The profiles screen's places: three across, two down
		float profileX(size_t profile)		{ return (profile % 3 == 0) ? 24.0f : (profile % 3 == 1) ? 226.0f : 428.0f; }
		float profileY(size_t profile)		{ return (profile < 3) ? 50.0f : 264.0f; }

		// 0x4120f0: the profile's name typed from as it is (the keys and buttons cleared)
		void startTyping(ObjectWorld& world)
		{
			MenuState& menu = world.getMenu();
			menu.mTyping = true;
			menu.mTyped = world.getSettings().mProfiles[menu.mProfile].mName;
			menu.mTypedChecked = 0;
			world.setButtons(0, 0);
		}

		// Input_EndTyping's callback (0x412060): the name kept unless empty or Escape; typed on the title (a first run):
		// a new profile's help, then the shop
		void endTyping(ObjectWorld& world, bool cancelled)
		{
			MenuState& menu = world.getMenu();
			menu.mTyping = false;
			world.setButtons(0, 0);
			if (!menu.mTyped.empty() && !cancelled)
				world.getSettings().mProfiles[menu.mProfile].mName = menu.mTyped;
			if (world.getGameState() == GameState::Title)
			{
				menu.mHelpToShop = true;
				menu.mShopFirst = true;
				world.setProfile(menu.mProfile);
				world.leaveMap("Help");
			}
			world.playSound("Menu");
		}

		// The keys typed (Input_EndFrame while typing), then 0x412150: a character without a glyph (System.gfx's under 3
		// wide) or past 116 pixels of the name font is taken back (PizzaBlink), else Type
		void typingTick(ObjectWorld& world)
		{
			MenuState& menu = world.getMenu();
			for (const char c : world.getTyped())
			{
				if (!menu.mTyping)
					break;
				if (c == '\r')
					endTyping(world, false);
				else if (c == '\x1b')
					endTyping(world, true);
				else if (c == '\b')
				{
					if (!menu.mTyped.empty())
						menu.mTyped.pop_back();
				}
				else if (int(menu.mTyped.size()) < NAME_LIMIT - 1 && uint8(c) >= 32)
					menu.mTyped += c;
			}
			if (!menu.mTyping || menu.mTyped.size() == menu.mTypedChecked)
				return;
			const GfxImage* system = world.getSheet(SYSTEM_GFX);
			const GfxImage* names = world.getSheet(TITLE_SPRITES);
			if (menu.mTypedChecked < menu.mTyped.size() && uint8(menu.mTyped[menu.mTypedChecked]) > 0x20)
			{
				const size_t glyph = size_t(uint8(menu.mTyped[menu.mTypedChecked])) - 32;
				const bool narrow = nullptr != system && (glyph >= system->mFrames.size() || system->mFrames[glyph].mWidth < 3);
				if (narrow || (nullptr != names && textWidth(*names, menu.mTyped, NAME_FONT, -1) > 116))
				{
					menu.mTyped.resize(menu.mTypedChecked);
					world.playSound("PizzaBlink", 44100, 128);
					return;
				}
			}
			menu.mTypedChecked = menu.mTyped.size();
			world.playSound("Type");
		}

		bool anyKeyOrClick(const ObjectWorld& world)
		{
			return world.isMousePressed() || (world.getPressed() & (BUTTON_SHIFT | BUTTON_CONTROL | BUTTON_SPACE | BUTTON_ENTER | BUTTON_ESCAPE)) != 0;
		}

		// 0x412220: play (a first run names the first profile, else the profiles), options, help, quit
		void titleTick(ObjectWorld& world)
		{
			MenuState& menu = world.getMenu();
			if (menu.mTyping)
			{
				if (clicked(world, 408.0f, 260.0f, 27.0f, 27.0f))
					endTyping(world, false);
				typingTick(world);
				return;
			}
			if (clicked(world, 65.0f, 310.0f, 140.0f, 140.0f))
			{
				if (menu.mFirstRun)
				{
					menu.mFirstRun = false;
					menu.mProfile = 0;
					startTyping(world);
					world.playSound("Menu");
				}
				else
					world.leaveMap("Profiles");
				world.playSound("Mark");
			}
			if (clicked(world, 480.0f, 225.0f, 140.0f, 140.0f))
			{
				world.leaveMap("Options");
				world.playSound("Mark");
			}
			if (clicked(world, 18.0f, 196.0f, 106.0f, 106.0f))
			{
				menu.mHelpToShop = false;
				world.leaveMap("Help");
				world.playSound("Mark");
			}
			if (clicked(world, 420.0f, 355.0f, 103.0f, 103.0f))
			{
				menu.mQuit = true;
				world.playSound("Mark");
			}
		}

		// 0x4126c0: the profile under the mouse; a click on its pizza plays it (a new one through the help to the shop,
		// else the world map), on its cross asks to clear it, on its name renames it; the corner or Escape back to the
		// title
		void profilesTick(ObjectWorld& world)
		{
			MenuState& menu = world.getMenu();
			if (world.getMouseX() == menu.mStillX && world.getMouseY() == menu.mStillY)
				++menu.mStill;
			else
				menu.mStill = 0;
			menu.mStillX = world.getMouseX();
			menu.mStillY = world.getMouseY();
			const uint32 pressed = world.getPressed();
			if (menu.mTyping && !menu.mConfirmClear)
			{
				if (clicked(world, 407.0f, 259.0f, 27.0f, 27.0f))
					endTyping(world, false);
				typingTick(world);
				return;
			}
			if (menu.mConfirmClear)
			{
				if (clicked(world, 239.0f, 271.0f, 74.0f, 32.0f) || (pressed & BUTTON_ENTER) != 0)
				{
					clearProfile(world, menu.mProfile);
					menu.mConfirmClear = false;
					world.playSound("Confirm");
				}
				if (clicked(world, 331.0f, 271.0f, 74.0f, 32.0f) || (pressed & BUTTON_ESCAPE) != 0)
				{
					menu.mConfirmClear = false;
					world.playSound("Menu");
				}
				return;
			}
			static constexpr float RECT_X[] = { 35.0f, 230.0f, 435.0f };
			int32 hovered = -1;
			for (size_t n = 0; n < SETTINGS_PROFILES && hovered < 0; ++n)
				if (world.isMouseIn(RECT_X[n % 3], (n < 3) ? 55.0f : 271.0f, 175.0f, 190.0f))
					hovered = int32(n);
			if (hovered >= 0 && world.isMousePressed())
			{
				menu.mProfile = size_t(hovered);
				const float x = profileX(menu.mProfile);
				const float y = profileY(menu.mProfile);
				if (mouseDistance(world, x + 136.0f, y + 101.0f) < 37.0f)
				{
					world.setProfile(menu.mProfile);
					if (world.getProfile().mValues[VALUE_SCORE] == 0)
					{
						menu.mShopFirst = true;
						menu.mHelpToShop = true;
						world.leaveMap("Help");
					}
					else
						world.leaveMap("Map");
					world.playSound("PizzaFly", 44100, 200);
				}
				if (mouseDistance(world, x + 163.0f, y + 29.0f) < 14.0f)
				{
					menu.mConfirmClear = true;
					world.playSound("Menu");
				}
				if (world.isMouseIn(x + 20.0f, y + 15.0f, 110.0f, 30.0f))
				{
					startTyping(world);
					world.playSound("Menu");
				}
			}
			if (clicked(world, 0.0f, 0.0f, 60.0f, 20.0f) || (pressed & BUTTON_ESCAPE) != 0)
			{
				world.leaveMap("Title");
				world.playSound("Swosch");
			}
		}

		// 0x413680: the volume sliders dragged (0-21 by 23 pixels from 61; the effects' let go: EnemyFish), the full
		// screen switch, back by the pizza (45 round 568, 397) or Escape. The joystick switch is Hanatoka's widescreen
		// (user, 2026-11-03: gamepads always on, through SDL); the full screen bar's right end Hanatoka's frame rate cap
		// (user, 2026-11-06), its own click
		constexpr int32 FRAME_RATES[] = { 60, 120, 144, 180, 240, 0 };		// validFrameRate's, in turn
		constexpr float FRAME_RATE_X = 262.0f;		// the full screen bar's free right end (past its label)

		void optionsTick(ObjectWorld& world)
		{
			MenuState& menu = world.getMenu();
			SettingsFile& settings = world.getSettings();
			const auto slider = [&] { return uint32(std::clamp((int(world.getMouseX()) - 61) / 23, 0, 21)); };
			if (!world.isMouseHeld())
			{
				if (menu.mSlider == 2)
					world.playSound("EnemyFish", 44100, 200);
				menu.mSlider = 0;
			}
			else
			{
				if (world.isMouseIn(62.0f, 100.0f, 517.0f, 87.0f) && menu.mSlider != 2)
					menu.mSlider = 1;
				if (world.isMouseIn(62.0f, 210.0f, 517.0f, 87.0f) && menu.mSlider != 1)
					menu.mSlider = 2;
				if (menu.mSlider == 1)
					settings.mMusicVolume = slider();
				else if (menu.mSlider == 2)
					settings.mEffectsVolume = slider();
			}
			if (clicked(world, FRAME_RATE_X, 320.0f, 333.0f - FRAME_RATE_X, 62.0f))
			{
				const auto at = std::find(std::begin(FRAME_RATES), std::end(FRAME_RATES), menu.mFrameRate);
				menu.mFrameRate = (at == std::end(FRAME_RATES) || at + 1 == std::end(FRAME_RATES)) ? FRAME_RATES[0] : at[1];
				world.playSound("ItemFloor2");
			}
			else if (clicked(world, 62.0f, 320.0f, 271.0f, 62.0f))
			{
				settings.mFullscreen = (settings.mFullscreen != 0) ? 0 : -1;
				world.playSound("BubblePop");
			}
			if (clicked(world, 62.0f, 400.0f, 271.0f, 62.0f))
			{
				menu.mAspect = (menu.mAspect + 1) % 3;
				world.playSound("ItemFloor2");
			}
			if ((world.isMousePressed() && mouseDistance(world, 568.0f, 397.0f) < 45.0f) || (world.getPressed() & BUTTON_ESCAPE) != 0)
			{
				world.leaveMap("Title");
				world.playSound("Mark");
			}
		}

		// 0x413470: on to the shop (a new profile: its states seen, no tips needed: the chef's hints) or back to the
		// title
		void helpTick(ObjectWorld& world)
		{
			if (!anyKeyOrClick(world))
				return;
			MenuState& menu = world.getMenu();
			if (menu.mHelpToShop)
			{
				world.setProfile(menu.mProfile);
				world.getLevel().mTipsNeeded = -1;
				world.leaveMap("Shop");
			}
			else
				world.leaveMap("Title");
			world.playSound("Mark");
		}

		// Obj_DrawFrame of a sheet's frame at a screen place (its full box's top left there)
		void drawAt(const DrawContext& screen, const char* sheet, int frame, float x, float y)
		{
			drawFrame(screen, frame, x, y, 0.0f, 0.0f, INT_MAX, sheet);
		}

		// 0x424b00 (blitFrame): a frame's rectangle with its top left there
		void blitAt(const DrawContext& screen, const char* sheet, int frame, float x, float y)
		{
			if (const GfxImage* image = screen.mSheets(sheet))
				blitFrame(screen.mImage, *image, frame, int(x), int(y));
		}

		// Gfx_BltOpaque: a background sheet whole
		void background(const DrawContext& screen, const char* sheet)
		{
			if (const GfxImage* image = screen.mSheets(sheet))
				blitImage(screen.mImage, *image);
		}

		// The name typing's panel (TitleSprites 32 at 180, 210; OK lit 33), the name and its blinking caret (160)
		void drawTyping(const ObjectWorld& world, const DrawContext& screen, const GfxImage& sprites)
		{
			blitAt(screen, TITLE_SPRITES, 32, 180.0f, 210.0f);
			if (world.isMouseIn(408.0f, 260.0f, 27.0f, 27.0f))
				blitAt(screen, TITLE_SPRITES, 33, 408.0f, 260.0f);
			const std::string& typed = world.getMenu().mTyped;
			drawText(screen, sprites, typed, 215.0f, 265.0f, NAME_FONT, -1);
			if ((screen.mTickCount & 63) > 32)
				blitAt(screen, TITLE_SPRITES, 160, float(textWidth(sprites, typed, NAME_FONT, -1) + 216), 279.0f);
		}

		void drawProfiles(const ObjectWorld& world, const DrawContext& screen, const GfxImage& sprites)
		{
			const MenuState& menu = world.getMenu();
			const auto& settings = world.getSettings();
			const bool idle = !menu.mTyping && !menu.mConfirmClear;
			for (size_t n = 0; n < SETTINGS_PROFILES; ++n)
			{
				const SettingsProfile& profile = settings.mProfiles[n];
				const float x = profileX(n);
				const float y = profileY(n);
				drawText(screen, sprites, profile.mName, x + 30.0f, y + 20.0f, NAME_FONT, -1);
				int32 stars = 0;
				for (size_t slot = 2; slot < SETTINGS_LEVEL_SLOTS; ++slot)
					if (profile.mLevels[LEVEL_STATE][slot] > 0)
						stars += levelStars(profile, slot);
				const int digits = int(n) * 10 + 18;
				drawText(screen, sprites, std::to_string(stars), x + 49.0f, y + 68.0f, digits);
				drawText(screen, sprites, std::to_string(profile.mValues[VALUE_MONEY]), x + 49.0f, y + 112.0f, digits);
				const std::string score = std::to_string(profile.mValues[VALUE_SCORE]);
				drawText(screen, sprites, score, x + 162.0f - float(textWidth(sprites, score, 4, 1)), y + 162.0f, 4, 1);
				if (idle && mouseDistance(world, x + 136.0f, y + 101.0f) < 37.0f)
					blitAt(screen, TITLE_SPRITES, 30, x + 99.0f, y + 64.0f);
				if (idle && mouseDistance(world, x + 163.0f, y + 29.0f) < 14.0f)
					blitAt(screen, TITLE_SPRITES, 31, x + 150.0f, y + 16.0f);
			}
			// What a part does, once the mouse stayed put 80 ticks: by the mouse in the yellow box
			for (size_t n = 0; n < SETTINGS_PROFILES && idle && menu.mStill > 79; ++n)
			{
				const std::string& name = settings.mProfiles[n].mName;
				const float x = profileX(n);
				const float y = profileY(n);
				const auto named = [&](size_t word)
				{
					std::string text(world.getWord(word));
					if (const size_t at = text.find("%s"); at != std::string::npos)
						text.replace(at, 2, name);
					return text;
				};
				std::string text;
				if (world.isMouseIn(x + 20.0f, y + 15.0f, 110.0f, 30.0f))
					text = world.getWord(22);
				if (mouseDistance(world, x + 163.0f, y + 29.0f) < 14.0f)
					text = world.getWord(23);
				if (mouseDistance(world, x + 136.0f, y + 101.0f) < 37.0f)
					text = named(24);
				if (world.isMouseIn(x + 53.0f, y + 158.0f, 114.0f, 30.0f))
					text = named(25);
				if (mouseDistance(world, x + 27.0f, y + 77.0f) < 20.0f)
					text = named(26);
				if (mouseDistance(world, x + 27.0f, y + 127.0f) < 20.0f)
					text = named(27);
				const int width = textWidth(sprites, text, 321);
				if (width == 0)
					continue;
				const int screenWidth = world.getViewWidth();
				int boxX = int(world.getMouseX()) + 3;
				if (boxX + width >= screenWidth)
					boxX = screenWidth - width - 6;
				const int boxY = std::min(int(world.getMouseY()), world.getViewHeight() - 42) + 23;
				Framebuffer& image = screen.mImage;
				image.fillRect(boxX, boxY, width + 5, 18, 0xf2e86b);
				image.fillRect(boxX, boxY, width + 5, 1, 0);
				image.fillRect(boxX, boxY + 17, width + 5, 1, 0);
				image.fillRect(boxX, boxY, 1, 18, 0);
				image.fillRect(boxX + width + 4, boxY, 1, 18, 0);
				drawText(screen, sprites, text, float(boxX) + 2.0f, float(boxY) + 3.0f, 321);
			}
			if (idle && world.isMouseIn(0.0f, 0.0f, 60.0f, 20.0f))
				blitAt(screen, TITLE_SPRITES, 19, 7.0f, 8.0f);
			if (menu.mTyping)
				drawTyping(world, screen, sprites);
			if (menu.mConfirmClear)
			{
				blitAt(screen, TITLE_SPRITES, 16, 181.0f, 201.0f);
				if (world.isMouseIn(239.0f, 271.0f, 74.0f, 32.0f))
					blitAt(screen, TITLE_SPRITES, 17, 239.0f, 271.0f);
				if (world.isMouseIn(331.0f, 271.0f, 74.0f, 32.0f))
					blitAt(screen, TITLE_SPRITES, 18, 331.0f, 271.0f);
			}
		}

		// The second switch's label (Hanatoka's): "ENABLE JOYSTICK" painted over by each row's bar colour left of it (the
		// bar is shaded top to bottom only), then "WIDESCREEN" from the Options.gfx labels' own letters (W: MUSIC's M
		// turned round): each letter's piece by its share of the labels' yellow over its bar, blended onto this bar
		void drawWidescreenLabel(const DrawContext& screen)
		{
			Framebuffer& image = screen.mImage;
			for (int y = 414; y < 450; ++y)
				std::fill(image.getRow(y) + 122, image.getRow(y) + 330, image.getRow(y)[90]);
			const GfxImage* art = screen.mSheets("Graphics/Options.gfx");
			if (nullptr == art || art->mWidth < 640 || art->mHeight < 480)
				return;
			constexpr int YELLOW[3] = { 231, 247, 107 };
			const auto rgb = [&](int x, int y, int c) { return int(art->mPixels[(size_t(y) * art->mWidth + size_t(x)) * 4 + size_t(c)]); };
			// The yellow's share of a pixel over its bar (the bar's colour at barX on its row), by the channel that differs most
			const auto share = [&](int x, int y, int barX)
			{
				int channel = 0;
				for (int c = 1; c < 3; ++c)
					if (std::abs(YELLOW[c] - rgb(barX, y, c)) > std::abs(YELLOW[channel] - rgb(barX, y, channel)))
						channel = c;
				const int range = YELLOW[channel] - rgb(barX, y, channel);
				return (range == 0) ? 0.0f : std::clamp(float(rgb(x, y, channel) - rgb(barX, y, channel)) / float(range), 0.0f, 1.0f);
			};
			// The letters: their box in Options.gfx (left, top, right, bottom: the label's baseline), the bar's text-free column
			struct Letter { int mLeft, mTop, mRight, mBottom, mBarX; bool mTurned; };
			constexpr Letter W { 246, 108, 262, 123, 100, true }, I { 271, 423, 277, 438, 90, false }, D { 297, 218, 310, 233, 100, false },
				E { 219, 343, 232, 358, 90, false }, S { 179, 343, 191, 358, 90, false }, C { 193, 343, 205, 358, 90, false },
				R { 205, 343, 218, 358, 90, false }, N { 245, 343, 259, 358, 90, false };
			int penX = 125;
			for (const Letter& letter : { W, I, D, E, S, C, R, E, E, N })
			{
				const int width = letter.mRight - letter.mLeft, height = letter.mBottom - letter.mTop;
				std::vector<float> alpha(size_t(width * height));
				for (int y = 0; y < height; ++y)
					for (int x = 0; x < width; ++x)
						alpha[size_t(y * width + x)] = share(letter.mLeft + x, letter.mTop + y, letter.mBarX);
				// Only the letter's own piece (the most ink of the box's connected pieces): no slivers of its neighbours
				std::vector<int> piece(alpha.size(), -1);
				std::vector<float> ink;
				for (size_t start = 0; start < alpha.size(); ++start)
				{
					if (alpha[start] < 0.05f || piece[start] >= 0)
						continue;
					ink.push_back(0.0f);
					std::vector<size_t> stack { start };
					piece[start] = int(ink.size()) - 1;
					while (!stack.empty())
					{
						const size_t at = stack.back();
						stack.pop_back();
						ink.back() += alpha[at];
						const int ax = int(at) % width, ay = int(at) / width;
						for (int dy = -1; dy <= 1; ++dy)
							for (int dx = -1; dx <= 1; ++dx)
								if (const int nx = ax + dx, ny = ay + dy; nx >= 0 && nx < width && ny >= 0 && ny < height)
									if (const size_t next = size_t(ny * width + nx); alpha[next] >= 0.05f && piece[next] < 0)
									{
										piece[next] = piece[start];
										stack.push_back(next);
									}
					}
				}
				const int letterPiece = int(std::max_element(ink.begin(), ink.end()) - ink.begin());
				for (int y = 0; y < height; ++y)
					for (int x = 0; x < width; ++x)
					{
						const size_t at = letter.mTurned ? size_t((height - 1 - y) * width + (width - 1 - x)) : size_t(y * width + x);
						if (piece[at] != letterPiece)
							continue;
						uint32& out = image.getRow(438 - height + y)[penX + x];
						const float a = alpha[at];
						const auto mix = [&](int shift, int yellow)
							{ return uint32(float((out >> shift) & 255) * (1.0f - a) + float(yellow) * a + 0.5f) << shift; };
						out = mix(16, YELLOW[0]) | mix(8, YELLOW[1]) | mix(0, YELLOW[2]);
					}
				penX += width + 1;
			}
		}

		void drawOptions(const ObjectWorld& world, const DrawContext& screen)
		{
			const MenuState& menu = world.getMenu();
			const SettingsFile& settings = world.getSettings();
			background(screen, "Graphics/Options.gfx");
			if ((world.isMouseIn(62.0f, 100.0f, 517.0f, 87.0f) && menu.mSlider != 2) || menu.mSlider == 1)
			{
				drawAt(screen, TITLE_SPRITES, 4, 62.0f, 100.0f);
				drawAt(screen, TITLE_SPRITES, 5, 574.0f, 100.0f);
			}
			if ((world.isMouseIn(62.0f, 210.0f, 517.0f, 87.0f) && menu.mSlider != 1) || menu.mSlider == 2)
			{
				drawAt(screen, TITLE_SPRITES, 6, 62.0f, 210.0f);
				drawAt(screen, TITLE_SPRITES, 7, 574.0f, 210.0f);
			}
			if (world.isMouseIn(62.0f, 320.0f, 271.0f, 62.0f) && menu.mSlider == 0)
				drawAt(screen, TITLE_SPRITES, 8, 62.0f, 320.0f);
			if (world.isMouseIn(62.0f, 400.0f, 271.0f, 62.0f) && menu.mSlider == 0)
				drawAt(screen, TITLE_SPRITES, 94, 62.0f, 400.0f);
			drawWidescreenLabel(screen);
			if (mouseDistance(world, 568.0f, 397.0f) < 45.0f && menu.mSlider == 0)
				drawAt(screen, TITLE_SPRITES, 9, 523.0f, 352.0f);
			// The sliders' 21 notches, lit up to the volume
			for (uint32 n = 0; n < 21; ++n)
			{
				drawAt(screen, TITLE_SPRITES, (n < settings.mMusicVolume) ? 11 : 10, float(n) * 23.0f + 80.0f, 132.0f);
				drawAt(screen, TITLE_SPRITES, (n < settings.mEffectsVolume) ? 13 : 12, float(n) * 23.0f + 80.0f, 241.0f);
			}
			drawAt(screen, TITLE_SPRITES, (settings.mFullscreen == -1) ? 15 : 14, 73.0f, 329.0f);
			drawAt(screen, TITLE_SPRITES, (menu.mAspect != 0) ? 96 : 95, 73.0f, 409.0f);
			// The widescreen's shape, right of its label
			if (const GfxImage* sprites = screen.mSheets(TITLE_SPRITES); nullptr != sprites && menu.mAspect != 0)
			{
				const std::string_view shape = (menu.mAspect == 1) ? "16:9" : "AUTO";
				drawText(screen, *sprites, shape, 326.0f - float(textWidth(*sprites, shape, NAME_FONT, -1)), 421.0f, NAME_FONT, -1);
			}
			// The frame rate cap right of the full screen's label, over "FPS" (one line overlaps the label)
			if (const GfxImage* sprites = screen.mSheets(TITLE_SPRITES); nullptr != sprites)
			{
				const std::string rate = (menu.mFrameRate > 0) ? std::to_string(menu.mFrameRate) : std::string("MAX");
				for (const auto& [text, y] : { std::pair<std::string_view, float>(rate, 332.0f), { "FPS", 350.0f } })
					drawText(screen, *sprites, text, 326.0f - float(textWidth(*sprites, text, NAME_FONT, -1)), y, NAME_FONT, -1);
			}
		}
	}

	void clearProfile(ObjectWorld& world, size_t profile)
	{
		const std::string_view player = world.getWord(WORD_PLAYER);
		world.getSettings().mProfiles[profile % SETTINGS_PROFILES] = makeDefaultProfile(player.empty() ? "PLAYER" : player, profile % SETTINGS_PROFILES);
	}

	void menuTick(ObjectWorld& world)
	{
		switch (world.getGameState())
		{
		// 0x411c90: the sound set up after the screen's fourth drawing; at tick 1250 the title
		case GameState::Loading:
			if (world.getTickCount() == 1250)
				world.leaveMap(world.getMenu().mSplash ? "Hanatoka" : "Title");
			break;
		// Hanatoka's splash (ours, after the developer's screen as in every Hanatoka game): 4 seconds, or a key or click,
		// then the fade to the title
		case GameState::Hanatoka:
			if (!world.isFading() && (world.getTickCount() >= 1000 || anyKeyOrClick(world)))
				world.leaveMap("Title");
			break;
		case GameState::Title:		titleTick(world); break;
		case GameState::Profiles:	profilesTick(world); break;
		case GameState::Options:	optionsTick(world); break;
		case GameState::Help:		helpTick(world); break;
		// 0x4135a0: on to the world map
		case GameState::End:
			if (anyKeyOrClick(world))
				world.leaveMap("Map");
			break;
		default:
			break;
		}
	}

	void drawMenu(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets)
	{
		const DrawContext screen { image, sheets, 0, 0, world.getTickCount() };
		const GfxImage* sprites = sheets(TITLE_SPRITES);
		switch (world.getGameState())
		{
		// 0x411ce0: Loading.gfx's logo (0) centred at 315 over a blue-grey, its line (1) at + 4, + 104
		case GameState::Loading:
			image.fill(0x383860);
			if (const GfxImage* loading = sheets("Graphics/Loading.gfx"); nullptr != loading && !loading->mFrames.empty())
			{
				const float x = 315.0f - float(loading->mFrames[0].mWidth / 2);
				blitAt(screen, "Graphics/Loading.gfx", 0, x, 160.0f);
				blitAt(screen, "Graphics/Loading.gfx", 1, 319.0f, 264.0f);
			}
			break;
		// 0x4123f0: Title.gfx; the parts lit by the mouse's nearness (help, play, quit, options), or the typing; the
		// version (text 0) at the bottom right
		case GameState::Title:
			background(screen, "Graphics/Title.gfx");
			if (!world.getMenu().mTyping)
			{
				if (mouseDistance(world, 72.0f, 250.0f) < 54.0f)
					drawAt(screen, TITLE_SPRITES, 0, 18.0f, 196.0f);
				if (mouseDistance(world, 131.0f, 379.0f) < 70.0f)
					drawAt(screen, TITLE_SPRITES, 1, 61.0f, 310.0f);
				if (mouseDistance(world, 471.0f, 406.0f) < 50.0f)
					drawAt(screen, TITLE_SPRITES, 2, 420.0f, 355.0f);
				if (mouseDistance(world, 546.0f, 292.0f) < 70.0f)
					drawAt(screen, TITLE_SPRITES, 3, 476.0f, 222.0f);
			}
			else if (nullptr != sprites)
				drawTyping(world, screen, *sprites);
			if (const GfxImage* system = sheets(SYSTEM_GFX))
			{
				const std::string_view version = world.getWord(0);
				drawText(screen, *system, version, 632.0f - float(textWidth(*system, version, 1033, -1)), 462.0f, 1033, -1);
			}
			break;
		// Profiles_Draw (0x412b80)
		case GameState::Profiles:
			background(screen, "Graphics/Profiles.gfx");
			if (nullptr != sprites)
				drawProfiles(world, screen, *sprites);
			break;
		case GameState::Options:	drawOptions(world, screen); break;
		case GameState::Help:		background(screen, "Graphics/Help.gfx"); break;
		case GameState::End:		background(screen, "Graphics/End.gfx"); break;
		default:					break;
		}
	}

	namespace
	{
		// 0x415a40: the pause menu's items (their texts)
		std::span<const size_t> pauseItems(const ObjectWorld& world)
		{
			static constexpr size_t LEVEL[] = { 7, 8, 9, 10 };
			static constexpr size_t MAP[] = { 7, 10 };
			return world.isLevel() ? std::span<const size_t>(LEVEL) : std::span<const size_t>(MAP);
		}

		// The box's top: 240 less half its first height (96; 0x415da0 at the start); its width text 92, the items from 320
		// less text 93 across (sscanf'd)
		constexpr float PAUSE_TOP = 192.0f;
		int pauseNumber(const ObjectWorld& world, size_t word)	{ return std::atoi(std::string(world.getWord(word)).c_str()); }
		int pauseHeight(const ObjectWorld& world)				{ return int(pauseItems(world).size()) * 15 + 51; }

		// 0x4263c0: g_paused switched, the input cleared (Input_Clear)
		void switchPause(ObjectWorld& world)
		{
			world.getMenu().mPaused = !world.getMenu().mPaused;
			world.setMouseCaptured(!world.getMenu().mPaused && world.isLevel());
			world.setButtons(0, 0);
			world.setMouse(world.getMouseX(), world.getMouseY(), false);
			world.setTyped({});
		}
	}

	void pauseTick(ObjectWorld& world)
	{
		MenuState& menu = world.getMenu();
		const bool moved = world.getMouseX() != menu.mPauseMouseX || world.getMouseY() != menu.mPauseMouseY;
		menu.mPauseMouseX = world.getMouseX();
		menu.mPauseMouseY = world.getMouseY();
		if (world.getLevel().mDone)
			return;
		if (world.getTyped().find_first_of("\x1b pP") != std::string::npos)
		{
			menu.mPauseMenu = !menu.mPauseMenu;
			switchPause(world);
			if (menu.mPauseMenu)
			{
				menu.mPauseItem = 0;
				world.muteLoops();
			}
			menu.mMusicScale = menu.mPauseMenu ? 3 : 7;
			world.playSound("Menu");
		}
		if (!menu.mPauseMenu)
			return;
		// A click outside the box hides it (the music left quieter, as the game)
		const int width = pauseNumber(world, 92);
		if (world.isMousePressed() && !world.isMouseIn(float(320 - width / 2), PAUSE_TOP, float(width), float(pauseHeight(world))))
		{
			menu.mPauseMenu = false;
			switchPause(world);
			return;
		}

		// 0x415ad0: an item under the mouse lit when it moved, the up and down keys round; chosen by a click on one, Enter or
		// a button past the cursor keys
		const GfxImage* system = world.getSheet(SYSTEM_GFX);
		const auto items = pauseItems(world);
		const float x = 320.0f - float(pauseNumber(world, 93));
		int32 hovered = -1;
		for (size_t n = 0; n < items.size(); ++n)
		{
			const int textW = (nullptr != system) ? textWidth(*system, world.getWord(items[n]), 225) : 0;
			if (!world.isMouseIn(float(int(x)), PAUSE_TOP + 36.0f + float(n) * 15.0f, float(textW), 11.0f))
				continue;
			hovered = int32(n);
			if (moved && menu.mPauseItem != hovered)
			{
				menu.mPauseItem = hovered;
				world.playSingle("Type");
			}
		}
		const int32 count = int32(items.size());
		if (world.getPressed() & BUTTON_UP)
		{
			menu.mPauseItem = (menu.mPauseItem > 0) ? menu.mPauseItem - 1 : count - 1;
			world.playSingle("Type");
		}
		if (world.getPressed() & BUTTON_DOWN)
		{
			menu.mPauseItem = (menu.mPauseItem + 1 < count) ? menu.mPauseItem + 1 : 0;
			world.playSingle("Type");
		}
		const bool clickedItem = world.isMousePressed() && hovered >= 0;
		if (clickedItem)
			menu.mPauseItem = hovered;
		if (!clickedItem && (world.getPressed() & (BUTTON_SHIFT | BUTTON_CONTROL | BUTTON_SPACE | BUTTON_ENTER)) == 0)
			return;
		world.playSingle("Confirm");
		menu.mMusicScale = 7;
		// Continue; restart (the map again, the music stopped); the world map (Game_LeaveMap's tune 11: 0x911e2c); the
		// main menu (the music stopped)
		switch (items[size_t(std::clamp(menu.mPauseItem, 0, count - 1))])
		{
		case 7:
			menu.mPauseMenu = false;
			switchPause(world);
			break;
		case 8:
			world.playTune(0);
			world.leaveMap(world.getMapName());
			break;
		case 9:
			world.leaveMap("Map");
			world.playTune(11);
			break;
		default:
			world.playTune(0);
			world.leaveMap("Title");
			break;
		}
	}

	void drawPause(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets)
	{
		const MenuState& menu = world.getMenu();
		const GfxImage* system = sheets(SYSTEM_GFX);
		if (!menu.mPauseMenu || nullptr == system)
			return;
		const DrawContext screen { image, sheets, 0, 0, world.getTickCount() };
		const int width = pauseNumber(world, 92);
		drawBox(image, *system, 320 - width / 2, int(PAUSE_TOP), width, pauseHeight(world), 450, 3);
		// 0x415c50: "PAUSED" (text 6) above, the items 15 apart, the lit one's frame 449 to its left
		const float x = 320.0f - float(pauseNumber(world, 93));
		float y = PAUSE_TOP + 36.0f;
		drawText(screen, *system, world.getWord(6), float(width / 5) + x, y - 22.0f, 1);
		const auto items = pauseItems(world);
		for (size_t n = 0; n < items.size(); ++n, y += 15.0f)
		{
			const bool lit = int32(n) == menu.mPauseItem;
			if (lit)
				drawFrame(screen, 449, x - 14.0f, y, 0.0f, 0.0f, INT_MAX, SYSTEM_GFX);
			drawText(screen, *system, world.getWord(items[n]), x, y, lit ? 225 : 1);
		}
	}

}
