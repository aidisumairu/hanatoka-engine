/*
*	The world map's object types (docs/re/pizza-panic.md "Objects"): the skater walking the map's paths (SkaterMini) and
*	the markers (Level, Home, Race) chosen to play a level, a race or go to the shop. The path is Main's open tiles
*	(not solid); the skater goes a tile at a time towards its target, never turning back. mVars[n] is the record's
*	+0xc8 + 4n; frames are of MapSprites.gfx.
*/

#include "pizzapanic/game/Behaviours.h"

#include <cstdio>


namespace hanatoka::pizzapanic::behaviour
{

	namespace
	{
		constexpr const char* MAP_SPRITES = "Graphics/MapSprites.gfx";
		constexpr const char* TITLE_SPRITES = "Graphics/TitleSprites.gfx";		// g_spritesSheet on the world map (Level_Begin)
		constexpr float TILE = 32.0f;

		// The ways: 1 left, 2 right, 3 up, 4 down (+0xe0)
		enum Way { WAY_NONE, WAY_LEFT, WAY_RIGHT, WAY_UP, WAY_DOWN };

		// SkaterMini (0x405280): box −10, −10, 20 × 20 (list 1); its place the profile's (values 3, 4) when set. Walking
		// (+0xc8) to a target tile (+0xd0, +0xd4) from the last tile passed (+0xd8, +0xdc): at each tile (+0xcc) a way
		// chosen by the target's angle among the open sides, not back the way it came, else on its way, else it stops.
		// A cursor key (not walking): the target the last open tile that way before a side opens, a marker or 10000
		// pixels. 1 a tick, slowing within 8 of the target. Shortcut: the mouse's target, the obstacles (list 8) and
		// presents (list 4) stopping it (MapObject, MapPresentBox not written yet)
		enum Mini { MINI_WALKING, MINI_CHOOSE, MINI_TARGET_X, MINI_TARGET_Y, MINI_LAST_X, MINI_LAST_Y, MINI_WAY };

		bool isOpen(const ObjectWorld& world, float x, float y)	{ return !world.isTileSolid(x, y); }

		bool isMarkerTile(const ObjectWorld& world, float x, float y)
		{
			const float tx = tileCentre(x);
			const float ty = tileCentre(y);
			for (const auto& [mx, my] : world.getWorldMap().mMarkerTiles)
				if (mx == tx && my == ty)
					return true;
			return false;
		}

		void miniCreate(ObjectWorld& world, GameObject& object)
		{
			world.setPlayer(&object);
			const SettingsProfile& profile = world.getProfile();
			if (profile.mValues[VALUE_MAP_X] != 0 && profile.mValues[VALUE_MAP_Y] != 0)
			{
				object.mX = float(profile.mValues[VALUE_MAP_X]);
				object.mY = float(profile.mValues[VALUE_MAP_Y]);
			}
			ObjectWorld::setBox(object, -10.0f, -10.0f, 20.0f, 20.0f, 1);
		}

		void miniTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			WorldMapState& map = world.getWorldMap();
			map.mSkaterTileX = tileCentre(object.mX);
			map.mSkaterTileY = tileCentre(object.mY);
			world.getProfile().mValues[VALUE_MAP_X] = int32(map.mSkaterTileX);
			world.getProfile().mValues[VALUE_MAP_Y] = int32(map.mSkaterTileY);

