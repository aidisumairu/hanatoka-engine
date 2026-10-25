/*
*	The HUD's records: the text's width, the lives, the health bar (and its clamp), the missile and power-up panels,
*	the level's name typed out and faded.
*/

#include "framework/Test.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/game/Hud.h"
#include "airstrike/game/World.h"

#include <algorithm>


using namespace hanatoka::airstrike;

namespace
{
	struct Level
	{
		ObjectTable mObjects;
		LevelDef mLevel;
		LevelMap mMap;
		Terrain mTerrain;
		FileSystem mFiles;			// nothing mounted: no scripts or models are read

		Level()
		{
			std::vector<std::string> warnings;
			mObjects.parse("test.obj", "heli { type TYPE_MODEL player health 500 }\n", warnings);
			mLevel.mName = "AB C";
			mLevel.mHeightMin = -100.0f;
			mMap.mWidth = 32;
			mMap.mLength = 64;
			mMap.mHeights.assign(size_t(32) * 64, 0);
			mMap.mTiles.resize(size_t(32) * 64);
		}
	};

	std::vector<Quad2D> quadsOf(const Hud& hud, HudTexture texture)
	{
		std::vector<Quad2D> found;
		std::copy_if(hud.quads().begin(), hud.quads().end(), std::back_inserter(found), [&](const Quad2D& q) { return q.mTexture == texture; });
		return found;
	}

	const Quad2D* quadAt(const Hud& hud, HudTexture texture, float x, float y)
	{
		const auto it = std::find_if(hud.quads().begin(), hud.quads().end(),
			[&](const Quad2D& q) { return q.mTexture == texture && q.mX == x && q.mY == y; });
		return (it != hud.quads().end()) ? &*it : nullptr;
	}
}

HANATOKA_TEST(hud_text_width_skips_the_colour_markup)
{
	HANATOKA_CHECK_EQUAL(glyphAdvance('A'), 15);
	HANATOKA_CHECK_EQUAL(textWidth("A{b}"), 15 + 11);
	HANATOKA_CHECK_EQUAL(textWidth(""), 0);
}

HANATOKA_TEST(hud_panels_show_the_players_record)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	ScriptMemory& memory = world.machine().memory();
	const uint32 record = world.playerRecord(0);
	Entity* heli = world.playerEntity(0);
	HANATOKA_CHECK(nullptr != heli);

	// Two lives, grey, at their own size; a full health bar 17 + 42 × 5 wide
	Hud hud;
	hud.update(world);
	const std::vector<Quad2D> lives = quadsOf(hud, HudTexture::Life);
	HANATOKA_CHECK_EQUAL(lives.size(), size_t(2));
	HANATOKA_CHECK_EQUAL(lives[1].mX, 47.0f);
	// (Aspect Ratio's wider image: the lives at its left edge, the score's frame at its right)
	HANATOKA_CHECK(lives[0].mAnchor == Anchor::Left);
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::MainBar, 568.0f, 6.0f) && quadAt(hud, HudTexture::MainBar, 568.0f, 6.0f)->mAnchor == Anchor::Right);
	HANATOKA_CHECK(lives[0].mTextureSize);
	HANATOKA_CHECK(lives[0].mColor[0] < 0.63f);
	const std::vector<Quad2D> bar = quadsOf(hud, HudTexture::MainBar);
	HANATOKA_CHECK_EQUAL(bar[1].mWidth, 227.0f);

	// Health above the maximum is clamped; half of it is 21 steps
	world.set(*heli, Field::HEALTH, heli->mMaxHealth * 2.0f);
	hud.update(world);
	HANATOKA_CHECK_EQUAL(world.get(*heli, Field::HEALTH), heli->mMaxHealth);
	world.set(*heli, Field::HEALTH, heli->mMaxHealth * 0.5f);
	hud.update(world);
	HANATOKA_CHECK_EQUAL(quadsOf(hud, HudTexture::MainBar)[1].mWidth, 122.0f);

	// A missile kind held and current: its panel, its icon opaque, the underline, its count right-aligned at 80
	memory.at(record + PlayerRecord::MISSILES + 2 * 4) = 3;
	memory.at(record + PlayerRecord::MISSILE) = 2;
	// Power-ups: kind 0 (grey while not current), kind 3 (a negative count: no count), kind 7 (current, always white)
	memory.at(record + PlayerRecord::POWER_UPS + 0 * 4) = 12;
	memory.at(record + PlayerRecord::POWER_UPS + 3 * 4) = uint32(-1);
	memory.at(record + PlayerRecord::POWER_UPS + 7 * 4) = 1;
	memory.at(record + PlayerRecord::POWER_UP) = 7;
	hud.update(world);
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::MainBar, 0.0f, 100.0f));
	const Quad2D* missile = quadAt(hud, HudTexture::Missiles, 15.0f, 117.0f);
	HANATOKA_CHECK(nullptr != missile && missile->mColor[3] == 1.0f);
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::MainBar, 22.0f, 105.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Font, 69.0f, 113.0f));		// '3' at 80 − 14 × 0.75
	const std::vector<Quad2D> items = quadsOf(hud, HudTexture::Items);
	HANATOKA_CHECK_EQUAL(items.size(), size_t(3));
	HANATOKA_CHECK_EQUAL(items[0].mY, 61.0f);
	HANATOKA_CHECK(items[0].mColor[0] < 0.26f && items[0].mColor[3] == 1.0f);
	HANATOKA_CHECK_EQUAL(items[1].mY, 121.0f);
	HANATOKA_CHECK(items[1].mColor[3] < 0.26f);								// not current: a quarter opaque
	HANATOKA_CHECK(nullptr == quadAt(hud, HudTexture::Font, 771.0f, 117.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::MainBar, 800.0f, 164.0f));	// 7's mirrored panel
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Font, 771.0f, 177.0f));		// its count
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::MainBar, 778.0f, 169.0f));	// its underline

	// Nothing once the level has ended
	world.endLevel();
	hud.update(world);
	HANATOKA_CHECK(hud.quads().empty());
}

