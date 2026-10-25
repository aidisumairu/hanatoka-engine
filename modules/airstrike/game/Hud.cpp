#include "airstrike/game/Hud.h"

#include "airstrike/game/Sound.h"
#include "airstrike/game/World.h"

#include <string>


namespace hanatoka::airstrike
{

	namespace
	{
		using Rect = std::array<float, 4>;

		constexpr std::array<int, 256> GLYPH_ADVANCE = {
			 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
			 8, 17, 17, 12, 14, 14, 11, 19, 19,  9,  9, 20, 21, 21, 12,  0,
			10,  3,  7, 12, 14, 19, 16,  4,  5,  5,  9, 12,  3,  7,  4, 15,
			14,  8, 12, 13, 14, 13, 13, 13, 13, 13,  3,  3, 11, 11, 11, 11,
			18, 15, 13, 13, 14, 11, 11, 14, 14,  3, 11, 13, 11, 17, 15, 13,
			13, 15, 13, 13, 13, 13, 15, 23, 15, 14, 13,  5,  8,  5, 11, 12,
			 5, 11, 11, 11, 11, 11,  7, 11, 10,  3,  4, 10,  3, 18, 10, 11,
			11, 11,  9, 11,  9, 10, 11, 16, 10, 10, 10,  6,  3,  6, 11,  0,
			 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
			 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
			 0,  0,  0,  0,  0,  0,  0,  0, 12,  0,  0,  0,  0,  0,  0,  0,
			 0,  0,  0,  0,  0,  0,  0,  0, 12,  0,  0,  0,  0,  0,  0,  0,
			15, 13, 12, 14, 13, 12, 14, 12, 14, 14, 13, 14, 15, 13, 13, 13,
			11, 13, 12, 13, 12, 12, 12, 12, 15, 15, 15, 14, 12, 12, 15, 14,
			11, 12, 11, 11, 13, 11, 14, 11, 13, 13, 13, 13, 15, 13, 12, 13,
			13, 12, 12, 14, 12, 12, 13, 13, 13, 14, 14, 14, 11, 11, 14, 11 };

		// The sheets' rectangles (mainbar2.tga, 256 × 256; v up)
		constexpr Rect HEALTH_FRAME = { 0.0f, 0.734375f, 0.90625f, 0.8671875f };
		constexpr Rect SCORE_FRAME = { 0.90625f, 0.6015625f, 0.0f, 0.734375f };		// mirrored
		constexpr Rect SCORE_FRAME_LEFT = { 0.0f, 0.6015625f, 0.90625f, 0.734375f };	// multiplayer's player 1
		constexpr Rect PANEL = { 0.0f, 0.3671875f, 0.33984375f, 0.6015625f };
		constexpr Rect SELECTION = { 0.08203125f, 0.2578125f, 0.2890625f, 0.2578125f };

		// Per weapon: the upgrade levels it has (0x49e1c4), its icon in weapons.tga (0x49e1e8)
		constexpr std::array<int, PlayerRecord::UPGRADE_KINDS> UPGRADE_LEVELS = { 4, 5, 7, 8, 5, 5, 4, 5, 3 };
		constexpr std::array<Rect, PlayerRecord::UPGRADE_KINDS> WEAPON_ICONS = { {
			{ 0.0f, 0.727f, 0.258f, 1.0f }, { 0.516f, 0.727f, 0.774f, 1.0f }, { 0.774f, 0.453f, 1.0f, 0.727f },
			{ 0.0f, 0.453f, 0.258f, 0.727f }, { 0.258f, 0.453f, 0.516f, 0.727f }, { 0.516f, 0.453f, 0.774f, 0.727f },
			{ 0.258f, 0.727f, 0.516f, 1.0f }, { 0.774f, 0.727f, 1.0f, 1.0f }, { 0.0f, 0.18f, 0.258f, 0.453f } } };
		// missiles.tga (0x49e278)
		constexpr std::array<Rect, PlayerRecord::MISSILE_KINDS> MISSILE_ICONS = { {
			{ 0.0f, 0.727f, 0.258f, 1.0f }, { 0.516f, 0.727f, 0.774f, 1.0f }, { 0.258f, 0.727f, 0.516f, 1.0f },
			{ 0.774f, 0.727f, 0.998f, 1.0f }, { 0.0f, 0.501f, 0.258f, 0.727f } } };

		// items.tga, power-ups 0 … 9 (0x407d20's switch); 6, 7 and 9 always opaque white, 0 grey while not the current
		// one; 10 … 15 have none
		struct PowerUpIcon
		{
			Rect mRect;
			BlendMode mBlend;
			bool mWhite;
		};
		constexpr std::array<PowerUpIcon, 10> POWER_UP_ICONS = { {
			{ { 0.0f, 0.453f, 0.258f, 0.727f }, BlendMode::Add, false },
			{ { 0.774f, 0.727f, 0.998f, 1.0f }, BlendMode::Alpha, false },
			{ { 0.258f, 0.727f, 0.516f, 1.0f }, BlendMode::Alpha, false },
			{ { 0.516f, 0.727f, 0.774f, 1.0f }, BlendMode::Alpha, false },
			{ { 0.258f, 0.453f, 0.516f, 0.727f }, BlendMode::Alpha, false },
			{ { 0.516f, 0.453f, 0.774f, 0.727f }, BlendMode::Alpha, false },
			{ { 0.0f, 0.727f, 0.258f, 1.0f }, BlendMode::Alpha, true },
			{ { 0.0f, 0.18f, 0.258f, 0.453f }, BlendMode::Alpha, true },
			{ { 0.774f, 0.453f, 0.998f, 0.727f }, BlendMode::Alpha, false },
			{ { 0.258f, 0.18f, 0.516f, 0.453f }, BlendMode::Alpha, true } } };

		// A character's cell in a font sheet: 8 columns of 0.125, 16 rows of 0.0625 from the top (the original's signed
		// division and remainder)
		Rect glyphCell(int character, float width, float height)
		{
			const float u = float(character % 8) * 0.125f;
			const float v = 0.9375f - float(character / 8) * 0.0625f;
			return { u, v, u + width, v + height };
		}

