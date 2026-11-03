/*
*	The shop between levels (docs/re/pizza-panic.md "Shop"): `_Shop` (0x413c90) is the screen, made by Level_Begin on
*	the Shop map; `_SkaterShop` (0x415780) rolls in, throws the level's tips onto the counter as `_ShopCoin`s and rolls
*	out; the chef talks. The level's summary scrolls up in a window: delivered (a star), the tips counted (all of them:
*	a star), the pickups counted (all: a star), the chili (found: a star), the stars' verdict; a click skips to the end
*	or, at the end, wipes the screen to the world map (a new profile's first visit: to Level01). Not enough tips: the
*	chef's try-again and how many were needed; a new profile: one of the chef's hints. On arriving the level's stars are
*	kept in the profile at their best (stored as the star count's tables: 2 the tips, 3 the coins, 4 the chili) and the
*	money is the profile's tips summed. mVars[n] is the record's +0xc8 + 4n.
*/

#include "pizzapanic/game/Behaviours.h"

#include <algorithm>
#include <cmath>


namespace hanatoka::pizzapanic::behaviour
{

	namespace
	{
		constexpr const char* SHOP_SPRITES = "Graphics/ShopSprites.gfx";
		constexpr const char* CHEF = "Graphics/PizzaChef.gfx";
		constexpr const char* CHEF_IDLE = "Graphics/PizzaChefIdle.gfx";
		constexpr int TITLE_FONT = 585;			// System.gfx's fonts: the panel's titles, numbers, plain lines
		constexpr int NUMBER_FONT = 809;
		constexpr int LINE_FONT = 1033;

		// _Shop's: +0xc8 the summary's scroll, +0xcc its target, +0xd0 its stage, +0xd4 the stage's ticks, +0xd8 the
		// tips counted (× 25), +0xdc, +0xe0 the tip coins' row (shown, growing), +0xe4 the pickups counted, +0xe8, +0xec
		// the pickups' row, +0xf8 a star's blink, +0xfc the stars, +0x100 the chef's line, +0x104 the blink's sound,
		// +0x108, +0x10c the counts last clicked; and the record's +0x38 (the top bar's cover), +0x3c (the ticks of the
		// shutter or the wipe)
		enum ShopVar { SH_SCROLL, SH_TARGET, SH_STAGE, SH_TICKS, SH_TIPS, SH_TIP_ROW_START, SH_TIP_ROW, SH_PICKUPS,
			SH_PICKUP_ROW_START, SH_PICKUP_ROW, SH_UNUSED_A, SH_UNUSED_B, SH_BLINK, SH_STARS, SH_LINE, SH_BLINK_SOUND };
		constexpr float STAR_X[] = { 509.0f, 539.0f, 569.0f, 599.0f };

		struct ShopState
		{
			int32 mPhase = 0;					// 0x8fc6f4: 0 the shutter opening, 1 open, 3 the wipe out
			int32 mServed = 0;					// 0x8fc880: ticks since the skater threw its last tip (past 250 the summary)
			bool mLeft = false;					// 0x903448
			int32 mSkater = 0;					// 0x903440: the skater 0 rolling in, 1 to leave, 2 rolling out
			float mWipe = 0.0f;					// 0x9032e4
			int32 mCover = 640;					// +0x38
			int32 mTicks = 0;					// +0x3c
			std::array<int32, 2> mClicked {};	// +0x108, +0x10c: the tips and pickups counted last clicked
			std::array<int32, 20> mPickupLooks {};	// 0x911560: the pickups' frames, 195-206
			int32 mChefChannel = -1;			// 0x433c00
		};
		ShopState g_shop;		// shortcut: the shop's globals kept here (one shop at a time), until ObjectWorld holds them

		void rollPickupLooks(ObjectWorld& world)
		{
			for (int32& look : g_shop.mPickupLooks)
				look = 195 + int32(world.random() * 11.99f);
		}

		int32 starsNow(const ObjectWorld& world)
		{
			const LevelState& level = world.getLevel();
			const auto& t = world.getProfile().mLevels;
			const size_t slot = size_t(level.mNumber) % SETTINGS_LEVEL_SLOTS;
			return 1 + int32(level.mTips == t[LEVEL_TIPS_POSSIBLE][slot]) + int32(int32(world.getCoins()) == level.mCoinsInLevel)
				+ int32(world.isChiliTaken());
		}