			const uint32 held = world.getHeld();
			if (map.mInputWait > 0)
				--map.mInputWait;
			else if (v[MINI_WALKING] == 0.0f && (held & 15) != 0)
			{
				// The first way held whose next tile is open, scanned along
				float x = object.mX;
				float y = object.mY;
				static constexpr std::pair<uint32, std::pair<float, float>> WAYS[] = { { BUTTON_LEFT, { -1.0f, 0.0f } },
					{ BUTTON_RIGHT, { 1.0f, 0.0f } }, { BUTTON_UP, { 0.0f, -1.0f } }, { BUTTON_DOWN, { 0.0f, 1.0f } } };
				for (const auto& [button, way] : WAYS)
				{
					const auto [dx, dy] = way;
					if (!(held & button) || !isOpen(world, object.mX + dx * TILE, object.mY + dy * TILE))
						continue;
					x = object.mX + dx * TILE;
					y = object.mY + dy * TILE;
					for (;;)
					{
						if (isOpen(world, x + dy * TILE, y + dx * TILE) || isOpen(world, x - dy * TILE, y - dx * TILE)
							|| isMarkerTile(world, x, y) || std::abs(x - object.mX) >= 10000.0f || std::abs(y - object.mY) >= 10000.0f)
							break;
						x += dx * TILE;
						y += dy * TILE;
						if (!isOpen(world, x, y))
							break;
					}
					break;
				}
				if (v[MINI_WALKING] == 0.0f)
				{
					v[MINI_LAST_X] = tileCentre(object.mX);
					v[MINI_LAST_Y] = tileCentre(object.mY);
					v[MINI_CHOOSE] = -1.0f;
				}
				v[MINI_WALKING] = -1.0f;
				v[MINI_TARGET_X] = tileCentre(x);
				v[MINI_TARGET_Y] = tileCentre(y);
				if (v[MINI_TARGET_X] == map.mSkaterTileX && v[MINI_TARGET_Y] == map.mSkaterTileY)
					v[MINI_CHOOSE] = v[MINI_WALKING] = 0.0f;
				map.mKeyWalk = true;
				map.mKeyTicks = -50;
			}
			if (map.mKeyWalk)
				++map.mKeyTicks;
			if (world.isFading())
				v[MINI_WALKING] = v[MINI_CHOOSE] = 0.0f;

			// Rolling while walking
			int32& roll = world.rollChannel();
			if (v[MINI_WALKING] != 0.0f)
			{
				map.mStopped = false;
				if (roll == -1)
					roll = world.playSound("SkaterRoll");
			}
			else if (roll >= 0)
			{
				world.stopSound(roll);
				roll = -1;
			}

			const auto stop = [&]
			{
				v[MINI_WAY] = WAY_NONE;
				v[MINI_WALKING] = 0.0f;
				map.mStopped = true;
				map.mStopX = int32(object.mX);
				map.mStopY = int32(object.mY);
			};
			if (v[MINI_CHOOSE] == -1.0f)
			{
				// The open sides, not back the way it came
				v[MINI_CHOOSE] = 0.0f;
				const int way = int(v[MINI_WAY]);
				const bool left = isOpen(world, object.mX - TILE, object.mY) && way != WAY_RIGHT;
				const bool right = isOpen(world, object.mX + TILE, object.mY) && way != WAY_LEFT;
				const bool up = isOpen(world, object.mX, object.mY - TILE) && way != WAY_DOWN;
				const bool down = isOpen(world, object.mX, object.mY + TILE) && way != WAY_UP;
				object.mSpeedX = object.mSpeedY = 0.0f;
				const auto go = [&](Way to)
				{
					object.mSpeedX = (to == WAY_LEFT) ? -1.0f : (to == WAY_RIGHT) ? 1.0f : 0.0f;
					object.mSpeedY = (to == WAY_UP) ? -1.0f : (to == WAY_DOWN) ? 1.0f : 0.0f;
					v[MINI_WAY] = float(to);
				};
				// Math_Angle: 0 down, 90 right, 180 up, 270 left
				const float dx = v[MINI_TARGET_X] - map.mSkaterTileX;
				const float dy = v[MINI_TARGET_Y] - map.mSkaterTileY;
				int angle = (dx == 0.0f && dy == 0.0f) ? 0 : int(float(std::atan2(double(dx), double(dy))) * 57.295776f);
				if (angle < 0)
					angle += 360;
				if (angle >= 45 && angle < 135)
				{
					if (right)
						go(WAY_RIGHT);
					else if (angle < 90 && down)
						go(WAY_DOWN);
					else if (up)
						go(WAY_UP);
				}
				else if (angle >= 135 && angle < 225)
				{
					if (up)
						go(WAY_UP);
					else if (angle < 180 && right)
						go(WAY_RIGHT);
					else if (left)
						go(WAY_LEFT);
				}
				else if (angle >= 225 && angle < 315)
				{
					if (left)
						go(WAY_LEFT);
					else if (angle < 270 && up)
						go(WAY_UP);
					else if (down)
						go(WAY_DOWN);
				}
				else if (down)
					go(WAY_DOWN);
				else if (angle >= 315 && left)
					go(WAY_LEFT);
				else if (right)
					go(WAY_RIGHT);
				// None towards it: on its way, or (just set off) any open side
				if (object.mSpeedX == 0.0f && object.mSpeedY == 0.0f
					&& (v[MINI_TARGET_X] != map.mSkaterTileX || v[MINI_TARGET_Y] != map.mSkaterTileY))
				{
					if (way == WAY_LEFT && left)
						go(WAY_LEFT);
					else if (way == WAY_RIGHT && right)
						go(WAY_RIGHT);
					else if (way == WAY_UP && up)
						go(WAY_UP);
					else if (way == WAY_DOWN && down)
						go(WAY_DOWN);
					else if (way == WAY_NONE)
					{
						if (left)
							go(WAY_LEFT);
						else if (right)
							go(WAY_RIGHT);
						else if (up)
							go(WAY_UP);
						else if (down)
							go(WAY_DOWN);
					}
				}
				if (object.mSpeedX == 0.0f && object.mSpeedY == 0.0f)
					stop();
			}

