/*
*	The world map's object types (docs/re/pizza-panic.md "Objects"): the skater walking the map's paths (SkaterMini),
*	the markers (Level, Home, Race) chosen to play a level, a race or go to the shop, the obstacles, gates and cats'
*	cages (MapObject) opened by stars or levels done, the presents and cats they leave (MapPresentBox, MapCat) and the
*	star puffs (MapStarPuff). The path is Main's open tiles (not solid); the skater goes a tile at a time towards its
*	target (a key's or a click's), never turning back. mVars[n] is the record's +0xc8 + 4n; frames are of
*	MapSprites.gfx.
*/

#include "pizzapanic/game/Behaviours.h"

#include <algorithm>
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

		// MapObject's (0x40ff50): +0xc8 shown, +0xcc open (removable: its sign), +0xd0 named (its sound played), +0xd4 the
		// ticks removing, +0xd8 its own frame, +0xdc, +0xe0 the sign's bob, +0xe4 a cage's frame, +0xe8 its number, +0xec
		// its cage's, +0xf0 the levels done; +0x38 removing (1, 2 gone), +0x3c removable; and its name box shown now
		enum Obstacle { OB_SHOWN, OB_OPEN, OB_NAMED, OB_COUNT, OB_FRAME, OB_PHASE, OB_BOB, OB_ANIM, OB_NUMBER, OB_CAGE, OB_DONE,
			OB_REMOVING, OB_REMOVABLE, OB_SHOWING };
		constexpr float FRAME_CONE = 41.0f;
		constexpr float FRAME_ROCK = 42.0f;
		constexpr float FRAME_GATE = 33.0f;		// frames 43-64 drawn closed, their present's look

		// The yellow name box (0xf2e86b, a black line round it; text in TitleSprites.gfx's font from 321) at x, y on the
		// screen
		void drawNameBox(Framebuffer& image, const GfxImage& font, const DrawContext& screen, std::string_view text, int x, int y)
		{
			const int width = textWidth(font, text, 321);
			image.fillRect(x, y, width + 5, 18, 0xf2e86b);
			image.fillRect(x, y, width + 5, 1, 0);
			image.fillRect(x, y + 17, width + 5, 1, 0);
			image.fillRect(x, y, 1, 18, 0);
			image.fillRect(x + width + 4, y, 1, 18, 0);
			drawText(screen, font, text, float(x) + 2.0f, float(y) + 3.0f, 321);
		}

		// SkaterMini's clicks: a tile of these is a target
		bool isPathTile(uint16 tile)
		{
			return tile == 20 || tile == 24 || tile == 31 || tile == 44 || (tile >= 4 && tile <= 7) || (tile >= 61 && tile <= 64);
		}

		// SkaterMini (0x405280): box −10, −10, 20 × 20 (list 1); its place the profile's (values 3, 4) when set. Walking
		// (+0xc8) to a target tile (+0xd0, +0xd4) from the last tile passed (+0xd8, +0xdc): at each tile (+0xcc) a way
		// chosen by the target's angle among the open sides, not back the way it came, else on its way, else it stops.
		// A cursor key (not walking): the target the last open tile that way before a side opens, a marker or 10000
		// pixels; a click on a path tile: the target there. 1 a tick, slowing within 8 of the target. An obstacle (list
		// 8) stops it: a cone or rock (its text kept shown after a key's walk), one removable starts going (the keys wait
		// 250 ticks); after a key's walk a locked one (list 4) stops it on its tile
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
			const bool ready = map.mInputWait <= 0;
			if (!ready)
				--map.mInputWait;
			else if (world.isMousePressed())
			{
				// A click on a path tile: the target there; any click forgets the obstacle's text
				const float x = world.getMouseX() + world.getCameraX();
				const float y = world.getMouseY() + world.getCameraY();
				if (isPathTile(world.getTileAt(x, y)))
				{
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
					if (v[MINI_WALKING] != 0.0f)
						map.mClickWalk = true;
				}
				map.mHint = -1;
			}
			if (ready && v[MINI_WALKING] == 0.0f && (held & 15) != 0)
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
				map.mClickWalk = false;
				map.mHint = -1;
				map.mAnchorX = world.getMouseX();
				map.mAnchorY = world.getMouseY();
			}
			// The mouse moved 4 pixels off since a key's walk: it names things again
			if (map.mKeyWalk)
			{
				++map.mKeyTicks;
				if (!world.isMouseIn(map.mAnchorX - 4.0f, map.mAnchorY - 4.0f, 8.0f, 8.0f))
				{
					map.mAnchorX = world.getMouseX();
					map.mAnchorY = world.getMouseY();
					map.mKeyWalk = false;
				}
			}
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
				// An obstacle in the way
				bool blocked = false;
				if (GameObject* obstacle = world.findOverlap(object, 8))
				{
					if (obstacle->mFrame == FRAME_CONE || obstacle->mFrame == FRAME_ROCK)
					{
						blocked = true;
						if (map.mKeyWalk)
							map.mHint = int32(obstacle->mVars[OB_NUMBER]);
					}
					if (obstacle->mVars[OB_REMOVABLE] != 0.0f)
					{
						obstacle->mVars[OB_REMOVING] = 1.0f;
						blocked = true;
						map.mInputWait = 250;
					}
				}
				// A tile passed: choose again there (after a key's walk, a locked obstacle there stops it)
				if ((object.mSpeedX > 0.0f && object.mX >= v[MINI_LAST_X] + TILE) || (object.mSpeedX < 0.0f && object.mX <= v[MINI_LAST_X] - TILE)
					|| (object.mSpeedY > 0.0f && object.mY >= v[MINI_LAST_Y] + TILE) || (object.mSpeedY < 0.0f && object.mY <= v[MINI_LAST_Y] - TILE))
					v[MINI_CHOOSE] = -1.0f;
				if (v[MINI_CHOOSE] == -1.0f && map.mKeyWalk)
					if (const GameObject* locked = world.findOverlap(object, 4))
					{
						blocked = true;
						map.mHint = int32(locked->mVars[OB_NUMBER]);
					}
				if (v[MINI_CHOOSE] != -1.0f && !blocked)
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
					if ((v[MINI_TARGET_X] == map.mSkaterTileX && v[MINI_TARGET_Y] == map.mSkaterTileY) || blocked)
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
		// Lit (+5) while the skater stopped on it, the mouse over it or a key pressed. Chosen (no fade; a click, Enter,
		// shift, control or space, or stopped on after a click's walk) with the skater on its tile (a click: on the
		// clicked tile): Home the shop, a race or a level by its number. Drawn: hidden, a dot (20; a race 25); not done (a
		// race: no best) a flag (26); done its stars (28 none, 29 one, all four twinkling with 30); Home its sign (31);
		// the mouse over it, or the skater on it 50 ticks after a key's walk, its name (text 95 + number) in a yellow box;
		// a new profile's first level text 20 blinking. Seen: a MapStarPuff when in view. The SKATE cheat shows every
		// marker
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
				if (world.getCheats().mShowAll)
					object.mVisible = true;
				if (object.mVisible)
					map.mMarkerTiles.emplace_back(tileCentre(object.mX), tileCentre(object.mY));
				v[MARKER_STARTED] = 1.0f;
				markerTable(world, LEVEL_RACE, number) = (object.mFrame == FRAME_RACE) ? 1 : 0;
			}

			if (object.mVisible)
			{
				const auto& box = object.mBox;
				const auto inBox = [&](float x, float y)
				{
					return x >= object.mX + box[0] && x <= object.mX + box[0] + box[2] && y >= object.mY + box[1] && y <= object.mY + box[1] + box[3];
				};
				const bool pressed = (world.getPressed() & (BUTTON_SHIFT | BUTTON_CONTROL | BUTTON_SPACE | BUTTON_ENTER)) != 0;
				const bool standing = map.mStopped && inBox(float(map.mStopX), float(map.mStopY));
				const float mouseX = world.getMouseX() + world.getCameraX();
				const float mouseY = world.getMouseY() + world.getCameraY();
				object.mFrame = v[MARKER_FRAME];
				if (standing || pressed || inBox(mouseX, mouseY))
				{
					object.mFrame = v[MARKER_FRAME] + LIT;
					// The tile chosen: the click's, else the skater's when on this marker's
					bool chosen = false;
					if (world.isMousePressed())
						chosen = tileCentre(mouseX) == map.mSkaterTileX && tileCentre(mouseY) == map.mSkaterTileY;
					else if (pressed || (standing && map.mClickWalk))
						chosen = tileCentre(object.mX) == map.mSkaterTileX && tileCentre(object.mY) == map.mSkaterTileY;
					if (!world.isFading() && chosen)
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

				// Its name shown (the mouse over it; the skater on it, 50 ticks after a key's walk; not the hint's marker),
				// its sound once
				const GameObject* player = world.getPlayer();
				const float screenX = object.mX - world.getCameraX();
				const float screenY = object.mY - world.getCameraY();
				const bool shown = !world.isFading() && !(world.isMapHint() && number == 2)
					&& ((!map.mKeyWalk && world.isMouseIn(screenX - 12.0f, screenY - 12.0f, 24.0f, 24.0f))
						|| (map.mKeyWalk && map.mKeyTicks > 0 && nullptr != player && world.findOverlap(object, 1) == player));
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
					if (world.isBoxInView(object))
						world.create(*findObjectType("MapStarPuff"), object.mX, object.mY, false);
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
				// The twinkle: the ticks less its bob's phase × −8
				const uint32 phase = (ticks - uint32(int32(v[MARKER_PHASE] * -8.0f))) & 255;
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

		// Its name over the rest (MapMarker_Func's drawing after the markers', here in the map's HUD), below the marker
		void drawMarkerName(const ObjectWorld& world, const GameObject& object, std::string_view text, Framebuffer& image,
			const GfxImage& font, const DrawContext& screen, int viewLeft = 0)
		{
			const int x = viewLeft + int(object.mX) - int(world.getCameraX()) - textWidth(font, text, 321) / 2;
			drawNameBox(image, font, screen, text, x, int(object.mY) - int(world.getCameraY()) + 18);
		}

		// MapObject (0x40ff50), frames 41-64, 72, 88, 104, 120: the obstacles (41 a cone, 42 a rock: removed once ints[1]
		// levels are done), the gates (43-64, drawn closed (33) until opened, leaving a present of their own look: ints[0]
		// stars on the level they link to once it is done, or unlinked ints[0] stars in all) and the cats' cages (72,
		// 88, 104, 120, animated, letting out MapCat … MapCatRed: ints[0] stars in all). Numbered as made: the profile's
		// mObstacles keeps those removed (gone again on the next visit, without the puff and sound). Removable: its sign
		// (32) bobbing over it, in list 8 (the skater walking into it removes it, 50 ticks); cones and rocks always in
		// list 8 (they stop the skater), the rest shown but locked in list 4. Named (the mouse, the skater on it after a
		// key's walk, or kept after the skater ran into it): what it needs (texts 43-45) or how it goes (46, 47).
		// Any cheat opens every one; SKATE also shows them
		void obstacleCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			WorldMapState& map = world.getWorldMap();
			v[OB_FRAME] = float(int32(object.mFrame));
			if (object.mFrame < 72.0f && object.mFrame != FRAME_CONE && object.mFrame != FRAME_ROCK)
				object.mFrame = FRAME_GATE;
			v[OB_NAMED] = 0.0f;
			v[OB_PHASE] = world.random() * 10.0f;
			object.mVisible = false;
			v[OB_NUMBER] = float(map.mObstacles);
			int32& removed = world.getProfile().mObstacles[size_t(map.mObstacles) % 128];
			if (removed == -1)
				removed = 0;
			if (removed == 1)
				v[OB_REMOVING] = 1.0f;
			++map.mObstacles;
			if (object.mFrame >= 72.0f && object.mFrame < 124.0f)
				v[OB_CAGE] = float(map.mCages++);
		}

		void obstacleUpdate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const uint32 ticks = world.getTickCount();
			if (ticks < 3)
				return;
			const std::array<int32, 4> ints = (nullptr != object.mMapObject) ? object.mMapObject->mInts : std::array<int32, 4> {};
			const bool cone = object.mFrame == FRAME_CONE || object.mFrame == FRAME_ROCK;
			if (ticks == 3)
			{
				// Shown and open by the profile (the markers have made their tiles' list by now)
				object.mVisible = false;
				v[OB_SHOWN] = v[OB_OPEN] = 0.0f;
				const GameObject* linked = (nullptr != object.mMapObject) ? world.findMadeFrom(object.mMapObject->mLinks[0]) : nullptr;
				const bool cheated = world.getCheats().mCheated;
				const auto open = [&](float left, float top, float width, float height)
				{
					v[OB_OPEN] = -1.0f;
					v[OB_REMOVABLE] = 1.0f;
					ObjectWorld::setBox(object, left, top, width, height, 8);
				};
				if (nullptr == linked)
				{
					v[OB_SHOWN] = -1.0f;
					if (cone)
					{
						ObjectWorld::setBox(object, -22.0f, -22.0f, 44.0f, 44.0f, 8);
						const auto& t = world.getProfile().mLevels;
						int32 done = 0;
						for (size_t slot = 2; slot < SETTINGS_LEVEL_SLOTS; ++slot)
							done += int32(t[LEVEL_STATE][slot] > 0 && t[LEVEL_RACE][slot] == 0);
						if (done >= ints[1] || cheated)
							open(-22.0f, -22.0f, 44.0f, 44.0f);
						v[OB_DONE] = float(done);
					}
					else if (world.getWorldMap().mStars >= ints[0] || cheated)
						open(-22.0f, -22.0f, 44.0f, 44.0f);
				}
				else if (const int32 slot = markerNumber(*linked); markerTable(world, LEVEL_STATE, slot) != 0 || cheated)
				{
					v[OB_SHOWN] = -1.0f;
					if (levelStars(world.getProfile(), size_t(slot)) >= ints[0] || cheated)
						open(-24.0f, -32.0f, 48.0f, 46.0f);
				}
				if (v[OB_SHOWN] != 0.0f && v[OB_OPEN] == 0.0f && (object.mFrame >= 72.0f || object.mFrame == FRAME_GATE))
					ObjectWorld::setBox(object, -14.0f, -10.0f, 30.0f, 21.0f, 4);
				if (world.getCheats().mShowAll)
					v[OB_SHOWN] = v[OB_OPEN] = -1.0f;
			}
			v[OB_PHASE] += 0.02f;
			v[OB_BOB] = sine(v[OB_PHASE] + 1.5f) * 5.0f;
			if (object.mFrame == 72.0f || object.mFrame == 88.0f || object.mFrame == 104.0f || object.mFrame == 120.0f)
			{
				v[OB_ANIM] += 0.03f;
				if (v[OB_ANIM] >= 4.0f)
					v[OB_ANIM] -= 4.0f;
			}
			if (v[OB_REMOVING] != 1.0f)
				return;

			// Removing: kept removed, gone after 50 ticks (a puff and its sound once the fade is over, past tick 100)
			v[OB_COUNT] += 1.0f;
			world.getProfile().mObstacles[size_t(v[OB_NUMBER]) % 128] = 1;
			if (v[OB_COUNT] < 50.0f)
				return;
			const auto puff = [&](const char* sample, int32 frequency, int32 volume)
			{
				if (!world.isFadeOver() || ticks <= 100)
					return;
				world.create(*findObjectType("MapStarPuff"), object.mX, object.mY + 1.0f, false);
				world.playSound(sample, frequency, volume);
			};
			object.mDead = true;
			if (cone)
				puff(object.mFrame == FRAME_CONE ? "MapCone" : "MapRock", -1, -1);
			else if (object.mFrame < 72.0f)
			{
				// A gate: its present
				v[OB_REMOVING] = 2.0f;
				object.mFrame = v[OB_FRAME];
				object.mBoxLists = 0;
				v[OB_OPEN] = 0.0f;
				if (GameObject* present = world.create(*findObjectType("MapPresentBox"), object.mX, object.mY, false))
					present->mVars[9] = float(int32(object.mFrame));
			}
			else
			{
				// A cage: its cat
				const char* cat = (object.mFrame < 76.0f) ? "MapCat" : (object.mFrame < 92.0f) ? "MapCatBlack"
					: (object.mFrame < 108.0f) ? "MapCatGrey" : (object.mFrame < 124.0f) ? "MapCatRed" : nullptr;
				if (nullptr != cat)
				{
					world.getWorldMap().mNextCat = int32(v[OB_CAGE]);
					world.create(*findObjectType(cat), object.mX, object.mY + 3.0f, false);
				}
				puff("StompCart", 44100, 128);
			}
		}

		void obstacleTick(ObjectWorld& world, GameObject& object)
		{
			obstacleUpdate(world, object);
			// Named: not gone, the fade over; the mouse over it (not after a key's walk), the skater on it after a key's
			// walk, or the one the skater ran into. Its sound once; a stars one blinks the HUD's star
			auto& v = object.mVars;
			WorldMapState& map = world.getWorldMap();
			const GameObject* player = world.getPlayer();
			const bool named = v[OB_REMOVING] != 2.0f && world.isFadeOver()
				&& ((!map.mKeyWalk && world.isMouseIn(object.mX - world.getCameraX() - 12.0f, object.mY - world.getCameraY() - 12.0f, 24.0f, 24.0f))
					|| (map.mKeyWalk && nullptr != player && world.findOverlap(object, 1) == player && map.mKeyTicks >= 1)
					|| map.mHint == int32(v[OB_NUMBER]));
			v[OB_SHOWING] = 0.0f;
			if (!named)
			{
				v[OB_NAMED] = 0.0f;
				return;
			}
			const bool linked = nullptr != object.mMapObject && nullptr != world.findMadeFrom(object.mMapObject->mLinks[0]);
			if (!linked && object.mFrame != FRAME_CONE && object.mFrame != FRAME_ROCK)
				map.mStarBlink = true;
			if (v[OB_SHOWN] != 0.0f)
			{
				v[OB_SHOWING] = 1.0f;
				if (v[OB_NAMED] == 0.0f)
					world.playSound("Mark");
				v[OB_NAMED] = -1.0f;
			}
		}

		void obstacleDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			const auto& v = object.mVars;
			const float cameraX = world.getCameraX();
			const float cameraY = world.getCameraY();
			if (object.mX < cameraX - 40.0f || object.mX > cameraX + 680.0f || object.mY < cameraY - 40.0f || object.mY > cameraY + 520.0f)
				return;
			if (v[OB_SHOWN] != 0.0f)
			{
				drawFrame(context, int(object.mFrame + v[OB_ANIM]), object.mX, object.mY, 0.5f, 0.5f, INT_MAX, MAP_SPRITES);
				if (v[OB_OPEN] != 0.0f)
					drawFrame(context, 32, object.mX - 1.0f, object.mY - 24.0f - v[OB_BOB], 0.5f, 0.5f, INT_MAX, MAP_SPRITES);
			}
			const GfxImage* font = context.mSheets(TITLE_SPRITES);
			if (v[OB_SHOWING] == 0.0f || nullptr == font || nullptr == object.mMapObject)
				return;
			// What it needs, or how it goes
			const auto& ints = object.mMapObject->mInts;
			const bool cone = object.mFrame == FRAME_CONE || object.mFrame == FRAME_ROCK;
			std::string text;
			if (v[OB_REMOVABLE] != 0.0f)
				text = world.getWord(cone ? 47 : 46);
			else if (const GameObject* linked = world.findMadeFrom(object.mMapObject->mLinks[0]))
			{
				text = formatWord(world.getWord(43), ints[0]);
				if (const size_t at = text.find("%s"); at != std::string::npos)
					text.replace(at, 2, world.getWord(size_t(95 + markerNumber(*linked))));
			}
			else
				text = cone ? formatWord(world.getWord(44), ints[1] - int32(v[OB_DONE])) : formatWord(world.getWord(45), ints[0]);
			// Kept on the screen
			const int width = textWidth(*font, text, 321);
			const int screenWidth = world.getViewWidth();
			int x = int(object.mX) - width / 2 - int(cameraX);
			if (x + width >= screenWidth)
				x = screenWidth - width - 6;
			else if (x < 2)
				x = 2;
			const int y = std::min(int(object.mY) - int(cameraY) - 5, world.getViewHeight() - 44);
			const DrawContext screen { context.mImage, context.mSheets, 0, 0, context.mTickCount };
			drawNameBox(context.mImage, *font, screen, text, x, y + 23);
		}

		// MapPresentBox (0x410a70): a gate's present (the box, 34) where it stood. Opening (MapBoxOpen) its lid flies off
		// (35-40) and its look (a gate's frame) rises out of it, clipped by the box, bobbing (MapBonus at 90); a puff at
		// 180; open (27) from 200. One from an earlier visit (made before the fade is over) shows open. +0xc8 the ticks,
		// +0xcc the lid's y, +0xd0 its speed, +0xd4 its frame, +0xd8 the rise, +0xe0 closed, +0xe4 the bob's phase, +0xe8
		// the bob; mVars[9] the look (+0x3c)
		enum Present { PR_TICKS, PR_LID_Y, PR_LID_SPEED, PR_LID_FRAME, PR_RISE, PR_UNUSED, PR_CLOSED, PR_PHASE, PR_BOB, PR_LOOK };

		void presentCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			object.mVisible = false;
			v[PR_LID_SPEED] = -1.1f;
			v[PR_RISE] = 12.0f;
			v[PR_CLOSED] = -1.0f;
			if (world.isFadeOver())
				world.playSound("MapBoxOpen");
			else
				v[PR_LID_FRAME] = 10.0f;
		}

		void presentTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			v[PR_TICKS] += 1.0f;
			if (v[PR_TICKS] == 180.0f && world.getTickCount() > 260)
				world.create(*findObjectType("MapStarPuff"), object.mX, object.mY + 1.0f, false);
			if (v[PR_TICKS] == 200.0f)
				v[PR_CLOSED] = 0.0f;
			v[PR_PHASE] += 0.02f;
			v[PR_BOB] = sine(v[PR_PHASE] + 1.5f) * 5.0f - 5.0f;
			if (v[PR_TICKS] <= 90.0f)
			{
				if (v[PR_TICKS] == 90.0f && world.isFadeOver())
					world.playSound("MapBonus");
				v[PR_RISE] -= 0.2f;
			}
			v[PR_LID_Y] += v[PR_LID_SPEED];
			v[PR_LID_SPEED] += 0.01f;
			v[PR_LID_FRAME] += 0.04f;
		}

		void presentDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			const auto& v = object.mVars;
			const bool started = context.mTickCount > 260;
			if (v[PR_CLOSED] == -1.0f && started)
				drawFrame(context, int(object.mFrame), object.mX, object.mY, 0.5f, 0.5f, INT_MAX, MAP_SPRITES);
			// The look clipped by the box's top (and until 70 ticks 7 right of its middle)
			const int clipBottom = int(object.mY - world.getCameraY() - 3.0f);
			const int clipRight = (v[PR_TICKS] < 70.0f) ? int(object.mX - world.getCameraX() + 7.0f) : INT_MAX;
			drawFrame(context, int(v[PR_LOOK]), object.mX, object.mY - 6.0f + v[PR_BOB] + v[PR_RISE], 0.5f, 0.5f, clipBottom,
				MAP_SPRITES, 0, clipRight);
			if (v[PR_CLOSED] == 0.0f || !started)
				drawFrame(context, 27, object.mX, object.mY + 2.0f, 0.5f, 0.5f, INT_MAX, MAP_SPRITES);
			else if (v[PR_LID_FRAME] < 6.0f)
				drawFrame(context, int(object.mFrame + v[PR_LID_FRAME] + 1.0f), object.mX - 1.0f, object.mY - 8.0f + v[PR_LID_Y],
					0.5f, 0.5f, INT_MAX, MAP_SPRITES);
		}

		// MapStarPuff (0x411350): MapPoof, five stars (65-71) flying out round it, 0.5 × (90 − t²) away as t goes 9 to 0
		// (0.06 a tick), at π + 0.4π n; while t is between 7 and 2 five more inside (49 − t², from 1.2π). Made only once
		// the fade is over. +0xc8 t, +0xcc the scale
		enum Puff { PUFF_T, PUFF_SCALE };

		void puffCreate(ObjectWorld& world, GameObject& object)
		{
			if (!world.isFadeOver())
			{
				object.mDead = true;
				return;
			}
			object.mVisible = false;
			object.mVars[PUFF_T] = 9.0f;
			object.mVars[PUFF_SCALE] = 0.5f;
			object.mSpeedY = -1.0f;
			world.playSound("MapPoof");
		}

		void puffTick(ObjectWorld& world, GameObject& object)
		{
			(void)world;
			object.mVars[PUFF_T] -= 0.06f;
			if (object.mVars[PUFF_T] <= 0.0f)
				object.mDead = true;
		}

		void puffDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			(void)world;
			const float t = object.mVars[PUFF_T];
			const auto ring = [&](float start, float reach, double frame)
			{
				const float radius = (reach - t * t) * object.mVars[PUFF_SCALE];
				for (int n = 0; n < 5; ++n)
				{
					const float angle = (start + 0.4f * float(n)) * 3.14159f;
					drawFrame(context, int(frame), object.mX + sine(angle) * radius, object.mY + cosine(angle) * radius, 0.5f, 0.5f,
						INT_MAX, MAP_SPRITES);
				}
			};
			ring(1.0f, 90.0f, 71.0 - double(t) * (2.0 / 3.0));
			if (t < 7.0f && t > 2.0f)
				ring(1.2f, 49.0f, double(71.0f - t * 0.25f));
		}

		// MapCat, MapCatBlack, MapCatGrey, MapCatRed (0x410d90): a cat let out of its cage, put on its tile's centre (box
		// list 16); after 200 ticks it wanders the open tiles at 0.1 a tick, at each tile's centre a random open way not
		// back, turning round at an obstacle (list 8); its frames from its look (+0xd8: its first frame − 80): left 76-79,
		// right 80-83 (4, 0.015), up 86-87, down 84-85 (2). Named (the mouse; the skater on it after a key's walk) by its
		// cage's name (text 52 + +0xdc) under it. +0xc8 the wait, +0xcc choosing, +0xd0 its last way, +0xd4 its way,
		// +0xe0 named; and its name box shown now
		enum Cat { CAT_WAIT, CAT_CHOOSE, CAT_LAST, CAT_WAY, CAT_LOOK, CAT_NAME, CAT_NAMED, CAT_SHOWING };

		void catCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			v[CAT_CHOOSE] = 1.0f;
			v[CAT_LOOK] = object.mFrame - 80.0f;
			v[CAT_NAME] = float(world.getWorldMap().mNextCat);
			object.mX -= float((int32(object.mX) & 31) - 16);
			object.mY -= float((int32(object.mY) & 31) - 16);
			ObjectWorld::setBox(object, -6.0f, -10.0f, 12.0f, 16.0f, 16);
		}

		void catWalk(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const float wait = v[CAT_WAIT];
			v[CAT_WAIT] += 1.0f;
			if (wait < 200.0f)
				return;
			if (v[CAT_CHOOSE] == 1.0f)
			{
				// A random open way, not back
				v[CAT_CHOOSE] = -1.0f;
				v[CAT_LAST] = v[CAT_WAY];
				const int last = int(v[CAT_LAST]);
				int ways[4] = {};
				int count = 0;
				if (isOpen(world, object.mX, object.mY - TILE) && last != WAY_DOWN)
					ways[count++] = WAY_UP;
				if (isOpen(world, object.mX, object.mY + TILE) && last != WAY_UP)
					ways[count++] = WAY_DOWN;
				if (isOpen(world, object.mX - TILE, object.mY) && last != WAY_RIGHT)
					ways[count++] = WAY_LEFT;
				if (isOpen(world, object.mX + TILE, object.mY) && last != WAY_LEFT)
					ways[count++] = WAY_RIGHT;
				// A dead end: the game reads an unset slot of its list (stack garbage: stopped for good or walking through the
				// walls); ours turns back, the only open way (our choice)
				const float pick = world.random() * float(count);		// drawn either way, as the game's
				if (count > 0)
					v[CAT_WAY] = float(ways[std::min(int(pick), count - 1)]);
				else if (last != WAY_NONE)
					v[CAT_WAY] = float((last == WAY_LEFT || last == WAY_UP) ? last + 1 : last - 1);
			}
			const auto walk = [&](float dx, float dy, float first, float frames, Way back)
			{
				object.mX += dx;
				object.mY += dy;
				ObjectWorld::animate(object, v[CAT_LOOK] + first, frames, 0.015f);
				if (nullptr != world.findOverlap(object, 8))
					v[CAT_WAY] = float(back);
			};
			switch (int(v[CAT_WAY]))
			{
			case WAY_LEFT:	walk(-0.1f, 0.0f, 76.0f, 4.0f, WAY_RIGHT); break;
			case WAY_RIGHT:	walk(0.1f, 0.0f, 80.0f, 4.0f, WAY_LEFT); break;
			case WAY_UP:	walk(0.0f, -0.1f, 86.0f, 2.0f, WAY_DOWN); break;
			case WAY_DOWN:	walk(0.0f, 0.1f, 84.0f, 2.0f, WAY_UP); break;
			default:		break;
			}
			// At a tile's centre (15-17 into it both ways): choosing there, once
			const int32 inX = int32(object.mX) & 31;
			const int32 inY = int32(object.mY) & 31;
			if (inX > 14 && inX < 18 && inY > 14 && inY < 18)
			{
				if (v[CAT_CHOOSE] != -1.0f)
					v[CAT_CHOOSE] = 1.0f;
			}
			else
				v[CAT_CHOOSE] = 0.0f;
		}

		void catTick(ObjectWorld& world, GameObject& object)
		{
			catWalk(world, object);
			auto& v = object.mVars;
			const WorldMapState& map = world.getWorldMap();
			const GameObject* player = world.getPlayer();
			const bool named = (!map.mKeyWalk && world.isMouseIn(object.mX - world.getCameraX() - 16.0f, object.mY - world.getCameraY() - 20.0f, 32.0f, 32.0f))
				|| (map.mKeyWalk && world.isBoxInView(object) && nullptr != player && world.findOverlap(object, 1) == player && map.mKeyTicks >= 1);
			v[CAT_SHOWING] = named ? 1.0f : 0.0f;
			if (!named)
				v[CAT_NAMED] = 0.0f;
			else if (v[CAT_NAMED] == 0.0f)
			{
				world.playSound("Mark");
				v[CAT_NAMED] = -1.0f;
			}
		}

		void catDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			const GfxImage* font = context.mSheets(TITLE_SPRITES);
			if (object.mVars[CAT_SHOWING] == 0.0f || nullptr == font)
				return;
			const std::string_view text = world.getWord(size_t(52 + int32(object.mVars[CAT_NAME])));
			const int x = int(object.mX) - textWidth(*font, text, 321) / 2 - int(world.getCameraX()) - 2;
			const DrawContext screen { context.mImage, context.mSheets, 0, 0, context.mTickCount };
			drawNameBox(context.mImage, *font, screen, text, x, int(object.mY) - int(world.getCameraY()) + 8);
		}

		constexpr Behaviour WORLD_MAP_BEHAVIOURS[] = {
			{ "SkaterMini", miniCreate, miniTick, nullptr },
			{ "Level", markerCreate, markerTick, markerDraw },
			{ "Home", markerCreate, markerTick, markerDraw },
			{ "Race", markerCreate, markerTick, markerDraw },
			{ "MapObject", obstacleCreate, obstacleTick, obstacleDraw },
			{ "MapPresentBox", presentCreate, presentTick, presentDraw },
			{ "MapStarPuff", puffCreate, puffTick, puffDraw },
			{ "MapCat", catCreate, catTick, catDraw },
			{ "MapCatBlack", catCreate, catTick, catDraw },
			{ "MapCatGrey", catCreate, catTick, catDraw },
			{ "MapCatRed", catCreate, catTick, catDraw },
		};
	}

	std::span<const Behaviour> worldMapBehaviours()
	{
		return WORLD_MAP_BEHAVIOURS;
	}

}

namespace hanatoka::pizzapanic
{

	void drawMapHud(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets, int viewLeft)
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
						drawMarkerName(world, marker, world.getWord(20), image, *sprites, screen, viewLeft);
				}
				else if (marker.mVars[MARKER_NAMED] != 0.0f)
					drawMarkerName(world, marker, world.getWord(size_t(95 + markerNumber(marker))), image, *sprites, screen, viewLeft);
			}
		// The star total, once the first level is done (blinking while a stars obstacle is named)
		if (world.getProfile().mLevels[LEVEL_STATE][2] > 0)
		{
			const bool blink = world.getWorldMap().mStarBlink && (ticks & 63) > 32;
			drawFrame(screen, blink ? 30 : 29, 6.0f, 6.0f, 0.0f, 0.0f, INT_MAX, MAP_SPRITES);
			if (const GfxImage* system = sheets(SYSTEM_GFX))
				drawText(screen, *system, std::to_string(world.getWorldMap().mStars), 20.0f, 6.0f, 1);
		}
		world.getWorldMap().mStarBlink = false;
	}

}