		void starBurst(ObjectWorld& world, int32 stars)
		{
			world.create(*findObjectType("_StarParticles"), STAR_X[std::clamp(stars, 1, 4) - 1], 427.0f, false);
		}

		// Made: the skater, the level's result kept at its best, the money summed, a new profile's next hint
		void shopCreate(ObjectWorld& world, GameObject& object)
		{
			world.create(*findObjectType("_SkaterShop"), -50.0f, 330.0f, false);
			object.mVisible = false;
			g_shop = ShopState();
			LevelState& level = world.getLevel();
			SettingsProfile& profile = world.getProfile();
			auto& t = profile.mLevels;
			const size_t slot = size_t(level.mNumber) % SETTINGS_LEVEL_SLOTS;
			const int32 possible = t[LEVEL_TIPS_POSSIBLE][slot];
			const int32 coins = t[LEVEL_COINS][slot];
			const auto stars = [&]
			{
				return int32(t[LEVEL_STATE][slot] > 0) + int32(t[LEVEL_TIPS][slot] == possible) + int32(t[LEVEL_BEST_COINS][slot] == coins);
			};
			const int32 before = stars() + int32(t[LEVEL_CHILI][slot] == 1);
			t[LEVEL_CHILI][slot] = 1;
			t[LEVEL_TIPS][slot] = level.mTips;
			t[LEVEL_SERVED][slot] = level.mDelivered;
			t[LEVEL_BEST_COINS][slot] = int32(world.getCoins());
			const int32 now = stars() + int32(world.isChiliTaken());
			const int32 best = std::max(before, now);
			t[LEVEL_TIPS][slot] = (best >= 2) ? possible : 0;
			t[LEVEL_BEST_COINS][slot] = (best >= 3) ? coins : 0;
			t[LEVEL_CHILI][slot] = int32(best == 4);
			profile.mValues[VALUE_MONEY] = 0;
			for (const int32 tips : t[LEVEL_TIPS])
				profile.mValues[VALUE_MONEY] += tips;
			rollPickupLooks(world);
			if (level.mTipsNeeded == -1 && profile.mValues[VALUE_HINT] < 23)
				++profile.mValues[VALUE_HINT];
		}

		void shopTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			LevelState& level = world.getLevel();
			const int32 tips = level.mTips;
			const int32 needed = level.mTipsNeeded;
			const bool failed = needed == -1 || tips < needed;
			const bool keyed = world.isMousePressed() || (world.getPressed() & (BUTTON_SHIFT | BUTTON_CONTROL | BUTTON_SPACE | BUTTON_ENTER | BUTTON_ESCAPE)) != 0;
			const uint32 ticks = world.getTickCount();

			// The shutter, then the wipe out (the draw's in the original; here by the tick)
			if (ticks >= 381 && g_shop.mPhase == 0 && float(g_shop.mTicks - 380) * 1.5f > 240.0f)
				g_shop.mPhase = 1;
			if (g_shop.mPhase == 3)
			{
				g_shop.mWipe = float(g_shop.mTicks) * 1.85f;
				if (g_shop.mWipe >= 640.0f)
				{
					if (!g_shop.mLeft)
					{
						MenuState& menu = world.getMenu();
						if (menu.mShopFirst)
						{
							menu.mShopFirst = false;
							level.mNumber = 1;
							level.mRace = false;
							world.leaveMap("Level01");
						}
						else
							world.leaveMap("Map");
						g_shop.mLeft = true;
					}
					g_shop.mWipe = 640.0f;
				}
			}

			// A key or click: at the end on (the wipe, the skater rolling out), before it the summary skipped to its end
			if (ticks > 500 && g_shop.mPhase == 1 && keyed)
			{
				if (v[SH_SCROLL] >= 480.0f || failed)
				{
					if (g_shop.mServed > 249 || tips >= needed)
					{
						g_shop.mPhase = 3;
						g_shop.mSkater = 1;
						g_shop.mTicks = 0;
					}
				}
				else
				{
					v[SH_SCROLL] = 480.0f;
					v[SH_STARS] = float(starsNow(world));
					v[SH_BLINK] = 0.0f;
					v[SH_STAGE] = 12.0f;
					g_shop.mServed = 251;
					world.playSound("ShopStar");
					for (int32 star = 1; star <= int32(v[SH_STARS]); ++star)
						starBurst(world, star);
				}
			}
			++g_shop.mTicks;