		// The selected item's count colour and the others'
		constexpr std::array<float, 4> SELECTED_COUNT = { 0.8156863f, 0.2509804f, 0.0f, 1.0f };
		constexpr std::array<float, 4> COUNT = { 0.5019608f, 0.03137255f, 0.0f, 1.0f };
		constexpr uint32 SELECTED = 0xffffffffu, NOT_SELECTED = 0x40ffffffu;		// white, a quarter opaque
	}

	HudTexture loadingComic(int comic, int column, int row)
	{
		return HudTexture(uint8(HudTexture::LoadingComics) + ((comic < 0) ? 18 + row * 4 + column : comic * 6 + column * 2 + row));
	}

	HudTextureFile hudTextureFile(HudTexture texture)
	{
		// The loading comics' pieces (no mipmaps: 0x438550, 0x436e70)
		if (texture >= HudTexture::LoadingComics && texture < HudTexture::LoadingComicsEnd)
		{
			static const std::array<std::string, 26> PATHS = []()
			{
				std::array<std::string, 26> paths;
				for (int i = 0; i < 26; ++i)
				{
					const std::string name = (i < 18) ? std::to_string(i / 6 + 1) + "_" + std::to_string(i / 2 % 3 + 1) + "_" + std::to_string(i % 2 + 1)
						: "1_" + std::to_string((i - 18) / 4) + "_" + std::to_string((i - 18) % 4);
					paths[size_t(i)] = "gfx\\ui\\comix\\loading" + name + ".tga";
				}
				return paths;
			}();
			return { PATHS[size_t(uint8(texture) - uint8(HudTexture::LoadingComics))].c_str(), false };
		}
		if (texture >= HudTexture::IntroComic && texture < HudTexture::IntroComicEnd)
		{
			static constexpr const char* NAMES[42] = { "1_0_0", "1_0_1", "1_0_2", "1_0_3", "1_1_0", "1_1_1", "1_1_2", "1_1_3",
				"2_0_0", "2_0_1", "2_0_2", "2_0_3", "2_1_0", "2_1_1", "2_1_2", "2_1_3",
				"3_1_0_0", "3_1_0_1", "3_1_0_2", "3_1_0_3", "3_2_0_0", "3_2_0_1", "3_2_1_0", "3_2_1_1", "3_3_0_0", "3_3_0_1",
				"3_4_0_0", "3_4_0_1", "3_4_1_0", "3_4_1_1", "3_5_0_0", "3_5_0_1",
				"4_1_0_0", "4_1_0_1", "4_1_0_2", "4_1_0_3", "4_1_1_0", "4_1_1_1", "4_1_1_2", "4_1_1_3", "4_2_0_0", "4_2_0_1" };
			static const std::array<std::string, 42> PATHS = []()
			{
				std::array<std::string, 42> paths;
				for (size_t i = 0; i < paths.size(); ++i)
					paths[i] = std::string("gfx\\ui\\comix\\intro\\Frame#") + NAMES[i] + ".tga";
				return paths;
			}();
			return { PATHS[size_t(uint8(texture) - uint8(HudTexture::IntroComic))].c_str(), false };		// (0x438550)
		}
		switch (texture)
		{
		case HudTexture::DivoGamesLogo:	return { "gfx\\logo.tga", true };		// (0x40ed10: R_RegisterTexture)
		case HudTexture::MainBar:	return { "gfx\\ui\\mainbar2.tga", false };
		case HudTexture::Life:		return { "gfx\\ui\\life.tga", false };
		case HudTexture::Weapons:	return { "gfx\\ui\\weapons.tga", false };
		case HudTexture::Missiles:	return { "gfx\\ui\\missiles.tga", false };
		case HudTexture::Items:		return { "gfx\\ui\\items.tga", false };
		// (AirStrike 3D's HUD_Init 0x401aa0: R_RegisterTextureNoMip)
		case HudTexture::MainBarAirStrike3D:	return { "gfx\\ui\\mainbar.tga", false };
		case HudTexture::MouseCursor:	return { "gfx\\mc_cur.tga", false };
		case HudTexture::Loading:	return { "menu\\loading.tga", false };
		case HudTexture::Font:		return { "gfx\\ui\\font.tga", true };
		case HudTexture::FontAlpha:	return { "gfx\\ui\\font_alpha.tga", true };
		case HudTexture::Cursor1:	return { "menu\\cursor_1.tga", true };
		case HudTexture::Cursor2:	return { "menu\\cursor_2.tga", true };
		case HudTexture::Logo:		return { "gfx\\logo\\logo.tga", true };
		case HudTexture::Glow:		return { "gfx\\logo\\glow.tga", true };
		case HudTexture::Two3:		return { "gfx\\logo\\two3.tga", true };
		case HudTexture::Clouds:	return { "gfx\\logo\\clouds.tga", true };
		case HudTexture::Interface:	return { "gfx\\ui\\interface.tga", true };
		case HudTexture::Snow:		return { "gfx\\ui\\snow.tga", false };
		case HudTexture::Grid:		return { "gfx\\ui\\grid.tga", true };
		case HudTexture::HelicNa:	return { "gfx\\ui\\helicna.tga", false };
		case HudTexture::GameOver11:	return { "gfx\\ui\\comix\\gameover_1_1.tga", false };
		case HudTexture::GameOver12:	return { "gfx\\ui\\comix\\gameover_1_2.tga", false };
		case HudTexture::GameOver21:	return { "gfx\\ui\\comix\\gameover_2_1.tga", false };
		case HudTexture::GameOver22:	return { "gfx\\ui\\comix\\gameover_2_2.tga", false };
		case HudTexture::GameOver31:	return { "gfx\\ui\\comix\\gameover_3_1.tga", false };
		case HudTexture::GameOver32:	return { "gfx\\ui\\comix\\gameover_3_2.tga", false };
		case HudTexture::GameOverTitle:	return { "gfx\\ui\\comix\\gamov.tga", false };
		case HudTexture::Portraits:	return { "gfx\\ui\\portraits2.tga", false };
		case HudTexture::GameDone11:	return { "gfx\\ui\\comix\\gamedone_1_1.tga", false };
		case HudTexture::GameDone12:	return { "gfx\\ui\\comix\\gamedone_1_2.tga", false };
		case HudTexture::GameDone21:	return { "gfx\\ui\\comix\\gamedone_2_1.tga", false };
		case HudTexture::GameDone22:	return { "gfx\\ui\\comix\\gamedone_2_2.tga", false };
		case HudTexture::GameDone31:	return { "gfx\\ui\\comix\\gamedone_3_1.tga", false };
		case HudTexture::GameDone32:	return { "gfx\\ui\\comix\\gamedone_3_2.tga", false };
		case HudTexture::InterfaceGulf:	return { "gfx\\ui\\interface_gulf.tga", true };
		case HudTexture::LogoGulf:	return { "gfx\\logo\\logo_gulf.tga", true };
		case HudTexture::LinesGulf:	return { "gfx\\logo\\lines_gulf.tga", true };
		// AirStrike 3D's menus' (UI_Init 0x426f50 and the builders: R_RegisterTexture 0x418cf0, with mipmaps)
		case HudTexture::MainMenu1:	return { "menu\\mmenu_1.tga", true };
		case HudTexture::MainMenu2:	return { "menu\\mmenu_2.tga", true };
		case HudTexture::Corner:	return { "menu\\corner.tga", true };
		case HudTexture::YesNo1:	return { "menu\\yesno_1.tga", true };
		case HudTexture::YesNo2:	return { "menu\\yesno_2.tga", true };
		case HudTexture::Back1:		return { "menu\\back_1.tga", true };
		case HudTexture::Back2:		return { "menu\\back_2.tga", true };
		case HudTexture::Start1:	return { "menu\\start_1.tga", true };
		case HudTexture::Start2:	return { "menu\\start_2.tga", true };
		case HudTexture::Scroller1:	return { "menu\\scroller_1.tga", true };
		case HudTexture::Scroller2:	return { "menu\\scroller_2.tga", true };
		case HudTexture::IconBorder:	return { "menu\\icon_border_2.tga", true };
		case HudTexture::Icons1:	return { "menu\\icons_1.tga", true };
		case HudTexture::Icons2:	return { "menu\\icons_2.tga", true };
		case HudTexture::Icons3:	return { "menu\\icons_3.tga", true };
		case HudTexture::Restart1:	return { "menu\\restart_1.tga", true };
		case HudTexture::Restart2:	return { "menu\\restart_2.tga", true };
		case HudTexture::Quit1:		return { "menu\\quit_1.tga", true };
		case HudTexture::Quit2:		return { "menu\\quit_2.tga", true };
		case HudTexture::Continue1:	return { "menu\\continue_1.tga", true };
		case HudTexture::Continue2:	return { "menu\\continue_2.tga", true };
		case HudTexture::ApplyOk1:	return { "menu\\apply_ok_1.tga", true };
		case HudTexture::ApplyOk2:	return { "menu\\apply_ok_2.tga", true };
		case HudTexture::Slider:	return { "menu\\slider.tga", true };
		case HudTexture::SlideButton1:	return { "menu\\slidebutt_1.tga", true };
		case HudTexture::SlideButton2:	return { "menu\\slidebutt_2.tga", true };
		// (Mission Complete's and Game Over's titles: R_RegisterTextureNoMip, 0x423e50, 0x424f50)
		case HudTexture::MissionComplete1:	return { "menu\\miscompl_1.tga", false };
		case HudTexture::MissionComplete2:	return { "menu\\miscompl_2.tga", false };
		case HudTexture::GameOver0:	return { "menu\\gameover_0.tga", false };
		case HudTexture::GameOver3:	return { "menu\\gameover_3.tga", false };
		// (the headers of Top Scores, Options and Configure Controls: 0x429d00, 0x428520, 0x420bd0)
		case HudTexture::TopScores0:	return { "menu\\topscores_0.tga", false };
		case HudTexture::TopScores1:	return { "menu\\topscores_1.tga", false };
		case HudTexture::TopScores2:	return { "menu\\topscores_2.tga", false };
		case HudTexture::OptionsHeader0:	return { "menu\\optionsh_0.tga", false };
		case HudTexture::OptionsHeader1:	return { "menu\\optionsh_1.tga", false };
		case HudTexture::OptionsHeader2:	return { "menu\\optionsh_2.tga", false };
		case HudTexture::ControlsHeader0:	return { "menu\\controlsh_0.tga", false };
		case HudTexture::ControlsHeader1:	return { "menu\\controlsh_1.tga", false };
		case HudTexture::ControlsHeader2:	return { "menu\\controlsh_2.tga", false };
		// (the start-game menu's header: R_LoadTGA and R_UploadTexture without mipmaps, 0x428db0)
		case HudTexture::StartHeader0:	return { "menu\\starth_0.tga", false };
		case HudTexture::StartHeader1:	return { "menu\\starth_1.tga", false };
		case HudTexture::StartHeader2:	return { "menu\\starth_2.tga", false };
		default:					return { "", false };
		}
	}

