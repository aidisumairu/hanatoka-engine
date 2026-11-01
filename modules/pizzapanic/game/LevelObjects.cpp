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

		const Behaviour LEVEL_BEHAVIOURS[] = {
			{ "Cone", coneCreate, coneTick, nullptr },
			{ "Drill", drillCreate, drillTick, drillDraw },
			{ "_StoneParticle", stoneCreate, stoneTick, nullptr },
			{ "Saw1", saw1Create, sawTick, nullptr },
			{ "Saw2", saw2Create, sawTick, nullptr },
			{ "Tire", tireCreate, tireTick, nullptr },
		};
	}

	std::span<const Behaviour> levelBehaviours()
	{
		return LEVEL_BEHAVIOURS;
	}

}
