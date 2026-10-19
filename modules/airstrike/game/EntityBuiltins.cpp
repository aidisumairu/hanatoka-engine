/*
*	The built-ins that act on the world's entities (AirStrike 3D II 0x41f7d0 … 0x420160, 0x420630, 0x420d50 …;
*	docs/game/entities.md). Scripts pass an entity as its script block; our entities' cell 0 holds the block too, so
*	`getentity(index(e, 0))` gives the block back as in the original.
*/

#include "airstrike/game/World.h"
#include "airstrike/script/ScriptBuiltins.h"

#include <algorithm>
#include <cmath>
#include <format>


namespace hanatoka::airstrike
{

	namespace
	{
		// The original follows the block's cell 0 to the entity: a block that is none crashes it
		Entity& argumentEntity(World& world, ScriptMachine& m, int index)	{ return world.scriptEntity(m.argument(index)); }
		Entity& selfEntity(World& world, ScriptMachine& m)					{ return world.scriptEntity(m.self()); }

		Entity* rootOf(Entity& e)
		{
			Entity* root = &e;
			while (nullptr != root->mParent)
				root = root->mParent;
			return root;
		}

		void setCallback(ScriptMachine& m, int first)
		{
			ScriptMemory& memory = m.memory();
			memory.at(m.callbackMessageCell()) = m.argument(first);
			memory.at(m.callbackParameter1Cell()) = m.argument(first + 1);
			memory.at(m.callbackParameter2Cell()) = m.argument(first + 2);
		}

		// AttachActivate / AttachDeactivate / AttachCallback: self's first part with that id
		Entity* findPart(World& world, ScriptMachine& m, bool skipRemoved)
		{
			const std::string_view name = m.string(m.argument(0));
			for (std::unique_ptr<Entity>& child : selfEntity(world, m).mChildren)
			{
				if (child->mName == name && (!skipRemoved || !(child->mFlags & EntityFlags::REMOVED)))
					return child.get();
			}
			return nullptr;
		}

		void addToField(World& world, ScriptMachine& m, uint32 field, float value)
		{
			const Entity& self = selfEntity(world, m);
			world.set(self, field, value * m.frameTime() + world.get(self, field));
		}

		float pointDelay(const Path& path, int point)		// a point's last value (waypoint delay)
		{
			const std::vector<MapPathPoint>& points = *path.mPoints;
			return (point >= 0 && size_t(point) < points.size()) ? points[size_t(point)].mLast : 0.0f;
		}

		// G_MoveAlongPath (0x40d130): done at the path's end and on reaching a point (its delay in field 37), else moved
		// on along the curve, facing along it with `face`, banked into its turns with a bank (field 25)
		bool moveAlongPath(World& world, Entity& e, bool face)
		{
			Path* path = e.mPath;
			if (nullptr == path)
				return true;
			if (path->mFinished)
			{
				world.setActive(e, false);
				return true;
			}
			e.mPathDistance = world.get(e, Field::SPEED) * world.machine().frameTime() + e.mPathDistance;
			if (float(int32(path->mParameters.size()) - 1) < float(double(e.mPathDistance) * 0.125))
			{
				e.mPathDistance = 0.0f;
				e.mWaypoint = 0.0f;
				if (!path->mLoop)
				{
					path->mFinished = true;
					world.set(e, Field::WAYPOINT_DELAY, path->mPoints->back().mLast);
					return true;
				}
			}
			Vector3 position = world.getVector(e, Field::POSITION);
			float yaw = 0.0f;
			float turn = 0.0f;		// shortcut: left as the original's caller's stack holds it when the yaw doesn't change
			const int segment = pathPosition(*path, e.mPathDistance, position, yaw, turn);
			world.setVector(e, Field::POSITION, position);
			if (float(segment) != e.mWaypoint)
			{
				e.mWaypoint = float(segment);
				world.set(e, Field::WAYPOINT_DELAY, pointDelay(*path, segment));
				return true;
			}
			world.set(e, Field::WAYPOINT_DELAY, 0.0f);
			if (face)
				world.set(e, Field::ANGLES + 2, yaw);
			if (const float bank = world.get(e, Field::BANK); bank != 0.0f)
				world.set(e, Field::ANGLES + 1, float(double(turn * bank) / 4.8));
			return false;
		}