			if (v[MINI_WALKING] == -1.0f)
			{
				// A tile passed: choose again there
				if ((object.mSpeedX > 0.0f && object.mX >= v[MINI_LAST_X] + TILE) || (object.mSpeedX < 0.0f && object.mX <= v[MINI_LAST_X] - TILE)
					|| (object.mSpeedY > 0.0f && object.mY >= v[MINI_LAST_Y] + TILE) || (object.mSpeedY < 0.0f && object.mY <= v[MINI_LAST_Y] - TILE))
					v[MINI_CHOOSE] = -1.0f;
				if (v[MINI_CHOOSE] != -1.0f)
				{
					const float distance = std::hypot(object.mX - v[MINI_TARGET_X], object.mY - v[MINI_TARGET_Y]);
					const float step = (distance >= 8.0f) ? 1.0f : (distance <= 1.0f) ? 0.1f : distance * 0.0625f;
					object.mX += object.mSpeedX * step;
					object.mY += object.mSpeedY * step;
					if (distance < 8.0f && distance < 0.1f)
					{
						object.mX = tileCentre(object.mX);
						object.mY = tileCentre(object.mY);
					}
				}
				else
				{
					// On the tile: snapped to its centre, there or on
					object.mX = tileCentre(object.mX);
					object.mY = tileCentre(object.mY);
					v[MINI_LAST_X] = object.mX;
					v[MINI_LAST_Y] = object.mY;
					if (v[MINI_TARGET_X] == map.mSkaterTileX && v[MINI_TARGET_Y] == map.mSkaterTileY)
					{
						v[MINI_CHOOSE] = 0.0f;
						stop();
					}
				}
			}

			switch (int(v[MINI_WAY]))
			{
			case WAY_UP:	ObjectWorld::animate(object, 12.0f, 4.0f, 0.05f); break;
			case WAY_DOWN:	ObjectWorld::animate(object, 8.0f, 4.0f, 0.05f); break;
			case WAY_LEFT:	ObjectWorld::animate(object, 0.0f, 4.0f, 0.075f); break;
			case WAY_RIGHT:	ObjectWorld::animate(object, 4.0f, 4.0f, 0.075f); break;
			default:		break;
			}
		}