			// The chef: idle (babbling once) until the tips are thrown, then excellent or try again (the second line at 430)
			if (g_shop.mServed >= 251 && g_shop.mCover > 0)
				g_shop.mCover -= 5;
			if (g_shop.mServed < 251 || needed == -1)
			{
				ObjectWorld::animate(object, 0.0f, 20.0f, 0.15f);
				if (v[SH_LINE] == 0.0f && v[SH_SCROLL] > 10.0f)
				{
					world.playSound(world.random() < 0.5f ? "ChefBabble1" : "ChefBabble2");
					v[SH_LINE] = 1.0f;
				}
			}
			else
			{
				const bool short_ = tips < needed;
				if (short_)
					ObjectWorld::animate(object, 0.0f, 20.0f, 0.1f);
				else
					ObjectWorld::animate(object, 20.0f, 20.0f, 0.15f);
				if (v[SH_LINE] == 0.0f)
				{
					g_shop.mChefChannel = world.playSound(short_ ? "ChefTryAgain1" : "ChefExcellent1");
					world.playTune(8);
					v[SH_LINE] = 1.0f;
				}
				if (v[SH_SCROLL] > 430.0f && v[SH_LINE] < 2.0f)
				{
					world.stopSound(std::exchange(g_shop.mChefChannel, -1));
					world.playSound((v[SH_STARS] == 4.0f || v[SH_STARS] == 3.0f) ? "ChefExcellent2" : "ChefTryAgain2");
					v[SH_LINE] = 2.0f;
				}
			}
			if (g_shop.mServed > 400 && v[SH_SCROLL] < v[SH_TARGET])
				v[SH_SCROLL] += 0.5f;
			if (g_shop.mPhase != 1)
				return;