	int glyphAdvance(uint8 character)
	{
		return GLYPH_ADVANCE[character];
	}

	int textWidth(std::string_view text)
	{
		int width = 0;
		for (char c : text)
		{
			if (c != '{' && c != '}')
				width += glyphAdvance(uint8(c));
		}
		return width;
	}

	void Hud::update(World& world)
	{
		// (the original empties the records after drawing them)
		mQuads.clear();
		const LevelDef* level = world.level();
		if (nullptr == level || level->mIntermission || world.levelEnded() || world.gameOver())
			return;
		addTitle(world);
		// (Hanatoka's: the panels, every one within a half of the screen, kept to that edge of a wider image; the title and
		// the cursor with the layer)
		const size_t panels = mQuads.size();
		if (world.version() == EngineVersion::AirStrike3D)
		{
			// 0x4041b0: the level's name, the panels, then (MouseControl on) mc_cur.tga added at the cursor − (7, 7)
			for (int player = 0; player < (world.multiplayer() ? 2 : 1); ++player)
				addAirStrike3DPanels(world, player, world.multiplayer());
			anchorToSides(panels);
			addMoveCursor(world);
			return;
		}
		if (!world.multiplayer())
			addPanels(world);
		else
		{
			addPlayerPanels(world, 0);
			addPlayerPanels(world, 1);
		}
		// (Mirrored Panels: a negative width made positive from the other edge, the texture's u reversed: the same picture
		// the original meant, which its 2D layer's culling hides)
		if (mMirroredPanels)
		{
			for (Quad2D& quad : mQuads)
			{
				if (quad.mWidth >= 0.0f)
					continue;
				quad.mX += quad.mWidth;
				quad.mWidth = -quad.mWidth;
				std::swap(quad.mTexRect[0], quad.mTexRect[2]);
			}
		}
		anchorToSides(panels);
		addMoveCursor(world);
	}