		// Level, Home, Race (0x40ef40): a marker, its number its map object's first int (the profile's slot), box −14,
		// −10, 30 × 21 (list 2). Made: its slot opened (−1 → 0), a done level's look 17, Home done. Shown once the marker
		// it links to is done (a newly done one's blinks 768 ticks, then is seen); bobbing (sin, 8.5 not done, 3.5 done).
		// Chosen (Enter, shift, control or space with the skater on its tile): Home the shop, a race or a level by its
		// number. Drawn: hidden, a dot (20; a race 25); not done (a race: no best) a flag (26); done its stars (28 none,
		// 29 one, all four twinkling with 30); Home its sign (31); the skater on it (50 ticks after a key's walk) its name
		// (text 95 + number) in a yellow box; a new profile's first level text 20 blinking. Shortcuts: the mouse (hover
		// and clicks), the MapStarPuff at a reveal (MapStarPuff not written yet), the cheat showing every marker
		enum Marker { MARKER_STARTED, MARKER_FRAME, MARKER_PHASE, MARKER_BOB, MARKER_NAMED, MARKER_REVEAL };

		constexpr float FRAME_LEVEL = 16.0f;
		constexpr float FRAME_DONE = 17.0f;
		constexpr float FRAME_HOME = 18.0f;
		constexpr float FRAME_RACE = 19.0f;
		constexpr float LIT = 5.0f;			// a marker's frame lit (hovered)

		int32 markerNumber(const GameObject& object)	{ return nullptr != object.mMapObject ? object.mMapObject->mInts[0] : 0; }

		int32& markerTable(ObjectWorld& world, SettingsLevelTable table, int32 number)
		{
			return world.getProfile().mLevels[table][size_t(number) % SETTINGS_LEVEL_SLOTS];
		}

		int32 markerTable(const ObjectWorld& world, SettingsLevelTable table, int32 number)
		{
			return world.getProfile().mLevels[table][size_t(number) % SETTINGS_LEVEL_SLOTS];
		}

