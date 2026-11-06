/*
*	The object types' functions (Objects.h), from the game's (docs/re/pizza-panic.md "Objects"). mVars[n] is the record's
*	+0xc8 + 4n; each behaviour names its own. Frames are of Sprites.gfx (0x8fc638) unless said otherwise; the extra
*	frames a function draws itself are placed by their top left (origin 0, 0) unless said otherwise.
*/

#include "pizzapanic/game/Behaviours.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <utility>


namespace hanatoka::pizzapanic
{

	namespace
	{
		using namespace behaviour;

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

		// Chili (0x4066e0): the level's chili (a goal the end panel counts), bobbing 10 pixels round its place, a ring of
		// 10 stars (frame 182, centred) turning round it inside the update range. Touched by the player (its box −30, −30,
		// 60 × 60, list 2) it is taken (0x90817c) and for 700 ticks blinks, the ring spinning faster, closing in and opening
		// out; then _EnemySmoke (no points) and gone. The first touch sounds (Chili) and shows text 50 (400 ticks later,
		// a chime)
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
				if (v[CHILI_SOUNDED] == 0.0f)
				{
					world.playSound("Chili");
					world.getLevel().showMessage(world.getWord(50), 1000, 400);
					world.getLevel().mChiliChime = true;
				}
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
		// the screen's width) the top animates and drops water now and then (_WaterDrop), its loop (FountainLoop) near
		enum FirePost { FIREPOST_GROUND, FIREPOST_SPEED };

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
			keepLoopNear(world, object, SoundLoop::Fountain);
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

		// _ScorePopup (0x403ab0): the points of what was taken (the world's popup value, added to the score when made),
		// rising half a pixel a tick for 200 ticks, then _Particles at its place; hidden and not scored after a tip coin
		// was taken (0x908194: as the game, the next one made, a vegetable's, is)
		enum ScorePopup { POPUP_POINTS, POPUP_TICKS, POPUP_HIDDEN };

		void scorePopupCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVisible = false;
			object.mVars[POPUP_TICKS] = 200.0f;
			object.mVars[POPUP_POINTS] = float(world.getPopupValue());
			object.mVars[POPUP_HIDDEN] = world.isPopupHidden() ? 1.0f : 0.0f;
			if (!world.isPopupHidden())
				world.addScore(world.getPopupValue());
			world.setPopupHidden(false);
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
			if (nullptr == font || object.mVars[POPUP_HIDDEN] != 0.0f)
				return;
			const std::string text = std::to_string(int32(object.mVars[POPUP_POINTS]));
			drawText(context, *font, text, object.mX - float(textWidth(*font, text, 1) / 2), object.mY, 1);
		}