	void Hud::addMoveCursor(World& world)
	{
		// (the sequels': with Mouse Movement's AirStrike 3D, their own mc_cur.tga, which their HUD_Init loads too; the
		// System Cursor setting: the system's instead)
		if (float x = 0.0f, y = 0.0f; !mSystemCursor && world.cursor2D(x, y))
		{
			setColor(1.0f, 1.0f, 1.0f, 1.0f);
			addPicture(HudTexture::MouseCursor, int32(x) - 7, int32(y) - 7, BlendMode::Add);
		}
	}

	void Hud::addTitle(World& world)
	{
		// From the level's first second: its name typed out at 8 characters a second (each but a space with a sound;
		// shortcut: not played), shown 3 seconds more, faded out in the next, centred at y 500 over a shadow 2 lower
		// and right
		const float time = world.levelTime();
		if (time < 1.0f)
		{
			mTyped = 0;
			return;
		}
		std::string text = world.level()->mName;
		const int width = textWidth(text);
		const float length = float(text.size()) * 0.125f;		// in seconds
		const float shown = time - 1.0f;
		if (length + 4.0f < shown)
			return;
		if (length > shown)
		{
			// Each new character but a space with sounds	ype.wav (2D). Shortcut: the original plays the index HUD_Init
			// registered at start-up, which the level's teardown leaves stale (the menus' order decides what it plays then);
			// here type.wav in the level's table
			const int typed = int32(shown * 8.0f);
			if (typed != mTyped)
			{
				mTyped = typed;
				Sound* sound = world.sound();
				if (text[size_t(typed)] != ' ' && nullptr != sound)
					sound->play(sound->registerSound("sounds\\type.wav", true));
			}
			text.resize(size_t(typed) + 1);
		}
		const double x = 400.0 - double(width) * 0.5;
		uint32 alpha = 0xff;
		if (length + 3.0f < shown)
			alpha = uint32(int32(255.0f - (shown - length - 3.0f) * 255.0f)) & 0xff;
		addTextShadow(text, int32(x + 2.0), 502, alpha << 24);
		addText(text, int32(x), 500, (alpha << 16) | (alpha << 8) | alpha);
	}

	void Hud::addPanels(World& world)
	{
		ScriptMemory& memory = world.machine().memory();
		const uint32 record = world.playerRecord(0);
		const auto count = [&](uint32 field, int kind) { return int32(memory.at(record + field + uint32(kind) * 4)); };

		addLives(world, 0, 15, 32);
		addHealthBar(world, 0, 0.0f, 1.0f);

		// The weapon: its panel, the upgrade levels it has and its own (7 pixels each), its icon
		addQuad(HudTexture::MainBar, 0.0f, 40.0f, 87.0f, 60.0f, PANEL, BlendMode::Alpha);
		const int32 weapon = int32(memory.getFloat(record + PlayerRecord::WEAPON));
		if (uint32(weapon) < uint32(PlayerRecord::UPGRADE_KINDS))
		{
			for (const auto& [level, v0, v1] : { std::array<float, 3>{ float(UPGRADE_LEVELS[size_t(weapon)]), 0.2890625f, 0.3125f },
				std::array<float, 3>{ float(count(PlayerRecord::UPGRADES, weapon)), 0.3359375f, 0.359375f } })
			{
				const float width = level * 7.0f;
				addQuad(HudTexture::MainBar, 18.0f, 51.0f, width, 6.0f, { 0.0625f, v0, (width + 16.0f) * 0.00390625f, v1 }, BlendMode::Add);
			}
			addQuad(HudTexture::Weapons, 15.0f, 57.0f, 66.0f, 35.0f, WEAPON_ICONS[size_t(weapon)], BlendMode::Add);
		}

		// The missiles held, a panel each down the left: the icon (the current one opaque and underlined), the count
		const int32 missile = int32(memory.at(record + PlayerRecord::MISSILE));
		int y = 105;
		for (int kind = 0; kind < PlayerRecord::MISSILE_KINDS; ++kind)
		{
			const int32 held = count(PlayerRecord::MISSILES, kind);
			if (held == 0)
				continue;
			setColor(1.0f, 1.0f, 1.0f, 1.0f);
			addQuad(HudTexture::MainBar, 0.0f, float(y - 5), 87.0f, 60.0f, PANEL, BlendMode::Alpha);
			setColor(missile == kind ? SELECTED : NOT_SELECTED, true);
			addQuad(HudTexture::Missiles, 15.0f, float(y + 12), 66.0f, 35.0f, MISSILE_ICONS[size_t(kind)], BlendMode::Alpha);
			if (missile == kind)
				addQuad(HudTexture::MainBar, 22.0f, float(y), 53.0f, 1.0f, SELECTION, BlendMode::Add);
			mColor = (missile == kind) ? SELECTED_COUNT : COUNT;
			const std::string text = std::to_string(held);
			addDigits(text, int32(80.0 - double(text.size() * 14) * 0.75), y + 8, 0.75f);
			y += 60;
		}

		// The score (this level's and the levels' before), right of the top
		setColor(1.0f, 1.0f, 1.0f, 1.0f);
		addQuad(HudTexture::MainBar, 568.0f, 6.0f, 232.0f, 34.0f, SCORE_FRAME, BlendMode::Alpha);
		setColor(0.7529412f, 0.1882353f, 0.0f, 1.0f);
		const int32 score = int32(memory.getFloat(record + PlayerRecord::SCORES)) + int32(memory.at(record + PlayerRecord::SAVED_SCORE));
		addDigits(std::to_string(score), 600, 17, 1.0f);

		// The power-ups held, a mirrored panel each down the right (a negative count: no count, no underline)
		const int32 powerUp = int32(memory.at(record + PlayerRecord::POWER_UP));
		y = 61;
		for (int kind = 0; kind < PlayerRecord::POWER_UP_KINDS; ++kind)
		{
			const int32 held = count(PlayerRecord::POWER_UPS, kind);
			if (held == 0)
				continue;
			setColor(1.0f, 1.0f, 1.0f, 1.0f);
			addQuad(HudTexture::MainBar, 800.0f, float(y - 17), -87.0f, 60.0f, PANEL, BlendMode::Alpha);
			if (held > 0)
			{
				if (powerUp == kind)
					addQuad(HudTexture::MainBar, 778.0f, float(y - 12), -53.0f, 1.0f, SELECTION, BlendMode::Add);
				mColor = (powerUp == kind) ? SELECTED_COUNT : COUNT;
				const std::string text = std::to_string(held);
				addDigits(text, int32(782.0 - double(text.size() * 14) * 0.75), y - 4, 0.75f);
			}
			setColor(powerUp == kind ? SELECTED : NOT_SELECTED, true);
			if (size_t(kind) < POWER_UP_ICONS.size())
			{
				const PowerUpIcon& icon = POWER_UP_ICONS[size_t(kind)];
				if (icon.mWhite)
					setColor(1.0f, 1.0f, 1.0f, 1.0f);
				else if (kind == 0 && powerUp != 0)
					setColor(0.2509804f, 0.2509804f, 0.2509804f, 1.0f);
				addQuad(HudTexture::Items, 721.0f, float(y), 66.0f, 35.0f, icon.mRect, icon.mBlend);
			}
			y += 60;
		}
	}