			// A star won: it blinks 500 ticks (ShopBlink each blink; in the last 64 its burst and ShopStar)
			v[SH_TICKS] += 1.0f;
			if (v[SH_BLINK] > 0.0f)
			{
				v[SH_BLINK] -= 1.0f;
				if ((int32(v[SH_BLINK]) & 0x20) == 0)
					v[SH_BLINK_SOUND] = 0.0f;
				else if (v[SH_BLINK_SOUND] == 0.0f)
				{
					world.playSound("ShopBlink");
					if (v[SH_BLINK] < 64.0f)
					{
						world.playSound("ShopStar");
						starBurst(world, int32(v[SH_STARS]));
					}
					v[SH_BLINK_SOUND] = -1.0f;
				}
			}
			if (failed)
			{
				if (v[SH_STAGE] == 0.0f)
				{
					v[SH_TARGET] = 80.0f;
					v[SH_STAGE] = 1.0f;
					v[SH_TICKS] = 0.0f;
				}
				return;
			}
			// The summary's stages: scrolled to each part, counted, a star or not
			const auto star = [&]
			{
				v[SH_BLINK] = 500.0f;
				v[SH_STARS] += 1.0f;
			};
			const auto award = [&](bool won)
			{
				if (won)
				{
					star();
					v[SH_TICKS] = -250.0f;
				}
				else
				{
					v[SH_TICKS] = 250.0f;
					world.playSound("ShopNoStar");
				}
			};
			// The stage's ticks go on twice a tick in these (as the game's)
			const auto next = [&](float stage, int32 after, bool scroll)
			{
				const float was = v[SH_TICKS];
				v[SH_TICKS] += 1.0f;
				if (was > float(after))
				{
					if (scroll)
						v[SH_TARGET] += 100.0f;
					v[SH_STAGE] = stage;
					v[SH_TICKS] = 0.0f;
					return true;
				}
				return false;
			};
			const auto& t = world.getProfile().mLevels;
			const int32 possible = t[LEVEL_TIPS_POSSIBLE][size_t(level.mNumber) % SETTINGS_LEVEL_SLOTS];
			const int32 coins = int32(world.getCoins());
			const int32 step = (coins > 199) ? 5 : 10;
			switch (int(v[SH_STAGE]))
			{
			case 0:
				v[SH_TARGET] = 80.0f;
				if (g_shop.mServed > 400)
					v[SH_STAGE] = 1.0f;
				v[SH_TICKS] = 0.0f;
				break;
			case 1:
				if (v[SH_SCROLL] >= v[SH_TARGET])
				{
					v[SH_BLINK] = 500.0f;
					v[SH_STAGE] = 2.0f;
					v[SH_STARS] += 1.0f;
				}
				break;
			case 2:		next(3.0f, 1750, true); break;
			case 3:		next(4.0f, 750, false); break;
			case 4:
				// The tips counted one each 25 ticks (the stage waits while counting)
				v[SH_TIPS] += 1.0f;
				v[SH_TIP_ROW] += 1.0f;
				if (std::min(int32(v[SH_TIPS]) / 25, tips) != tips)
					v[SH_TICKS] = 0.0f;
				if (next(5.0f, 100, false))
					award(tips == possible);
				break;
			case 5:		next(6.0f, 1000, true); break;
			case 6:
				if (next(7.0f, 500, false))
					v[SH_PICKUP_ROW] = 0.0f;
				break;
			case 7:
				v[SH_PICKUP_ROW] += 1.0f;
				v[SH_PICKUPS] += 1.0f;
				if (std::min(int32(v[SH_PICKUPS]) / step, coins) != coins)
					v[SH_TICKS] = 0.0f;
				if (next(8.0f, 100, false))
					award(coins == level.mCoinsInLevel);
				break;
			case 8:		next(9.0f, 1000, true); break;
			case 9:		next(10.0f, 500, false); break;
			case 10:
				if (next(11.0f, 100, false))
				{
					if (world.isChiliTaken())
						star();
					else
						world.playSound("ShopNoStar");
				}
				break;
			case 11:	next(12.0f, 1500, true); break;
			default:	break;
			}

			// The counts click as they go up (the pickups' every second), the rows start over when full (ShopLine;
			// the pickups' looks rolled again)
			const int32 tipsShown = std::min(int32(v[SH_TIPS]) / 25, tips);
			if (g_shop.mClicked[0] < tipsShown)
			{
				world.playSound("ShopCount");
				g_shop.mClicked[0] = tipsShown;
			}
			const int32 pickupsShown = std::min(int32(v[SH_PICKUPS]) / step, coins);
			if (g_shop.mClicked[1] < pickupsShown && (pickupsShown & 1) == 0)
			{
				world.playSound("ShopCount");
				g_shop.mClicked[1] = pickupsShown;
			}
			if (250 < int32(v[SH_TIP_ROW]) && int32(v[SH_TIP_ROW_START]) + 10 < tips)
			{
				v[SH_TIP_ROW] = 0.0f;
				v[SH_TIP_ROW_START] += 10.0f;
				world.playSound("ShopLine");
			}
			if (step * 20 < int32(v[SH_PICKUP_ROW]) && int32(v[SH_PICKUP_ROW_START]) + 20 < coins)
			{
				v[SH_PICKUP_ROW] = 0.0f;
				v[SH_PICKUP_ROW_START] += 20.0f;
				rollPickupLooks(world);
				world.playSound("ShopLine");
			}
		}

		// A greedy wrap of a word list text at a width ('@' its line breaks), each line 14 below the last
		void drawWrapped(const DrawContext& context, const GfxImage& font, std::string_view text, float x, float y, int width)
		{
			std::vector<std::string> lines(1);
			size_t start = 0;
			while (start <= text.size())
			{
				size_t end = text.find_first_of(" @", start);
				const std::string_view word = text.substr(start, (end == std::string_view::npos) ? std::string_view::npos : end - start);
				std::string& line = lines.back();
				const std::string joined = line.empty() ? std::string(word) : line + " " + std::string(word);
				if (!line.empty() && textWidth(font, joined, LINE_FONT, -1) >= width)
					lines.emplace_back(word);
				else
					line = joined;
				if (end == std::string_view::npos)
					break;
				if (text[end] == '@')
					lines.emplace_back();
				start = end + 1;
			}
			for (size_t n = 0; n < lines.size(); ++n)
				drawText(context, font, lines[n], x, y + 14.0f * float(n), LINE_FONT, -1);
		}