		void markerCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			ObjectWorld::setBox(object, -14.0f, -10.0f, 30.0f, 21.0f, 2);
			const int32 number = markerNumber(object);
			int32& state = markerTable(world, LEVEL_STATE, number);
			if (state == -1)
				state = 0;
			if (state > 0 && object.mFrame == FRAME_LEVEL)
				object.mFrame = FRAME_DONE;
			if (object.mFrame == FRAME_HOME)
				state = 1;
			v[MARKER_NAMED] = 0.0f;
			v[MARKER_FRAME] = object.mFrame;
			v[MARKER_PHASE] = world.random() * 10.0f;
		}

		void markerTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			WorldMapState& map = world.getWorldMap();
			const int32 number = markerNumber(object);
			v[MARKER_PHASE] += 0.02f;
			v[MARKER_BOB] = sine(v[MARKER_PHASE] + 1.5f) * (markerTable(world, LEVEL_STATE, number) > 0 ? 3.5f : 8.5f);
			const GameObject* linked = (nullptr != object.mMapObject) ? world.findMadeFrom(object.mMapObject->mLinks[0]) : nullptr;
			if (v[MARKER_STARTED] == 0.0f)
			{
				if (nullptr != linked)
				{
					const int32 other = markerNumber(*linked);
					if (markerTable(world, LEVEL_STATE, other) == 0)
						object.mVisible = false;
					else if (world.seenState(other) == 0)
						v[MARKER_REVEAL] = 1.0f;
				}
				if (object.mVisible)
					map.mMarkerTiles.emplace_back(tileCentre(object.mX), tileCentre(object.mY));
				v[MARKER_STARTED] = 1.0f;
				markerTable(world, LEVEL_RACE, number) = (object.mFrame == FRAME_RACE) ? 1 : 0;
			}

			if (object.mVisible)
			{
				const auto& box = object.mBox;
				const bool pressed = (world.getPressed() & (BUTTON_SHIFT | BUTTON_CONTROL | BUTTON_SPACE | BUTTON_ENTER)) != 0;
				const bool standing = map.mStopped && float(map.mStopX) >= object.mX + box[0] && float(map.mStopX) <= object.mX + box[0] + box[2]
					&& float(map.mStopY) >= object.mY + box[1] && float(map.mStopY) <= object.mY + box[1] + box[3];
				if (standing || pressed)
				{
					object.mFrame = v[MARKER_FRAME] + LIT;
					if (!world.isFading() && pressed && tileCentre(object.mX) == map.mSkaterTileX && tileCentre(object.mY) == map.mSkaterTileY)
					{
						LevelState& level = world.getLevel();
						char name[32];
						if (object.mFrame == FRAME_HOME + LIT)
							std::snprintf(name, sizeof(name), "Shop");
						else
						{
							const bool race = object.mFrame == FRAME_RACE + LIT;
							std::snprintf(name, sizeof(name), race ? "Race%02d" : "Level%02d", number);
							level.mNumber = number;
							level.mRace = race;
							if (race)
								level.mStarCoins = { object.mMapObject->mInts[1], object.mMapObject->mInts[2], object.mMapObject->mInts[3] };
						}
						world.leaveMap(name);
					}
				}
				object.mFrame = v[MARKER_FRAME];

				// Its name shown (the skater on it, 50 ticks after a key's walk; not the hint's marker), its sound once
				const GameObject* player = world.getPlayer();
				const bool shown = !world.isFading() && !(world.isMapHint() && number == 2) && map.mKeyWalk && map.mKeyTicks > 0
					&& nullptr != player && world.findOverlap(object, 1) == player;
				if (shown && v[MARKER_NAMED] == 0.0f)
					world.playSound("Mark");
				v[MARKER_NAMED] = shown ? -1.0f : 0.0f;
			}

			// A newly shown one: its sound twice every 128 ticks, seen after 767
			const uint32 ticks = world.getTickCount();
			if (v[MARKER_REVEAL] != 0.0f && ticks > 160)
			{
				if ((ticks & 127) == 0 || (ticks & 127) == 64)
					world.playSingle("Mark", 44100, 224);
				if (ticks > 766)
				{
					v[MARKER_REVEAL] = 0.0f;
					if (nullptr != linked)
						world.seenState(markerNumber(*linked)) = 1;
				}
			}
		}

		void markerDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			const auto& v = object.mVars;
			const int32 number = markerNumber(object);
			const float frame = object.mFrame;
			const bool home = frame == FRAME_HOME || frame == FRAME_HOME + LIT;
			const bool race = frame == FRAME_RACE || frame == FRAME_RACE + LIT;
			const uint32 ticks = context.mTickCount;
			const float bob = v[MARKER_BOB];
			if ((v[MARKER_REVEAL] != 0.0f && ticks < 768 && (ticks & 63) < 32) || (!object.mVisible && !home))
				drawFrame(context, (frame == FRAME_RACE) ? 25 : 20, object.mX, object.mY, 0.5f, 0.5f, INT_MAX, MAP_SPRITES);
			const int32 state = markerTable(world, LEVEL_STATE, number);
			const int32 best = markerTable(world, LEVEL_BEST_COINS, number);
			if (object.mVisible && ((state == 0 && !home) || (best == 0 && race)))
				drawFrame(context, 26, object.mX - 7.0f, object.mY - 40.0f - bob, 0.0f, 0.0f, INT_MAX, MAP_SPRITES);
			if (state > 0 && object.mVisible && (race || frame == FRAME_DONE || frame == FRAME_DONE + LIT))
			{
				int32 stars = 1;
				if (race)
					for (const int32 coins : { object.mMapObject->mInts[1], object.mMapObject->mInts[2], object.mMapObject->mInts[3] })
						stars += int32(best >= coins);
				else
					stars += int32(markerTable(world, LEVEL_TIPS, number) == markerTable(world, LEVEL_TIPS_POSSIBLE, number))
						+ int32(markerTable(world, LEVEL_CHILI, number) == 1) + int32(best == markerTable(world, LEVEL_COINS, number));
				// shortcut: the twinkle's phase from the marker's x (the game's ftol operand not read)
				const uint32 phase = (ticks - uint32(int32(object.mX))) & 255;
				static constexpr float STAR_X[] = { -25.0f, -12.0f, 2.0f, 16.0f };
				for (int k = 0; k < 4; ++k)
				{
					int star = (stars > k) ? 29 : 28;
					if (stars == 4 && phase >= uint32(11 + 15 * k) && phase <= uint32(44 + 15 * k))
						star = 30;
					drawFrame(context, star, object.mX + STAR_X[k], object.mY - 30.0f - bob, 0.0f, 0.0f, INT_MAX, MAP_SPRITES);
				}
			}
			if (home)
				drawFrame(context, 31, object.mX - 9.0f, object.mY - 37.0f - bob, 0.0f, 0.0f, INT_MAX, MAP_SPRITES);
		}

		// Its name over the rest (MapMarker_Func's drawing after the markers', here in the map's HUD): a yellow box with a
		// black line, TitleSprites.gfx's font from 321, below the marker
		void drawMarkerName(const ObjectWorld& world, const GameObject& object, std::string_view text, Framebuffer& image,
			const GfxImage& font, const DrawContext& screen)
		{
			const int width = textWidth(font, text, 321);
			const int x = int(object.mX) - int(world.getCameraX()) - width / 2;
			const int y = int(object.mY) - int(world.getCameraY());
			image.fillRect(x, y + 18, width + 5, 18, 0xf2e86b);
			image.fillRect(x, y + 18, width + 5, 1, 0);
			image.fillRect(x, y + 35, width + 5, 1, 0);
			image.fillRect(x, y + 18, 1, 18, 0);
			image.fillRect(x + width + 4, y + 18, 1, 18, 0);
			drawText(screen, font, text, float(x) + 2.0f, float(y) + 21.0f, 321);
		}

		constexpr Behaviour WORLD_MAP_BEHAVIOURS[] = {
			{ "SkaterMini", miniCreate, miniTick, nullptr },
			{ "Level", markerCreate, markerTick, markerDraw },
			{ "Home", markerCreate, markerTick, markerDraw },
			{ "Race", markerCreate, markerTick, markerDraw },
		};
	}

	std::span<const Behaviour> worldMapBehaviours()
	{
		return WORLD_MAP_BEHAVIOURS;
	}

}