	void Hud::addPlayerPanels(World& world, int player)
	{
		// 0x408b00: player 1's column down the left, player 2's down the right. Player 2's frames, panels, level bars
		// and underlines are player 1's mirrored by a negative width (culled, as the single player's power-up panels);
		// its icons and counts are placed, not mirrored
		ScriptMemory& memory = world.machine().memory();
		const uint32 record = world.playerRecord(player);
		const auto count = [&](uint32 field, int kind) { return int32(memory.at(record + field + uint32(kind) * 4)); };
		const bool right = player == 1;
		const float sign = right ? -1.0f : 1.0f;
		const auto x = [&](float left) { return right ? SCREEN_2D_WIDTH - left : left; };
		const float iconX = right ? 719.0f : 15.0f;
		const auto countX = [&](const std::string& text, double left, double rightEdge)
			{ return int32((right ? rightEdge : left) - double(text.size() * 14) * 0.75); };

		if (!right)
			addLives(world, player, 15, 32);
		addHealthBar(world, player, x(0.0f), sign);

		// The score under the health bar: player 1's right-aligned at 200, player 2's from 600
		setColor(1.0f, 1.0f, 1.0f, 1.0f);
		addQuad(HudTexture::MainBar, right ? 568.0f : 0.0f, 40.0f, 232.0f, 34.0f, right ? SCORE_FRAME : SCORE_FRAME_LEFT, BlendMode::Alpha);
		setColor(0.7529412f, 0.1882353f, 0.0f, 1.0f);
		const std::string score = std::to_string(int32(memory.getFloat(record + PlayerRecord::SCORES))
			+ int32(memory.at(record + PlayerRecord::SAVED_SCORE)));
		addDigits(score, right ? 600 : 200 - int32(score.size()) * 14, 51, 1.0f);
		if (right)
			addLives(world, player, 753, -32);

		// The weapon, 34 lower than the single player's
		setColor(1.0f, 1.0f, 1.0f, 1.0f);
		addQuad(HudTexture::MainBar, x(0.0f), 74.0f, sign * 87.0f, 60.0f, PANEL, BlendMode::Alpha);
		const int32 weapon = int32(memory.getFloat(record + PlayerRecord::WEAPON));
		if (uint32(weapon) < uint32(PlayerRecord::UPGRADE_KINDS))
		{
			for (const auto& [level, v0, v1] : { std::array<float, 3>{ float(UPGRADE_LEVELS[size_t(weapon)]), 0.2890625f, 0.3125f },
				std::array<float, 3>{ float(count(PlayerRecord::UPGRADES, weapon)), 0.3359375f, 0.359375f } })
			{
				const float width = level * 7.0f;
				addQuad(HudTexture::MainBar, x(18.0f), 85.0f, sign * width, 6.0f, { 0.0625f, v0, (width + 16.0f) * 0.00390625f, v1 }, BlendMode::Add);
			}
			addQuad(HudTexture::Weapons, iconX, 91.0f, 66.0f, 35.0f, WEAPON_ICONS[size_t(weapon)], BlendMode::Add);
		}

		// The missiles held, then the power-ups held, down the same column, 60 apart
		const int32 missile = int32(memory.at(record + PlayerRecord::MISSILE));
		int y = 139;
		for (int kind = 0; kind < PlayerRecord::MISSILE_KINDS; ++kind)
		{
			const int32 held = count(PlayerRecord::MISSILES, kind);
			if (held == 0)
				continue;
			setColor(1.0f, 1.0f, 1.0f, 1.0f);
			addQuad(HudTexture::MainBar, x(0.0f), float(y - 5), sign * 87.0f, 60.0f, PANEL, BlendMode::Alpha);
			setColor(missile == kind ? SELECTED : NOT_SELECTED, true);
			addQuad(HudTexture::Missiles, iconX, float(y + 8), 66.0f, 35.0f, MISSILE_ICONS[size_t(kind)], BlendMode::Alpha);
			if (missile == kind)
				addQuad(HudTexture::MainBar, x(22.0f), float(y), sign * 53.0f, 1.0f, SELECTION, BlendMode::Add);
			mColor = (missile == kind) ? SELECTED_COUNT : COUNT;
			const std::string text = std::to_string(held);
			addDigits(text, countX(text, 80.0, 780.0), y + 8, 0.75f);
			y += 60;
		}

		const int32 powerUp = int32(memory.at(record + PlayerRecord::POWER_UP));
		y += 12;
		for (int kind = 0; kind < PlayerRecord::POWER_UP_KINDS; ++kind)
		{
			const int32 held = count(PlayerRecord::POWER_UPS, kind);
			if (held == 0)
				continue;
			setColor(1.0f, 1.0f, 1.0f, 1.0f);
			addQuad(HudTexture::MainBar, x(0.0f), float(y - 17), sign * 87.0f, 60.0f, PANEL, BlendMode::Alpha);
			if (held > 0)
			{
				if (powerUp == kind)
					addQuad(HudTexture::MainBar, x(22.0f), float(y - 12), sign * 53.0f, 1.0f, SELECTION, BlendMode::Add);
				mColor = (powerUp == kind) ? SELECTED_COUNT : COUNT;
				const std::string text = std::to_string(held);
				addDigits(text, countX(text, 80.0, 782.0), y - 4, 0.75f);
			}
			setColor(powerUp == kind ? SELECTED : NOT_SELECTED, true);
			if (size_t(kind) < POWER_UP_ICONS.size())
			{
				const PowerUpIcon& icon = POWER_UP_ICONS[size_t(kind)];
				if (icon.mWhite)
					setColor(1.0f, 1.0f, 1.0f, 1.0f);
				else if (kind == 0 && powerUp != 0)
					setColor(0.2509804f, 0.2509804f, 0.2509804f, 1.0f);
				addQuad(HudTexture::Items, right ? 721.0f : 15.0f, float(y), 66.0f, 35.0f, icon.mRect, icon.mBlend);
			}
			y += 60;
		}
	}