HANATOKA_TEST(hud_multiplayer_puts_a_column_per_player)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli", "heli" });
	HANATOKA_CHECK(world.multiplayer());
	ScriptMemory& memory = world.machine().memory();
	for (int player = 0; player < 2; ++player)
	{
		const uint32 record = world.playerRecord(player);
		memory.at(record + PlayerRecord::MISSILES + 1 * 4) = 4;
		memory.at(record + PlayerRecord::MISSILE) = 1;
		memory.at(record + PlayerRecord::POWER_UPS + 2 * 4) = 5;
	}

	Hud hud;
	hud.update(world);
	// The lives from both edges; player 2's health bar mirrored from 800
	const std::vector<Quad2D> lives = quadsOf(hud, HudTexture::Life);
	HANATOKA_CHECK_EQUAL(lives.size(), size_t(4));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Life, 753.0f, 555.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Life, 721.0f, 555.0f));
	const Quad2D* frame = quadAt(hud, HudTexture::MainBar, 800.0f, 6.0f);
	HANATOKA_CHECK(nullptr != frame && frame->mWidth == -232.0f);
	// The score frames under the health bars, the weapon icons 34 lower than the single player's
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::MainBar, 0.0f, 40.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::MainBar, 568.0f, 40.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Font, 186.0f, 51.0f));		// '0' right-aligned at 200
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Font, 600.0f, 51.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Weapons, 15.0f, 91.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Weapons, 719.0f, 91.0f));
	// The missile at 139 (icon and count 8 lower), the power-up below it in the same column
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Missiles, 15.0f, 147.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Missiles, 719.0f, 147.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Font, 69.0f, 147.0f));		// '4' at 80 − 14 × 0.75
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Font, 769.0f, 147.0f));		// at 780 − 10.5
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Items, 15.0f, 211.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Items, 721.0f, 211.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Font, 771.0f, 207.0f));		// at 782 − 10.5
}