		// The summary in its window (rows 387-466), scrolled up by +0xc8
		void drawSummary(const ObjectWorld& world, const GameObject& object, const DrawContext& screen, const GfxImage& system)
		{
			const auto& v = object.mVars;
			const float s = v[SH_SCROLL];
			const LevelState& level = world.getLevel();
			const SettingsProfile& profile = world.getProfile();
			const auto text = [&](size_t word, float x, float y, int font)
			{
				drawText(screen, system, world.getWord(word), x, y - s, font, -1);
			};
			const auto icon = [&](int frame, float y) { drawFrame(screen, frame, 30.0f, y - s, 0.0f, 0.0f); };
			if (level.mTipsNeeded == -1)
			{
				// A new profile: the chef's hint
				const int32 hint = std::max(profile.mValues[VALUE_HINT], 0);
				icon(192, 480.0f);
				text((hint == 0) ? 30 : 29, 100.0f, 475.0f, TITLE_FONT);
				drawWrapped(screen, system, world.getWord(size_t(68 + hint)), 100.0f, 495.0f - s, 520);
				return;
			}
			if (level.mTips < level.mTipsNeeded)
			{
				icon(191, 480.0f);
				text(31, 95.0f, 485.0f, TITLE_FONT);
				drawWrapped(screen, system, formatWord(world.getWord(32), level.mTipsNeeded), 95.0f, 505.0f - s, 500);
				return;
			}
			icon(190, 480.0f);
			text(33, 95.0f, 490.0f, TITLE_FONT);
			icon(193, 580.0f);
			text(34, 95.0f, 590.0f, TITLE_FONT);
			const int32 tips = std::min(int32(v[SH_TIPS]) / 25, level.mTips);
			const int32 possible = profile.mLevels[LEVEL_TIPS_POSSIBLE][size_t(level.mNumber) % SETTINGS_LEVEL_SLOTS];
			drawText(screen, system, std::to_string(tips), 95.0f, 610.0f - s, NUMBER_FONT, -1);
			drawText(screen, system, formatWord(world.getWord(13), possible), 110.0f, 610.0f - s, LINE_FONT, -1);
			// The tip coins' row: ten at a time, each growing (21 down to 17)
			for (int k = 0; k <= 10; ++k)
				if (25 * k < int(v[SH_TIP_ROW]) && int(v[SH_TIP_ROW_START]) + k < level.mTips)
					drawFrame(screen, std::max(21 - (int(v[SH_TIP_ROW]) - 25 * k) / 10, 17), float(k) * 25.0f + 190.0f, 595.0f - s, 0.0f, 0.0f);
			icon(194, 680.0f);
			text(12, 95.0f, 690.0f, TITLE_FONT);
			const int32 coins = int32(world.getCoins());
			const int32 step = (coins > 199) ? 5 : 10;
			const int32 pickups = std::min(int32(v[SH_PICKUPS]) / step, coins);
			drawText(screen, system, std::to_string(pickups), 95.0f, 710.0f - s, NUMBER_FONT, -1);
			drawText(screen, system, formatWord(world.getWord(13), level.mCoinsInLevel), 117.0f, 710.0f - s, LINE_FONT, -1);
			for (int k = 0; k <= 20; ++k)
				if (step * k < int(v[SH_PICKUP_ROW]) && int(v[SH_PICKUP_ROW_START]) + k < coins)
					drawFrame(screen, g_shop.mPickupLooks[size_t(k) % 20], float(k) * 12.0f + 190.0f, 700.0f - s, 0.0f, 0.0f);
			icon(109, 780.0f);
			text(35, 95.0f, 790.0f, TITLE_FONT);
			text(world.isChiliTaken() ? 36 : 37, 95.0f, 810.0f, world.isChiliTaken() ? NUMBER_FONT : LINE_FONT);
			icon(192, 880.0f);
			const int32 stars = int32(v[SH_STARS]);
			text((stars == 4) ? 41 : (stars == 3) ? 40 : (stars == 2) ? 39 : 38, 95.0f, 890.0f, TITLE_FONT);
			text(42, 95.0f, 910.0f, LINE_FONT);
		}