	void Hud::addAirStrike3DPanels(World& world, int player, bool coop)
	{
		// mainbar.tga (256 × 256): the health frame, the health bar, a panel; all additive, the frames and panels grey.
		// Single player: the health top left, the weapon under it, the missiles under that (41 apart), the score's frame
		// top right, the power-ups down the right. Co-op: each player's column, player 2's mirrored on the right: the
		// health, the score's frame under it, the weapon, the missiles; the power-ups in a column beside them
		static constexpr Rect FRAME = { 0.0f, 0.8359375f, 0.703125f, 1.0f };
		static constexpr Rect FRAME_MIRRORED = { 0.703125f, 0.8359375f, 0.0f, 1.0f };
		static constexpr Rect PANEL_UV = { 0.0f, 0.375f, 0.2734375f, 0.671875f };
		static constexpr Rect PANEL_MIRRORED = { 0.2734375f, 0.375f, 0.0f, 0.671875f };
		// The weapons' icons (0x456ae0, by p_weapon; its last ten empty) and the missiles' (0x456c20)
		static constexpr std::array<Rect, 10> WEAPONS = { { { 0.0f, 0.727f, 0.258f, 1.0f }, { 0.258f, 0.727f, 0.516f, 1.0f },
			{ 0.516f, 0.727f, 0.774f, 1.0f }, { 0.774f, 0.727f, 0.998f, 1.0f }, { 0.0f, 0.18f, 0.258f, 0.453f },
			{ 0.516f, 0.453f, 0.774f, 0.727f }, { 0.774f, 0.453f, 0.998f, 0.727f }, { 0.0f, 0.453f, 0.258f, 0.727f },
			{ 0.258f, 0.453f, 0.516f, 0.727f }, { 0.258f, 0.18f, 0.516f, 0.453f } } };
		static constexpr std::array<Rect, 5> MISSILES = { { { 0.0f, 0.727f, 0.258f, 1.0f }, { 0.516f, 0.727f, 0.774f, 1.0f },
			{ 0.258f, 0.727f, 0.516f, 1.0f }, { 0.774f, 0.727f, 0.998f, 1.0f }, { 0.0f, 0.501f, 0.258f, 0.727f } } };
		// The power-ups' icons: only the first four have one (the first added)
		static constexpr std::array<Rect, 4> POWER_UPS = { { { 0.0f, 0.453f, 0.258f, 0.727f }, { 0.774f, 0.727f, 0.998f, 1.0f },
			{ 0.258f, 0.727f, 0.516f, 1.0f }, { 0.516f, 0.727f, 0.774f, 1.0f } } };
		constexpr float GREY = 128.0f / 255.0f;
		ScriptMemory& memory = world.machine().memory();
		const uint32 record = world.playerRecord(player);
		const auto count = [&](uint32 field, int kind) { return int32(memory.at(record + field + uint32(kind) * 4)); };
		const bool right = player == 1;
		const auto grey = [this]() { setColor(GREY, GREY, GREY, 1.0f); };
		const auto countText = [this](const std::string& text, float edge, int y)
			{ addDigits(text, int32(edge - double(text.size() * 14) * 0.75), y, 0.75f); };

		addLives(world, player, right ? 753 : 15, right ? -32 : 32, 5);
		// The health: its frame, then the bar (the health / 400) 172 wide at most from x 12 (player 2's to x 788)
		grey();
		addQuad(HudTexture::MainBarAirStrike3D, right ? 610.0f : 10.0f, 10.0f, 180.0f, 21.0f, right ? FRAME_MIRRORED : FRAME, BlendMode::Add);
		if (const Entity* helicopter = world.playerEntity(player))
		{
			const float health = world.get(*helicopter, Field::HEALTH) / 400.0f;
			const float width = health * 172.0f, u = health * 174.0f * 0.00390625f;
			setColor(1.0f, 1.0f, 1.0f, 1.0f);
			addQuad(HudTexture::MainBarAirStrike3D, right ? 788.0f - width : 12.0f, 10.0f, width, 21.0f,
				right ? Rect{ u, 0.671875f, 0.0078125f, 0.8359375f } : Rect{ 0.0078125f, 0.671875f, u, 0.8359375f }, BlendMode::Add);
		}
		// The score (this level's and the saved): single player in the frame top right, co-op in its own under the health
		const std::string score = std::to_string(int32(memory.getFloat(record + PlayerRecord::SCORES))
			+ int32(memory.at(record + PlayerRecord::SAVED_SCORE)));
		grey();
		if (!coop)
			addQuad(HudTexture::MainBarAirStrike3D, 610.0f, 10.0f, 180.0f, 21.0f, FRAME_MIRRORED, BlendMode::Add);
		else
			addQuad(HudTexture::MainBarAirStrike3D, right ? 610.0f : 10.0f, 32.0f, 180.0f, 21.0f, right ? FRAME_MIRRORED : FRAME, BlendMode::Add);
		setColor(192.0f / 255.0f, 48.0f / 255.0f, 0.0f, 1.0f);
		addDigits(score, (!coop || right) ? 630 : 170 - int32(score.size()) * 14, coop ? 34 : 12, 1.0f);

		// The weapon's panel and icon (p_weapon, truncated)
		const float top = coop ? 54.0f : 32.0f;
		const float column = right ? 720.0f : 10.0f;
		const Rect& panel = (coop && !right) ? PANEL_MIRRORED : PANEL_UV;
		grey();
		addQuad(HudTexture::MainBarAirStrike3D, column, top, 70.0f, 39.0f, panel, BlendMode::Add);
		const int32 weapon = int32(memory.getFloat(record + PlayerRecord::WEAPON));
		setColor(1.0f, 1.0f, 1.0f, 1.0f);
		if (weapon >= 0 && size_t(weapon) < WEAPONS.size())
			addQuad(HudTexture::Weapons, column + 1.0f, top + 3.0f, 66.0f, 35.0f, WEAPONS[size_t(weapon)], BlendMode::Add);

		// The missiles held under it, 41 apart: the panel (twice for the current one), the icon, the count orange for the
		// current one, else dark red
		const int32 missile = int32(memory.at(record + PlayerRecord::MISSILE));
		float y = top + 41.0f;
		for (int kind = 0; kind < PlayerRecord::MISSILE_KINDS; ++kind)
		{
			const int32 held = count(PlayerRecord::MISSILES, kind);
			if (held == 0)
				continue;
			grey();
			for (int i = (missile == kind) ? 0 : 1; i < 2; ++i)
				addQuad(HudTexture::MainBarAirStrike3D, column, y, 70.0f, 39.0f, panel, BlendMode::Add);
			setColor(1.0f, 1.0f, 1.0f, 1.0f);
			addQuad(HudTexture::Missiles, column + 1.0f, y + 3.0f, 66.0f, 35.0f, MISSILES[size_t(kind)], BlendMode::Alpha);
			if (missile == kind)
				setColor(208.0f / 255.0f, 64.0f / 255.0f, 0.0f, 1.0f);
			else
				setColor(GREY, 8.0f / 255.0f, 0.0f, 1.0f);
			countText(std::to_string(held), right ? 786.0f : 76.0f, int32(y) + 3);
			y += 41.0f;
		}

		// The power-ups held: single player down the right from y 35, co-op beside the column (x 82, player 2's 648); the
		// count only above 1. (The original sets an unselected count's green alone, its red left as the last set: the
		// score's or the last selected count's; kept)
		const int32 powerUp = int32(memory.at(record + PlayerRecord::POWER_UP));
		const float powerX = !coop ? 720.0f : right ? 648.0f : 82.0f;
		const float iconX = !coop ? 721.0f : right ? 649.0f : 86.0f;
		const float countEdge = !coop ? 786.0f : right ? 714.0f : 148.0f;
		const Rect& powerPanel = (!coop || right) ? PANEL_MIRRORED : PANEL_UV;
		float red = 192.0f / 255.0f;
		y = coop ? 57.0f : 35.0f;
		for (int kind = 0; kind < PlayerRecord::POWER_UP_KINDS; ++kind)
		{
			const int32 held = count(PlayerRecord::POWER_UPS, kind);
			if (held == 0)
				continue;
			grey();
			for (int i = (powerUp == kind) ? 0 : 1; i < 2; ++i)
				addQuad(HudTexture::MainBarAirStrike3D, powerX, y - 3.0f, 70.0f, 39.0f, powerPanel, BlendMode::Add);
			if (held > 1)
			{
				if (powerUp == kind)
					red = 208.0f / 255.0f;
				setColor(red, (powerUp == kind) ? 64.0f / 255.0f : 8.0f / 255.0f, 0.0f, 1.0f);
				countText(std::to_string(held), countEdge, int32(y));
			}
			setColor(1.0f, 1.0f, 1.0f, 1.0f);
			if (size_t(kind) < POWER_UPS.size())
				addQuad(HudTexture::Items, iconX, y, 66.0f, 35.0f, POWER_UPS[size_t(kind)], (kind == 0) ? BlendMode::Add : BlendMode::Alpha);
			y += 41.0f;
		}
	}

