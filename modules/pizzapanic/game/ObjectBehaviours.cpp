/*
*	The object types' functions (Objects.h), from the game's (docs/re/pizza-panic.md "Objects"). mVars[n] is the record's
*	+0xc8 + 4n; each behaviour names its own. Frames are of Sprites.gfx (0x8fc638) unless said otherwise; the extra
*	frames a function draws itself are placed by their top left (origin 0, 0) unless said otherwise.
*/

#include "pizzapanic/game/Objects.h"

#include <algorithm>
#include <cmath>
#include <numbers>


namespace hanatoka::pizzapanic
{

	namespace
	{
		void drawFrame(const DrawContext& context, int frame, float x, float y, float originX = 0.0f, float originY = 0.0f,
			int clipBottom = INT_MAX, const char* sheetPath = SPRITES_GFX)
		{
			if (const GfxImage* sheet = context.mSheets(sheetPath))
				drawSprite(context.mImage, *sheet, frame, x, y, originX, originY, false, context.mCameraX, context.mCameraY, clipBottom);
		}

		float sine(float value)		{ return float(std::sin(double(value))); }
		float cosine(float value)	{ return float(std::cos(double(value))); }

		// _DrawDecors (0x40eb70): hidden itself; draws the level's decors at its place in the list (order 50)
		void drawDecorsCreate(ObjectWorld&, GameObject& object)		{ object.mVisible = false; }
		void drawDecorsDraw(const ObjectWorld& world, const GameObject&, const DrawContext& context)	{ world.drawDecors(context); }

		// AnimDecor_Hamster (0x40ed30): a hamster in a wheel cage; only inside the update range. The hamster runs to and
		// fro inside (5 … 45 pixels at 0.15 a tick, frame 46 one way, 47 back), bobbing; hidden when the slow bob is high
		enum Hamster { HAMSTER_X, HAMSTER_SPEED, HAMSTER_FRAME, HAMSTER_FAST_PHASE = 4, HAMSTER_SLOW_PHASE, HAMSTER_FAST_BOB, HAMSTER_SLOW_BOB };

		void hamsterCreate(ObjectWorld&, GameObject& object)
		{
			object.mVisible = false;
			object.mVars[HAMSTER_X] = 5.0f;
			object.mVars[HAMSTER_SPEED] = 0.15f;
			object.mVars[HAMSTER_FRAME] = 46.0f;
		}

		void hamsterTick(ObjectWorld& world, GameObject& object)
		{
			if (!world.isInUpdateRange(object))
				return;
			auto& v = object.mVars;
			v[HAMSTER_FAST_PHASE] += 0.06f;
			v[HAMSTER_SLOW_PHASE] += 0.002f;
			v[HAMSTER_FAST_BOB] = sine(v[HAMSTER_FAST_PHASE]) * 1.5f;
			v[HAMSTER_SLOW_BOB] = sine(v[HAMSTER_SLOW_PHASE]) * 3.0f;
			v[HAMSTER_X] += v[HAMSTER_SPEED];
			if (v[HAMSTER_X] > 45.0f)
			{
				v[HAMSTER_SPEED] = -v[HAMSTER_SPEED];
				v[HAMSTER_FRAME] = 47.0f;
			}
			if (v[HAMSTER_X] < 5.0f)
			{
				v[HAMSTER_SPEED] = -v[HAMSTER_SPEED];
				v[HAMSTER_FRAME] = 46.0f;
			}
		}

		void hamsterDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			if (!world.isInUpdateRange(object))
				return;
			const auto& v = object.mVars;
			drawFrame(context, 45, object.mX, object.mY);
			drawFrame(context, 48, object.mX + 32.0f, object.mY + 10.0f);
			if (v[HAMSTER_SLOW_BOB] < 2.0f)
				drawFrame(context, int(v[HAMSTER_FRAME]), object.mX + v[HAMSTER_X],
					v[HAMSTER_FAST_BOB] + v[HAMSTER_SLOW_BOB] + object.mY + 17.0f);
			drawFrame(context, 44, object.mX, object.mY);
		}

		// AnimDecor_Fish (0x40ebc0): swims round its place (±13 across, −6 … +10 down) at random speeds, frame 49 going
		// left, 50 right
		enum Fish { FISH_HOME_X, FISH_HOME_Y };