		void shopDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			const auto& v = object.mVars;
			Framebuffer& image = context.mImage;
			const DrawContext screen { image, context.mSheets, 0, 0, context.mTickCount };
			if (context.mTickCount < 381)
			{
				image.fill(0);
				return;
			}
			if (const GfxImage* background = context.mSheets("Graphics/Shop.gfx"))
				blitImage(image, *background);
			const LevelState& level = world.getLevel();
			const bool idle = g_shop.mServed < 251 || level.mTipsNeeded == -1;
			drawFrame(screen, int(object.mFrame), 460.0f, idle ? 184.0f : 170.0f, 0.0f, 0.0f, INT_MAX, idle ? CHEF_IDLE : CHEF);
			drawFrame(screen, 2, 490.0f, 247.0f, 0.0f, 0.0f, INT_MAX, SHOP_SPRITES);
			if (level.mTips < level.mTipsNeeded)
			{
				drawFrame(screen, 0, 3.0f, 3.0f, 0.0f, 0.0f, INT_MAX, SHOP_SPRITES);
				drawFrame(screen, 1, 515.0f, 3.0f, 0.0f, 0.0f, INT_MAX, SHOP_SPRITES);
			}
			// The top bar's black, uncovered from the left once the tips are thrown
			if (level.mTipsNeeded == -1 || g_shop.mServed < 250)
				image.fillRect(0, 0, image.getWidth(), 60, 0);
			image.fillRect(640 - g_shop.mCover, 0, 640, 60, 0);
			const GfxImage* system = context.mSheets(SYSTEM_GFX);
			if (nullptr == system)
				return;
			if (level.mTipsNeeded != -1)
			{
				const std::string_view title = world.getWord(28);
				drawText(screen, *system, title, 555.0f - float(textWidth(*system, title, LINE_FONT, -1) / 2), 445.0f, LINE_FONT, -1);
				const int32 stars = int32(v[SH_STARS]);
				for (int32 n = 0; n < 4; ++n)
				{
					drawFrame(screen, 186, STAR_X[n] - 14.0f, 415.0f, 0.0f, 0.0f);
					if (stars > n + 1 || (stars == n + 1 && (v[SH_BLINK] == 0.0f || (context.mTickCount & 63) > 32)))
						drawFrame(screen, 187, STAR_X[n] - 14.0f, 415.0f, 0.0f, 0.0f);
				}
			}
			// The summary clipped to its window: what it drew outside put back
			const Framebuffer before = image;
			drawSummary(world, object, screen, *system);
			for (int y = 0; y < image.getHeight(); ++y)
				if (y < 387 || y >= 466)
					std::copy_n(before.getRow(y), image.getWidth(), image.getRow(y));
		}

		// _SkaterShop (0x415780): rolls in from −50 to 370 eased over 400 ticks (frames 0-15; its roll sound), throws a
		// tip coin every 32 ticks at 370 until the level's tips are on the counter (each a Swosch), then counts the
		// ticks since (0x8fc880); told to leave it rolls back out eased (16-27)
		enum SkaterShopVar { SS_START, SS_SHIFT, SS_THROWN };

		void skaterShopCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVars[SS_START] = object.mX;
			world.setPlayer(&object);
			object.mMirrored = true;
			int32& roll = world.rollChannel();
			if (roll == -1)
				roll = world.playSound("SkaterRoll", 44100, 160);
		}

		void skaterShopTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const int32 tips = world.getLevel().mTips;
			if (g_shop.mServed > 250)
				v[SS_THROWN] = float(tips);
			if (int32(object.mX) == 370 && int32(v[SS_THROWN]) < tips && (world.getTickCount() & 31) == 0)
			{
				world.create(*findObjectType("_ShopCoin"), object.mX, object.mY - 50.0f, false);
				v[SS_THROWN] += 1.0f;
				world.playSingle("Swosch", 44100, 224);
			}
			if (int32(v[SS_THROWN]) == tips)
				++g_shop.mServed;
			int32& roll = world.rollChannel();
			if (g_shop.mSkater == 0)
			{
				const float t = std::clamp(v[SS_SHIFT] * 0.0025f, 0.0f, 1.0f);
				if (v[SS_SHIFT] * 0.0025f > 1.0f && roll >= 0)
					world.stopSound(std::exchange(roll, -1));
				v[SS_SHIFT] += 1.0f;
				object.mX = v[SS_START] + (1.0f - (sine(t * 3.1415927f + 1.5707964f) + 1.0f) * 0.5f) * 420.0f;
				ObjectWorld::animate(object, 0.0f, 16.0f, 0.08f);
				return;
			}
			if (g_shop.mSkater == 1)
			{
				v[SS_SHIFT] = 0.0f;
				object.mMirrored = false;
				g_shop.mSkater = 2;
				if (roll == -1)
					roll = world.playSound("SkaterRoll", 44100, 160);
				return;
			}
			v[SS_SHIFT] += 1.0f;
			const float t = std::clamp(v[SS_SHIFT] * 0.0025f, 0.0f, 1.0f);
			object.mX = v[SS_START] + (sine(t * 3.1415927f + 1.5707964f) + 1.0f) * 0.5f * 420.0f;
			ObjectWorld::animate(object, 16.0f, 12.0f, 0.08f);
		}

		// _ShopCoin (0x415640): a tip thrown onto the counter (1.2, −1.8, gravity 0.02), after 150 ticks `_Particles`,
		// CoinGet and CoinCollect; drawn (207) left of the wipe
		void shopCoinCreate(ObjectWorld& world, GameObject& object)
		{
			(void)world;
			object.mSpeedX = 1.2f;
			object.mSpeedY = -1.8f;
			object.mVars[0] = 150.0f;
			object.mVisible = false;
		}

		void shopCoinTick(ObjectWorld& world, GameObject& object)
		{
			object.mX += object.mSpeedX;
			object.mSpeedY += 0.02f;
			object.mY += object.mSpeedY;
			object.mVars[0] -= 1.0f;
			if (object.mVars[0] < 1.0f)
			{
				object.mDead = true;
				world.create(*findObjectType("_Particles"), object.mX, object.mY, false);
				world.playSingle("CoinGet", 44100, 192);
				world.playSingle("CoinCollect", world.soundFrequency(40000, 4100), 192);
			}
		}

		void shopCoinDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			(void)world;
			const int width = context.mImage.getWidth();
			drawFrame(context, 207, object.mX, object.mY, 0.5f, 0.5f, INT_MAX, SPRITES_GFX, 0, width - int(g_shop.mWipe * float(width) / 640.0f));
		}

		constexpr Behaviour SHOP_BEHAVIOURS[] = {
			{ "_Shop", shopCreate, shopTick, shopDraw },
			{ "_SkaterShop", skaterShopCreate, skaterShopTick, nullptr },
			{ "_ShopCoin", shopCoinCreate, shopCoinTick, shopCoinDraw },
		};
	}

	std::span<const Behaviour> shopBehaviours()
	{
		return SHOP_BEHAVIOURS;
	}

}

namespace hanatoka::pizzapanic
{

	void drawShopCover(const ObjectWorld& world, Framebuffer& image)
	{
		using behaviour::g_shop;
		if (world.getTickCount() < 381)
			return;
		// The shutter opening from the middle (1.5 a tick from tick 380), the wipe out from the right
		if (g_shop.mPhase == 0)
		{
			const int open = std::clamp(int((float(g_shop.mTicks) - 380.0f) * 1.5f), 0, 240);
			image.fillRect(0, 0, image.getWidth(), 240 - open, 0);
			image.fillRect(0, 240 + open, image.getWidth(), 240 - open, 0);
		}
		else if (g_shop.mPhase == 3)
		{
			const int wipe = int(g_shop.mWipe * float(image.getWidth()) / 640.0f);		// (a wider image: across all of it)
			image.fillRect(image.getWidth() - wipe, 0, wipe, image.getHeight(), 0);
		}
	}

}