	void Hud::addLives(World& world, int player, int x, int step, int most)
	{
		// At most 10 along the bottom (AirStrike 3D's 5), grey
		setColor(0.627451f, 0.627451f, 0.627451f, 1.0f);
		float lives = world.machine().memory().getFloat(world.playerRecord(player) + PlayerRecord::LIVES);
		if (lives > float(most))
			lives = float(most);
		for (int i = 0; i < int32(lives); ++i)
			addPicture(HudTexture::Life, x + i * step, 555, BlendMode::Add);
	}

	void Hud::addHealthBar(World& world, int player, float x, float sign)
	{
		// Its frame, then 17 + 5 pixels per 42nd of the maximum
		setColor(1.0f, 1.0f, 1.0f, 1.0f);
		addQuad(HudTexture::MainBar, x, 6.0f, sign * 232.0f, 34.0f, HEALTH_FRAME, BlendMode::Alpha);
		if (Entity* helicopter = world.playerEntity(player); nullptr != helicopter && helicopter->mMaxHealth > 0.0f)
		{
			float health = world.get(*helicopter, Field::HEALTH);
			if (health > helicopter->mMaxHealth)
			{
				health = helicopter->mMaxHealth;
				world.set(*helicopter, Field::HEALTH, health);
			}
			const float width = float(int32(health / helicopter->mMaxHealth * 42.0f)) * 5.0f + 17.0f;
			addQuad(HudTexture::MainBar, x, 6.0f, sign * width, 34.0f, { 0.0f, 0.8671875f, width * 0.00390625f, 1.0f }, BlendMode::Alpha);
		}
	}