HANATOKA_TEST(hud_types_the_levels_name_then_fades_it)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.startLevel(level.mLevel, level.mMap, level.mTerrain);
	Hud hud;
	const auto runTo = [&](float time)
	{
		while (world.levelTime() < time)
			world.runFrame(std::min(0.01f, time - world.levelTime()));
		hud.update(world);
	};
	const auto title = [&]			// font.tga's quads at y 500 (not the score's)
	{
		std::vector<Quad2D> found = quadsOf(hud, HudTexture::Font);
		std::erase_if(found, [](const Quad2D& q) { return q.mY != 500.0f; });
		return found;
	};

	runTo(0.9f);
	HANATOKA_CHECK(quadsOf(hud, HudTexture::FontAlpha).empty());
	runTo(1.3f);					// "AB C" at 8 a second: the third character typed
	HANATOKA_CHECK_EQUAL(quadsOf(hud, HudTexture::FontAlpha).size(), size_t(3));
	const std::vector<Quad2D> text = title();
	HANATOKA_CHECK_EQUAL(text.size(), size_t(3));
	HANATOKA_CHECK_EQUAL(text[0].mX, float(int(400.0 - textWidth("AB C") * 0.5)));
	HANATOKA_CHECK_EQUAL(text[0].mY, 500.0f);
	HANATOKA_CHECK(text[2].mAnchor == Anchor::Centre);		// (with the layer, not its half's edge)
	HANATOKA_CHECK_EQUAL(quadsOf(hud, HudTexture::FontAlpha)[0].mX, text[0].mX + 2.0f);
	runTo(3.0f);					// all of it, opaque
	HANATOKA_CHECK_EQUAL(title().size(), size_t(4));
	HANATOKA_CHECK_EQUAL(quadsOf(hud, HudTexture::FontAlpha)[0].mColor[3], 1.0f);
	runTo(5.0f);					// half faded: the shadow's alpha, the text's colour (additive)
	HANATOKA_CHECK_EQUAL(quadsOf(hud, HudTexture::FontAlpha)[0].mColor[3], 127.0f / 255.0f);
	HANATOKA_CHECK_EQUAL(title()[0].mColor[0], 127.0f / 255.0f);
	runTo(5.6f);
	HANATOKA_CHECK(title().empty());
}

HANATOKA_TEST(hud_airstrike3d_has_its_own_panels)
{
	// AirStrike 3D's HUD (0x401ed0): mainbar.tga's health frame at (10, 10) and the bar 172 × health / 400 from 12; the
	// weapon's panel at (10, 32), its icon at (11, 35); a missile's panel 41 lower, twice when current, its count at
	// 76 − 10.5; the score's frame top right
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3D);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	ScriptMemory& memory = world.machine().memory();
	const uint32 record = world.playerRecord(0);
	world.set(*world.playerEntity(0), Field::HEALTH, 200.0f);
	memory.setFloat(record + PlayerRecord::WEAPON, 0.0f);
	memory.at(record + PlayerRecord::MISSILES + 4) = 3;
	memory.at(record + PlayerRecord::MISSILE) = 1;
	Hud hud;
	hud.update(world);
	HANATOKA_CHECK(quadsOf(hud, HudTexture::MainBar).empty());
	const Quad2D* bar = quadAt(hud, HudTexture::MainBarAirStrike3D, 12.0f, 10.0f);
	HANATOKA_CHECK(nullptr != bar && bar->mWidth == 86.0f && bar->mBlend == BlendMode::Add);
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::MainBarAirStrike3D, 610.0f, 10.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Weapons, 11.0f, 35.0f));
	const std::vector<Quad2D> panels = quadsOf(hud, HudTexture::MainBarAirStrike3D);
	HANATOKA_CHECK_EQUAL(std::count_if(panels.begin(), panels.end(), [](const Quad2D& q) { return q.mY == 73.0f; }), 2);
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Missiles, 11.0f, 76.0f));
	HANATOKA_CHECK(nullptr != quadAt(hud, HudTexture::Font, 65.0f, 76.0f));
}

HANATOKA_TEST(hud_mirrored_panels_option_draws_them)
{
	// (Hanatoka's Mirrored Panels) player 2's column, mirrored by a negative width in the original (and culled there),
	// made positive from the other edge with the texture's u reversed
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli", "heli" });
	Hud hud;
	hud.update(world);
	const auto negative = [&hud]() { return std::count_if(hud.quads().begin(), hud.quads().end(), [](const Quad2D& q) { return q.mWidth < 0.0f; }); };
	HANATOKA_CHECK(negative() > 0);
	const Quad2D* frame = quadAt(hud, HudTexture::MainBar, 800.0f, 6.0f);		// player 2's health frame, −232 wide
	HANATOKA_CHECK(nullptr != frame && frame->mWidth == -232.0f);
	const float u0 = frame->mTexRect[0], u1 = frame->mTexRect[2];
	hud.setMirroredPanels(true);
	hud.update(world);
	HANATOKA_CHECK_EQUAL(negative(), 0);
	frame = quadAt(hud, HudTexture::MainBar, 568.0f, 6.0f);
	HANATOKA_CHECK(nullptr != frame && frame->mWidth == 232.0f && frame->mTexRect[0] == u1 && frame->mTexRect[2] == u0);
}
