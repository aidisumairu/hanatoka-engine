/*
*	The levels' object types beyond the first two levels' (ObjectBehaviours.cpp has the skater, the customers, Level01's
*	and Level02's), from the game's functions (docs/re/pizza-panic.md "Objects"). mVars[n] is the record's +0xc8 + 4n;
*	frames are of Sprites.gfx unless said otherwise, the extra frames a function draws placed by their top left unless
*	said otherwise.
*/

#include "pizzapanic/game/Behaviours.h"


namespace hanatoka::pizzapanic::behaviour
{

	namespace
	{
		// Cone (0x40b140): a traffic cone (box −9, −20, 18 × 21, list 2) kicked by the player or an enemy (list 4): it
		// flies off their way (0.7 of their speed + 0.4 … 0.8, up 0.6 … 1.2 + half their speed), spinning (frames 0-31,
		// 0.1 … 0.5 a tick, backwards to the left) and falling 0.01 a tick. Shortcut: its sound
		enum Cone { CONE_FLYING, CONE_SPIN };

		void coneCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -9.0f, -20.0f, 18.0f, 21.0f, 2); }

		void coneTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			for (const uint32 list : { 1u, 4u })
			{
				const GameObject* kicker = world.findOverlap(object, list);
				if (nullptr == kicker)
					continue;
				const float speed = kicker->mLastSpeedX;
				if (speed > 0.0f)
					object.mSpeedX = speed * 0.7f + world.random() * 0.4f + 0.4f;
				if (speed < 0.0f)
					object.mSpeedX = speed * 0.7f - 0.4f - world.random() * 0.4f;
				object.mSpeedY = -0.6f - std::abs(speed) * 0.5f - world.random() * 0.6f;
				v[CONE_FLYING] = 1.0f;
				if (speed > 0.0f)
					v[CONE_SPIN] = world.random() * 0.4f + 0.1f;
				if (speed < 0.0f)
					v[CONE_SPIN] = -0.1f - world.random() * 0.4f;
			}
			if (v[CONE_FLYING] == 0.0f)
				return;
			if (v[CONE_SPIN] > 0.0f)
				ObjectWorld::animate(object, 0.0f, 32.0f, v[CONE_SPIN]);
			if (v[CONE_SPIN] < 0.0f)
				animateBack(object, 0.0f, 32.0f, std::abs(v[CONE_SPIN]));
			object.mX += object.mSpeedX;
			object.mY += object.mSpeedY;
			object.mSpeedY += 0.01f;
		}

		// Drill (0x40df80): a road drill walking between its place and its point (0.3 a tick), drawn by itself inside the
		// update range shaking (−3 … 3 pixels, new every 16 ticks) on its base (frames 2, 3 by turns); in view: frames 0-1
		// at 0.05, a _StoneParticle every 8 ticks thrown with its motion; 75 points. Box −15, −65, 30 × 65. Shortcut: its
		// sound
		enum Drill { DRILL_SAFE, DRILL_SHAKE };

		void drillCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -15.0f, -65.0f, 30.0f, 65.0f, 4);
			object.mVisible = false;
		}

		void drillTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			world.walkPath(object, 0.3f);
			if (!world.isBoxInView(object))
				return;
			ObjectWorld::animate(object, 0.0f, 2.0f, 0.05f);
			if (enemyHit(world, object, v[DRILL_SAFE], 75, -30.0f))
				return;
			if ((world.getTickCount() & 15) == 0)
				v[DRILL_SHAKE] = world.random() * 5.99f - 3.0f;
			if ((world.getTickCount() & 7) == 0)
			{
				world.setStoneDrift(object.mX - object.mLastX);
				world.create(*findObjectType("_StoneParticle"), object.mX, object.mY, false);
			}
		}

		void drillDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			if (!world.isInUpdateRange(object))
				return;
			const char* sheet = object.mType->mGfx.c_str();
			drawFrame(context, int(object.mFrame), object.mX, object.mY + object.mVars[DRILL_SHAKE], 0.5f, 1.0f, INT_MAX, sheet);
			drawFrame(context, ((context.mTickCount & 63) > 32) ? 2 : 3, object.mX, object.mY + 3.0f, 0.5f, 1.0f, INT_MAX, sheet);
		}

		// _StoneParticle (0x40dec0): a stone (frames 170-172 at random) thrown up to 0.6 a tick to a random side plus the
		// drill's motion (0x9032e8), up to 0.6 up, for 41 ticks
		void stoneCreate(ObjectWorld& world, GameObject& object)
		{
			object.mSpeedX = world.random() * 0.6f;
			if (world.random() > 0.5f)
				object.mSpeedX = -object.mSpeedX;
			object.mSpeedX += world.getStoneDrift();
			object.mSpeedY = -(world.random() * 0.6f);
			object.mFrame = world.random() * 2.99f + 170.0f;
		}

		void stoneTick(ObjectWorld&, GameObject& object)
		{
			object.mX += object.mSpeedX;
			object.mY += object.mSpeedY;
			if (object.mVars[0]++ == 40.0f)
				object.mDead = true;
		}

		// Saw1, Saw2 (0x40c270, 0x40c3a0): a saw blade along its path (0.5 a tick, facing its way), frames 0-7 at 0.05
		// inside the update range; 50 points. Boxes −12, −32, 18 × 60 (upright) and −32, −14, 60 × 18. Shortcut: its sound
		enum Saw { SAW_SAFE };

		void saw1Create(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -12.0f, -32.0f, 18.0f, 60.0f, 4); }
		void saw2Create(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -32.0f, -14.0f, 60.0f, 18.0f, 4); }

		void sawTick(ObjectWorld& world, GameObject& object)
		{
			world.moveAlongPath(object, 0.5f);
			if (!world.isInUpdateRange(object))
				return;
			ObjectWorld::animate(object, 0.0f, 8.0f, 0.05f);
			enemyHit(world, object, object.mVars[SAW_SAFE], 50, 0.0f);
		}

		// Tire (0x40e470): once seen, within the screen's width of the player, rolls 0.6 a tick towards its point (frames
		// 0-3 at 0.08, backwards going right), turned by walls, falling 0.01 a tick and bouncing off floors (1 a tick up,
		// sparks); landed on it isn't hurt (the skater bounces off). Box −21, −42, 42 × 42 (list 4). Shortcut: its sounds
		enum Tire { TIRE_STARTED };

		void tireCreate(ObjectWorld& world, GameObject& object)
		{
			ObjectWorld::setBox(object, -21.0f, -42.0f, 42.0f, 42.0f, 4);
			const ObjectPath* path = world.findPath(object);
			if (nullptr != path && path->mSegments > 0)
				object.mSpeedX = (path->mPoints[0].mX <= path->mPoints[1].mX) ? -0.6f : 0.6f;
		}

		void tireTick(ObjectWorld& world, GameObject& object)
		{
			if (object.mVars[TIRE_STARTED] == 0.0f)
			{
				if (!world.isBoxInView(object))
					return;
				object.mVars[TIRE_STARTED] = 1.0f;
			}
			const GameObject* player = world.getPlayer();
			if (nullptr == player || std::hypot(player->mX - object.mX, player->mY - object.mY) >= float(world.getViewWidth()))
				return;
			object.mX += object.mSpeedX;
			if (object.mX <= object.mLastX)
				ObjectWorld::animate(object, 0.0f, 4.0f, 0.08f);
			else
				animateBack(object, 0.0f, 4.0f, 0.08f);
			if (world.hitLeft(object))
				object.mSpeedX = -object.mSpeedX;
			if (world.hitRight(object))
				object.mSpeedX = -object.mSpeedX;
			object.mSpeedY += 0.01f;
			object.mY += object.mSpeedY;
			if (world.hitFloor(object, true))
			{
				object.mSpeedY = -1.0f;
				world.create(*findObjectType("_Particles"), object.mX, object.mY, false);
			}
			object.mDead = false;
		}

		// 0x425940: the frame moved back by speed from first down to first − count, held there (true when it got there)
		bool animateOnceBack(GameObject& object, float first, float count, float speed)
		{
			const float end = first - count;
			if (object.mFrame > first || end >= object.mFrame)
				object.mFrame = first;
			object.mFrame -= speed;
			if (object.mFrame > end)
				return false;
			object.mFrame = end + 0.01f;
			return true;
		}

		bool nearPlayer(const ObjectWorld& world, const GameObject& object)
		{
			const GameObject* player = world.getPlayer();
			return nullptr != player && std::hypot(player->mX - object.mX, player->mY - object.mY) < float(world.getViewWidth());
		}

		// Cart (0x40ae30): a vegetable cart within the screen's width of the player, rolling 0.5 a tick (left, or right when
		// its map object's first int is set), its wheels' frames 0-15 at 0.1 round, turned (and mirrored) by walls. Landed
		// on it bursts into five _Vegetables (frames 92-96) and a _CartParticle, no points of its own. Box −23, −45, 44 × 45.
		// Shortcut: its sounds
		enum Cart { CART_UNUSED, CART_SAFE };

		void cartCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -23.0f, -45.0f, 44.0f, 45.0f, 4);
			object.mSpeedX = (nullptr != object.mMapObject && object.mMapObject->mInts[0] != 0) ? 0.5f : -0.5f;
		}

		void cartTick(ObjectWorld& world, GameObject& object)
		{
			if (!nearPlayer(world, object))
				return;
			auto& v = object.mVars;
			if (animateOnce(object, 0.0f, 16.0f, 0.1f))
				object.mFrame = 0.0f;
			object.mX += object.mSpeedX;
			if (world.hitLeft(object))
			{
				object.mSpeedX = -object.mSpeedX;
				object.mMirrored = true;
			}
			if (world.hitRight(object))
			{
				object.mSpeedX = -object.mSpeedX;
				object.mMirrored = false;
			}
			if (v[CART_SAFE] > 0.0f)
			{
				v[CART_SAFE] -= 1.0f;
				object.mDead = false;
			}
			if (!object.mDead || v[CART_SAFE] != 0.0f)
				return;
			for (const float frame : { 92.0f, 93.0f, 94.0f, 95.0f, 96.0f })
				if (GameObject* vegetable = world.create(*findObjectType("_Vegetable"), object.mX, object.mY - 20.0f, false))
					vegetable->mFrame = frame;
			world.create(*findObjectType("_CartParticle"), object.mX, object.mY - 20.0f, false);
		}

		// _Vegetable (0x40a9e0): thrown 0.3 … 0.7 a tick to a random side, 0.6 … 1.6 up, falling 0.02 a tick, bouncing off
		// floors three times at half the speed, then still; walls turn it. After 200 ticks the player takes it: 75 points
		// (_ScorePopup). Box −10, −10, 20 × 24 (list 2). Shortcut: its sounds
		enum Vegetable { VEGETABLE_BOUNCES, VEGETABLE_BOUNCE_SPEED, VEGETABLE_WAIT };

		void vegetableCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			object.mSpeedX = world.random() * 0.4f + 0.3f;
			if (world.random() * 100.0f > 50.0f)
				object.mSpeedX = -object.mSpeedX;
			object.mSpeedY = v[VEGETABLE_BOUNCE_SPEED] = -0.6f - world.random();
			v[VEGETABLE_WAIT] = 200.0f;
			ObjectWorld::setBox(object, -10.0f, -10.0f, 20.0f, 24.0f, 2);
		}

		void vegetableTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			object.mX += object.mSpeedX;
			object.mSpeedY += 0.02f;
			object.mY += object.mSpeedY;
			if (v[VEGETABLE_WAIT] != 0.0f)
				v[VEGETABLE_WAIT] -= 1.0f;
			else if (nullptr != world.findOverlap(object, 1))
			{
				object.mDead = true;
				world.setPopupValue(75);
				world.create(*findObjectType("_ScorePopup"), object.mX, object.mY, false);
			}
			if (world.hitFloor(object, true))
			{
				if (v[VEGETABLE_BOUNCES] < 3.0f)
				{
					v[VEGETABLE_BOUNCE_SPEED] *= 0.5f;
					object.mSpeedY = v[VEGETABLE_BOUNCE_SPEED];
					v[VEGETABLE_BOUNCES] += 1.0f;
				}
				else
					object.mSpeedX = object.mSpeedY = 0.0f;
			}
			if (world.hitLeft(object) || world.hitRight(object))
				object.mSpeedX = -object.mSpeedX;
		}

		// _CartParticle (0x40ac60): the cart's pieces (hidden; drawn by itself): 24 of them in three rays from its place at a
		// random angle 0.375 apart, ray n at (n + 1) / 4 of its spread (20, growing 0.3 a tick), each of its 8 frames from
		// 101 by turns from a random one; the n-th piece gone once the spread passes n + 12; falling to 3 a tick (0.015);
		// gone at 500
		enum CartParticle { CART_SPREAD, CART_ANGLE, CART_FIRST_FRAME };

		void cartParticleCreate(ObjectWorld& world, GameObject& object)
		{
			if (object.mSpeedY == 0.0f)
				object.mSpeedY = -1.0f;
			object.mVisible = false;
			object.mVars[CART_ANGLE] = world.random();
			object.mVars[CART_FIRST_FRAME] = world.random() * 8.0f;
		}

		void cartParticleTick(ObjectWorld&, GameObject& object)
		{
			auto& v = object.mVars;
			v[CART_SPREAD] += 0.3f;
			if (object.mSpeedY < 3.0f)
				object.mSpeedY += 0.015f;
			object.mY += object.mSpeedY;
			if (v[CART_SPREAD] >= 500.0f)
				object.mDead = true;
		}

		void cartParticleDraw(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			if (object.mDelay != 0)
				return;
			const auto& v = object.mVars;
			int32 frame = int32(v[CART_FIRST_FRAME]);
			for (int32 n = 0; n < 24; ++n)
			{
				if (float(n + 12) > v[CART_SPREAD])
				{
					const float ray = float(n / 8);
					const float angle = v[CART_ANGLE] * 3.1415927f + ray * 0.375f;
					const float reach = (ray + 1.0f) * (v[CART_SPREAD] + 20.0f) * 0.25f;
					drawFrame(context, int32(object.mFrame) + frame, sine(angle) * reach + object.mX, cosine(angle) * reach + object.mY,
						0.5f, 0.5f, INT_MAX, object.mType->mGfx.c_str());
				}
				if (++frame > 7)
					frame = 0;
			}
		}

		// DoubleLift1, DoubleLift2 (0x409790): a pair of balance platforms (list 16, box 6, 6, 70 × 8, drawn by themselves
		// at their top left) linked to each other: stepped on, this one goes down (towards 0.3 a tick, 0.003 a tick nearer)
		// and its partner up; let go, both stop. It stops going down past its map object's first int below its place
		enum DoubleLift { DOUBLE_LIFT_UNUSED, DOUBLE_LIFT_PLACE_Y, DOUBLE_LIFT_UNUSED2, DOUBLE_LIFT_HOME_Y, DOUBLE_LIFT_DOWN };

		void doubleLiftCreate(ObjectWorld&, GameObject& object)
		{
			auto& v = object.mVars;
			v[DOUBLE_LIFT_PLACE_Y] = object.mY;
			v[DOUBLE_LIFT_HOME_Y] = object.mY;
			object.mY += 10.0f;
			ObjectWorld::setBox(object, 6.0f, 6.0f, 70.0f, 8.0f, 16);
			object.mVisible = false;
		}

		void doubleLiftTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			// The target speed in +0x98 (mSpeedX), the speed in +0x9c
			GameObject* partner = (nullptr != object.mMapObject) ? const_cast<GameObject*>(world.findMadeFrom(object.mMapObject->mLinks[0])) : nullptr;
			const auto target = [&](float speed)
			{
				object.mSpeedX = speed;
				if (nullptr != partner)
					partner->mSpeedX = -speed;
			};
			if (nullptr != object.mRider && v[DOUBLE_LIFT_DOWN] == 0.0f)
			{
				target(0.3f);
				v[DOUBLE_LIFT_DOWN] = 1.0f;
			}
			else if (nullptr == object.mRider && v[DOUBLE_LIFT_DOWN] != 0.0f)
			{
				target(0.0f);
				v[DOUBLE_LIFT_DOWN] = 0.0f;
			}
			const float drop = (nullptr != object.mMapObject) ? float(object.mMapObject->mInts[0]) : 0.0f;
			if (drop + v[DOUBLE_LIFT_HOME_Y] < object.mY && v[DOUBLE_LIFT_DOWN] != 0.0f)
				target(0.0f);
			if (object.mSpeedY < object.mSpeedX)
				object.mSpeedY += 0.003f;
			if (object.mSpeedX < object.mSpeedY)
				object.mSpeedY -= 0.003f;
			if (object.mSpeedX == 0.0f && object.mSpeedY < 0.01f && object.mSpeedY > -0.01f)
				object.mSpeedY = 0.0f;
			object.mRider = nullptr;
			object.mY += object.mSpeedY;
		}

		void doubleLiftDraw(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			drawFrame(context, int32(object.mFrame), object.mX, object.mY);
		}

		// Scissors (0x40c0c0): hopping in place (1.3 a tick up, every third hop 2.5; falling 0.02 a tick), frames 0-7 at
		// 0.1; 100 points. Box −10, −30, 20 × 30. Shortcut: its sounds
		enum Scissors { SCISSORS_HOPS, SCISSORS_SAFE };

		void scissorsCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -10.0f, -30.0f, 20.0f, 30.0f, 4);
			object.mVars[SCISSORS_HOPS] = 1.0f;
		}

		void scissorsTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			ObjectWorld::animate(object, 0.0f, 8.0f, 0.1f);
			object.mSpeedY += 0.02f;
			object.mY += object.mSpeedY;
			if (world.hitFloor(object, true))
			{
				if (v[SCISSORS_HOPS] < 3.0f)
				{
					object.mSpeedY = -1.3f;
					v[SCISSORS_HOPS] += 1.0f;
				}
				else
				{
					object.mSpeedY = -2.5f;
					v[SCISSORS_HOPS] = 1.0f;
				}
			}
			enemyHit(world, object, v[SCISSORS_SAFE], 100, 0.0f);
		}

		// Tool (0x40c4d0): along its path (0.5 a tick, facing its way), frames 0-49 at 0.15; 25 points. Box −12, −32, 18 × 60
		enum Tool { TOOL_SAFE };

		void toolCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -12.0f, -32.0f, 18.0f, 60.0f, 4); }

		void toolTick(ObjectWorld& world, GameObject& object)
		{
			world.moveAlongPath(object, 0.5f);
			ObjectWorld::animate(object, 0.0f, 50.0f, 0.15f);
			enemyHit(world, object, object.mVars[TOOL_SAFE], 25, 0.0f);
		}

		// Hand, Hand1 (0x40da20; Sprites 151, 152): a hand out of the ground, after its map object's first int in ticks
		// (+0x20), rising and sinking 25 pixels round its place (0.015 a tick) within the screen's width of the player,
		// drawn by itself above its place (by (0.5, 0)); its box (−10, 0, 20 wide) as high as it stands out; 50 points.
		// Shortcut: its sound
		enum Hand { HAND_SAFE, HAND_PHASE, HAND_RISE, HAND_HOME_Y };

		void handCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -10.0f, 0.0f, 20.0f, 20.0f, 4);
			object.mVisible = false;
			object.mVars[HAND_HOME_Y] = object.mY;
			object.mDelay = (nullptr != object.mMapObject) ? object.mMapObject->mInts[0] : 0;
		}

		void handTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const GameObject* player = world.getPlayer();
			if (nullptr == player || std::hypot(player->mX - object.mX, player->mY - object.mY) > float(world.getViewWidth()))
				return;
			v[HAND_PHASE] += 0.015f;
			v[HAND_RISE] = sine(v[HAND_PHASE]) * 25.0f;
			object.mY = v[HAND_RISE] + v[HAND_HOME_Y];
			// The box from its top to the ground (set when drawn in the game); none while below
			object.mBox[1] = 0.0f;
			object.mBox[3] = v[HAND_HOME_Y] - object.mY;
			if (object.mBox[3] < 0.0f)
				object.mBox[1] = 100000.0f;
			enemyHit(world, object, v[HAND_SAFE], 50, 5.0f);
		}

		void handDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			if (!world.isInUpdateRange(object))
				return;
			const int ground = int32(object.mVars[HAND_HOME_Y]) - context.mCameraY + 3;
			drawFrame(context, int32(object.mFrame), object.mX, object.mY, 0.5f, 0.0f, ground + 1);
		}

		// Smoke (0x40cc70): a steam vent, after its map object's first int in ticks (+0x20), in view: idle 500 ticks (frames
		// 0-1), bursting (1-6 once), blowing 500 ticks (6-7; its box −20, −80, 40 × 80 then), dying down (6 back to 0);
		// landed on it's not hurt and the skater doesn't bounce. Shortcut: its sound
		enum Smoke { SMOKE_TICKS, SMOKE_STAGE };

		void smokeVentCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, 0.0f, 0.0f, 0.0f, 0.0f, 4);
			object.mDelay = (nullptr != object.mMapObject) ? object.mMapObject->mInts[0] : 0;
		}

		void smokeVentTick(ObjectWorld& world, GameObject& object)
		{
			if (!world.isBoxInView(object))
				return;
			auto& v = object.mVars;
			v[SMOKE_TICKS] += 1.0f;
			switch (int32(v[SMOKE_STAGE]))
			{
			case 0:
				ObjectWorld::animate(object, 0.0f, 2.0f, 0.05f);
				if (v[SMOKE_TICKS] > 500.0f)
				{
					v[SMOKE_STAGE] = 1.0f;
					v[SMOKE_TICKS] = 0.0f;
				}
				break;
			case 1:
				if (animateOnce(object, 1.0f, 6.0f, 0.065f))
					v[SMOKE_STAGE] = 2.0f;
				break;
			case 2:
				object.mBox = { -20.0f, -80.0f, 40.0f, 80.0f };
				ObjectWorld::animate(object, 6.0f, 2.0f, 0.05f);
				if (v[SMOKE_TICKS] > 500.0f)
				{
					v[SMOKE_STAGE] = 3.0f;
					v[SMOKE_TICKS] = 0.0f;
				}
				break;
			case 3:
				object.mBox = { 0.0f, 0.0f, 0.0f, 0.0f };
				if (animateOnceBack(object, 6.0f, 6.0f, 0.065f))
					v[SMOKE_STAGE] = 0.0f;
				break;
			}
			object.mDead = false;
		}

		// Suitcase (0x40d8c0): within the screen's width of the player, frames 0-1 at 0.03, walking between its place and
		// its point (0.5 a tick); 25 points. Box −25, −40, 50 × 40. Shortcut: its sound
		enum Suitcase { SUITCASE_SAFE };

		void suitcaseCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -25.0f, -40.0f, 50.0f, 40.0f, 4); }

		void suitcaseTick(ObjectWorld& world, GameObject& object)
		{
			if (!nearPlayer(world, object))
				return;
			ObjectWorld::animate(object, 0.0f, 2.0f, 0.03f);
			world.walkPath(object, 0.5f);
			enemyHit(world, object, object.mVars[SUITCASE_SAFE], 25, -20.0f);
		}

		// Umbrella (0x40dc80): an umbrella that jumps (2.5 a tick up, frame 1) every 250 ticks on the ground (the first
		// after its map object's first int more), floats down swaying 25 pixels (0.018 a tick, falling at most 0.2 a tick,
		// frame 0) with sparkles while rising (_Sparkle every 8 ticks in view); 100 points. Box −25, −60, 50 × 60.
		// Shortcut: its sounds
		enum Umbrella { UMBRELLA_GROUND_TICKS, UMBRELLA_SAFE, UMBRELLA_PHASE, UMBRELLA_SWAY, UMBRELLA_HOME_X };

		void umbrellaCreate(ObjectWorld&, GameObject& object)
		{
			auto& v = object.mVars;
			ObjectWorld::setBox(object, -25.0f, -60.0f, 50.0f, 60.0f, 4);
			v[UMBRELLA_HOME_X] = object.mX;
			v[UMBRELLA_GROUND_TICKS] = (nullptr != object.mMapObject) ? -float(object.mMapObject->mInts[0]) : 0.0f;
		}

		void umbrellaTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			if (object.mSpeedY <= 0.2f)
				object.mSpeedY += 0.02f;
			else
			{
				object.mFrame = 0.0f;
				v[UMBRELLA_PHASE] += 0.018f;
				v[UMBRELLA_SWAY] = sine(v[UMBRELLA_PHASE]) * 25.0f;
			}
			if (object.mSpeedY < -0.1f && (world.getTickCount() & 7) == 0)
			{
				const float x = world.random() * 20.0f - 10.0f + object.mX;
				if (world.isBoxInView(object))
					world.create(*findObjectType("_Sparkle"), x, object.mY, false);
			}
			object.mY += object.mSpeedY;
			object.mX = v[UMBRELLA_HOME_X] + v[UMBRELLA_SWAY];
			if (world.hitFloor(object, true))
			{
				object.mSpeedY = 0.0f;
				if (++v[UMBRELLA_GROUND_TICKS] == 250.0f)
				{
					v[UMBRELLA_GROUND_TICKS] = 0.0f;
					object.mSpeedY = -2.5f;
					object.mFrame = 1.0f;
				}
			}
			enemyHit(world, object, v[UMBRELLA_SAFE], 100, -40.0f);
		}

		// _Sparkle (0x40d880): frames 173-181 once at 0.015, then gone
		void sparkleTick(ObjectWorld&, GameObject& object)
		{
			if (animateOnce(object, 173.0f, 9.0f, 0.015f))
				object.mDead = true;
		}

		// Crab (0x40c850): within the screen's width of the player, walking between its place and its point (0.25 a tick),
		// frames 0-15 at 0.1, starting again from a random place in the first; it can't be beaten (landed on, it hurts).
		// Box −25, −30, 50 × 30. Shortcut: its sound
		void crabCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -25.0f, -30.0f, 50.0f, 30.0f, 4); }

		void crabTick(ObjectWorld& world, GameObject& object)
		{
			if (!nearPlayer(world, object))
				return;
			world.walkPath(object, 0.25f);
			if (animateOnce(object, 0.0f, 16.0f, 0.1f))
				object.mFrame = world.random();
			object.mDead = false;
		}

		const Behaviour LEVEL_BEHAVIOURS[] = {
			{ "Cone", coneCreate, coneTick, nullptr },
			{ "Drill", drillCreate, drillTick, drillDraw },
			{ "_StoneParticle", stoneCreate, stoneTick, nullptr },
			{ "Saw1", saw1Create, sawTick, nullptr },
			{ "Saw2", saw2Create, sawTick, nullptr },
			{ "Tire", tireCreate, tireTick, nullptr },
			{ "Cart", cartCreate, cartTick, nullptr },
			{ "_Vegetable", vegetableCreate, vegetableTick, nullptr },
			{ "_CartParticle", cartParticleCreate, cartParticleTick, cartParticleDraw },
			{ "DoubleLift1", doubleLiftCreate, doubleLiftTick, doubleLiftDraw },
			{ "DoubleLift2", doubleLiftCreate, doubleLiftTick, doubleLiftDraw },
			{ "Scissors", scissorsCreate, scissorsTick, nullptr },
			{ "Tool", toolCreate, toolTick, nullptr },
			{ "Hand", handCreate, handTick, handDraw },
			{ "Hand1", handCreate, handTick, handDraw },
			{ "Smoke", smokeVentCreate, smokeVentTick, nullptr },
			{ "Suitcase", suitcaseCreate, suitcaseTick, nullptr },
			{ "Umbrella", umbrellaCreate, umbrellaTick, nullptr },
			{ "_Sparkle", nullptr, sparkleTick, nullptr },
			{ "Crab", crabCreate, crabTick, nullptr },
		};
	}

	std::span<const Behaviour> levelBehaviours()
	{
		return LEVEL_BEHAVIOURS;
	}

}
