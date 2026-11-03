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
		// 0.1 … 0.5 a tick, backwards to the left) and falling 0.01 a tick; a kick sounds (ConeBounce, 34100 … 44098 Hz)
		// unless one did in the last 8 ticks
		enum Cone { CONE_FLYING, CONE_SPIN, CONE_QUIET };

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
				if (v[CONE_QUIET] == 0.0f)
					world.playSingle("ConeBounce", 34100 + int32(world.random() * 9999.0f));
				v[CONE_QUIET] = 8.0f;
			}
			if (v[CONE_QUIET] > 0.0f)
				v[CONE_QUIET] -= 1.0f;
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
		// at 0.05, a _StoneParticle every 8 ticks thrown with its motion; 75 points; its loop (EnemyDrillLoop). Box −15,
		// −65, 30 × 65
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
			keepLoopNear(world, object, SoundLoop::Drill);
			if (!world.isBoxInView(object))
				return;
			ObjectWorld::animate(object, 0.0f, 2.0f, 0.05f);
			if (enemyHit(world, object, v[DRILL_SAFE], 75, "StompDrill", -30.0f))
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
		// inside the update range, its loop there (EnemySawLoop); 50 points. Boxes −12, −32, 18 × 60 (upright) and −32,
		// −14, 60 × 18
		enum Saw { SAW_SAFE };

		void saw1Create(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -12.0f, -32.0f, 18.0f, 60.0f, 4); }
		void saw2Create(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -32.0f, -14.0f, 60.0f, 18.0f, 4); }

		void sawTick(ObjectWorld& world, GameObject& object)
		{
			world.moveAlongPath(object, 0.5f);
			if (!world.isInUpdateRange(object))
				return;
			ObjectWorld::animate(object, 0.0f, 8.0f, 0.05f);
			keepLoopNear(world, object, SoundLoop::Saw);
			enemyHit(world, object, object.mVars[SAW_SAFE], 50, "StompSaw", 0.0f);
		}

		// Tire (0x40e470): once seen, within the screen's width of the player, rolls 0.6 a tick towards its point (frames
		// 0-3 at 0.08, backwards going right), turned by walls, falling 0.01 a tick and bouncing off floors (1 a tick up,
		// sparks, EnemyTire); landed on it isn't hurt (the skater bounces off; StompTire, 16 ticks apart at least). Box
		// −21, −42, 42 × 42 (list 4)
		enum Tire { TIRE_STARTED, TIRE_QUIET };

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
				soundAt(world, object, "EnemyTire", 40000, 4100);
			}
			auto& v = object.mVars;
			if (object.mDead)
			{
				object.mDead = false;
				if (v[TIRE_QUIET] == 0.0f)
					world.playSound("StompTire");
				v[TIRE_QUIET] = 16.0f;
			}
			if (v[TIRE_QUIET] > 0.0f)
				v[TIRE_QUIET] -= 1.0f;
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
		// on it bursts into five _Vegetables (frames 92-96) and a _CartParticle (StompCart), no points of its own. Its
		// items rattle each wheel turn (EnemyCartItems), its loop (EnemyCartLoop) near the player. Box −23, −45, 44 × 45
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
			{
				object.mFrame = 0.0f;
				world.playSingle("EnemyCartItems", world.soundFrequency(40000, 4100), world.soundVolume(object.mX, object.mY));
			}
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
			if (object.mDead && v[CART_SAFE] == 0.0f)
			{
				for (const float frame : { 92.0f, 93.0f, 94.0f, 95.0f, 96.0f })
					if (GameObject* vegetable = world.create(*findObjectType("_Vegetable"), object.mX, object.mY - 20.0f, false))
						vegetable->mFrame = frame;
				world.create(*findObjectType("_CartParticle"), object.mX, object.mY - 20.0f, false);
				world.playSound("StompCart");
			}
			keepLoopNear(world, object, SoundLoop::Cart);
		}

		// _Vegetable (0x40a9e0): thrown 0.3 … 0.7 a tick to a random side, 0.6 … 1.6 up, falling 0.02 a tick, bouncing off
		// floors three times at half the speed, then still; walls turn it. After 200 ticks the player takes it: 75 points
		// (_ScorePopup, PickUpC or D). Its bounces sound (ItemFloor1 or 2, quieter each). Box −10, −10, 20 × 24 (list 2)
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
				world.playSound((world.random() < 0.5f) ? "PickUpC" : "PickUpD", world.soundFrequency(36000, 8100));
			}
			if (world.hitFloor(object, true))
			{
				if (v[VEGETABLE_BOUNCES] < 3.0f)
				{
					v[VEGETABLE_BOUNCE_SPEED] *= 0.5f;
					object.mSpeedY = v[VEGETABLE_BOUNCE_SPEED];
					world.playSingle((world.random() < 0.5f) ? "ItemFloor1" : "ItemFloor2", world.soundFrequency(40000, 4100),
						255 - 60 * int32(v[VEGETABLE_BOUNCES]));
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

		// DoubleLift1, DoubleLift2, DoubleSwing (0x409790): a pair of balance platforms (list 16, box 6, 6, 70 × 8, drawn by
		// themselves at their top left; the swing's look, 63, hangs on ropes from its path's first point) linked to each
		// other: stepped on, this one goes down (towards 0.3 a tick, 0.003 a tick nearer) and its partner up; let go, both
		// stop. It stops going down past its map object's first int below its place
		enum DoubleLift { DOUBLE_LIFT_PIVOT_Y, DOUBLE_LIFT_PLACE_Y, DOUBLE_LIFT_UNUSED, DOUBLE_LIFT_HOME_Y, DOUBLE_LIFT_DOWN };

		// The swings' two ropes (frame 64 at x + 6 and + 76) from 2 above its top up every 4 pixels to its pivot
		void drawSwingRopes(const DrawContext& context, const GameObject& object, float pivotY, int clipTop = 0)
		{
			const int32 links = 2 - int32((object.mY - pivotY) * -0.25f);
			for (int32 n = 0; n < links; ++n)
			{
				const float y = object.mY - 2.0f - float(n) * 4.0f;
				drawFrame(context, 64, object.mX + 6.0f, y, 0.0f, 0.0f, INT_MAX, SPRITES_GFX, clipTop);
				drawFrame(context, 64, object.mX + 76.0f, y, 0.0f, 0.0f, INT_MAX, SPRITES_GFX, clipTop);
			}
		}

		void doubleLiftCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const ObjectPath* path = world.findPath(object);
			if (nullptr != path && path->mSegments > 0)
				v[DOUBLE_LIFT_PIVOT_Y] = path->mPoints[2].mY;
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
			if (object.mFrame == 63.0f)
				drawSwingRopes(context, object, object.mVars[DOUBLE_LIFT_PIVOT_Y]);
		}

		// Scissors (0x40c0c0): hopping in place (1.3 a tick up, every third hop 2.5; falling 0.02 a tick), frames 0-7 at
		// 0.1, each landing a tap (EnemyScissorTap; the high hop EnemyScissorCut); 100 points. Box −10, −30, 20 × 30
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
					world.playSound("EnemyScissorTap", 44100, world.soundVolume(object.mX, object.mY));
				}
				else
				{
					object.mSpeedY = -2.5f;
					v[SCISSORS_HOPS] = 1.0f;
					world.playSound("EnemyScissorCut", 44100, world.soundVolume(object.mX, object.mY));
				}
			}
			enemyHit(world, object, v[SCISSORS_SAFE], 100, "StompScissor", 0.0f);
		}

		// Tool (0x40c4d0): along its path (0.5 a tick, facing its way), frames 0-49 at 0.15; 25 points. Box −12, −32, 18 × 60
		enum Tool { TOOL_SAFE };

		void toolCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -12.0f, -32.0f, 18.0f, 60.0f, 4); }

		void toolTick(ObjectWorld& world, GameObject& object)
		{
			world.moveAlongPath(object, 0.5f);
			ObjectWorld::animate(object, 0.0f, 50.0f, 0.15f);
			enemyHit(world, object, object.mVars[TOOL_SAFE], 25, "StompGeneral", 0.0f);
		}

		// Hand, Hand1 (0x40da20; Sprites 151, 152): a hand out of the ground, after its map object's first int in ticks
		// (+0x20), rising and sinking 25 pixels round its place (0.015 a tick) within the screen's width of the player,
		// drawn by itself above its place (by (0.5, 0)); its box (−10, 0, 20 wide) as high as it stands out; 50 points.
		// Rising out it swishes (Swosch)
		enum Hand { HAND_SAFE, HAND_PHASE, HAND_RISE, HAND_HOME_Y, HAND_OUT };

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
			if (v[HAND_RISE] >= 0.0f)
				v[HAND_OUT] = 0.0f;
			else if (v[HAND_OUT] == 0.0f)
			{
				soundAt(world, object, "Swosch", 40000, 4100);
				v[HAND_OUT] = 1.0f;
			}
			// The box from its top to the ground (set when drawn in the game); none while below
			object.mBox[1] = 0.0f;
			object.mBox[3] = v[HAND_HOME_Y] - object.mY;
			if (object.mBox[3] < 0.0f)
				object.mBox[1] = 100000.0f;
			enemyHit(world, object, v[HAND_SAFE], 50, "StompGeneral", 5.0f);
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
		// landed on it's not hurt and the skater doesn't bounce. Bursting it hisses (EnemySteam)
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
					soundAt(world, object, "EnemySteam", 40000, 4100);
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
		// its point (0.5 a tick), its loop (EnemySuitcaseLoop); 25 points. Box −25, −40, 50 × 40
		enum Suitcase { SUITCASE_SAFE };

		void suitcaseCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -25.0f, -40.0f, 50.0f, 40.0f, 4); }

		void suitcaseTick(ObjectWorld& world, GameObject& object)
		{
			if (!nearPlayer(world, object))
				return;
			ObjectWorld::animate(object, 0.0f, 2.0f, 0.03f);
			world.walkPath(object, 0.5f);
			enemyHit(world, object, object.mVars[SUITCASE_SAFE], 25, "StompGeneral", -20.0f);
			keepLoopNear(world, object, SoundLoop::Suitcase);
		}

		// Umbrella (0x40dc80): an umbrella that jumps (2.5 a tick up, frame 1) every 250 ticks on the ground (the first
		// after its map object's first int more), floats down swaying 25 pixels (0.018 a tick, falling at most 0.2 a tick,
		// frame 0) with sparkles while rising (_Sparkle every 8 ticks in view), each jump sounding (EnemyUmbrella); 100
		// points. Box −25, −60, 50 × 60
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
					soundAt(world, object, "EnemyUmbrella", 40000, 4100);
				}
			}
			enemyHit(world, object, v[UMBRELLA_SAFE], 100, "StompGeneral", -40.0f);
		}

		// _Sparkle (0x40d880): frames 173-181 once at 0.015, then gone
		void sparkleTick(ObjectWorld&, GameObject& object)
		{
			if (animateOnce(object, 173.0f, 9.0f, 0.015f))
				object.mDead = true;
		}

		// Crab (0x40c850): within the screen's width of the player, walking between its place and its point (0.25 a tick),
		// frames 0-15 at 0.1, starting again from a random place in the first; it can't be beaten (landed on, it hurts).
		// Each round of its frames it clicks (EnemyCrab). Box −25, −30, 50 × 30
		enum Crab { CRAB_UNUSED, CRAB_UNUSED2, CRAB_CLICKED };

		void crabCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -25.0f, -30.0f, 50.0f, 30.0f, 4); }

		void crabTick(ObjectWorld& world, GameObject& object)
		{
			if (!nearPlayer(world, object))
				return;
			world.walkPath(object, 0.25f);
			if (animateOnce(object, 0.0f, 16.0f, 0.1f))
			{
				object.mFrame = world.random();
				if (object.mVars[CRAB_CLICKED] == 0.0f)
					soundAt(world, object, "EnemyCrab", 38000, 6100);
				object.mVars[CRAB_CLICKED] = 1.0f;
			}
			else
				object.mVars[CRAB_CLICKED] = 0.0f;
			object.mDead = false;
		}

		// The ground below a place: the first solid tile down from it (32-pixel steps, at most 2000 below), its centre
		float groundBelow(const ObjectWorld& world, float x, float y)
		{
			float ground = y;
			while (!world.isTileSolid(tileCentre(x), tileCentre(ground)))
			{
				ground += 32.0f;
				if (ground > y + 2000.0f)
					break;
			}
			return tileCentre(ground);
		}

		// 0x4230d0: towards the target (its unit direction × 0.25 a tick at most, 0.005 a tick nearer), facing it; moved
		// and, with collide, stopped by the walls, ceilings and floors
		void chase(ObjectWorld& world, GameObject& object, const GameObject& target, bool collide)
		{
			const float distance = std::hypot(target.mX - object.mX, target.mY - object.mY);
			if (distance <= 0.0f)
				return;
			const float dx = (target.mX - object.mX) / distance;
			const float dy = (target.mY - object.mY) / distance;
			object.mMirrored = dx > 0.0f;
			if (dx <= 0.0f ? dx * 0.25f < object.mSpeedX : object.mSpeedX < dx * 0.25f)
				object.mSpeedX += dx * 0.005f;
			if (dy <= 0.0f ? object.mSpeedY > dy * 0.25f : dy * 0.25f > object.mSpeedY)
				object.mSpeedY += dy * 0.005f;
			object.mX += object.mSpeedX;
			if (collide)
			{
				if (object.mSpeedX < 0.0f)
					world.hitLeft(object);
				if (object.mSpeedX > 0.0f)
					world.hitRight(object);
			}
			object.mY += object.mSpeedY;
			if (collide)
			{
				if (object.mSpeedY < 0.0f)
					world.hitCeiling(object);
				if (object.mSpeedY > 0.0f)
					world.hitFloor(object, true);
			}
		}

		// Dog (0x40bb10): walking between its place and its point (0.5 a tick), frames 0-23 at 0.2 inside the update range;
		// 100 points; a bark (EnemyDog1 or 2) every 200 … 299 ticks. Box −30, −50, 60 × 50
		enum Dog { DOG_SAFE, DOG_BARK };

		void dogCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -30.0f, -50.0f, 60.0f, 50.0f, 4);
			object.mVars[DOG_BARK] = 50.0f;
		}

		void dogTick(ObjectWorld& world, GameObject& object)
		{
			world.walkPath(object, 0.5f);
			if (!world.isInUpdateRange(object))
				return;
			ObjectWorld::animate(object, 0.0f, 24.0f, 0.2f);
			enemyHit(world, object, object.mVars[DOG_SAFE], 100, "StompDog", -15.0f);
			float& bark = object.mVars[DOG_BARK];
			if (bark > 0.0f)
			{
				bark -= 1.0f;
				return;
			}
			bark = float(200 + int32(world.random() * 100.0f));
			soundAt(world, object, (world.random() < 0.5f) ? "EnemyDog1" : "EnemyDog2", 40000, 4100);
		}

		// Hedgehog (0x40bcd0): within the screen's width of the player: curled up 500 ticks (frames 16-31 at 0.15, 2 below
		// its place), then walking between its place and its point (0.25 a tick, frames 0-15 at 0.25, 1 above) 750 ticks,
		// then one more round of its frames and curled again for 100 … 300 ticks. It can't be beaten (landed on, it
		// hurts). Curling up it sniffs (EnemySniff1, 2 or 3). Box −25, −30, 50 × 30
		enum Hedgehog { HEDGEHOG_TICKS, HEDGEHOG_HOME_Y, HEDGEHOG_SNIFFED };

		void hedgehogCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -25.0f, -30.0f, 50.0f, 30.0f, 4);
			object.mVars[HEDGEHOG_HOME_Y] = object.mY;
			object.mVars[HEDGEHOG_TICKS] = 500.0f;
		}

		void hedgehogTick(ObjectWorld& world, GameObject& object)
		{
			if (!nearPlayer(world, object))
				return;
			auto& v = object.mVars;
			v[HEDGEHOG_TICKS] += 1.0f;
			if (v[HEDGEHOG_TICKS] < 500.0f)
			{
				ObjectWorld::animate(object, 16.0f, 16.0f, 0.15f);
				object.mY = v[HEDGEHOG_HOME_Y] + 2.0f;
				if (v[HEDGEHOG_SNIFFED] == 0.0f)
				{
					const float pick = world.random();
					soundAt(world, object, (pick < 0.33f) ? "EnemySniff1" : (world.random() < 0.5f) ? "EnemySniff2" : "EnemySniff3",
						40000, 4100);
					v[HEDGEHOG_SNIFFED] = 1.0f;
				}
			}
			else if (v[HEDGEHOG_TICKS] < 1250.0f)
			{
				world.walkPath(object, 0.25f);
				ObjectWorld::animate(object, 0.0f, 16.0f, 0.25f);
				object.mY = v[HEDGEHOG_HOME_Y] - 1.0f;
			}
			else
			{
				object.mY = v[HEDGEHOG_HOME_Y] - 1.0f;
				world.walkPath(object, 0.25f);
				if (animateOnce(object, 0.0f, 16.0f, 0.25f))
				{
					object.mFrame = 22.0f;
					object.mY = v[HEDGEHOG_HOME_Y] - 2.0f;
					v[HEDGEHOG_TICKS] = 100.0f + float(int32(world.random() * 200.0f));
					v[HEDGEHOG_SNIFFED] = 0.0f;
				}
			}
			object.mDead = false;
		}

		// Swirl (0x40d250): a whirlwind (frames 168-169 at 0.04) rolling at its map object's first float (away from its
		// point), turned by walls with a hop (1 a tick up), falling 0.02 a tick; it starts when the player comes within its
		// first int (at once when that's 0); throws a _StoneParticle every 8 ticks; 50 points. Box −15, −45, 30 × 45
		enum Swirl { SWIRL_SAFE, SWIRL_SPEED, SWIRL_MOVING };

		void swirlCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			ObjectWorld::setBox(object, -15.0f, -45.0f, 30.0f, 45.0f, 4);
			const float speed = (nullptr != object.mMapObject) ? object.mMapObject->mFloats[0] : 0.0f;
			v[SWIRL_SPEED] = speed;
			const ObjectPath* path = world.findPath(object);
			if (nullptr != path && path->mSegments > 0 && path->mPoints[0].mX < path->mPoints[1].mX)
				v[SWIRL_SPEED] = -speed;
			object.mSpeedX = v[SWIRL_SPEED];
			if (nullptr == object.mMapObject || object.mMapObject->mInts[0] == 0)
				v[SWIRL_MOVING] = 1.0f;
		}

		void swirlTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			ObjectWorld::animate(object, 168.0f, 2.0f, 0.04f);
			const GameObject* player = world.getPlayer();
			if (nullptr != player && nullptr != object.mMapObject
				&& std::hypot(object.mX - player->mX, object.mY - player->mY) < float(object.mMapObject->mInts[0]))
				v[SWIRL_MOVING] = 1.0f;
			if (v[SWIRL_MOVING] != 0.0f)
			{
				object.mX += object.mSpeedX;
				if (world.hitLeft(object))
				{
					object.mSpeedX = -object.mSpeedX;
					object.mSpeedY = -1.0f;
				}
				if (world.hitRight(object))
				{
					object.mSpeedX = -object.mSpeedX;
					object.mSpeedY = -1.0f;
				}
				object.mSpeedY += 0.02f;
				object.mY += object.mSpeedY;
				if (world.hitFloor(object, true))
					object.mSpeedY = 0.0f;
			}
			if ((world.getTickCount() & 7) == 0)
			{
				world.setStoneDrift(object.mX - object.mLastX);
				world.create(*findObjectType("_StoneParticle"), object.mX, object.mY, false);
			}
			enemyHit(world, object, v[SWIRL_SAFE], 50, "StompGeneral", -30.0f);
		}

		// Bumblebee (0x40b4e0): within the screen's width of the player, frames 0-23 at 0.2, along its path at its map
		// object's first float, or, without points, chasing the player (`Obj_Chase`); 75 points. Box −18, −10, 36 × 20; its
		// buzz (EnemyBeeLoop) near
		enum Bumblebee { BEE_SAFE, BEE_SPEED };

		void beeCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -18.0f, -10.0f, 36.0f, 20.0f, 4);
			object.mVars[BEE_SPEED] = (nullptr != object.mMapObject) ? object.mMapObject->mFloats[0] : 0.0f;
		}

		void beeTick(ObjectWorld& world, GameObject& object)
		{
			if (!nearPlayer(world, object))
				return;
			ObjectWorld::animate(object, 0.0f, 24.0f, 0.2f);
			if (nullptr != object.mMapObject)
			{
				if (object.mMapObject->mPoints.empty())
					chase(world, object, *world.getPlayer(), true);
				else
					world.moveAlongPath(object, object.mVars[BEE_SPEED]);
			}
			if (!enemyHit(world, object, object.mVars[BEE_SAFE], 75, "StompBee", 0.0f))
				keepLoopNear(world, object, SoundLoop::Bee);
		}

		// Fountain (0x409fa0): FirePost's twin (a platform, list 16, −40, −10, 80 × 10, its jet's top along its path at 0.9
		// × its map object's first float, drops near the player), its basin (frame 84) at its ground − 106 and the jet
		// (frame + 2, + 4 three times) clipped above it; its loop (FountainLoop) near
		enum Fountain { FOUNTAIN_GROUND, FOUNTAIN_SPEED };

		void fountainCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			v[FOUNTAIN_SPEED] = (nullptr != object.mMapObject) ? object.mMapObject->mFloats[0] : 0.0f;
			ObjectWorld::setBox(object, -40.0f, -10.0f, 80.0f, 10.0f, 16);
			v[FOUNTAIN_GROUND] = groundBelow(world, object.mX, object.mY) - 16.0f;
		}

		void fountainTick(ObjectWorld& world, GameObject& object)
		{
			world.moveAlongPath(object, object.mVars[FOUNTAIN_SPEED] * 0.9f);
			if (!nearPlayer(world, object))
				return;
			ObjectWorld::animate(object, 86.0f, 2.0f, 0.03f);
			if ((world.getTickCount() & 63) > 62 || world.random() > 0.995f)
				world.create(*findObjectType("_WaterDrop"), object.mX, object.mY + 5.0f, false);
			keepLoopNear(world, object, SoundLoop::Fountain);
		}

		void fountainDraw(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			const float ground = object.mVars[FOUNTAIN_GROUND];
			drawFrame(context, 84, object.mX - 40.0f, ground - 106.0f);
			const int clipBottom = int32(ground) - context.mCameraY - 106 + 1;
			const int frame = int32(object.mFrame);
			drawFrame(context, frame + 2, object.mX - 10.0f, object.mY, 0.0f, 0.0f, clipBottom);
			for (const float y : { 37.0f, 143.0f, 249.0f })
				drawFrame(context, frame + 4, object.mX - 5.0f, object.mY + y, 0.0f, 0.0f, clipBottom);
		}

		// Leaves, Leaves1-3 (0x40a820): a leaf (box −2, −2, 4 × 4, list 2) kicked up by the player or an enemy touching it
		// at rest (up 1.7 × their speed, along 0.8 of it), slowing (0.003 a tick) and falling (0.03 a tick up to 0.2), then
		// drifting down swaying 25 pixels (0.018 a tick); still on a floor, stopped by walls
		enum Leaves { LEAVES_PHASE, LEAVES_SWAY, LEAVES_BASE_X };

		void leavesCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -2.0f, -2.0f, 4.0f, 4.0f, 2);
			object.mVars[LEAVES_BASE_X] = object.mX;
		}

		void leavesTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			object.mY += object.mSpeedY;
			v[LEAVES_BASE_X] += object.mSpeedX;
			object.mX = v[LEAVES_BASE_X] + v[LEAVES_SWAY];
			if (world.hitFloor(object, true))
			{
				object.mSpeedY = 0.0f;
				object.mSpeedX = 0.0f;
			}
			else if (world.hitLeft(object) || world.hitRight(object))
				object.mSpeedX = 0.0f;
			else if (object.mSpeedY <= 0.2f)
			{
				object.mSpeedY += 0.03f;
				if (object.mSpeedX > 0.0f)
					object.mSpeedX -= 0.003f;
				else if (object.mSpeedX < 0.0f)
					object.mSpeedX += 0.003f;
			}
			else
			{
				v[LEAVES_PHASE] += 0.018f;
				v[LEAVES_SWAY] = sine(v[LEAVES_PHASE]) * 25.0f;
			}
			const GameObject* player = world.getPlayer();
			if (nullptr == player || (nullptr == world.findOverlap(object, 1) && nullptr == world.findOverlap(object, 4)))
				return;
			if (object.mSpeedY == 0.0f)
			{
				object.mSpeedY = -std::abs(player->mSpeedX * 1.7f);
				object.mSpeedX = player->mSpeedX * 0.8f;
			}
		}

		// Rope (0x408ef0): a rope bridge from its place to its first point (a platform, list 16, −5, 6, its length + 10 ×
		// 7, from tick 10), drawn by itself: its post (57) at x − 87, links (58-61 by turns) every 18 pixels sagging 1, 2, 3
		// pixels as the player stands within 40, 30, 15 of one (not while jumping or falling), the far post (62)
		enum Rope { ROPE_END_X };

		void ropeCreate(ObjectWorld& world, GameObject& object)
		{
			const ObjectPath* path = world.findPath(object);
			if (nullptr != path && path->mSegments > 0)
				object.mVars[ROPE_END_X] = path->mPoints[2].mX;
			object.mVisible = false;
		}

		void ropeTick(ObjectWorld& world, GameObject& object)
		{
			if (world.getTickCount() == 10)
				ObjectWorld::setBox(object, -5.0f, 6.0f, object.mVars[ROPE_END_X] - object.mX + 10.0f, 7.0f, 16);
		}

		void ropeDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			const float endX = object.mVars[ROPE_END_X];
			drawFrame(context, 57, object.mX - 87.0f, object.mY);
			const GameObject* player = world.getPlayer();
			const int32 links = 1 - int32((endX - object.mX) * -0.0555555559f);
			int32 link = 1;
			for (int32 n = 0; n < links; ++n)
			{
				const float x = float(n * 18);
				float sag = 0.0f;
				if (nullptr != player)
				{
					const float distance = std::hypot(player->mX - (x + object.mX + 9.0f), player->mY - object.mY);
					if (distance < 40.0f)
						sag = 1.0f;
					if (distance < 30.0f)
						sag = 2.0f;
					if (distance < 15.0f)
						sag = 3.0f;
					if (player->mSpeedY != 0.0f)
						sag = 0.0f;
				}
				drawFrame(context, link + 57, x + object.mX, sag + object.mY);
				if (++link > 4)
					link = 1;
			}
			drawFrame(context, 62, endX, object.mY);
		}

		// Ball (0x40b670): within the screen's width of the player, falling 0.01 a tick; on a floor squashed (frames 0-7
		// once at 0.1), then thrown up again at its fastest fall; landed on, stopped. Box −14, −30, 28 × 33 (list 4); it
		// can't be beaten. Landing sounds (EnemyBallFloor), thrown up again too (EnemyBallJump)
		enum Ball { BALL_FASTEST, BALL_SOUNDED };

		void ballCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -14.0f, -30.0f, 28.0f, 33.0f, 4); }

		void ballTick(ObjectWorld& world, GameObject& object)
		{
			if (!nearPlayer(world, object))
				return;
			auto& v = object.mVars;
			object.mSpeedY += 0.01f;
			object.mY += object.mSpeedY;
			if (!world.hitFloor(object, true))
			{
				v[BALL_FASTEST] = std::max(v[BALL_FASTEST], object.mSpeedY);
				v[BALL_SOUNDED] = 0.0f;
			}
			else
			{
				if (animateOnce(object, 0.0f, 8.0f, 0.1f))
				{
					object.mSpeedY = -v[BALL_FASTEST];
					object.mFrame = 0.0f;
					if (v[BALL_SOUNDED] == 1.0f)
					{
						soundAt(world, object, "EnemyBallJump", 43000, 1100);
						v[BALL_SOUNDED] = 2.0f;
					}
				}
				if (v[BALL_SOUNDED] == 0.0f)
				{
					soundAt(world, object, "EnemyBallFloor", 40000, 4100);
					v[BALL_SOUNDED] = 1.0f;
				}
			}
			if (object.mDead)
			{
				object.mDead = false;
				object.mSpeedY = 0.0f;
			}
		}

		// Bubble (0x40e370): hidden, it lets a _Bubble rise (10 pixels about its place) every N … 2N ticks, N its map object's
		// first int, each with a sound (BubbleInflate)
		enum BubbleMaker { BUBBLES_WAIT };

		int32 bubbleWait(ObjectWorld& world, const GameObject& object)
		{
			const float n = (nullptr != object.mMapObject) ? float(object.mMapObject->mInts[0]) : 0.0f;
			return int32(world.random() * n + n);
		}

		void bubbleMakerCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVisible = false;
			object.mVars[BUBBLES_WAIT] = float(bubbleWait(world, object));
		}

		void bubbleMakerTick(ObjectWorld& world, GameObject& object)
		{
			if (--object.mVars[BUBBLES_WAIT] >= 1.0f)
				return;
			const int32 offset = int32(world.random() * 20.0f - 10.0f);
			world.create(*findObjectType("_Bubble"), float(offset) + object.mX, object.mY, false);
			object.mVars[BUBBLES_WAIT] = float(bubbleWait(world, object));
			soundAt(world, object, "BubbleInflate", 38000, 6100);
		}

		// _Bubble (0x40e1d0): rising 0.04 … 0.14 a tick, swaying 10 … 20 pixels (0.015 a tick from a random phase), frames
		// 156-161 once at 0.05; touched by the player, or after 2500 ticks, it pops (162-167 once at 0.07) and is gone. Box
		// −5, −5, 10 × 10 (list 2). Touched it pops with a sound (BubblePop)
		enum Bubble { BUBBLE_TICKS, BUBBLE_POP, BUBBLE_PHASE, BUBBLE_SWAY, BUBBLE_HOME_X, BUBBLE_AMPLITUDE };

		void bubbleCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			ObjectWorld::setBox(object, -5.0f, -5.0f, 10.0f, 10.0f, 2);
			v[BUBBLE_HOME_X] = object.mX;
			v[BUBBLE_POP] = -1.0f;
			v[BUBBLE_PHASE] = world.random() * 6.2831854f;
			v[BUBBLE_AMPLITUDE] = world.random() * 10.0f + 10.0f;
			object.mSpeedY = world.random() * 0.1f + 0.04f;
		}

		void bubbleTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const bool rising = v[BUBBLE_POP] == -1.0f;
			if (rising)
				animateOnce(object, 156.0f, 6.0f, 0.05f);
			v[BUBBLE_PHASE] += 0.015f;
			v[BUBBLE_SWAY] = sine(v[BUBBLE_PHASE]) * v[BUBBLE_AMPLITUDE];
			if (rising)
			{
				object.mX = v[BUBBLE_SWAY] + v[BUBBLE_HOME_X];
				object.mY -= object.mSpeedY;
			}
			if (nullptr != world.findOverlap(object, 1) && v[BUBBLE_POP] == -1.0f)
			{
				v[BUBBLE_POP] = 250.0f;
				world.playSound("BubblePop", world.soundFrequency(40000, 4100));
			}
			if (++v[BUBBLE_TICKS] > 2500.0f && v[BUBBLE_POP] == -1.0f)
				v[BUBBLE_POP] = 1.0f;
			if (v[BUBBLE_POP] > 0.0f && animateOnce(object, 162.0f, 6.0f, 0.07f))
				object.mDead = true;
		}

		// Car (0x40ce50): a toy car, once the player has come within the screen's width, driving at its map object's first
		// float (away from its point; mirrored driving left), frames 0-1 at 0.04, falling 0.03 a tick; a wall or another
		// car bumps it back (0.4 of its speed, 1 a tick up, three bounces at half, then 100 ticks still) and it drives off
		// the other way (each bump EnemyCarWall); its loop (EnemyCarLoop) while driving; 100 points. Box −21, −16, 42 × 16
		enum Car { CAR_SAFE, CAR_BOUNCES, CAR_SPEED, CAR_WAIT, CAR_STARTED };

		void carCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			ObjectWorld::setBox(object, -21.0f, -16.0f, 42.0f, 16.0f, 4);
			v[CAR_SPEED] = (nullptr != object.mMapObject) ? object.mMapObject->mFloats[0] : 0.0f;
			const ObjectPath* path = world.findPath(object);
			if (nullptr != path && path->mSegments > 0)
			{
				object.mMirrored = path->mPoints[0].mX <= path->mPoints[1].mX;
				if (object.mMirrored)
					v[CAR_SPEED] = -v[CAR_SPEED];
			}
			object.mSpeedX = v[CAR_SPEED];
		}

		void carTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			if (v[CAR_STARTED] == 0.0f)
			{
				if (!nearPlayer(world, object))
					return;
				v[CAR_STARTED] = 1.0f;
			}
			ObjectWorld::animate(object, 0.0f, 2.0f, 0.04f);
			object.mX += object.mSpeedX;
			const auto bump = [&]
			{
				object.mSpeedY = -1.0f;
				v[CAR_BOUNCES] = 3.0f;
				object.mSpeedX = -(object.mSpeedX * 0.4f);
				v[CAR_WAIT] = 100.0f;
				soundAt(world, object, "EnemyCarWall", 40000, 4100);
			};
			if (world.hitLeft(object))
				bump();
			if (world.hitRight(object))
				bump();
			const GameObject* other = world.findOverlap(object, 4);
			if (nullptr != other && v[CAR_WAIT] == 0.0f && other->mBehaviour == object.mBehaviour)
				bump();
			object.mSpeedY += 0.03f;
			object.mY += object.mSpeedY;
			if (world.hitFloor(object, true))
			{
				if (v[CAR_BOUNCES] >= 1.0f)
				{
					v[CAR_BOUNCES] -= 1.0f;
					object.mSpeedY = -(object.mSpeedY * 0.5f);
				}
				else if (v[CAR_WAIT] >= 1.0f)
				{
					v[CAR_WAIT] -= 1.0f;
					object.mSpeedX = 0.0f;
				}
				else
				{
					if (object.mSpeedX == 0.0f)
					{
						v[CAR_SPEED] = -v[CAR_SPEED];
						object.mSpeedX = v[CAR_SPEED];
						object.mMirrored = v[CAR_SPEED] < 0.0f;
					}
					object.mSpeedY = 0.0f;
					keepLoopNear(world, object, SoundLoop::Car);
				}
			}
			enemyHit(world, object, v[CAR_SAFE], 100, "StompCar", 0.0f);
		}

		// Lawnmower (0x40d600): walking between its place and its point (0.5 a tick); within the screen's width of the
		// player frames 0-2 at 0.015, its box 75 wide ahead of it (−20 or −55, −35 high), cut grass thrown up now and then
		// in view (_Grass, 15 %), its loop (EnemyMowerLoop); 50 points (the smoke 15 behind its middle)
		enum Lawnmower { MOWER_SAFE };

		void mowerCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -20.0f, -35.0f, 75.0f, 35.0f, 4); }

		void mowerTick(ObjectWorld& world, GameObject& object)
		{
			world.walkPath(object, 0.5f);
			if (!nearPlayer(world, object))
				return;
			ObjectWorld::animate(object, 0.0f, 3.0f, 0.015f);
			object.mBox[0] = object.mMirrored ? -20.0f : -55.0f;
			object.mBox[2] = 75.0f;
			if (enemyHit(world, object, object.mVars[MOWER_SAFE], 50, "StompMower", -20.0f, object.mMirrored ? 15.0f : -15.0f))
				return;
			if (world.isBoxInView(object) && world.random() > 0.85f)
				world.create(*findObjectType("_Grass"), object.mX, object.mY - 30.0f, false);
			keepLoopNear(world, object, SoundLoop::Mower);
		}

		// _Grass (0x40d800): a blade (frames 122-125 at random) thrown up 1 … 2 a tick, falling 0.02 a tick, for 201 ticks
		void grassCreate(ObjectWorld& world, GameObject& object)
		{
			object.mFrame = world.random() * 3.99f + 122.0f;
			object.mSpeedY = -1.0f - world.random();
		}

		void grassTick(ObjectWorld&, GameObject& object)
		{
			object.mSpeedY += 0.02f;
			object.mY += object.mSpeedY;
			if (++object.mVars[0] > 200.0f)
				object.mDead = true;
		}

		// Biplane (0x40a6c0): along its path (0.8 a tick, facing its way); within the screen's width of the player frames
		// 0-14 at 0.05, its loop (EnemyPlaneLoop); 75 points. Box −22, −11, 44 × 22
		enum Biplane { PLANE_SAFE };

		void planeCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -22.0f, -11.0f, 44.0f, 22.0f, 4); }

		void planeTick(ObjectWorld& world, GameObject& object)
		{
			world.moveAlongPath(object, 0.8f);
			if (!nearPlayer(world, object))
				return;
			ObjectWorld::animate(object, 0.0f, 15.0f, 0.05f);
			if (!enemyHit(world, object, object.mVars[PLANE_SAFE], 75, "StompPlane", 0.0f))
				keepLoopNear(world, object, SoundLoop::Plane);
		}

		// Snake (0x40bf40): within the screen's width of the player, resting 50 ticks (frame 0), then slithering between its
		// place and its point (0.1 a tick) through frames 0-7 once at 0.1 (each round EnemySnake), and again; 25 points.
		// Box −45, −12, 90 × 12
		enum Snake { SNAKE_TICKS, SNAKE_SAFE };

		void snakeCreate(ObjectWorld&, GameObject& object)	{ ObjectWorld::setBox(object, -45.0f, -12.0f, 90.0f, 12.0f, 4); }

		void snakeTick(ObjectWorld& world, GameObject& object)
		{
			if (!nearPlayer(world, object))
				return;
			auto& v = object.mVars;
			if (++v[SNAKE_TICKS] < 50.0f)
				object.mFrame = 0.0f;
			else
			{
				world.walkPath(object, 0.1f);
				if (animateOnce(object, 0.0f, 8.0f, 0.1f))
				{
					v[SNAKE_TICKS] = 0.0f;
					soundAt(world, object, "EnemySnake", 40000, 4100);
				}
			}
			enemyHit(world, object, v[SNAKE_SAFE], 25, "StompSnake", 0.0f);
		}

		// SwirlNodes (0x40d4b0): a whirlwind (frames 168-169 at 0.04) along its path at its map object's first float,
		// throwing a _StoneParticle every 8 ticks; 50 points. Box −15, −45, 30 × 45
		enum SwirlNodes { NODES_SAFE, NODES_SPEED };

		void nodesCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -15.0f, -45.0f, 30.0f, 45.0f, 4);
			object.mVars[NODES_SPEED] = (nullptr != object.mMapObject) ? object.mMapObject->mFloats[0] : 0.0f;
			object.mSpeedX = object.mVars[NODES_SPEED];
		}

		void nodesTick(ObjectWorld& world, GameObject& object)
		{
			ObjectWorld::animate(object, 168.0f, 2.0f, 0.04f);
			world.moveAlongPath(object, object.mVars[NODES_SPEED]);
			if ((world.getTickCount() & 7) == 0)
			{
				world.setStoneDrift(object.mX - object.mLastX);
				world.create(*findObjectType("_StoneParticle"), object.mX, object.mY, false);
			}
			enemyHit(world, object, object.mVars[NODES_SAFE], 50, "StompGeneral", -30.0f);
		}

		// Swing (0x409110): a seat on two ropes from its path's first point (a platform, list 16, 6, 6, 70 × 8; drawn by
		// itself, the ropes clipped from about its pivot): stepped on, it drops (0.3 a tick, pulled back 0.005 a tick) and
		// swings back up to its place, ready again once left
		enum Swing { SWING_PIVOT_Y, SWING_UNUSED, SWING_READY, SWING_UNUSED2, SWING_HOME_Y, SWING_TICKS };

		void swingCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const ObjectPath* path = world.findPath(object);
			if (nullptr != path && path->mSegments > 0)
				v[SWING_PIVOT_Y] = path->mPoints[2].mY;
			ObjectWorld::setBox(object, 6.0f, 6.0f, 70.0f, 8.0f, 16);
			object.mVisible = false;
			v[SWING_HOME_Y] = object.mY;
			v[SWING_READY] = 1.0f;
		}

		void swingTick(ObjectWorld&, GameObject& object)
		{
			auto& v = object.mVars;
			if (nullptr != object.mRider && v[SWING_READY] != 0.0f)
			{
				v[SWING_TICKS] = 10.0f;
				v[SWING_READY] = 0.0f;
				object.mSpeedY = 0.3f;
			}
			object.mY += object.mSpeedY;
			object.mSpeedY -= 0.005f;
			if (object.mY <= v[SWING_HOME_Y])
			{
				object.mY = v[SWING_HOME_Y];
				object.mSpeedY = 0.0f;
				if (nullptr == object.mRider)
					v[SWING_READY] = 1.0f;
			}
			object.mRider = nullptr;
		}

		void swingDraw(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			drawFrame(context, 63, object.mX, object.mY);
			// Obj_SetClipRect (0x421410) from its place: the top at its y less whole 16s of its drop below the pivot
			const float home = object.mVars[SWING_HOME_Y];
			const int32 top = int32(home) + 16 * int32((home - object.mVars[SWING_PIVOT_Y]) * -0.0625f);
			drawSwingRopes(context, object, object.mVars[SWING_PIVOT_Y], top - context.mCameraY);
		}

		// Swing2 (0x409340): a seat on ropes (a platform, list 16, 6, 6, 70 × 8, 10 below its place; drawn by itself) that
		// sinks while ridden (towards 0.3 a tick by 0.003) down to its map object's first int below its place, and rises
		// back (to −0.3) when left
		enum Swing2 { SWING2_PIVOT_Y, SWING2_PLACE_Y, SWING2_UNUSED, SWING2_UNUSED2, SWING2_HOME_Y, SWING2_WAY };

		void swing2Create(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const ObjectPath* path = world.findPath(object);
			if (nullptr != path && path->mSegments > 0)
				v[SWING2_PIVOT_Y] = path->mPoints[2].mY;
			v[SWING2_PLACE_Y] = v[SWING2_HOME_Y] = object.mY;
			object.mY += 10.0f;
			ObjectWorld::setBox(object, 6.0f, 6.0f, 70.0f, 8.0f, 16);
			object.mVisible = false;
		}

		void swing2Tick(ObjectWorld&, GameObject& object)
		{
			auto& v = object.mVars;
			const float home = v[SWING2_HOME_Y];
			if (nullptr == object.mRider)
			{
				if (object.mY > home + 0.1f)
					v[SWING2_WAY] = 1.0f;
				else if (object.mY < home - 0.1f)
					v[SWING2_WAY] = 2.0f;
			}
			else
			{
				v[SWING2_WAY] = 2.0f;
				const float drop = (nullptr != object.mMapObject) ? float(object.mMapObject->mInts[0]) : 0.0f;
				if (drop + home < object.mY)
					v[SWING2_WAY] = 1.0f;
			}
			if (v[SWING2_WAY] == 2.0f && object.mSpeedY < 0.3f)
				object.mSpeedY += 0.003f;
			if (v[SWING2_WAY] == 1.0f && object.mSpeedY > -0.3f)
				object.mSpeedY -= 0.003f;
			object.mRider = nullptr;
			object.mY += object.mSpeedY;
		}

		void swing2Draw(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			drawFrame(context, 63, object.mX, object.mY);
			drawSwingRopes(context, object, object.mVars[SWING2_PIVOT_Y]);
		}

		// SwingMoving (0x409590): a seat (a platform, list 16, 6, 6, 70 × 8) swinging round its place, 100 pixels across
		// (0.008 a tick) and 20 up and down (0.016 a tick; the other way round when its map object's first int is set),
		// its two ropes drawn slanting from its path's first point
		enum SwingMoving { MOVING_PIVOT_X, MOVING_PIVOT_Y, MOVING_HOME_X, MOVING_PHASE_X, MOVING_SWAY_X, MOVING_HOME_Y,
			MOVING_PHASE_Y, MOVING_SWAY_Y, MOVING_SPEED };

		void swingMovingCreate(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const ObjectPath* path = world.findPath(object);
			if (nullptr != path && path->mSegments > 0)
			{
				v[MOVING_PIVOT_X] = path->mPoints[2].mX;
				v[MOVING_PIVOT_Y] = path->mPoints[2].mY;
			}
			v[MOVING_SPEED] = (nullptr != object.mMapObject && object.mMapObject->mInts[0] != 0) ? -0.016f : 0.016f;
			ObjectWorld::setBox(object, 6.0f, 6.0f, 70.0f, 8.0f, 16);
			v[MOVING_HOME_X] = object.mX;
			v[MOVING_HOME_Y] = object.mY;
		}

		void swingMovingTick(ObjectWorld&, GameObject& object)
		{
			auto& v = object.mVars;
			v[MOVING_PHASE_X] += v[MOVING_SPEED] * 0.5f;
			v[MOVING_SWAY_X] = sine(v[MOVING_PHASE_X]) * 100.0f;
			object.mX = v[MOVING_SWAY_X] + v[MOVING_HOME_X];
			v[MOVING_PHASE_Y] += v[MOVING_SPEED];
			v[MOVING_SWAY_Y] = cosine(v[MOVING_PHASE_Y]) * 20.0f;
			object.mY = v[MOVING_SWAY_Y] + v[MOVING_HOME_Y];
		}

		void swingMovingDraw(const ObjectWorld&, const GameObject& object, const DrawContext& context)
		{
			const auto& v = object.mVars;
			const float links = (object.mY - v[MOVING_PIVOT_Y]) * 0.25f;
			const float across = (object.mX - v[MOVING_PIVOT_X]) * 0.5f;
			for (int32 n = 0; float(n) < links; ++n)
			{
				const float x = across / links * float(n) * 2.0f;
				const float y = float(n) * 4.0f + v[MOVING_PIVOT_Y];
				drawFrame(context, 64, x + v[MOVING_PIVOT_X] + 6.0f, y);
				drawFrame(context, 64, x + v[MOVING_PIVOT_X] + 76.0f, y);
			}
		}

		// BuoyWater (0x409cb0): a buoy (a platform, list 16, −35, 0, 70 × 20) along its path across at its map object's
		// first float, rocking up to 5 pixels on the water; the skater landing on it sinks it (0.5 a tick, a splash) and it
		// springs back as the boat does
		enum BuoyWater { BUOY_PHASE, BUOY_ROCK, BUOY_HOME_Y, BUOY_AMPLITUDE, BUOY_ROCKING, BUOY_UNUSED, BUOY_FREE };

		void buoyCreate(ObjectWorld&, GameObject& object)
		{
			ObjectWorld::setBox(object, -35.0f, 0.0f, 70.0f, 20.0f, 16);
			object.mVars[BUOY_HOME_Y] = object.mY;
			object.mVars[BUOY_ROCKING] = 1.0f;
			object.mVars[BUOY_AMPLITUDE] = 5.0f;
		}

		void buoyTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			const float home = v[BUOY_HOME_Y];
			const float y = object.mY;
			world.moveAlongPath(object, (nullptr != object.mMapObject) ? object.mMapObject->mFloats[0] : 0.0f);
			object.mY = y;
			if (v[BUOY_ROCKING] != 0.0f)
			{
				v[BUOY_PHASE] += 0.01f;
				v[BUOY_ROCK] = sine(v[BUOY_PHASE]) * v[BUOY_AMPLITUDE];
				object.mY = v[BUOY_ROCK] + home;
				if (v[BUOY_AMPLITUDE] < 5.0f)
					v[BUOY_AMPLITUDE] += 0.03f;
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
				v[BUOY_ROCKING] = 1.0f;
			}
			object.mY += object.mSpeedY;
			if (nullptr == object.mRider)
				v[BUOY_FREE] = 1.0f;
			else if (v[BUOY_FREE] != 0.0f && object.mRider == world.getPlayer())
			{
				object.mSpeedY = 0.5f;
				v[BUOY_FREE] = v[BUOY_ROCKING] = v[BUOY_AMPLITUDE] = 0.0f;
				splashInView(world, object.mX, object.mY + 60.0f);
			}
			object.mRider = nullptr;
		}

		// _EnemyStars (0x40e800): what an _EnemySmoke leaves (hidden, drawn by itself inside the update range): five stars
		// round its place at a random angle 0.4 π apart, spreading 0.2 a tick from 8 pixels; Star.gfx's frames 0-15 at
		// 0.12 while the spread is below 30, then Sprites.gfx's 110-115 once at 0.12, and gone
		enum EnemyStars { STARS_SPREAD, STARS_ANGLE };

		void starsCreate(ObjectWorld& world, GameObject& object)
		{
			object.mVisible = false;
			object.mVars[STARS_ANGLE] = world.random();
		}

		void starsTick(ObjectWorld&, GameObject& object)
		{
			object.mVars[STARS_SPREAD] += 0.2f;
			if (object.mVars[STARS_SPREAD] < 30.0f)
				ObjectWorld::animate(object, 0.0f, 16.0f, 0.12f);
			else if (animateOnce(object, 110.0f, 6.0f, 0.12f))
				object.mDead = true;
		}

		void starsDraw(const ObjectWorld& world, const GameObject& object, const DrawContext& context)
		{
			if (!world.isInUpdateRange(object))
				return;
			const auto& v = object.mVars;
			const char* sheet = (v[STARS_SPREAD] < 30.0f) ? object.mType->mGfx.c_str() : SPRITES_GFX;
			const float radius = v[STARS_SPREAD] + 8.0f;
			float angle = v[STARS_ANGLE];
			for (int n = 0; n < 5; ++n, angle += 0.4f)
			{
				const float a = angle * 3.1415927f;
				drawFrame(context, int32(object.mFrame), sine(a) * radius + object.mX, cosine(a) * radius + object.mY, 0.5f,
					0.5f, INT_MAX, sheet);
			}
		}

		// SpeedUp (0x406640): bobbing 10 pixels round its place (0.02 a tick); taken by the player: 2500 ticks sped up
		// (0x90fd58, the skater's lean three times as far), gone. Box −8, −8, 16 × 16 (list 2)
		enum SpeedUp { SPEEDUP_PHASE, SPEEDUP_BOB, SPEEDUP_HOME_Y };

		void speedUpCreate(ObjectWorld&, GameObject& object)
		{
			object.mVars[SPEEDUP_HOME_Y] = object.mY;
			ObjectWorld::setBox(object, -8.0f, -8.0f, 16.0f, 16.0f, 2);
		}

		void speedUpTick(ObjectWorld& world, GameObject& object)
		{
			auto& v = object.mVars;
			v[SPEEDUP_PHASE] += 0.02f;
			v[SPEEDUP_BOB] = sine(v[SPEEDUP_PHASE] + 1.5f) * 10.0f;
			object.mY = v[SPEEDUP_BOB] + v[SPEEDUP_HOME_Y];
			if (nullptr == world.findOverlap(object, 1))
				return;
			world.getLevel().mSpeedUp = 2500;
			object.mDead = true;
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
			{ "Dog", dogCreate, dogTick, nullptr },
			{ "Hedgehog", hedgehogCreate, hedgehogTick, nullptr },
			{ "Swirl", swirlCreate, swirlTick, nullptr },
			{ "Bumblebee", beeCreate, beeTick, nullptr },
			{ "Fountain", fountainCreate, fountainTick, fountainDraw },
			{ "Leaves", leavesCreate, leavesTick, nullptr },
			{ "Leaves1", leavesCreate, leavesTick, nullptr },
			{ "Leaves2", leavesCreate, leavesTick, nullptr },
			{ "Leaves3", leavesCreate, leavesTick, nullptr },
			{ "Rope", ropeCreate, ropeTick, ropeDraw },
			{ "Ball", ballCreate, ballTick, nullptr },
			{ "Bubble", bubbleMakerCreate, bubbleMakerTick, nullptr },
			{ "_Bubble", bubbleCreate, bubbleTick, nullptr },
			{ "Car", carCreate, carTick, nullptr },
			{ "Lawnmower", mowerCreate, mowerTick, nullptr },
			{ "_Grass", grassCreate, grassTick, nullptr },
			{ "Biplane", planeCreate, planeTick, nullptr },
			{ "Snake", snakeCreate, snakeTick, nullptr },
			{ "SwirlNodes", nodesCreate, nodesTick, nullptr },
			{ "Swing", swingCreate, swingTick, swingDraw },
			{ "Swing2", swing2Create, swing2Tick, swing2Draw },
			{ "SwingMoving", swingMovingCreate, swingMovingTick, swingMovingDraw },
			{ "DoubleSwing", doubleLiftCreate, doubleLiftTick, doubleLiftDraw },
			{ "BuoyWater", buoyCreate, buoyTick, nullptr },
			{ "_EnemyStars", starsCreate, starsTick, starsDraw },
			{ "SpeedUp", speedUpCreate, speedUpTick, nullptr },
		};
	}

	std::span<const Behaviour> levelBehaviours()
	{
		return LEVEL_BEHAVIOURS;
	}

}