		// Skater_TakeCoins (0x403c10): a coin tile (300-311) in Main's working copy at a point: cleared, _Particles and
		// a _ScorePopup of its points at the tile's centre, a coin counted; PickUp (34100 … 44098 Hz) and the tile's own
		// (300-303 PickUpA; 305-307, 311 PickUpC or D, else PickUpB: 40000 … 44098 Hz)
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
			world.setPopupHidden(false);
			world.create(*findObjectType("_ScorePopup"), centreX, centreY, false);
			world.playSingle("PickUp", 34100 + int32(world.random() * 9999.0f));
			if (tile < 304)
				world.playSingle("PickUpA");
			else if ((tile > 304 && tile < 308) || tile == 311)
				world.playSingle((world.random() < 0.5f) ? "PickUpC" : "PickUpD", 40000 + int32(world.random() * 4099.0f));
			else
				world.playSingle("PickUpB", 40000 + int32(world.random() * 4099.0f));
		}

		// Skater_Hurt (0x403df0): text 2 over the skater; a tip coin lost, falling from above it (_LostCoin)
		void skaterHurt(ObjectWorld& world, const GameObject& skater)
		{
			LevelState& level = world.getLevel();
			level.mPlayerText = world.getWord(2);
			level.mPlayerTextTicks = 500;
			world.playSound("PlayerHit");
			if (level.mTips <= 0)
				return;
			--level.mTips;
			world.create(*findObjectType("_LostCoin"), skater.mX, skater.mY - 75.0f, false);
			world.playSound("CoinLose");
		}

		// Skater (0x403e80): the player. The cursor keys lean (25 a tick, up to ±256: the speed's target is the lean / 256
		// pixels a tick); past 128 (64 from a stop) the skater pushes off, else coasts to a stop; up or shift, control,
		// space jump (held: higher), down ducks. Walls bounce it back (no steering for 100 ticks), as does the screen's
		// edge; it lands on floors and platforms, riding them; it takes the coins at six points of its box. The enemies
		// (list 4) above its ground: one whose top is more than 10 pixels above its feet hurts it (500 ticks blinking, 250
		// safe, a tip lost); else it lands on them (they're gone, it bounces off; a hedgehog or crab hurts all the same).
		// Once the exit is reached it skates off the view's right side to the shop. Fallen into the subway (below the view
		// on a map with Tiles2.gfx) it splashes and comes back 250 ticks later at the last floor landed on. In a race it
		// waits 751 ticks, then skates right at full speed by itself (sped up): an enemy hitting it throws it up, it
		// falls through everything smoking and after 450 ticks it's back on the world map, as from the subway; the
		// view's right side ends the race (the end panel). SLIPPERY keeps it safe, SPEEDUP sped up; a race's hit throws it
		// out all the same (as the game's: outside the safe check)
		enum Skater { SKATER_DUCKING, SKATER_JUMP_HOLD, SKATER_PUSHING, SKATER_PUSHES, SKATER_ON_GROUND, SKATER_LAST_FRAME,
			SKATER_BUMPED, SKATER_LEAN, SKATER_Y_BEFORE, SKATER_HURT, SKATER_FALL, SKATER_STEERED = 13, SKATER_STOPPED };

		constexpr float SKATER_BOX[] = { -20.0f, -71.0f, 40.0f, 72.0f };
		constexpr float SKATER_DUCKING_BOX[] = { -20.0f, -54.0f, 40.0f, 55.0f };
		constexpr uint32 JUMP_BUTTONS = BUTTON_UP | BUTTON_SHIFT | BUTTON_CONTROL | BUTTON_SPACE;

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

			// Safe while held (a delivery) or after a hurt; the hurt counted down
			LevelState& level = world.getLevel();
			if (level.mHold > 0)
				level.mSafe = 250;
			if (level.mExitReached || world.getCheats().mSlippery)
				level.mSafe = 5;
			if (level.mSafe > 0)
				--level.mSafe;
			if (v[SKATER_HURT] > 0.0f)
				v[SKATER_HURT] -= 1.0f;
			// The text over it: a blip each time it blinks on
			if (level.mPlayerTextTicks > 0 && (--level.mPlayerTextTicks & 63) == 32)
				world.playSound("Mark", 44100, 160);
			// The race's end panel up: held
			if (level.mDone)
				level.mHold = 1;

			// The enemies touched (list 4), each above its ground (the first solid tile down from it)
			const auto hurt = [&]
			{
				if (v[SKATER_HURT] != 0.0f || level.mSafe != 0)
					return;
				v[SKATER_HURT] = 500.0f;
				skaterHurt(world, object);
				object.mFlash = 16;
				level.mSafe = 250;
			};
			bool landed = false;
			for (GameObject* enemy = world.findOverlap(object, 4); nullptr != enemy; enemy = world.findOverlap(object, 4, enemy))
			{
				float ground = enemy->mY;
				while (!world.isTileSolid(tileCentre(enemy->mX), tileCentre(ground)))
				{
					ground += 32.0f;
					if (ground > enemy->mY + 2000.0f)
						break;
				}
				if (tileCentre(ground) - 16.0f < object.mY)
					continue;
				if (enemy->mBox[1] + enemy->mY < v[SKATER_Y_BEFORE] - 10.0f)
				{
					hurt();
					// In a race: thrown up, out of it
					if (level.mRace && !world.isFading())
					{
						object.mSpeedY = -2.0f;
						level.mRaceHit = true;
						level.mRaceHitTicks = 0;
						v[SKATER_HURT] = 0.0f;
						level.mPlayerTextTicks = 0;
					}
					continue;
				}
				// Landed on it (rising with it if it rises): it's hit (+0x1c, its own function takes it)
				const float rise = enemy->mY - enemy->mLastY;
				if (rise < 0.0f)
					object.mY += rise - 0.1f;
				if (object.mY >= v[SKATER_Y_BEFORE] || enemy->mSpeedY < 0.0f)
				{
					v[SKATER_DUCKING] = 0.0f;
					landed = true;
					enemy->mDead = true;
				}
				const std::string_view type = enemy->mType->mName;
				if (type == "Hedgehog" || type == "Crab")
					hurt();
				if (type == "Smoke")
					landed = false;
			}
			// Hit in a race: 450 ticks, a puff of smoke every 30
			if (level.mRaceHit)
			{
				if (++level.mRaceHitTicks == 450)
					world.leaveMap("Map");
				if (++level.mRaceSmoke > 29)
				{
					level.mRaceSmoke = 0;
					world.setSmokePoints(-1);
					world.create(*findObjectType("_EnemySmoke"), object.mX, object.mY - world.random() * 60.0f, false);
				}
			}

			// Sped up (a SpeedUp taken, 0x90fd58; the cheat keeps it so): the lean goes three times as far
			float maxLean = 256.0f;
			if (world.getCheats().mSpeedUp)
				level.mSpeedUp = 5;
			if (level.mSpeedUp > 0)
			{
				--level.mSpeedUp;
				maxLean = 768.0f;
			}
			const float pushLean = (v[SKATER_STOPPED] != 0.0f) ? 64.0f : 128.0f;

			// Riding: moved with the platform landed on last tick
			if (const GameObject* platform = object.mRiding)
			{
				object.mX += platform->mX - platform->mLastX;
				object.mY += platform->mY - platform->mLastY;
			}
			object.mRiding = nullptr;

			// The lean: the mouse's motion added, the keys push it 25 a tick, let go it falls back 25 a tick (to within ±25)
			float lean = v[SKATER_LEAN] + float(world.getMouseDeltaX());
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
			// A race: still for 751 ticks, then sped up, leaning right all the way (a third as far once hit); the exit
			// reached: leaning right all the way (it skates off)
			if (level.mRace)
			{
				if (world.getTickCount() < 751)
					lean = 0.0f;
				else
				{
					level.mSpeedUp = 1;
					lean = level.mRaceHit ? float(int32(maxLean) / 3) : maxLean;
				}
			}
			if (level.mExitReached)
				lean = maxLean;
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

			// A pizza being delivered (0x8fea10): no steering, slowing to a stop, no jumps
			if (level.mHold > 0)
			{
				v[SKATER_BUMPED] = 1.0f;
				--level.mHold;
				object.mSpeedX += (object.mSpeedX > 0.0f) ? -0.008f : 0.008f;
				if (object.mSpeedX > -0.05f && object.mSpeedX < 0.05f)
					object.mSpeedX = 0.0f;
				v[SKATER_LEAN] = 0.0f;
			}

			// Ducking (down held, not bouncing off an enemy): the box 17 pixels lower
			if ((!(held & BUTTON_DOWN) && !world.isMouseRightHeld()) || landed)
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

			// Rolling (0.4 a tick or more along the ground): SkaterRoll looping
			int32& roll = world.rollChannel();
			if ((object.mSpeedX >= 0.4f || object.mSpeedX <= -0.4f) && object.mSpeedY == 0.0f)
			{
				if (roll == -1)
					roll = world.playSound("SkaterRoll");
			}
			else
			{
				world.stopSound(roll);
				roll = -1;
			}

			// Moving: friction, gravity (0.02 a tick, falling at most 2 a tick), across then down
			object.mSpeedX *= 0.988f;
			if (object.mSpeedY < 2.0f)
				object.mSpeedY += 0.02f;
			object.mX += object.mSpeedX;
			if (world.hitLeft(object) || object.mBox[0] + object.mX <= 0.0f)
				skaterBounce(object);
			const float viewRight = float(world.getViewWidth()) + world.getCameraX();
			// The exit open: off the view's right side to the shop; a race's end at the view's right side (the map's end)
			if (world.hitRight(object) || object.mBox[2] + object.mBox[0] + object.mX >= viewRight)
			{
				if (!level.mRace || object.mBox[2] + object.mBox[0] + object.mX < viewRight)
				{
					if (!level.mExitReached)
						skaterBounce(object);
					else if (!world.isFading())
						world.leaveMap("Shop");
				}
				else
					world.setRaceDone();
			}
			v[SKATER_Y_BEFORE] = object.mY;
			object.mY += object.mSpeedY;
			if (world.hitCeiling(object))
			{
				object.mSpeedY = std::clamp(object.mSpeedY * -0.5f, 0.02f, 0.1f);
				v[SKATER_JUMP_HOLD] = 0.0f;
			}

			// On the ground: stays, or jumps (1.2 a tick up; a platform's motion added); off an enemy it always bounces
			bool onGround = false;
			if (level.mRaceHitTicks == 0 && (world.hitFloor(object, true) || landed))
			{
				// A floor tile's top under it kept as where it comes back from the subway (the tile behind when speeding
				// up, ahead when slowing)
				if (!landed)
				{
					int32 x = int32(object.mX * (1.0f / 32.0f)) * 32 + 16;
					const int32 row = int32(object.mY * (1.0f / 32.0f)) * 32;
					if (object.mSpeedX > object.mLastSpeedX)
						x -= 32;
					if (object.mSpeedX < object.mLastSpeedX)
						x += 32;
					if (world.getTileSides(float(x), float(row + 32)) & SIDE_FLOOR)
					{
						level.mReturnX = float(x);
						level.mReturnY = float(row + 32);
					}
				}
				if (object.mLastSpeedY != 0.0f && !landed)
					world.playSound("SkaterLand");
				object.mSpeedY = 0.0f;
				if (v[SKATER_DUCKING] == 0.0f)
				{
					if ((!world.isMousePressed() && !(pressed & BUTTON_UP) && (pressed & 127) < BUTTON_SHIFT && !landed) || level.mHold != 0)
						onGround = true;
					else
					{
						v[SKATER_JUMP_HOLD] = 80.0f;
						object.mSpeedY = -1.2f;
						if (!landed)
							world.playSound("SkaterJump");
						if (const GameObject* platform = object.mRiding)
							object.mSpeedX += platform->mX - platform->mLastX;
					}
				}
			}

			// A jump held: 1.4 a tick up for 40 ticks, then 1.6 for 40 more
			if (v[SKATER_JUMP_HOLD] > 0.0f)
			{
				if (!(held & JUMP_BUTTONS) && !world.isMouseHeld())
					v[SKATER_JUMP_HOLD] = 0.0f;
				else
				{
					object.mSpeedY = (v[SKATER_JUMP_HOLD] >= 40.0f) ? -1.4f : -1.6f;
					v[SKATER_JUMP_HOLD] -= 1.0f;
				}
			}

			// Below the view on a map with the subway: a splash (a race is over), slowed, no steering; 250 ticks later (the
			// count goes twice a tick once 200 below) back at the last floor, blinking
			const float viewBottom = float(world.getViewHeight()) + world.getCameraY();
			if (object.mX < viewRight && object.mY > viewBottom && world.getTickCount() > 50
				&& world.usesTileSet("TileSets/Tiles2.gfx"))
			{
				if (v[SKATER_FALL] == 0.0f)
				{
					splashInView(world, object.mX, object.mY);
					world.playSound("Water");
					if (level.mRace && !world.isFading() && !world.isRaceDone())
						world.leaveMap("Map");
				}
				v[SKATER_FALL] += 1.0f;
				object.mSpeedX *= 0.99f;
				v[SKATER_LEAN] = 0.0f;
				v[SKATER_BUMPED] = 100.0f;
			}
			if (object.mY - 200.0f > viewBottom && world.getTickCount() > 100 && !level.mRace && ++v[SKATER_FALL] > 250.0f)
			{
				v[SKATER_FALL] = 0.0f;
				object.mX = level.mReturnX;
				object.mY = level.mReturnY;
				v[SKATER_HURT] = 500.0f;
				v[SKATER_LEAN] = 0.0f;
				object.mSpeedX = object.mSpeedY = 0.0f;
				v[SKATER_BUMPED] = 100.0f;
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
			// Hurt: hidden half of every 32 ticks, but not while flashing (its draw, message 2)
			object.mVisible = !(v[SKATER_HURT] > 0.0f && (world.getTickCount() & 31) <= 16 && object.mFlash == 0);
		}

		// _StarParticles (0x403910): a star won on a race's end panel, its place on the screen: a ring of its five frames
		// (223-227, centred) from a random angle 0.4 apart, 8 pixels out and 0.24 more a tick; gone after 75 ticks. The
		// last one made (0x90fd3c) is drawn again over the panel
		enum StarParticles { STARS_AGE, STARS_ANGLE };

		void starsCreate(ObjectWorld& world, GameObject& object)
		{
			world.getLevel().mStar = &object;
			object.mVisible = false;
			object.mVars[STARS_ANGLE] = world.random();
		}

		void starsTick(ObjectWorld&, GameObject& object)
		{
			object.mX += object.mSpeedX;
			object.mY += object.mSpeedY;
			object.mVars[STARS_AGE] += 0.08f;
			if (object.mVars[STARS_AGE] >= 6.0f)
				object.mDead = true;
		}

		void starsDraw(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			if (object.mDelay > 0)
				return;
			const DrawContext screen { context.mImage, context.mSheets, 0, 0, context.mTickCount };
			float angle = object.mVars[STARS_ANGLE] * 3.1415927f;
			const float reach = object.mVars[STARS_AGE] * 3.0f + 8.0f;
			for (int n = 0; n < 5; ++n, angle += 0.4f)
				drawFrame(screen, int(object.mFrame) + n, float(int32(sine(angle) * reach + object.mX)),
					float(int32(cosine(angle) * reach + object.mY)), 0.5f, 0.5f, INT_MAX, object.mType->mGfx.c_str());
		}

		// _EnemySmoke (0x40e6a0): a puff (frames 130-145 at 0.12 a tick, centred, inside the update range) where something
		// went, an _EnemyStars ring round it; the world's smoke points (unless −1) scored when made and shown rising 0.15 a tick
		// from 10 pixels left of it in System.gfx's second font (225); gone at the puff's last frame
		enum EnemySmoke { SMOKE_RISE, SMOKE_POINTS };

		void smokeCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVisible = false;
			world.create(*findObjectType("_EnemyStars"), object.mX, object.mY, false);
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

		// DropOffPoint (0x407300): a customer, one look a type (by its frame: 38 and 39 at a window or door, 51 … 56 and
		// 148 in the street), a random face (0-9, frames 25-34; 4 has no eyes) on some. Made, counted (a customer left, 3
		// tips needed). Served by the map object's first int (0, 1, …): the current one shows, its speech bubble over the
		// map, the arrow pointing to it; touched, the pizza delivered (_DeliveredPizza, the skater held, the camera looking
		// at it), 450 ticks later the receipt (_Reciept, which brings on the next one) and, at a window or door, the
		// customer gone. The eyes look at the player
		enum DropOff { DROPOFF_FACE, DROPOFF_WAIT, DROPOFF_TOUCHED, DROPOFF_LOOK_LEFT, DROPOFF_LOOK_RIGHT, DROPOFF_LOOK_DOWN,
			DROPOFF_LEFT_EYE, DROPOFF_RIGHT_EYE, DROPOFF_EYES_Y, DROPOFF_SWING_PHASE = 10, DROPOFF_SWING, DROPOFF_BUBBLE_X = 13,
			DROPOFF_BUBBLE_Y };

		struct EyePlaces
		{
			int32 mLeft, mRight, mY;
		};

		// The eyes' places by look and face (none for 55, 56 and the face without eyes)
		std::optional<EyePlaces> dropOffEyes(int32 look, int32 face)
		{
			switch (look)
			{
			case 38:
				if (face <= 2)	return EyePlaces { 14, 24, 21 };
				if (face == 3)	return EyePlaces { 15, 25, 19 };
				if (face == 5)	return EyePlaces { 15, 25, 21 };
				if (face == 6)	return EyePlaces { 16, 23, 34 };
				if (face >= 7)	return EyePlaces { 16, 23, 32 };
				break;
			case 39:
				if (face <= 1)	return EyePlaces { 43, 53, 41 };
				if (face == 2)	return EyePlaces { 43, 54, 41 };
				if (face == 3)	return EyePlaces { 44, 54, 39 };
				if (face == 5)	return EyePlaces { 44, 54, 41 };
				if (face == 6)	return EyePlaces { 45, 52, 53 };
				if (face <= 8)	return EyePlaces { 45, 52, 52 };
				if (face == 9)	return EyePlaces { 45, 52, 51 };
				break;
			case 51:
				if (face <= 1)	return EyePlaces { -7, 3, -15 };
				if (face == 2)	return EyePlaces { -7, 4, -15 };
				if (face == 3)	return EyePlaces { -6, 4, -18 };
				if (face == 5)	return EyePlaces { -6, 4, -15 };
				if (face == 6)	return EyePlaces { -5, 2, -3 };
				if (face <= 8)	return EyePlaces { -5, 2, -4 };
				if (face == 9)	return EyePlaces { -5, 2, -5 };
				break;
			case 52:
			case 53:
				return EyePlaces { -7, 3, -1 };
			case 148:
				return EyePlaces { -4, 6, -16 };
			}
			return std::nullopt;
		}

		int32 dropOffLook(const GameObject& object)		{ return object.mType->mFrame; }
		int32 dropOffNumber(const GameObject& object)	{ return (nullptr != object.mMapObject) ? object.mMapObject->mInts[0] : 0; }

		void dropOffCreate(ObjectWorld& world, GameObject& object)
		{
			LevelState& level = world.getLevel();
			level.mTipsNeeded += 3;
			++level.mDropOffs;
			world.levelValue(LEVEL_TIPS_POSSIBLE) += 5;
			auto& v = object.mVars;
			switch (dropOffLook(object))
			{
			case 38:	ObjectWorld::setBox(object, 0.0f, 0.0f, 64.0f, 128.0f, 2); break;
			case 39:	ObjectWorld::setBox(object, 0.0f, 0.0f, 96.0f, 96.0f, 2); break;
			case 52:	ObjectWorld::setBox(object, -40.0f, -45.0f, 80.0f, 60.0f, 16); break;
			case 55:
			case 56:	ObjectWorld::setBox(object, -20.0f, -40.0f, 40.0f, 70.0f, 2); break;
			case 53:	ObjectWorld::setBox(object, -20.0f, -15.0f, 40.0f, 30.0f, 2); break;
			case 148:	ObjectWorld::setBox(object, -40.0f, -20.0f, 85.0f, 55.0f, 2); break;
			case 51:	ObjectWorld::setBox(object, -25.0f, -30.0f, 50.0f, 60.0f, 2); break;
			}
			v[DROPOFF_FACE] = float(int32(world.random() * 9.99f));
			object.mVisible = true;
			v[DROPOFF_TOUCHED] = 0.0f;
			if (const auto eyes = dropOffEyes(dropOffLook(object), int32(v[DROPOFF_FACE])))
			{
				v[DROPOFF_LEFT_EYE] = float(eyes->mLeft);
				v[DROPOFF_RIGHT_EYE] = float(eyes->mRight);
				v[DROPOFF_EYES_Y] = float(eyes->mY);
			}
		}

		void dropOffTick(ObjectWorld& world, GameObject& object)
		{
			LevelState& level = world.getLevel();
			auto& v = object.mVars;
			const int32 look = dropOffLook(object);
			if (dropOffNumber(object) != level.mCustomer)
			{
				if (look == 38 || look == 39 || look == 51 || look == 53)
					object.mVisible = false;
			}
			else
			{
				level.mCurrent = &object;
				object.mVisible = true;
				level.mArrowX = int32(object.mX);
				level.mArrowY = int32(object.mY);
				// Where the pizza goes, and the bubble's place (drawn while not yet touched)
				float x = object.mX;
				float y = object.mY;
				std::pair<int32, int32> bubble { 5, -90 };
				switch (look)
				{
				case 38:	x += 20.0f; y += 42.0f; bubble = { 30, -25 }; break;
				case 39:	x += 40.0f; y += 68.0f; bubble = { 60, 0 }; break;
				case 52:	bubble = { 5, -50 }; break;
				case 53:	bubble = { 6, -45 }; break;
				case 55:
				case 56:	y -= 40.0f; break;
				case 148:	y -= 10.0f; bubble = { 10, -80 }; break;
				case 51:	bubble = { 10, -60 }; break;
				}
				if (v[DROPOFF_TOUCHED] == 0.0f)
				{
					v[DROPOFF_BUBBLE_X] = float(int32(object.mX) + bubble.first);
					v[DROPOFF_BUBBLE_Y] = float(int32(object.mY) + bubble.second);
				}
				if (nullptr != world.findOverlap(object, 1))
				{
					if (v[DROPOFF_TOUCHED] == 0.0f)
						v[DROPOFF_WAIT] = 450.0f;
					v[DROPOFF_TOUCHED] = 1.0f;
				}
				if (v[DROPOFF_WAIT] == 450.0f)
				{
					world.create(*findObjectType("_DeliveredPizza"), x, y, false);
					level.mHold = 1450;
					level.mDelivering = true;
					level.mLookX = x;
					level.mLookY = y;
					level.mLookTicks = 0.0f;
				}
				if (v[DROPOFF_TOUCHED] != 0.0f)
				{
					if (v[DROPOFF_WAIT] > 0.0f)
						v[DROPOFF_WAIT] -= 1.0f;
					if (v[DROPOFF_WAIT] == 0.0f)
					{
						if (nullptr != object.mMapObject && object.mMapObject->mInts[2] == 1)
							level.mSlowCoins = true;
						world.create(*findObjectType("_Reciept"), x, y, false);
						level.mLastCustomer = level.mCustomer;
						level.mBonusCoins = (DELIVERY_RATING == 3) ? 5 : DELIVERY_RATING;
						level.mCustomer = -1;
						if (look == 38 || look == 39)
							object.mDead = true;
						// The customer's thanks (42000 … 44098 Hz): the doors' by their face, after the door closing
						const int32 frequency = world.soundFrequency(42000, 2100);
						if (look == 38 || look == 39 || look == 51)
						{
							static constexpr const char* THANKS[] = { "CustomerGet01", "CustomerGet02", "CustomerGet03",
								"CustomerGet04", "CustomerGet07", "CustomerGet05", "CustomerGet08", "CustomerGet09",
								"CustomerGet08", "CustomerGet09" };
							world.playSingle("CustomerCloseDoor");
							if (const int32 face = int32(v[DROPOFF_FACE]); face >= 0 && face < 10)
								world.playSingle(THANKS[face], frequency);
						}
						else if (look == 52)
							world.playSound("CustomerGet06", frequency);
						else if (look == 55)
							world.playSound("CustomerGet04", frequency);
						else if (look == 53)
							world.playSound("CustomerGet05", frequency);
						else if (look == 148)
							world.playSound("CustomerGet03", frequency);
						else if (look == 56)
							world.playSingle((world.random() < 0.4f) ? "CustomerGet02" : "CustomerGet04", frequency);
					}
				}
			}

			// The eyes turned towards the player: none within 29 pixels, a step past 30, two past 100 (exactly 30: kept)
			if (const GameObject* player = world.getPlayer())
			{
				const int32 across = int32(player->mX) - int32(v[DROPOFF_LEFT_EYE]) - int32(object.mX);
				const auto lookAcross = [&](float left, float right) { v[DROPOFF_LOOK_LEFT] = left; v[DROPOFF_LOOK_RIGHT] = right; };
				if (across >= -29 && across <= 29)
					lookAcross(0.0f, 0.0f);
				else if (across < -100)
					lookAcross(-2.0f, -1.0f);
				else if (across < -30)
					lookAcross(-1.0f, 0.0f);
				else if (across > 100)
					lookAcross(1.0f, 2.0f);
				else if (across > 30)
					lookAcross(0.0f, 1.0f);
				const int32 down = int32(player->mY) - int32(v[DROPOFF_EYES_Y]) - int32(object.mY) - 80;
				if (down >= -29 && down <= 29)
					v[DROPOFF_LOOK_DOWN] = 0.0f;
				else if (down < -100)
					v[DROPOFF_LOOK_DOWN] = -2.0f;
				else if (down < -30)
					v[DROPOFF_LOOK_DOWN] = -1.0f;
				else if (down > 30)
					v[DROPOFF_LOOK_DOWN] = 1.0f;
			}

			// On a swing: carried by what its first link made
			if (look == 148 && nullptr != object.mMapObject)
				if (const GameObject* carrier = world.findMadeFrom(object.mMapObject->mLinks[0]))
				{
					object.mX = carrier->mX;
					object.mY = carrier->mY - 35.0f;
				}
			v[DROPOFF_SWING_PHASE] += 0.01f;
			v[DROPOFF_SWING] = sine(v[DROPOFF_SWING_PHASE]) * 100.0f;
		}

		void dropOffDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			if (!object.mVisible)
				return;
			const auto& v = object.mVars;
			const int32 look = dropOffLook(object);
			const int32 face = int32(v[DROPOFF_FACE]);
			const bool current = dropOffNumber(object) == world.getLevel().mCustomer;
			const auto drawEyes = [&](int frame)
			{
				const float y = float(int32(v[DROPOFF_EYES_Y])) + v[DROPOFF_LOOK_DOWN] + object.mY;
				drawFrame(context, frame, float(int32(v[DROPOFF_LEFT_EYE])) + v[DROPOFF_LOOK_LEFT] + object.mX, y);
				drawFrame(context, frame, float(int32(v[DROPOFF_RIGHT_EYE])) + v[DROPOFF_LOOK_RIGHT] + object.mX, y);
			};
			const auto drawFace = [&](int body, float bodyX, float bodyY, float faceX, float faceY)
			{
				drawFrame(context, body, object.mX + bodyX, object.mY + bodyY);
				const GfxImage* sheet = context.mSheets(SPRITES_GFX);
				const int width = (nullptr != sheet && size_t(face + 25) < sheet->mFrames.size()) ? sheet->mFrames[size_t(face + 25)].mWidth : 0;
				drawFrame(context, face + 25, object.mX + faceX - float(width / 2), object.mY + faceY);
				if (face != 4)
					drawEyes(35);
			};
			switch (look)
			{
			case 38:	drawFace(40, 20.0f, 42.0f, 20.0f, 5.0f); break;
			case 39:	drawFace(41, 30.0f, 68.0f, 49.0f, 25.0f); break;
			case 51:	drawFace(41, -18.0f, 11.0f, -1.0f, -31.0f); break;
			case 52:
				if (current)
				{
					drawFrame(context, 53, object.mX - 10.0f, object.mY - 5.0f);
					drawEyes(54);
				}
				break;
			case 53:
				if (current)
					drawEyes(54);
				break;
			case 148:
				drawEyes(54);
				// The swing's rope: 40 links from its top, swaying less towards it
				for (int n = 40, y = 0; n > 0; --n, y += 3)
					drawFrame(context, 149, object.mX - 55.0f + v[DROPOFF_SWING] / float(n), object.mY - 32.0f + float(y));
				break;
			}
		}

		// Message 1024: the speech bubble (frame 11, its pizza 13 shown half the time) until touched
		void dropOffOverlay(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			const auto& v = object.mVars;
			if (v[DROPOFF_TOUCHED] != 0.0f)
				return;
			drawFrame(context, 11, v[DROPOFF_BUBBLE_X], v[DROPOFF_BUBBLE_Y]);
			if ((context.mTickCount & 127) > 64)
				drawFrame(context, 13, v[DROPOFF_BUBBLE_X] + 14.0f, v[DROPOFF_BUBBLE_Y] + 9.0f);
		}

		// _DeliveredPizza (0x408820): the HUD's last pizza (its frame 15 − the rating) blinks there 250 ticks, then flies
		// in 200 ticks (eased) to the customer and bursts into sparks; each blink on sounds (PizzaBlink), as the flight
		enum DeliveredPizza { PIZZA_HOME_X, PIZZA_HOME_Y, PIZZA_SLOT_X, PIZZA_SLOT_Y, PIZZA_TICKS, PIZZA_HIDDEN };

		void pizzaCreate(ObjectWorld& world, GameObject& object)
		{
			LevelState& level = world.getLevel();
			auto& v = object.mVars;
			object.mFrame = float(15 - DELIVERY_RATING);
			v[PIZZA_HOME_X] = object.mX;
			v[PIZZA_HOME_Y] = object.mY;
			if (level.mDropOffs > 0)
			{
				v[PIZZA_SLOT_X] = float(world.getViewWidth() - 40) - float(level.mDropOffs - 1) * 35.0f;
				v[PIZZA_SLOT_Y] = 10.0f;
			}
			level.mPizza = &object;
			v[PIZZA_TICKS] = -250.0f;
		}

		void pizzaTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			v[PIZZA_TICKS] += 1.0f;
			const float slotX = world.getCameraX() + v[PIZZA_SLOT_X] + float(world.getHudRight());
			const float slotY = world.getCameraY() + v[PIZZA_SLOT_Y];
			if (v[PIZZA_TICKS] < 0.0f)
			{
				object.mVisible = (world.getTickCount() & 63) >= 33;
				if (!object.mVisible)
					v[PIZZA_HIDDEN] = 1.0f;
				else if (v[PIZZA_HIDDEN] != 0.0f)
				{
					world.playSound("PizzaBlink");
					v[PIZZA_HIDDEN] = 0.0f;
				}
				object.mX = slotX;
				object.mY = slotY;
				return;
			}
			if (v[PIZZA_TICKS] == 0.0f)
			{
				object.mVisible = true;
				world.playSound("PizzaFly");
			}
			const float t = easeInOut(v[PIZZA_TICKS] * 0.005f);
			object.mX = (v[PIZZA_HOME_X] - slotX) * t + slotX;
			object.mY = (v[PIZZA_HOME_Y] - slotY) * t + slotY;
			if (v[PIZZA_TICKS] > 200.0f)
			{
				world.create(*findObjectType("_Particles"), object.mX, object.mY, false);
				object.mDead = true;
			}
		}

		void pizzaOverlay(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			if (object.mVisible)
				drawFrame(context, int(object.mFrame), object.mX, object.mY);
		}

		// _Reciept (0x406ac0): the receipt over the customer (never below the player's head, nor off the screen's top),
		// unrolling (85 pixels in 75 ticks) and bobbing; its lines shown one by one (300, 450, 600, 800 ticks: the
		// rating, the tip, a stamp, a line), at 900 the coins (_BonusCoins) thrown from below it, at 1000 rolled up
		// again; then three sparks, the next customer current, the skater free, the camera back. A click, shift, control,
		// space or Enter jumps to the coins. Its sounds: rolled out, each line written, stamped, the till; the last customer's
		// (PlayerLastPizza, text 51 and 400 ticks later a chime)
		enum Receipt { RECEIPT_OPEN, RECEIPT_TICKS, RECEIPT_STAGE, RECEIPT_BOB_PHASE, RECEIPT_BOB, RECEIPT_HOME_X,
			RECEIPT_HOME_Y, RECEIPT_CUSTOMER_Y };

		void receiptCreate(ObjectWorld& world, GameObject& object)
		{
			LevelState& level = world.getLevel();
			auto& v = object.mVars;
			v[RECEIPT_CUSTOMER_Y] = object.mY;
			object.mY = level.mLookCameraY + 140.0f;
			if (const GameObject* player = world.getPlayer(); nullptr != player && player->mY - 200.0f < object.mY)
				object.mY = player->mY - 200.0f;
			if (object.mY - 100.0f < world.getCameraY())
				object.mY = world.getCameraY() + 100.0f;
			object.mVisible = false;
			v[RECEIPT_HOME_X] = object.mX;
			v[RECEIPT_HOME_Y] = object.mY;
			level.mReceipt = &object;
			world.playSound("ReceiptRollout");
		}

		void receiptTick(ObjectWorld& world, GameObject& object)
		{
			LevelState& level = world.getLevel();
			auto& v = object.mVars;
			if (!world.isMousePressed() && !(world.getPressed() & (BUTTON_SHIFT | BUTTON_CONTROL | BUTTON_SPACE | BUTTON_ENTER)))
				v[RECEIPT_TICKS] += 1.0f;
			else if (v[RECEIPT_TICKS] > 50.0f && v[RECEIPT_TICKS] < 898.0f)
			{
				v[RECEIPT_STAGE] = 4.0f;
				v[RECEIPT_TICKS] = 899.0f;
			}
			const int32 ticks = int32(v[RECEIPT_TICKS]);
			for (const auto [at, stage] : { std::pair { 300, 1 }, { 450, 2 }, { 600, 3 }, { 800, 4 }, { 900, 5 }, { 1000, 7 } })
				if (ticks == at)
				{
					v[RECEIPT_STAGE] = float(stage);
					if (stage < 6)
						world.playSound((stage < 4) ? "ReceiptWrite" : (stage == 4) ? "ReceiptStamp" : "ReceiptKaching");
				}
			if (v[RECEIPT_STAGE] == 0.0f)
				v[RECEIPT_OPEN] = easeInOut(float(ticks) / 75.0f) * 85.0f;
			if (v[RECEIPT_STAGE] == 7.0f)
			{
				v[RECEIPT_OPEN] = (1.0f - easeInOut(float(ticks - 950) / 75.0f)) * 85.0f;
				if (v[RECEIPT_OPEN] <= 0.01f)
				{
					for (const float dx : { -40.0f, 0.0f, 40.0f })
						world.create(*findObjectType("_Particles1"), object.mX + dx, object.mY, false);
					level.mCustomer = level.mLastCustomer + 1;
					level.mLastCustomer = level.mCustomer;
					level.mReceipt = nullptr;
					--level.mDropOffs;
					++level.mDelivered;
					if (level.mDropOffs == 0)
					{
						world.playSound("PlayerLastPizza");
						level.showMessage(world.getWord(51), 1000, 400);
						level.mLastPizzaChime = true;
					}
					level.mPizza = nullptr;
					level.mLookX = level.mLookY = level.mLookTicks = 0.0f;
					level.mHold = 0;
					level.mDelivering = false;
					object.mDead = true;
				}
			}
			v[RECEIPT_BOB_PHASE] += 0.02f;
			v[RECEIPT_BOB] = sine(v[RECEIPT_BOB_PHASE] + 1.5f) * 10.0f;
			if (v[RECEIPT_STAGE] != 5.0f)
				return;
			for (int32 n = 0; n < level.mBonusCoins; ++n)
				world.create(*findObjectType("_BonusCoins"), v[RECEIPT_HOME_X], v[RECEIPT_CUSTOMER_Y], false);
			level.mSlowCoins = false;
			v[RECEIPT_STAGE] = 6.0f;
		}

		// Message 1024: the top roll (65) and the bottom one (66) parting from the receipt's line, the lines (67-71)
		// between them; the numbers in Sprites.gfx's font from 56
		void receiptOverlay(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			const auto& v = object.mVars;
			const float open = v[RECEIPT_OPEN];
			const float bob = v[RECEIPT_BOB];
			const float x = object.mX;
			const float y = object.mY;
			const int line = std::max(0, int32(bob) - context.mCameraY + int32(y));
			drawFrame(context, 65, x - 65.0f, y - open + bob, 0.0f, 0.0f, line + 1);
			drawFrame(context, 66, x - 65.0f, y - 85.0f + bob + open, 0.0f, 0.0f, 481, SPRITES_GFX, line);
			const int top = std::max(0, line - int32(open) + 6);
			const int bottom = std::max(0, line + int32(open) - 6) + 1;
			const int stage = int32(v[RECEIPT_STAGE]);
			const GfxImage* sheet = context.mSheets(SPRITES_GFX);
			const auto drawLine = [&](int frame, float lineX, float lineY)
			{
				drawFrame(context, frame, lineX, y + lineY - open + bob, 0.0f, 0.0f, bottom, SPRITES_GFX, top);
			};
			const auto drawNumber = [&](int32 number, float lineY)
			{
				if (nullptr == sheet)
					return;
				// Text_Draw, inside the lines' clip
				const std::string text = std::to_string(number);
				float textX = x + 45.0f;
				for (const char c : text)
				{
					const int frame = int(uint8(c)) - 32 + 56;
					if (frame < 0 || frame >= int(sheet->mFrames.size()))
						continue;
					drawSprite(context.mImage, *sheet, frame, textX, y + lineY - open + bob, 0.0f, 0.0f, false, context.mCameraX,
						context.mCameraY, bottom, top);
					textX += float(sheet->mFrames[size_t(frame)].mFullWidth);
				}
			};
			if (stage >= 0)
				drawLine(67, x - 60.0f, 10.0f);
			if (stage > 0)
			{
				drawLine(68, x - 50.0f, 56.0f);
				drawNumber(DELIVERY_RATING, 56.0f);
			}
			if (stage > 1)
			{
				drawLine(69, x - 50.0f, 71.0f);
				drawNumber((DELIVERY_RATING == 3) ? 2 : 0, 71.0f);
			}
			if (stage > 2)
			{
				const int width = (nullptr != sheet && sheet->mFrames.size() > 70) ? sheet->mFrames[70].mWidth : 0;
				drawLine(70, x - float(width / 2), 90.0f);
			}
			if (stage > 3)
				drawLine(71, x - 55.0f, 107.0f);
		}

		// _BonusCoins (0x406370): a tip coin thrown up (0.4 … 0.7 a tick to a random side, 0.1 … 0.19 for a slow
		// customer's), falling, bouncing off the floors three times at half the speed and off walls and the screen's
		// sides; after 100 ticks the player takes it (a _FlyingCoin of 1, CoinCollect). Each bounce sounds (CoinBounce,
		// quieter each time). Taken, it sets the popup's value 1 and hides the next popup (0x9081b4, 0x908194)
		enum BonusCoin { COIN_BOUNCES, COIN_BOUNCE_SPEED, COIN_WAIT, COIN_SPIN };

		void bonusCoinCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			object.mSpeedX = world.getLevel().mSlowCoins ? world.random() * 0.09f + 0.1f : world.random() * 0.3f + 0.4f;
			if (world.random() * 100.0f > 50.0f)
				object.mSpeedX = -object.mSpeedX;
			object.mSpeedY = -0.6f - world.random() * 2.0f;
			v[COIN_BOUNCE_SPEED] = object.mSpeedY;
			v[COIN_BOUNCES] = 0.0f;
			v[COIN_WAIT] = 100.0f;
			ObjectWorld::setBox(object, -16.0f, -16.0f, 32.0f, 32.0f, 2);
			object.mFrame = 21.0f;
			v[COIN_SPIN] = world.random() * 0.01f + 0.06f;
		}

		void bonusCoinTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			ObjectWorld::animate(object, 17.0f, 8.0f, v[COIN_SPIN]);
			object.mX += object.mSpeedX;
			object.mSpeedY += 0.02f;
			object.mY += object.mSpeedY;
			if (v[COIN_WAIT] != 0.0f)
				v[COIN_WAIT] -= 1.0f;
			else if (nullptr != world.findOverlap(object, 1))
			{
				object.mDead = true;
				world.setPopupValue(1);
				world.setPopupHidden(true);
				world.create(*findObjectType("_FlyingCoin"), object.mX, object.mY, false);
				world.playSingle("CoinCollect");
			}
			if (world.hitFloor(object, true))
			{
				if (v[COIN_BOUNCES] >= 3.0f)
					object.mSpeedX = object.mSpeedY = 0.0f;
				else
				{
					v[COIN_BOUNCE_SPEED] *= 0.5f;
					object.mSpeedY = v[COIN_BOUNCE_SPEED];
					v[COIN_BOUNCES] += 1.0f;
					world.playSound("CoinBounce", world.soundFrequency(40000, 4100), 255 - 60 * int32(v[COIN_BOUNCES]));
				}
			}
			if (world.hitLeft(object) || world.hitRight(object))
				object.mSpeedX = -object.mSpeedX;
			if (object.mBox[0] + object.mX <= 0.0f)
				object.mSpeedX = -object.mSpeedX;
			if (object.mBox[2] + object.mBox[0] + object.mX >= float(world.getViewWidth()) + world.getCameraX())
				object.mSpeedX = -object.mSpeedX;
		}

		// _FlyingCoin (0x4061b0): a coin taken flies (eased, 180 ticks) from where it was on the screen to the HUD's
		// tips (25, 60), then counts (Level_AddTips 0x403a30: the tips blink 320 ticks). Its value (0x903304) is 1 from
		// its one maker; CoinGet
		enum FlyingCoin { FLYING_TARGET_X, FLYING_TARGET_Y, FLYING_START_X, FLYING_START_Y, FLYING_TICKS, FLYING_VALUE };

		void flyingCoinCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			object.mFrame = 17.0f;
			v[FLYING_START_X] = object.mX - world.getCameraX();
			v[FLYING_START_Y] = object.mY - world.getCameraY();
			v[FLYING_VALUE] = 1.0f;
		}

		void flyingCoinTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			ObjectWorld::animate(object, 17.0f, 8.0f, 0.05f);
			v[FLYING_TICKS] += 1.0f;
			v[FLYING_TARGET_X] = world.getCameraX() + 25.0f + float(world.getHudLeft());
			v[FLYING_TARGET_Y] = world.getCameraY() + 60.0f;
			const float t = easeInOut(v[FLYING_TICKS] * 0.005f);
			const float startX = world.getCameraX() + v[FLYING_START_X];
			const float startY = world.getCameraY() + v[FLYING_START_Y];
			object.mX = (v[FLYING_TARGET_X] - startX) * t + startX;
			object.mY = (v[FLYING_TARGET_Y] - startY) * t + startY;
			if (v[FLYING_TICKS] > 180.0f)
			{
				LevelState& level = world.getLevel();
				level.mTipsPending += int32(v[FLYING_VALUE]);
				level.mTipsBlink = 320;
				world.playSingle("CoinGet");
				object.mDead = true;
			}
		}

		// Exit (0x408c10): the level's end, a box from its place to its path's first point (else 65 wide), 50 high. Once
		// every customer is served (level 1 also needs 6 tips) it blinks (frames 36, 37 every 32 ticks), the arrow points
		// to it (text 5 over the skater when it first does), and touching it ends the level
		void exitCreate(ObjectWorld&, GameObject& object)
		{
			float width = 65.0f;
			if (nullptr != object.mMapObject && !object.mMapObject->mPoints.empty())
				width = object.mMapObject->mPoints[0].mX - object.mX;
			ObjectWorld::setBox(object, 0.0f, -50.0f, width, 50.0f, 2);
		}

		void exitTick(ObjectWorld& world, GameObject& object)
		{
			LevelState& level = world.getLevel();
			if (level.mDropOffs != 0 || (level.mNumber == 1 && level.mTips < 6))
				return;
			if (level.mArrowX != int32(object.mX))
			{
				level.mPlayerText = world.getWord(5);
				level.mPlayerTextTicks = 500;
			}
			level.mArrowX = int32(object.mX);
			level.mArrowY = int32(object.mY);
			if (nullptr != world.findOverlap(object, 1))
				level.mExitReached = true;
			if ((world.getTickCount() & 31) > 30)
				object.mFrame = (object.mFrame == 36.0f) ? 37.0f : 36.0f;
		}

		// _LostCoin (0x408ae0): a tip lost when hurt, thrown 0.6 a tick (against the skater's motion; with it when the
		// skater moved right) and 1.2 up, falling 0.01 a tick. Its bounces (floors at −0.8, walls) are never reached:
		// they wait for its count (+0xc8) below 0, and it starts at 0. Its box (list 2) is taken by nothing
		void lostCoinCreate(ObjectWorld& world, GameObject& object)
		{
			object.mSpeedX = 0.6f;
			if (const GameObject* player = world.getPlayer())
			{
				if (player->mSpeedX >= 0.0f)
					object.mSpeedX = -0.6f;
				if (player->mX > player->mLastX)
					object.mSpeedX = -object.mSpeedX;
			}
			object.mSpeedY = -1.2f;
			ObjectWorld::setBox(object, -16.0f, -16.0f, 32.0f, 32.0f, 2);
		}

		void lostCoinTick(ObjectWorld&, GameObject& object)
		{
			object.mX += object.mSpeedX;
			object.mSpeedY += 0.01f;
			object.mY += object.mSpeedY;
		}

		// Cat (0x40b990): walks between its place and its point (0.15 a tick), frames 0-19 at 0.1 inside the update
		// range, a cry now and then (EnemyCat); 50 points. Box −22, −40, 44 × 40
		enum Cat { CAT_SAFE, CAT_CRY };

		void catCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -22.0f, -40.0f, 44.0f, 40.0f, 4);
			object.mVars[CAT_CRY] = 50.0f;
		}

		void catTick(ObjectWorld& world, GameObject& object)
		{
			world.walkPath(object, 0.15f);
			if (!world.isInUpdateRange(object))
				return;
			ObjectWorld::animate(object, 0.0f, 20.0f, 0.1f);
			if (!enemyHit(world, object, object.mVars[CAT_SAFE], 50, "StompCat", -15.0f))
				cry(world, object, object.mVars[CAT_CRY], "EnemyCat", 36000, 8100);
		}

		// Bird (0x40b820): flies along its path (0.8 a tick, facing its way), frames 0-24 at 0.13 inside the update
		// range, a cry now and then (EnemyGull); 75 points. Box −25, −6, 50 × 20
		enum Bird { BIRD_SAFE, BIRD_CRY };

		void birdCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -25.0f, -6.0f, 50.0f, 20.0f, 4);
			object.mVars[BIRD_CRY] = 50.0f;
		}

		void birdTick(ObjectWorld& world, GameObject& object)
		{
			world.moveAlongPath(object, 0.8f);
			if (!world.isInUpdateRange(object))
				return;
			ObjectWorld::animate(object, 0.0f, 25.0f, 0.13f);
			if (!enemyHit(world, object, object.mVars[BIRD_SAFE], 75, "StompGeneral", 0.0f))
				cry(world, object, object.mVars[BIRD_CRY], "EnemyGull", 38000, 6100);
		}

		// Fish (0x40c5c0): leaps from its place out of the water at its map object's first float (falling 0.01 a tick),
		// drifting by its second each tick, frames 0-15 at 0.25 on the way down; a splash (in view) on leaving and on
		// falling back in (20 below its place), then 500 ticks before the next leap (the first after 50); 50 points.
		// Box −15, −15, 30 × 30
		enum JumpingFish { FISHY_WAIT, FISHY_HOME_Y, FISHY_HOME_X, FISHY_UNUSED, FISHY_SAFE };

		void jumpingFishCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -15.0f, -15.0f, 30.0f, 30.0f, 4);
			object.mVars[FISHY_WAIT] = 50.0f;
			object.mVars[FISHY_HOME_Y] = object.mY;
			object.mVars[FISHY_HOME_X] = object.mX;
		}

		void jumpingFishTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const auto floats = (nullptr != object.mMapObject) ? object.mMapObject->mFloats : std::array<float, 4> {};
			if (object.mSpeedY > 0.0f)
				animateOnce(object, 0.0f, 16.0f, 0.25f);
			v[FISHY_WAIT] -= 1.0f;
			if (v[FISHY_WAIT] == 0.0f)
			{
				object.mSpeedY = -floats[0];
				object.mFrame = 0.0f;
				object.mLastY = v[FISHY_HOME_Y] + 1.0f;
				object.mY = v[FISHY_HOME_Y];
				object.mX = v[FISHY_HOME_X];
				if (world.isBoxInView(object))
					splashInView(world, object.mX, object.mY + 30.0f);
				if (const int32 volume = world.soundVolume(object.mX, object.mY); volume > 0)
					world.playSound("EnemyFish", world.soundFrequency(40000, 4100), volume);
			}
			object.mSpeedY += 0.01f;
			object.mX -= floats[1];
			object.mY += object.mSpeedY;
			if (object.mY + 20.0f > v[FISHY_HOME_Y] && v[FISHY_WAIT] < 0.0f && object.mSpeedY > 0.0f)
			{
				v[FISHY_WAIT] = 500.0f;
				if (world.isBoxInView(object))
					splashInView(world, object.mX, object.mY + 60.0f);
				if (const int32 volume = world.soundVolume(object.mX, object.mY); volume > 0)
					world.playSound("EnemyFish", 36000, volume);
			}
			enemyHit(world, object, v[FISHY_SAFE], 50, "StompFish", 0.0f);
		}

		// Lift1, Lift2, BuoyLift (0x408d60): a platform (list 16; its box by its frame) along its path at its map
		// object's first float, by its first int: 0 always, 1 while ridden, 2 from the first ride on, 3 switched on and off
		// (+0x10: nothing in 1.02 sets it, and no lift is placed so, so it stays)
		enum Lift { LIFT_STARTED, LIFT_SPEED };

		void liftCreate(ObjectWorld&, GameObject& object)
		{
			switch (object.mType->mFrame)
			{
			case 0:		ObjectWorld::setBox(object, -48.0f, 1.0f, 96.0f, 12.0f, 16); break;
			case 1:		ObjectWorld::setBox(object, -44.0f, 1.0f, 88.0f, 12.0f, 16); break;
			case 153:	ObjectWorld::setBox(object, -40.0f, 0.0f, 80.0f, 12.0f, 16); break;
			}
			object.mVars[LIFT_SPEED] = (nullptr != object.mMapObject) ? object.mMapObject->mFloats[0] : 0.0f;
		}

		void liftTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const int32 mode = (nullptr != object.mMapObject) ? object.mMapObject->mInts[0] : 0;
			bool moving = mode == 0;
			if (mode == 1)
				moving = nullptr != object.mRider;
			if (mode == 2)
			{
				if (nullptr != object.mRider)
					v[LIFT_STARTED] = 1.0f;
				moving = v[LIFT_STARTED] != 0.0f;
			}
			if (mode == 3)
				moving = v[LIFT_STARTED] != 0.0f;
			if (moving)
				world.moveAlongPath(object, v[LIFT_SPEED]);
			object.mRider = nullptr;
			object.mMirrored = false;
		}

		// Boat (0x409a60): a platform (list 16; −80, 0, 160 × 30) rocking up to 8 pixels round its place; the skater
		// landing on it sinks it (0.6 a tick, splashes on both sides), then it springs back (0.01 a tick, damped 0.002)
		// and rocks again once settled. The splash sounds (EnemyFish at 36000 Hz)
		enum Boat { BOAT_PHASE, BOAT_ROCK, BOAT_HOME_Y, BOAT_AMPLITUDE, BOAT_ROCKING, BOAT_FREE };

		void boatCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -80.0f, 0.0f, 160.0f, 30.0f, 16);
			object.mVars[BOAT_HOME_Y] = object.mY;
			object.mVars[BOAT_ROCKING] = 1.0f;
			object.mVars[BOAT_AMPLITUDE] = 8.0f;
		}

		void boatTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const float home = v[BOAT_HOME_Y];
			if (v[BOAT_ROCKING] != 0.0f)
			{
				v[BOAT_PHASE] += 0.01f;
				v[BOAT_ROCK] = sine(v[BOAT_PHASE]) * v[BOAT_AMPLITUDE];
				object.mY = v[BOAT_ROCK] + home;
				if (v[BOAT_AMPLITUDE] < 8.0f)
					v[BOAT_AMPLITUDE] += 0.03f;
			}
			if (object.mY > home)
				object.mSpeedY -= 0.01f;
			else if (object.mY < home)
				object.mSpeedY += 0.01f;
			if (object.mSpeedY > 0.0f)
				object.mSpeedY -= 0.002f;
			if (object.mSpeedY < 0.0f)
				object.mSpeedY += 0.002f;
			if (std::abs(object.mSpeedY) < 0.1f && std::abs(object.mY - home) < 0.4f)
			{
				object.mSpeedY = 0.0f;
				v[BOAT_ROCKING] = 1.0f;
			}
			object.mY += object.mSpeedY;
			if (nullptr == object.mRider)
				v[BOAT_FREE] = 1.0f;
			else if (v[BOAT_FREE] != 0.0f && object.mRider == world.getPlayer())
			{
				object.mSpeedY = 0.6f;
				v[BOAT_FREE] = v[BOAT_ROCKING] = v[BOAT_AMPLITUDE] = 0.0f;
				splashInView(world, object.mX - 70.0f, object.mY + 70.0f);
				splashInView(world, object.mX + 70.0f, object.mY + 70.0f);
				world.playSound("EnemyFish", 36000);
			}
			object.mRider = nullptr;
		}

		// Duck (0x40c970): within the screen's width of the player, paddles along its path (0.25 a tick, facing its way),
		// frames 0-15 at 0.1, bobbing 5 pixels round its place, quacking now and then (EnemyDuck)
		enum Duck { DUCK_PHASE, DUCK_BOB, DUCK_HOME_Y, DUCK_CRY };

		void duckCreate(ObjectWorld&, GameObject& object)
		{
			object.mVars[DUCK_HOME_Y] = object.mY;
			object.mVars[DUCK_CRY] = 100.0f;
		}

		void duckTick(ObjectWorld& world, GameObject& object)
		{
			const GameObject* player = world.getPlayer();
			if (nullptr == player || std::hypot(player->mX - object.mX, player->mY - object.mY) >= float(world.getViewWidth()))
				return;
			auto& v = object.mVars;
			ObjectWorld::animate(object, 0.0f, 16.0f, 0.1f);
			world.moveAlongPath(object, 0.25f);
			v[DUCK_PHASE] += 0.02f;
			v[DUCK_BOB] = sine(v[DUCK_PHASE]) * 5.0f;
			object.mY = v[DUCK_BOB] + v[DUCK_HOME_Y];
			cry(world, object, v[DUCK_CRY], "EnemyDuck", 21000, 3100);
		}

		// Duckling (0x40ca90): follows what its first link made (its duck), 0.001 a tick faster while more than 50
		// pixels behind or ahead, else easing off (0.0005); frame 154 going left, 155 right; bobbing 3 pixels; a peep
		// (EnemyDuckling1 or 2) every 100 … 349 ticks
		enum Duckling { DUCKLING_PHASE, DUCKLING_BOB, DUCKLING_HOME_Y, DUCKLING_PEEP };

		void ducklingCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVars[DUCKLING_HOME_Y] = object.mY;
			object.mVars[DUCKLING_PEEP] = float(int32(world.random() * 250.0f));
		}

		void ducklingTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const GameObject* leader = (nullptr != object.mMapObject) ? world.findMadeFrom(object.mMapObject->mLinks[0]) : nullptr;
			if (nullptr != leader)
			{
				if (object.mX + 50.0f < leader->mX)
					object.mSpeedX += 0.001f;
				else if (object.mX - 50.0f > leader->mX)
					object.mSpeedX -= 0.001f;
				else
				{
					if (object.mSpeedX > 0.0f)
						object.mSpeedX -= 0.0005f;
					if (object.mSpeedX < 0.0f)
						object.mSpeedX += 0.0005f;
				}
			}
			object.mFrame = (object.mSpeedX < 0.0f) ? 154.0f : 155.0f;
			v[DUCKLING_PHASE] += 0.04f;
			v[DUCKLING_BOB] = sine(v[DUCKLING_PHASE]) * 3.0f;
			object.mY = v[DUCKLING_BOB] + v[DUCKLING_HOME_Y];
			object.mX += object.mSpeedX;
			if (v[DUCKLING_PEEP] < 1.0f)
			{
				v[DUCKLING_PEEP] = float(100 + int32(world.random() * 250.0f));
				const char* peep = (world.random() < 0.5f) ? "EnemyDuckling1" : "EnemyDuckling2";
				world.playSound(peep, world.soundFrequency(36000, 8100), world.soundVolume(object.mX, object.mY));
				return;
			}
			v[DUCKLING_PEEP] -= 1.0f;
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
			{ "_Particles1", particlesCreate, particlesTick, particlesDraw },		// the same function, drawn later (order 290)
			{ "DropOffPoint", dropOffCreate, dropOffTick, dropOffDraw, dropOffOverlay },
			{ "DropOffPoint1", dropOffCreate, dropOffTick, dropOffDraw, dropOffOverlay },
			{ "DropOffPoint2", dropOffCreate, dropOffTick, dropOffDraw, dropOffOverlay },
			{ "DropOffPoint3", dropOffCreate, dropOffTick, dropOffDraw, dropOffOverlay },
			{ "DropOffPoint4", dropOffCreate, dropOffTick, dropOffDraw, dropOffOverlay },
			{ "DropOffPoint5", dropOffCreate, dropOffTick, dropOffDraw, dropOffOverlay },
			{ "DropOffPoint6", dropOffCreate, dropOffTick, dropOffDraw, dropOffOverlay },
			{ "DropOffPoint7", dropOffCreate, dropOffTick, dropOffDraw, dropOffOverlay },
			{ "_DeliveredPizza", pizzaCreate, pizzaTick, nullptr, pizzaOverlay },
			{ "_Reciept", receiptCreate, receiptTick, nullptr, receiptOverlay },
			{ "_BonusCoins", bonusCoinCreate, bonusCoinTick, nullptr },
			{ "_FlyingCoin", flyingCoinCreate, flyingCoinTick, nullptr },
			{ "Exit", exitCreate, exitTick, nullptr },
			{ "_LostCoin", lostCoinCreate, lostCoinTick, nullptr },
			{ "Cat", catCreate, catTick, nullptr },
			{ "Bird", birdCreate, birdTick, nullptr },
			{ "Fish", jumpingFishCreate, jumpingFishTick, nullptr },
			{ "Lift1", liftCreate, liftTick, nullptr },
			{ "Lift2", liftCreate, liftTick, nullptr },
			{ "BuoyLift", liftCreate, liftTick, nullptr },
			{ "Boat", boatCreate, boatTick, nullptr },
			{ "Duck", duckCreate, duckTick, nullptr },
			{ "Duckling", ducklingCreate, ducklingTick, nullptr },
			{ "_ScorePopup", scorePopupCreate, scorePopupTick, scorePopupDraw },
			{ "_EnemySmoke", smokeCreate, smokeTick, smokeDraw },
			{ "_StarParticles", starsCreate, starsTick, starsDraw },
			{ "_WaterSplash", splashCreate, splashTick, splashDraw },
		};
	}

	const Behaviour* findBehaviour(std::string_view typeName)
	{
		for (const std::span<const Behaviour> table : { std::span<const Behaviour>(BEHAVIOURS), behaviour::levelBehaviours(),
			behaviour::worldMapBehaviours(), behaviour::shopBehaviours() })
			for (const Behaviour& behaviour : table)
				if (typeName == behaviour.mName)
					return &behaviour;
		// A repeated name is numbered (MapObject1 …, Obj_RegisterType): the same function as the first
		const size_t digits = typeName.find_last_not_of("0123456789") + 1;
		if (digits > 0 && digits < typeName.size())
			return findBehaviour(typeName.substr(0, digits));
		return nullptr;
	}

	void drawLevelHud(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets, int cameraX, int cameraY)
	{
		using namespace behaviour;
		const LevelState& level = world.getLevel();
		const DrawContext context { image, sheets, cameraX, cameraY, world.getTickCount() };
		const DrawContext screen { image, sheets, 0, 0, world.getTickCount() };
		const GfxImage* system = sheets(SYSTEM_GFX);
		const GfxImage* sprites = sheets(SPRITES_GFX);
		const GameObject* player = world.getPlayer();
		const float middle = float((image.getWidth() - world.getViewWidth()) / 2);		// widescreen: the centred parts
		const float right = float(image.getWidth() - world.getViewWidth());				// and those at the right

		// Game_DrawHud: the text over the skater (System.gfx's font from 225, 100 above its feet): a message blinking, or
		// while sped up text 4 blinking slower; the message at the bottom (its font from 1) sliding up to 455 and back
		if (nullptr != system && nullptr != player)
		{
			std::string_view text;
			if (level.mPlayerTextTicks > 0)
			{
				if ((world.getTickCount() & 63) > 32)
					text = level.mPlayerText;
			}
			else if (level.mSpeedUp > 0 && (world.getTickCount() & 127) > 64)
				text = world.getWord(4);
			if (!text.empty())
				drawText(screen, *system, text, player->mX - float(cameraX) - float(textWidth(*system, text, 225) / 2),
					player->mY - float(cameraY) - 100.0f, 225);
		}
		if (nullptr != system && level.mMessageTicks >= 0)
		{
			const float y = (sine(level.mMessageSlide * 3.1415927f + 1.5f) + 1.0f) * 0.5f * 30.0f + 455.0f;
			drawText(screen, *system, level.mMessage, 320.0f + middle - float(textWidth(*system, level.mMessage, 1) / 2), y, 1);
		}

		for (const GameObject* object : { level.mRace ? nullptr : level.mCurrent, level.mPizza, level.mReceipt })
			if (nullptr != object && nullptr != object->mBehaviour && nullptr != object->mBehaviour->mOverlay)
				object->mBehaviour->mOverlay(world, *object, context);

		// The HUD on the screen: the score (System.gfx 484, its font from 489), the tips (485, 486 blinking, 487) and
		// those needed (Sprites.gfx 228, its font from 213)
		if (nullptr != system)
		{
			drawFrame(screen, 484, 10.0f, 10.0f, 0.0f, 0.0f, INT_MAX, SYSTEM_GFX);
			drawText(screen, *system, std::to_string(world.getScore()), 50.0f, 13.0f, 489);
		}
		if (!level.mRace && nullptr != system && nullptr != sprites)
		{
			const bool blink = level.mTipsBlink > 0 && (level.mTipsBlink & 32) != 0;
			drawFrame(screen, blink ? 486 : 485, 13.0f, 45.0f, 0.0f, 0.0f, INT_MAX, SYSTEM_GFX);
			drawFrame(screen, 487, 47.0f, 53.0f, 0.0f, 0.0f, INT_MAX, SYSTEM_GFX);
			drawText(screen, *system, std::to_string(level.mTips), 63.0f, 49.0f, 489);
			drawFrame(screen, 228, 44.0f, 76.0f);
			drawText(screen, *sprites, std::to_string(level.mTipsNeeded), 74.0f, 76.0f, 213);
		}

		// A pizza for each customer left, right to left (the last one hidden while it flies)
		for (int32 n = 0; n < level.mDropOffs; ++n)
			if (n != level.mDropOffs - 1 || !level.mDelivering)
				drawFrame(screen, 12, float(world.getViewWidth() - 40) + right - float(n) * 35.0f, 10.0f);

		// The arrow (Arrow.gfx, 32 frames round from straight up) from the player to the next customer or the exit
		if (!level.mRace && !level.mDelivering && level.mArrowX != 0 && !level.mExitReached && nullptr != player)
		{
			const float fromY = float(cameraY) + 32.0f;
			const float dx = float(level.mArrowX) - player->mX;
			const float dy = float(level.mArrowY) - fromY;
			const float distance = std::sqrt(dx * dx + dy * dy);
			int32 degrees = (distance > 0.0f) ? int32(std::atan2(dx / distance, dy / distance) * 57.295776f) : 0;
			if (degrees < 0)
				degrees += 360;
			degrees += 90;
			if (degrees > 360)
				degrees -= 360;
			int32 frame = int32(float(degrees) * 0.08888889f + 0.5f);
			if (frame >= 32)
				frame = 0;
			drawFrame(screen, frame, 310.0f + middle, 10.0f, 0.0f, 0.0f, INT_MAX, "Graphics/Arrow.gfx");
		}

		// The start panel: its two halves sliding together at 200 (6 apart, a level's 5 further left), the line rising
		// below the middle: a race's 208, a level's tips needed between 209 and 210 (the font from 195)
		if (!level.mStartOver && !level.mDone && world.isFadeOver() && level.mStartTicks < 750 && nullptr != sprites)
		{
			const auto width = [&](int frame) { return (size_t(frame) < sprites->mFrames.size()) ? sprites->mFrames[size_t(frame)].mWidth : 0; };
			const int first = level.mRace ? 99 : 97;
			const int half = (width(first) + width(first + 1) + 6) / 2 - (level.mRace ? 0 : 5);
			const int line = int(level.mStartLine) + 240;
			drawFrame(screen, first, float(int(level.mStartLeft) - half) + middle, 200.0f);
			drawFrame(screen, first + 1, float(int(level.mStartRight) - half + width(first) + 326) + middle, 200.0f);
			if (level.mRace)
				drawFrame(screen, 208, float(320 - width(208) / 2) + middle, float(line));
			else
			{
				const std::string tips = std::to_string(level.mTipsNeeded);
				const int tipsWidth = textWidth(*sprites, tips, 195, -1);
				const int x = world.getViewWidth() / 2 + int(middle) - (width(210) + tipsWidth + width(209)) / 2;
				drawFrame(screen, 209, float(x), float(line));
				drawText(screen, *sprites, tips, float(x + width(209)) + 2.0f, level.mStartLine + 240.0f, 195, -1);
				drawFrame(screen, 210, float(x + tipsWidth + 5 + width(209)), float(line));
			}
		}
	}

	void drawEndPanel(const ObjectWorld& world, Framebuffer& image, const ObjectWorld::SheetLoader& sheets)
	{
		using namespace behaviour;
		const LevelState& level = world.getLevel();
		const GfxImage* system = sheets(SYSTEM_GFX);
		const GfxImage* sprites = sheets(SPRITES_GFX);
		const DrawContext screen { image, sheets, 0, 0, world.getTickCount() };
		if (level.mDone && world.getTickCount() >= 11 && nullptr != system && nullptr != sprites)
		{
			// The clip (Gfx_SetClip; a negative side left as the view's): rows opening from the middle, then 152 … 487 across
			const int32 ticks = level.mPanelTicks;
			const int top = std::max(0, (160 - ticks) * 4);
			const int bottom = (ticks * 4 - 160 < 0) ? image.getHeight() - 1 : std::min(ticks * 4 - 160, image.getHeight() - 1);
			const auto keepInside = [&](const Framebuffer& before, int left, int right)
			{
				for (int y = 0; y < image.getHeight(); ++y)
					for (int x = 0; x < image.getWidth(); ++x)
						if (y < top || y > bottom || x < left || x > right)
							image.getRow(y)[x] = before.getRow(y)[x];
			};
			Framebuffer before = image;
			drawBox(image, *system, 150, 100, 340, 240, 450, 3);
			keepInside(before, 0, image.getWidth() - 1);
			before = image;

			const int32 count = int32(level.mPanelCount);
			const int32 coins = int32(world.getCoins());
			drawTextCentred(screen, *system, world.getWord(11), level.mPanelTitleX + 120.0f, 120.0f, 585, -1);
			blitFrame(image, *sprites, 185, int32(level.mPanelLinesX), 150);
			blitFrame(image, *sprites, 185, int32(level.mPanelLinesX), 300);
			blitFrame(image, *sprites, 189, int32(level.mPanelCoinX), 190);
			drawTextCentred(screen, *system, formatWord(world.getWord(12), count), level.mPanelLabelsX - 5.0f, 165.0f, 809, -1);
			drawText(screen, *system, std::to_string(count), level.mPanelCountX, 190.0f, 809, -1);
			drawText(screen, *system, formatWord(world.getWord(13), level.mCoinsInLevel), level.mPanelCountX + 25.0f, 190.0f, 1033, -1);
			// The best, or a new one blinking once counted
			if (count == coins && level.mBestCoins < coins)
			{
				if ((world.getTickCount() & 63) > 32)
					drawText(screen, *system, world.getWord(15), level.mPanelCountX, 205.0f, 809, -1);
			}
			else
				drawText(screen, *system, formatWord(world.getWord(14), level.mBestCoins), level.mPanelCountX, 205.0f, 1033, -1);
			drawTextCentred(screen, *system, formatWord(world.getWord(16), count), level.mPanelLabelsX - 5.0f, 235.0f, 809, -1);
			// The rank: a frame, then a star (lit once counted to its threshold) for each threshold
			blitFrame(image, *sprites, 187, int32(level.mPanelStarsX) + 35, 255);
			for (size_t n = 0; n < 3; ++n)
				blitFrame(image, *sprites, 186 + ((count >= level.mStarCoins[n]) ? 1 : 0), int32(level.mPanelStarsX) + 65 + 30 * int32(n), 255);
			// The thresholds: "n = " and a small star for each of the rank's stars it gives
			const float x = level.mPanelCountX;
			drawText(screen, *system, formatWord("%d = ", level.mStarCoins[0]), x - 120.0f - 30.0f, 313.0f, 1033, -2);
			for (const int dx : { 16, 32 })
				blitFrame(image, *sprites, 188, int32(x - 130.0f) + dx, 314);
			drawText(screen, *system, formatWord("%d = ", level.mStarCoins[1]), x - 175.0f + 108.0f, 313.0f, 1033, -2);
			for (const int dx : { 155, 170, 185 })
				blitFrame(image, *sprites, 188, int32(x - 185.0f) + dx, 314);
			drawText(screen, *system, formatWord("%d = ", level.mStarCoins[2]), x - 75.0f + 108.0f, 313.0f, 1033, -2);
			for (const int dx : { 155, 170, 185, 200 })
				blitFrame(image, *sprites, 188, int32(x - 85.0f) + dx, 314);
			keepInside(before, 152, 487);
		}
		if (level.mRace && nullptr != level.mStar)
			starsDraw(world, *level.mStar, screen);
	}

}