		// G_TurnToNextWaypoint (0x40d260): the yaw towards the point after the current segment at the turn speed (field
		// 24); a step past it lands on it but is done only the next time (within 0.1°)
		bool turnToNextWaypoint(World& world, Entity& e)
		{
			const Path* path = e.mPath;
			if (nullptr == path)
				return true;
			const float s = float(double(e.mPathDistance) * 0.125);
			const int k = int(std::floor(s));
			const std::vector<float>& parameters = path->mParameters;
			const float from = parameters[std::min(size_t(std::max(k, 0)), parameters.size() - 1)];
			const float to = parameters[std::min(size_t(std::max(k + 1, 0)), parameters.size() - 1)];
			const int segment = int(std::floor(from + (to - from) * (s - float(k))));
			const std::vector<MapPathPoint>& points = *path->mPoints;
			const MapPathPoint& next = points[size_t((segment + 1) % int(points.size()))];
			Vector3 direction = { float(next.mX) - world.get(e, Field::POSITION), float(next.mY) - world.get(e, Field::POSITION + 1), 0.0f };
			normalizeVectorSingle(direction);
			const float target = vectorToAngles(direction)[2];
			const float step = world.get(e, Field::TURN_SPEED) * world.machine().frameTime();
			const float yaw = world.get(e, Field::ANGLES + 2);
			float change = angleMod360(target - yaw);
			if (change > 180.0f)
				change = float(double(change) - 360.0);
			const float size = std::fabs(change);
			if (double(size) < 0.1)
			{
				world.set(e, Field::ANGLES + 2, target);
				return true;
			}
			if (step > size)
				world.set(e, Field::ANGLES + 2, target);
			else
				world.set(e, Field::ANGLES + 2, (change < 0.0f) ? yaw - step : step + yaw);
			return false;
		}

		// G_FindTarget (0x414c50): of the living in-view enemies, the nearest to its player's helicopter (each enemy's own
		// player) that lies ahead of it (the direction's y at least 0.3); flagged as targeted
		Entity* findTarget(World& world)
		{
			float nearest = 9999.0f;
			Entity* found = nullptr;
			for (Entity* e : world.entities())
			{
				if ((e->mFlags & EntityFlags::REMOVED) || world.get(*e, Field::SIDE) != 2.0f
					|| (scriptTruncate(world.get(*e, Field::FLAGS)) & ObjectFlags::NON_TARGET) || !(e->mFlags & EntityFlags::IN_VIEW)
					|| world.get(*e, Field::DEAD) != 0.0f || !(0.0f < world.get(*e, Field::HEALTH)))
					continue;
				const Entity* helicopter = world.playerEntity(e->mPlayer);
				if (nullptr == helicopter)
					continue;
				const Vector3 a = world.getVector(*e, Field::POSITION), b = world.getVector(*helicopter, Field::POSITION);
				Vector3 direction = { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
				const float distance = normalizeVectorSingle(direction);
				if (double(direction[1]) < 0.3 || !(nearest > distance))
					continue;
				nearest = distance;
				found = e;
			}
			if (nullptr != found)
				found->mFlags |= EntityFlags::TARGETED;
			return found;
		}
	}