	Quad2D* Layer2D::addQuad(HudTexture texture, float x, float y, float width, float height, const Rect& rect, BlendMode blend)
	{
		if (mQuads.size() >= MAX_2D_QUADS)
			return nullptr;
		Quad2D& quad = mQuads.emplace_back();
		quad.mX = x;
		quad.mY = y;
		quad.mWidth = width;
		quad.mHeight = height;
		quad.mTexRect = rect;
		quad.mTexture = texture;
		quad.mColor = mColor;
		quad.mBlend = blend;
		quad.mAnchor = mAnchor;
		return &quad;
	}

	void Layer2D::anchorToSides(size_t first)
	{
		for (size_t i = first; i < mQuads.size(); ++i)
			mQuads[i].mAnchor = (mQuads[i].mX + mQuads[i].mWidth * 0.5f < SCREEN_2D_WIDTH * 0.5f) ? Anchor::Left : Anchor::Right;
	}

	void Layer2D::addTexels(HudTexture texture, float x, float y, float width, float height, float u, float v, BlendMode blend)
	{
		if (Quad2D* quad = addQuad(texture, x, y, width, height, { u, v, width, height }, blend))
			quad->mTexelRect = true;
	}

	void Layer2D::addPicture(HudTexture texture, int x, int y, BlendMode blend)
	{
		if (Quad2D* quad = addQuad(texture, float(x), float(y), 0.0f, 0.0f, {}, blend))
			quad->mTextureSize = true;
	}

	void Layer2D::addFill(float x, float y, float width, float height, uint32 color, BlendMode blend)
	{
		setColor(color, true);
		addQuad(HudTexture::None, x, y, width, height, {}, blend);
	}

	void Layer2D::addOutline(float x, float y, float width, float height, uint32 color, BlendMode blend)
	{
		addFill(x, y, width + 1.0f, 1.0f, color, blend);
		addFill(x, y + height, width + 1.0f, 1.0f, color, blend);
		addFill(x, y + 1.0f, 1.0f, height - 1.0f, color, blend);
		addFill(x + width, y + 1.0f, 1.0f, height - 1.0f, color, blend);
	}

	void Layer2D::addText(std::string_view text, int x, int y, uint32 color, uint32 flags)
	{
		// Additive, 30 × 15 cells of font.tga; characters from 0x80 from a sheet never loaded (filled quads). Centred or
		// right-aligned by the text's width; with the markup, '{' turns the colour white and '}' back
		if (flags & TEXT_CENTRED)
			x -= textWidth(text) / 2;
		if (flags & TEXT_RIGHT)
			x -= textWidth(text);
		setColor(color, false);
		for (char c : text)
		{
			const uint8 character = uint8(c);
			if ((flags & TEXT_MARKUP) && (character == '{' || character == '}'))
			{
				if (character == '{')
					setColor(1.0f, 1.0f, 1.0f, 1.0f);
				else
					setColor(color, false);
				continue;
			}
			const bool low = character < 0x80;
			addQuad(low ? HudTexture::Font : HudTexture::None, float(x), float(y), 30.0f, 15.0f,
				glyphCell(low ? character : character - 0x80, 0.1171875f, 0.05859375f), BlendMode::Add);
			x += glyphAdvance(character);
		}
	}

	void Layer2D::addTextShadow(std::string_view text, int x, int y, uint32 color)
	{
		// Blended by its alpha, the same cells of font_alpha.tga. Shortcut: characters from 0x80 (the original reads them
		// signed, before its tables) not drawn
		setColor(color, true);
		for (char c : text)
		{
			const uint8 character = uint8(c);
			if (character >= 0x80)
				continue;
			addQuad(HudTexture::FontAlpha, float(x), float(y), 30.0f, 15.0f, glyphCell(character, 0.1171875f, 0.05859375f), BlendMode::Alpha);
			x += glyphAdvance(character);
		}
	}

	void Layer2D::addDigits(std::string_view text, int x, int y, float scale)
	{
		// Additive whole cells of font.tga scaled (32 × 16 at 1), 14 pixels apart, in the current colour
		for (char c : text)
		{
			addQuad(HudTexture::Font, float(x), float(y), scale * 32.0f, scale * 16.0f, glyphCell(c, 0.125f, 0.0625f), BlendMode::Add);
			x = int32(float(x) + 14.0f * scale);
		}
	}

	void Layer2D::setColor(uint32 color, bool keepAlpha)
	{
		mColor = { float(color & 0xff) / 255.0f, float((color >> 8) & 0xff) / 255.0f, float((color >> 16) & 0xff) / 255.0f,
			keepAlpha ? float(color >> 24) / 255.0f : 1.0f };
	}

}