		void fishCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVars[FISH_HOME_X] = object.mX;
			object.mVars[FISH_HOME_Y] = object.mY;
			object.mSpeedX = world.random() * 0.06f + 0.03f;
			object.mSpeedY = world.random() * 0.02f + 0.01f;
		}

		void fishTick(ObjectWorld& world, GameObject& object)
		{
			const auto& v = object.mVars;
			object.mX += object.mSpeedX;
			object.mY += object.mSpeedY;
			if (object.mX > v[FISH_HOME_X] + 13.0f)
				object.mSpeedX = -(world.random() * 0.05f + 0.03f);
			if (object.mX < v[FISH_HOME_X] - 13.0f)
				object.mSpeedX = world.random() * 0.05f + 0.03f;
			if (object.mY > v[FISH_HOME_Y] + 10.0f)
				object.mSpeedY = -(world.random() * 0.02f + 0.01f);
			if (object.mY < v[FISH_HOME_Y] - 6.0f)
				object.mSpeedY = world.random() * 0.02f + 0.01f;
			object.mFrame = (object.mSpeedX < 0.0f) ? 49.0f : 50.0f;
		}

		// AnimDecor_Parrot (0x40eb90): frames 42-43 round
		void parrotTick(ObjectWorld&, GameObject& object)	{ ObjectWorld::animate(object, 42.0f, 2.0f, 0.03f); }

		// LookingEyes (0x406920): two pupils (frame 54) in the dark looking at the player, 0.02 of the way, kept within
		// −2 … +1 (left), −1 … +2 (right), −2 … +1 (down)
		enum Eyes { EYES_LEFT, EYES_RIGHT, EYES_DOWN };

		void eyesTick(ObjectWorld& world, GameObject& object)
		{
			const GameObject* player = world.getPlayer();
			if (nullptr == player)
				return;
			auto& v = object.mVars;
			const float x = (player->mX - object.mX) * 0.02f;
			v[EYES_LEFT] = std::clamp(x, -2.0f, 1.0f);
			v[EYES_RIGHT] = std::clamp(x, -1.0f, 2.0f);
			v[EYES_DOWN] = std::clamp((player->mY - object.mY) * 0.02f, -2.0f, 1.0f);
		}

		void eyesDraw(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			const auto& v = object.mVars;
			const float y = object.mY - 1.0f + v[EYES_DOWN];
			drawFrame(context, 54, object.mX - 7.0f + float(int(v[EYES_LEFT])), y);
			drawFrame(context, 54, float(int(v[EYES_RIGHT])) + object.mX + 3.0f, y);
		}

		// Chili (0x4066e0): the speed-up pick-up, bobbing 10 pixels round its place, a ring of 10 stars (frame 182, centred)
		// turning round it inside the update range. Touched by the player (its box −30, −30, 60 × 60, list 2) it is taken
		// (0x90817c) and for 700 ticks blinks, the ring spinning faster, closing in and opening out; then _EnemySmoke
		// (no points) and gone. Shortcut: the first touch's sound (0x437840) and text 50, until the game plays effects
		// and shows the level's texts
		enum Chili { CHILI_TAKEN, CHILI_PHASE, CHILI_BOB, CHILI_HOME_Y, CHILI_RADIUS, CHILI_RADIUS_SPEED, CHILI_ANGLE, CHILI_SPIN, CHILI_SOUNDED };

		void chiliCreate(ObjectWorld&, GameObject& object)
		{
			auto& v = object.mVars;
			v[CHILI_HOME_Y] = object.mY;
			v[CHILI_RADIUS] = 50.0f;
			v[CHILI_RADIUS_SPEED] = -0.52f;
			ObjectWorld::setBox(object, -30.0f, -30.0f, 60.0f, 60.0f, 2);
			v[CHILI_SPIN] = 0.001f;
			v[CHILI_SOUNDED] = 0.0f;
		}

		void chiliTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			v[CHILI_PHASE] += 0.02f;
			v[CHILI_BOB] = sine(v[CHILI_PHASE] + 1.5f) * 10.0f;
			object.mY = v[CHILI_BOB] + v[CHILI_HOME_Y];
			v[CHILI_ANGLE] += v[CHILI_SPIN];
			if (nullptr != world.findOverlap(object, 1))
			{
				world.setChiliTaken();
				if (v[CHILI_TAKEN] == 0.0f)
					v[CHILI_TAKEN] = 1.0f;
				v[CHILI_SOUNDED] = 1.0f;
			}
			if (v[CHILI_TAKEN] == 0.0f)
				return;
			v[CHILI_TAKEN] += 1.0f;
			if (v[CHILI_TAKEN] > 700.0f)
			{
				world.setSmokePoints(-1);
				world.create(*findObjectType("_EnemySmoke"), object.mX, object.mY, false);
				object.mDead = true;
			}
			object.mVisible = (world.getTickCount() & 31) > 16;
			v[CHILI_SPIN] += 0.00002f;
			v[CHILI_RADIUS] += v[CHILI_RADIUS_SPEED];
			v[CHILI_RADIUS_SPEED] += 0.005f;
		}

		void chiliDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			if (!world.isInUpdateRange(object))
				return;
			const float radius = object.mVars[CHILI_RADIUS];
			float angle = object.mVars[CHILI_ANGLE];
			for (int n = 0; n < 10; ++n)
			{
				const float a = angle * std::numbers::pi_v<float>;
				drawFrame(context, 182, sine(a) * radius + object.mX, cosine(a) * radius + object.mY, 0.5f, 0.5f, INT_MAX,
					object.mType->mGfx.c_str());
				angle += 0.2f;
			}
		}

		// FirePost (0x40a300): a fire hydrant on the ground below its place, its water jet's top (the object, frames 86-87
		// round) going along the map object's path at 0.9 × its first float a tick; the jet (frames 88-89, then 90-91 in
		// three pieces) drawn down to the hydrant (frame 83), its light blinking (221, 222). Near the player (closer than
		// the screen's width) the top animates and drops water now and then (_WaterDrop); its sound's distance: P4
		enum FirePost { FIREPOST_GROUND, FIREPOST_SPEED };

		// 0x4020e0: a map pixel's tile's centre
		float tileCentre(float value)	{ return float(16 - 32 * int(value * -0.03125f)); }

		void firePostCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			v[FIREPOST_SPEED] = (nullptr != object.mMapObject) ? object.mMapObject->mFloats[0] : 0.0f;
			ObjectWorld::setBox(object, -40.0f, -10.0f, 80.0f, 10.0f, 16);
			// The ground: the first solid tile down from its place (at most 2000 pixels)
			v[FIREPOST_GROUND] = object.mY;
			while (!world.isTileSolid(tileCentre(object.mX), tileCentre(v[FIREPOST_GROUND])))
			{
				v[FIREPOST_GROUND] += 32.0f;
				if (v[FIREPOST_GROUND] > object.mY + 2000.0f)
					break;
			}
			v[FIREPOST_GROUND] = tileCentre(v[FIREPOST_GROUND]) + 22.0f;
		}

		void firePostTick(ObjectWorld& world, GameObject& object)
		{
			world.moveAlongPath(object, object.mVars[FIREPOST_SPEED] * 0.9f);
			const GameObject* player = world.getPlayer();
			if (nullptr == player || std::hypot(player->mX - object.mX, player->mY - object.mY) >= 640.0f)
				return;
			ObjectWorld::animate(object, 86.0f, 2.0f, 0.03f);
			if ((world.getTickCount() & 63) == 63 || world.random() > 0.995f)
				world.create(*findObjectType("_WaterDrop"), object.mX, object.mY + 5.0f, false);
		}

		void firePostDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			const float ground = object.mVars[FIREPOST_GROUND];
			drawFrame(context, 83, object.mX - 20.0f, ground - 106.0f);
			// The jet clipped to above the hydrant (the screen's rows to the last one inclusive)
			const int clipBottom = int(ground) - int(world.getCameraY()) - 106 + 1;
			const int frame = int(object.mFrame);
			drawFrame(context, frame + 2, object.mX - 9.0f, object.mY, 0.0f, 0.0f, clipBottom);
			for (float y : { 37.0f, 143.0f, 249.0f })
				drawFrame(context, frame + 4, object.mX - 4.0f, object.mY + y, 0.0f, 0.0f, clipBottom);
			drawFrame(context, ((context.mTickCount & 31) > 16) ? 222 : 221, object.mX - 7.0f, ground - 108.0f);
		}

		// _WaterDrop (0x409ed0): thrown 0 … 40 pixels to a random side, 0.2 … 0.4 a tick that way, falling (0.02 a tick
		// faster each tick) until 50 pixels below the screen
		void waterDropCreate(ObjectWorld& world, GameObject& object)
		{
			const float offset = world.random() * 40.0f;
			object.mSpeedX = world.random() * 0.2f + 0.2f;
			if (world.random() * 100.0f > 50.0f)
			{
				object.mSpeedX = -object.mSpeedX;
				object.mX -= offset;
			}
			else
				object.mX += offset;
		}

		void waterDropTick(ObjectWorld& world, GameObject& object)
		{
			object.mX += object.mSpeedX;
			object.mSpeedY += 0.02f;
			object.mY += object.mSpeedY;
			if (object.mY >= 480.0f + world.getCameraY() + 50.0f)
				object.mDead = true;
		}

		// _Particles (0x4037e0): five sparks (its frame, from 2 by 0.08 a tick) round its place, at a random angle and
		// 0.4 π apart, flying out from 4 pixels by 0.08 a tick; gone at 13 (112 ticks)
		enum Particles { PARTICLES_RADIUS, PARTICLES_ANGLE };

		void particlesCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVisible = false;
			object.mVars[PARTICLES_ANGLE] = world.random();
		}

		void particlesTick(ObjectWorld&, GameObject& object)
		{
			object.mFrame += 0.08f;
			object.mVars[PARTICLES_RADIUS] += 0.08f;
			if (object.mVars[PARTICLES_RADIUS] >= 9.0f)
				object.mDead = true;
		}

		void particlesDraw(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			const float radius = object.mVars[PARTICLES_RADIUS] + 4.0f;
			float angle = object.mVars[PARTICLES_ANGLE];
			for (int n = 0; n < 5; ++n)
			{
				const float a = angle * std::numbers::pi_v<float>;
				drawFrame(context, int(object.mFrame), sine(a) * radius + object.mX, cosine(a) * radius + object.mY, 0.5f, 0.5f,
					INT_MAX, object.mType->mGfx.c_str());
				angle += 0.4f;
			}
		}

		// 0x421870, 0x4218c0: text in a sheet's frames (System.gfx, 0x903308; its fonts from their first frame: 1, 225 …),
		// a character's frame its code − 32 + first, each frame's rectangle at its offset, the next at its full width on
		constexpr const char* SYSTEM_GFX = "Graphics/System.gfx";

		int textWidth(const GfxImage& font, std::string_view text, int first)
		{
			int width = 0;
			for (const char c : text)
				if (const int frame = int(uint8(c)) - 32 + first; frame >= 0 && frame < int(font.mFrames.size()))
					width += font.mFrames[size_t(frame)].mFullWidth;
			return width;
		}

		void drawText(const DrawContext& context, const GfxImage& font, std::string_view text, float x, float y, int first)
		{
			for (const char c : text)
			{
				const int frame = int(uint8(c)) - 32 + first;
				if (frame < 0 || frame >= int(font.mFrames.size()))
					continue;
				drawSprite(context.mImage, font, frame, x, y, 0.0f, 0.0f, false, context.mCameraX, context.mCameraY);
				x += float(font.mFrames[size_t(frame)].mFullWidth);
			}
		}

		// _ScorePopup (0x403ab0): the points of what was taken (the world's popup value, added to the score when made),
		// rising half a pixel a tick for 200 ticks, then _Particles at its place. Not written: the game's flag (0x908194
		// −1) that makes one hidden and not scored (no caller of it read yet)
		enum ScorePopup { POPUP_POINTS, POPUP_TICKS };

		void scorePopupCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVisible = false;
			object.mVars[POPUP_TICKS] = 200.0f;
			object.mVars[POPUP_POINTS] = float(world.getPopupValue());
			world.addScore(world.getPopupValue());
		}

		void scorePopupTick(ObjectWorld& world, GameObject& object)
		{
			object.mY -= 0.5f;
			object.mVars[POPUP_TICKS] -= 1.0f;
			if (object.mVars[POPUP_TICKS] == 0.0f)
			{
				object.mDead = true;
				world.create(*findObjectType("_Particles"), object.mX, object.mY, false);
			}
		}

		void scorePopupDraw(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			const GfxImage* font = context.mSheets(SYSTEM_GFX);
			if (nullptr == font)
				return;
			const std::string text = std::to_string(int32(object.mVars[POPUP_POINTS]));
			drawText(context, *font, text, object.mX - float(textWidth(*font, text, 1) / 2), object.mY, 1);
		}

		// Skater_TakeCoins (0x403c10): a coin tile (300-311) in Main's working copy at a point: cleared, _Particles and
		// a _ScorePopup of its points at the tile's centre, a coin counted. Shortcut: its sounds (by the tile), until the
		// game plays effects
		constexpr int32 COIN_POINTS[] = { 10, 10, 10, 10, 50, 25, 25, 25, 50, 50, 50, 25 };		// 0x433b9c, by tile − 300

		void skaterTakeCoins(ObjectWorld& world, float x, float y)
		{
			const uint16 tile = world.getTileAt(x, y);
			if (tile < 300 || tile >= 312)
				return;
			world.setTileAt(x, y, 0);
			const float centreX = tileCentre(x);
			const float centreY = tileCentre(y);
			world.create(*findObjectType("_Particles"), centreX, centreY, false);
			world.setPopupValue(COIN_POINTS[tile - 300]);
			world.addCoin();
			world.create(*findObjectType("_ScorePopup"), centreX, centreY, false);
		}

		// Skater (0x403e80): the player. The cursor keys lean (25 a tick, up to ±256: the speed's target is the lean / 256
		// pixels a tick); past 128 (64 from a stop) the skater pushes off, else coasts to a stop; up or shift, control,
		// space jump (held: higher), down ducks. Walls bounce it back (no steering for 100 ticks), as does the screen's
		// edge; it lands on floors and platforms, riding them; it takes the coins at six points of its box. Shortcuts,
		// until their parts are read or written: being hurt (list 4), the subway's fall and the place it comes back, a race's
		// running start, the level's end (the exit, 0x911e1c), speed-ups (0x90fd58), the mouse (its steering and buttons),
		// the sounds
		enum Skater { SKATER_DUCKING, SKATER_JUMP_HOLD, SKATER_PUSHING, SKATER_PUSHES, SKATER_ON_GROUND, SKATER_LAST_FRAME,
			SKATER_BUMPED, SKATER_LEAN, SKATER_STEERED = 13, SKATER_STOPPED };

		constexpr float SKATER_BOX[] = { -20.0f, -71.0f, 40.0f, 72.0f };
		constexpr float SKATER_DUCKING_BOX[] = { -20.0f, -54.0f, 40.0f, 55.0f };
		constexpr uint32 JUMP_BUTTONS = BUTTON_UP | BUTTON_SHIFT | BUTTON_CONTROL | BUTTON_SPACE;

		// 0x425850: the frame moved on by speed from first, held at the last (true when it got there)
		bool animateOnce(GameObject& object, float first, float count, float speed)
		{
			const float end = first + count;
			if (object.mFrame < first || object.mFrame >= end)
				object.mFrame = first;
			object.mFrame += speed;
			if (object.mFrame < end)
				return false;
			object.mFrame = end - 0.01f;
			return true;
		}

		// A wall or the view's edge: thrown back at least 0.15 a tick, no steering for 100 ticks
		void skaterBounce(GameObject& object)
		{
			auto& v = object.mVars;
			if (v[SKATER_BUMPED] != 0.0f)
				return;
			if (object.mSpeedX < 0.0f && object.mSpeedX > -0.15f)
				object.mSpeedX = -0.15f;
			if (object.mSpeedX > 0.0f && object.mSpeedX < 0.15f)
				object.mSpeedX = 0.15f;
			object.mSpeedX = -object.mSpeedX;
			v[SKATER_BUMPED] = 100.0f;
			v[SKATER_LEAN] = 0.0f;
		}

		void skaterCreate(ObjectWorld& world, GameObject& object)
		{
			world.setPlayer(&object);
			ObjectWorld::setBox(object, SKATER_BOX[0], SKATER_BOX[1], SKATER_BOX[2], SKATER_BOX[3], 1);
			world.setCamera(object.mX - float(world.getViewWidth() / 2), world.getCameraY());
		}

		void skaterTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const uint32 held = world.getHeld();
			const uint32 pressed = world.getPressed();
			if (world.getTickCount() == 1)
				world.setCamera(world.getCameraX(), object.mY - float(world.getViewHeight() / 2));
			for (const float dx : { -16.0f, 16.0f })
				for (const float dy : { 8.0f, 40.0f, 72.0f })
					skaterTakeCoins(world, object.mX + dx, object.mY - dy);
			const float maxLean = 256.0f;
			const float pushLean = (v[SKATER_STOPPED] != 0.0f) ? 64.0f : 128.0f;

			// Riding: moved with the platform landed on last tick
			if (const GameObject* platform = object.mRiding)
			{
				object.mX += platform->mX - platform->mLastX;
				object.mY += platform->mY - platform->mLastY;
			}
			object.mRiding = nullptr;

			// The lean: the keys push it 25 a tick, let go it falls back 25 a tick (to within ±25)
			float lean = v[SKATER_LEAN];
			if (held & BUTTON_LEFT)
			{
				v[SKATER_STEERED] = 1.0f;
				lean -= 25.0f;
			}
			else if (held & BUTTON_RIGHT)
			{
				v[SKATER_STEERED] = 1.0f;
				lean += 25.0f;
			}
			else if (v[SKATER_STEERED] != 0.0f)
			{
				if (lean < -25.0f)
					lean += 25.0f;
				else if (lean >= 26.0f)
					lean -= 25.0f;
			}
			if (object.mSpeedX == 0.0f)
				v[SKATER_STEERED] = 0.0f;
			lean = std::clamp(lean, -maxLean, maxLean);
			if (object.mSpeedX == 0.0f)
			{
				if (v[SKATER_STOPPED] == 0.0f)
					lean = 0.0f;
				v[SKATER_STOPPED] = 1.0f;
			}
			if (v[SKATER_STOPPED] != 0.0f && std::abs(lean) > 128.0f)
				v[SKATER_STOPPED] = 0.0f;
			v[SKATER_LEAN] = lean;

			// The speed: towards lean / 256 (0.01 + 0.005 of that a tick) while leaning past pushLean, else slowing 0.008 a
			// tick (stopped below 0.05 on the ground); none while bumped
			if (v[SKATER_BUMPED] > 0.0f)
				v[SKATER_BUMPED] -= 1.0f;
			else if (lean < -pushLean || lean > pushLean)
			{
				const bool right = lean > 0.0f;
				const float target = lean * 0.00390625f;
				if (object.mSpeedX == 0.0f || (v[SKATER_ON_GROUND] != 0.0f && object.mMirrored != right))
				{
					v[SKATER_PUSHING] = 1.0f;
					object.mFrame = 16.0f;
				}
				object.mMirrored = right;
				if (right ? (object.mSpeedX < target) : (object.mSpeedX > target))
					object.mSpeedX += target * 0.005f + (right ? 0.01f : -0.01f);
			}
			else
			{
				if (object.mSpeedX > 0.0f)
					object.mSpeedX -= 0.008f;
				else if (object.mSpeedX < 0.0f)
					object.mSpeedX += 0.008f;
				if (v[SKATER_ON_GROUND] != 0.0f && object.mSpeedX > -0.05f && object.mSpeedX < 0.05f)
					object.mSpeedX = 0.0f;
			}

			// Ducking (down held): the box 17 pixels lower
			if (!(held & BUTTON_DOWN))
			{
				v[SKATER_DUCKING] = 0.0f;
				object.mBox = { SKATER_BOX[0], SKATER_BOX[1], SKATER_BOX[2], SKATER_BOX[3] };
			}
			else if (v[SKATER_DUCKING] == 0.0f)
			{
				v[SKATER_DUCKING] = 1.0f;
				object.mFrame = 40.0f;
				object.mBox = { SKATER_DUCKING_BOX[0], SKATER_DUCKING_BOX[1], SKATER_DUCKING_BOX[2], SKATER_DUCKING_BOX[3] };
			}

			// Moving: friction, gravity (0.02 a tick, falling at most 2 a tick), across then down
			object.mSpeedX *= 0.988f;
			if (object.mSpeedY < 2.0f)
				object.mSpeedY += 0.02f;
			object.mX += object.mSpeedX;
			if (world.hitLeft(object) || object.mBox[0] + object.mX <= 0.0f)
				skaterBounce(object);
			const float viewRight = float(world.getViewWidth()) + world.getCameraX();
			if (world.hitRight(object) || object.mBox[2] + object.mBox[0] + object.mX >= viewRight)
				skaterBounce(object);
			object.mY += object.mSpeedY;
			if (world.hitCeiling(object))
			{
				object.mSpeedY = std::clamp(object.mSpeedY * -0.5f, 0.02f, 0.1f);
				v[SKATER_JUMP_HOLD] = 0.0f;
			}

			// On the ground: stays, or jumps (1.2 a tick up; a platform's motion added)
			bool onGround = false;
			if (world.hitFloor(object, true))
			{
				object.mSpeedY = 0.0f;
				if (v[SKATER_DUCKING] == 0.0f)
				{
					if (!(pressed & BUTTON_UP) && pressed < BUTTON_SHIFT)
						onGround = true;
					else
					{
						v[SKATER_JUMP_HOLD] = 80.0f;
						object.mSpeedY = -1.2f;
						if (const GameObject* platform = object.mRiding)
							object.mSpeedX += platform->mX - platform->mLastX;
					}
				}
			}

			// A jump held: 1.4 a tick up for 40 ticks, then 1.6 for 40 more
			if (v[SKATER_JUMP_HOLD] > 0.0f)
			{
				if (!(held & JUMP_BUTTONS))
					v[SKATER_JUMP_HOLD] = 0.0f;
				else
				{
					object.mSpeedY = (v[SKATER_JUMP_HOLD] >= 40.0f) ? -1.4f : -1.6f;
					v[SKATER_JUMP_HOLD] -= 1.0f;
				}
			}

			// The frames: 0-15 rolling, 16-27 pushing off, 28-32 going up, 34-36 coming down, 28-39 landing, 40-44
			// ducking, 40-47 getting up
			const float frame = object.mFrame;
			if (v[SKATER_DUCKING] != 0.0f)
				animateOnce(object, 40.0f, 5.0f, 0.12f);
			else if (frame >= 40.0f && frame < 47.9f)
				animateOnce(object, 40.0f, 8.0f, 0.12f);
			else if (object.mSpeedY < 0.0f)
				animateOnce(object, 28.0f, 5.0f, 0.08f);
			else if (object.mSpeedY > 0.0f)
			{
				if (frame < 28.0f || frame >= 40.0f)
					object.mFrame = 34.0f;
				animateOnce(object, 28.0f, 9.0f, 0.08f);
			}
			else if (frame >= 28.0f && frame < 39.9f)
				animateOnce(object, 28.0f, 12.0f, 0.12f);
			else if (v[SKATER_PUSHING] == 0.0f)
			{
				ObjectWorld::animate(object, 0.0f, 16.0f, 0.08f);
				// Rolling round three times with a key held: pushes off again
				if (object.mSpeedX != 0.0f && object.mFrame < v[SKATER_LAST_FRAME] && ++v[SKATER_PUSHES] > 2.0f
					&& (held & (BUTTON_LEFT | BUTTON_RIGHT)))
					v[SKATER_PUSHING] = 1.0f;
			}
			else
			{
				ObjectWorld::animate(object, 16.0f, 12.0f, 0.12f);
				if (object.mFrame < v[SKATER_LAST_FRAME])
				{
					v[SKATER_PUSHING] = 0.0f;
					object.mFrame = 6.0f;
				}
				v[SKATER_PUSHES] = 0.0f;
			}
			v[SKATER_ON_GROUND] = onGround ? 1.0f : 0.0f;
			v[SKATER_LAST_FRAME] = object.mFrame;
		}

		// _EnemySmoke (0x40e6a0): a puff (frames 130-145 at 0.12 a tick, centred, inside the update range) where something
		// went, a _WaterSplash under it; the world's smoke points (unless −1) scored when made and shown rising 0.15 a tick
		// from 10 pixels left of it in System.gfx's second font (225); gone at the puff's last frame
		enum EnemySmoke { SMOKE_RISE, SMOKE_POINTS };

		void smokeCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVisible = false;
			world.create(*findObjectType("_WaterSplash"), object.mX, object.mY, false);
			object.mVars[SMOKE_POINTS] = float(world.getSmokePoints());
			if (world.getSmokePoints() != -1)
				world.addScore(world.getSmokePoints());
		}

		void smokeTick(ObjectWorld&, GameObject& object)
		{
			if (animateOnce(object, 130.0f, 16.0f, 0.12f))
				object.mDead = true;
			object.mVars[SMOKE_RISE] += 0.15f;
		}

		void smokeDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			if (!world.isInUpdateRange(object))
				return;
			drawFrame(context, int(object.mFrame), object.mX, object.mY, 0.5f, 0.5f);
			const GfxImage* font = context.mSheets(SYSTEM_GFX);
			if (object.mVars[SMOKE_POINTS] == -1.0f || nullptr == font)
				return;
			drawText(context, *font, std::to_string(int32(object.mVars[SMOKE_POINTS])), object.mX - 10.0f,
				object.mY - object.mVars[SMOKE_RISE], 225);
		}

		// _WaterSplash (0x40e980): hidden; 25 droplets (frames 116-121, picked at random) from its place, thrown up
		// (x −0.5 … 0.5, y −0.9 … −1.8 a tick) and falling (0.02 a tick), drawn inside the update range; gone after 501
		// ticks. The droplets are in one of the world's 32 splash slots, taken round
		enum WaterSplash { SPLASH_SLOT, SPLASH_TICKS };

		void splashCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVisible = false;
			uint32 slot = 0;
			for (Droplet& droplet : world.takeSplash(slot))
			{
				droplet.mFrame = world.random() * 5.99f + 116.0f;
				droplet.mSpeedX = world.random() - 0.5f;
				droplet.mSpeedY = -0.9f - world.random() * 0.9f;
				droplet.mX = object.mX;
				droplet.mY = object.mY;
			}
			object.mVars[SPLASH_SLOT] = float(slot);
		}

		void splashTick(ObjectWorld& world, GameObject& object)
		{
			for (Droplet& droplet : world.getSplash(uint32(object.mVars[SPLASH_SLOT])))
			{
				droplet.mSpeedY += 0.02f;
				droplet.mX += droplet.mSpeedX;
				droplet.mY += droplet.mSpeedY;
			}
			if (++object.mVars[SPLASH_TICKS] > 500.0f)
				object.mDead = true;
		}

		void splashDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			if (!world.isInUpdateRange(object))
				return;
			for (const Droplet& droplet : world.getSplash(uint32(object.mVars[SPLASH_SLOT])))
				drawFrame(context, int(droplet.mFrame), droplet.mX, droplet.mY);
		}

		const Behaviour BEHAVIOURS[] = {
			{ "_DrawDecors", drawDecorsCreate, nullptr, drawDecorsDraw },
			{ "Skater", skaterCreate, skaterTick, nullptr },
			{ "AnimDecor_Hamster", hamsterCreate, hamsterTick, hamsterDraw },
			{ "AnimDecor_Fish", fishCreate, fishTick, nullptr },
			{ "AnimDecor_Parrot", nullptr, parrotTick, nullptr },
			{ "LookingEyes", nullptr, eyesTick, eyesDraw },
			{ "Chili", chiliCreate, chiliTick, chiliDraw },
			{ "FirePost", firePostCreate, firePostTick, firePostDraw },
			{ "_WaterDrop", waterDropCreate, waterDropTick, nullptr },
			{ "_Particles", particlesCreate, particlesTick, particlesDraw },
			{ "_ScorePopup", scorePopupCreate, scorePopupTick, scorePopupDraw },
			{ "_EnemySmoke", smokeCreate, smokeTick, smokeDraw },
			{ "_WaterSplash", splashCreate, splashTick, splashDraw },
		};
	}

	const Behaviour* findBehaviour(std::string_view typeName)
	{
		for (const Behaviour& behaviour : BEHAVIOURS)
			if (typeName == behaviour.mName)
				return &behaviour;
		return nullptr;
	}

}