	void defineEntityBuiltins(World& world)
	{
		ScriptMachine& vm = world.machine();
		World* w = &world;

		vm.defineFunction("create", [w](ScriptMachine& m)
			{
				const int type = w->findObject(m.string(m.argument(0)));
				const uint32 at = m.argument(1);
				const Vector3 position = { m.memory().getFloat(at), m.memory().getFloat(at + 4), m.memory().getFloat(at + 8) };
				Entity* e = w->spawnEntity(type, position);
				if (nullptr == e)
				{
					m.setReturn(0.0f);
					return;
				}
				const Entity& self = selfEntity(*w, m);
				w->setVector(*e, Field::ANGLES, w->getVector(self, Field::ANGLES));
				e->mPlayer = self.mPlayer;
				w->activate(*e);
				const uint32 flags = uint32(scriptTruncate(w->get(*e, Field::FLAGS)));
				if (w->get(*e, Field::SIDE) == 2.0f && !(flags & ObjectFlags::NON_TARGET))
					w->countEnemy();
				w->think(*e, true);
				m.setReturnBits(e->mBlock);
			});
		vm.defineFunction("remove", [w](ScriptMachine& m) { w->remove(argumentEntity(*w, m, 0)); });
		vm.defineFunction("activate", [w](ScriptMachine& m) { w->setActive(argumentEntity(*w, m, 0), true); });
		vm.defineFunction("deactivate", [w](ScriptMachine& m) { w->setActive(argumentEntity(*w, m, 0), false); });
		vm.defineFunction("getentity", [](ScriptMachine& m) { m.setReturnBits(m.argument(0)); });
		vm.defineFunction("setskin", [](ScriptMachine&) {});		// the skin is the renderer's (H4)
		vm.defineFunction("callback", [w](ScriptMachine& m)
			{
				Entity& e = argumentEntity(*w, m, 0);
				setCallback(m, 1);
				w->runEvent(e, ScriptEvent::Callback);
			});
		vm.defineFunction("AttachEntity", [w](ScriptMachine& m)
			{
				Entity* child = w->findEntity(m.argument(0));
				Entity* parent = w->findEntity(m.argument(1));
				if (nullptr == child || nullptr == parent)
					return;
				child->mParent = parent;
				child->mTag = std::string(m.string(m.argument(2)));
				child->mRelative = scriptTruncate(m.argumentFloat(3)) != 0;
				child->mFlags |= EntityFlags::ACTIVE | EntityFlags::OWN_CLIP;
				++rootOf(*parent)->mAttachedCount;
				child->mCounted = true;
			});
		vm.defineFunction("DetachEntity", [w](ScriptMachine& m)
			{
				Entity* e = w->findEntity(m.argument(0));
				if (nullptr == e)
					return;
				if (nullptr != e->mParent)
					w->setVector(*e, Field::ANGLES, w->getVector(*e->mParent, Field::ANGLES));
				if (e->mCounted && nullptr != e->mParent)
					--rootOf(*e->mParent)->mAttachedCount;
				e->mCounted = false;
				e->mParent = nullptr;
				e->mTag.clear();
				e->mRelative = false;
			});
		vm.defineFunction("AttachActivate", [w](ScriptMachine& m)
			{
				if (Entity* part = findPart(*w, m, true); nullptr != part && !(part->mFlags & EntityFlags::ACTIVE))
					w->setActive(*part, true);
			});
		vm.defineFunction("AttachDeactivate", [w](ScriptMachine& m)
			{
				if (Entity* part = findPart(*w, m, true); nullptr != part && (part->mFlags & EntityFlags::ACTIVE))
					w->setActive(*part, false);
			});
		vm.defineFunction("AttachCallback", [w](ScriptMachine& m)
			{
				Entity* part = findPart(*w, m, false);
				if (nullptr == part || (part->mFlags & EntityFlags::REMOVED) || !(part->mFlags & EntityFlags::ACTIVE))
					return;
				setCallback(m, 1);
				w->runEvent(*part, ScriptEvent::Callback);
			});
		vm.defineFunction("ParentCallback", [w](ScriptMachine& m)
			{
				Entity* parent = selfEntity(*w, m).mParent;
				if (nullptr == parent)
					return;
				setCallback(m, 0);
				w->runEvent(*parent, ScriptEvent::Callback);
			});

		vm.defineFunction("move", [w](ScriptMachine& m)
			{
				const uint32 v = m.argument(0);
				for (uint32 i = 0; i < 3; ++i)
					addToField(*w, m, Field::POSITION + i, m.memory().getFloat(v + i * 4));
			});
		vm.defineFunction("movex", [w](ScriptMachine& m) { addToField(*w, m, Field::POSITION, m.argumentFloat(0)); });
		vm.defineFunction("movey", [w](ScriptMachine& m) { addToField(*w, m, Field::POSITION + 1, m.argumentFloat(0)); });
		vm.defineFunction("movez", [w](ScriptMachine& m) { addToField(*w, m, Field::POSITION + 2, m.argumentFloat(0)); });
		vm.defineFunction("rotate", [w](ScriptMachine& m)
			{
				const uint32 v = m.argument(0);
				for (uint32 i = 0; i < 3; ++i)
					addToField(*w, m, Field::ANGLES + i, m.memory().getFloat(v + i * 4));
			});
		vm.defineFunction("rotatex", [w](ScriptMachine& m) { addToField(*w, m, Field::ANGLES, m.argumentFloat(0)); });
		vm.defineFunction("rotatey", [w](ScriptMachine& m) { addToField(*w, m, Field::ANGLES + 1, m.argumentFloat(0)); });
		vm.defineFunction("rotatez", [w](ScriptMachine& m) { addToField(*w, m, Field::ANGLES + 2, m.argumentFloat(0)); });

		vm.defineFunction("MoveToNextWP", [w](ScriptMachine& m)		// latent; also lMoveToNextWP
			{ m.setDone(moveAlongPath(*w, selfEntity(*w, m), scriptTruncate(m.argumentFloat(0)) != 0)); });
		vm.defineFunction("lMoveToNextWP", [w](ScriptMachine& m)
			{ m.setDone(moveAlongPath(*w, selfEntity(*w, m), scriptTruncate(m.argumentFloat(0)) != 0)); });
		vm.defineFunction("RotateToNextWP", [w](ScriptMachine& m) { m.setDone(turnToNextWaypoint(*w, selfEntity(*w, m))); });
		vm.defineFunction("lRotateToNextWP", [w](ScriptMachine& m) { m.setDone(turnToNextWaypoint(*w, selfEntity(*w, m))); });
		vm.defineFunction("GetWaypointDelay", [w](ScriptMachine& m)
			{
				const Path* path = selfEntity(*w, m).mPath;
				// (a negative point makes the original read before the points; 0 here)
				m.setReturn((nullptr != path) ? pointDelay(*path, scriptTruncate(m.argumentFloat(0)) % int(path->mPoints->size())) : 0.0f);
			});
		vm.defineFunction("LockTarget", [w](ScriptMachine& m)
			{
				const Entity* target = findTarget(*w);
				m.setReturnBits((nullptr != target) ? target->mBlock : 0);
			});
		vm.defineFunction("FreezeHealth", [w](ScriptMachine& m)		// (e, on): invulnerable or not
			{
				Entity& e = argumentEntity(*w, m, 0);
				e.mFlags = (m.argumentFloat(1) != 0.0f) ? (e.mFlags | EntityFlags::INVULNERABLE) : (e.mFlags & ~EntityFlags::INVULNERABLE);
			});
		vm.defineFunction("SetModel", [w](ScriptMachine& m)		// the radius stays the old model's (as the original)
			{ selfEntity(*w, m).mModel = w->findModel(std::string(m.string(m.argument(0)))); });

		vm.defineFunction("TerrainHeight", [w](ScriptMachine& m) { m.setReturn(w->terrainHeightAt(m.argumentFloat(0), m.argumentFloat(1))); });
		// shortcut: the waves (0x41d530); the level's flat water height until the water's step
		vm.defineFunction("WaterHeight", [w](ScriptMachine& m) { m.setReturn(w->waterHeight()); });
		vm.defineFunction("Damage", [w](ScriptMachine& m)		// shortcut: multiplayer credits player 2 for flag 0x2000
			{
				Entity& e = argumentEntity(*w, m, 0);
				w->damage(e, m.argumentFloat(1) * w->damageFactor(), 0);
			});
		vm.defineFunction("IsValidTarget", [](ScriptMachine& m)		// on the block itself: alive and with health
			{
				const uint32 block = m.argument(0);
				m.setReturn((block != 0 && m.memory().getFloat(block + Field::DEAD * 4) == 0.0f
					&& 0.0f < m.memory().getFloat(block + Field::HEALTH * 4)) ? 1.0f : 0.0f);
			});

		// Every other built-in: done at once, returning 0, until its step
		for (const ScriptName& name : scriptFunctions())
		{
			if (vm.hasFunction(name.mName))
				continue;
			vm.defineFunction(name.mName, [w, stub = std::string(name.mName)](ScriptMachine& m)
				{
					w->warnOnce(std::format("built-in '{}' not yet: a stub", stub));
					m.setReturn(0.0f);
					m.setDone(true);
				});
		}
	}

}
