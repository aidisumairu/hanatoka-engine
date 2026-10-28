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
		// turning round it inside the update range. Taken by the player (its box −30, −30, 60 × 60) it blinks, the ring
		// spinning out: P4, with the player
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

		void chiliTick(ObjectWorld&, GameObject& object)
		{
			auto& v = object.mVars;
			v[CHILI_PHASE] += 0.02f;
			v[CHILI_BOB] = sine(v[CHILI_PHASE] + 1.5f) * 10.0f;
			object.mY = v[CHILI_BOB] + v[CHILI_HOME_Y];
			v[CHILI_ANGLE] += v[CHILI_SPIN];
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

		const Behaviour BEHAVIOURS[] = {
			{ "_DrawDecors", drawDecorsCreate, nullptr, drawDecorsDraw },
			{ "AnimDecor_Hamster", hamsterCreate, hamsterTick, hamsterDraw },
			{ "AnimDecor_Fish", fishCreate, fishTick, nullptr },
			{ "AnimDecor_Parrot", nullptr, parrotTick, nullptr },
			{ "LookingEyes", nullptr, eyesTick, eyesDraw },
			{ "Chili", chiliCreate, chiliTick, chiliDraw },
			{ "FirePost", firePostCreate, firePostTick, firePostDraw },
			{ "_WaterDrop", waterDropCreate, waterDropTick, nullptr },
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