namespace hanatoka::pizzapanic
{

	void drawMapHud(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets)
	{
		using namespace behaviour;
		const DrawContext screen { image, sheets, 0, 0, world.getTickCount() };
		const uint32 ticks = world.getTickCount();
		const GfxImage* sprites = sheets(TITLE_SPRITES);
		// The markers' names and the hint, once the fade is over (not while paused)
		if (!world.isFading() && nullptr != sprites)
			for (const GameObject& marker : world.getObjects())
			{
				if (nullptr == marker.mBehaviour || marker.mBehaviour->mDraw != markerDraw || !marker.mVisible)
					continue;
				if (world.isMapHint() && markerNumber(marker) == 2)
				{
					if ((ticks & 127) > 64)
						drawMarkerName(world, marker, world.getWord(20), image, *sprites, screen);
				}
				else if (marker.mVars[MARKER_NAMED] != 0.0f)
					drawMarkerName(world, marker, world.getWord(size_t(95 + markerNumber(marker))), image, *sprites, screen);
			}
		// The star total, once the first level is done
		if (world.getProfile().mLevels[LEVEL_STATE][2] > 0)
		{
			drawFrame(screen, 29, 6.0f, 6.0f, 0.0f, 0.0f, INT_MAX, "Graphics/MapSprites.gfx");
			if (const GfxImage* system = sheets(SYSTEM_GFX))
				drawText(screen, *system, std::to_string(world.getWorldMap().mStars), 20.0f, 6.0f, 1);
		}
	}

}
