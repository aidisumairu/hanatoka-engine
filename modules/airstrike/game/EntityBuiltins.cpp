/*
*	The built-ins that act on the world's entities (AirStrike 3D II 0x41f7d0 … 0x420160, 0x420630, 0x420d50 …;
*	docs/game/entities.md). Scripts pass an entity as its script block; our entities' cell 0 holds the block too, so
*	`getentity(index(e, 0))` gives the block back as in the original.
*/

#include "airstrike/game/Sound.h"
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
		// A vector argument: the address of its three cells
		Vector3 argumentVector(ScriptMachine& m, int index)
		{
			const uint32 at = m.argument(index);
			return { m.memory().getFloat(at), m.memory().getFloat(at + 4), m.memory().getFloat(at + 8) };
		}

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

		// One axis of RotateTo: `change` (degrees, into ±180) towards the target; within 0.1° the angle reaches it (done),
		// a step past it lands on it (not done yet), else the angle moves a step
		bool turnAngle(World& world, const Entity& e, uint32 field, float change, float step)
		{
			if (change > 180.0f)
				change = float(double(change) - 360.0);
			if (change < -180.0f)
				change = float(double(change) + 360.0);
			const float angle = world.get(e, field);
			const float size = std::fabs(change);
			const bool done = double(size) < 0.1;
			if (done || step > size)
				world.set(e, field, change + angle);
			else
				world.set(e, field, (change < 0.0f) ? angle - step : step + angle);
			return done;
		}

		// RotateTo (0x4209b0, latent): (target, flags) turns the yaw (flag 1) and the pitch (flag 2) towards the target at
		// the turn speed (field 24), from the direction in the entity's own axes; done when every axis asked is
		// (flags other than 1 and 2: never). A target or self of 0: not done, nothing moves
		bool rotateTowards(World& world, ScriptMachine& m, int32 flags)
		{
			const uint32 target = m.argument(0);
			const Entity* self = world.findEntity(m.self());
			if (0 == target || nullptr == self)
				return false;
			ScriptMemory& memory = m.memory();
			const float step = world.get(*self, Field::TURN_SPEED) * m.frameTime();
			Axes axes;
			for (uint32 i = 0; i < 9; ++i)
				axes[i] = world.get(*self, Field::AXES + i);
			const Axes inverse = invertAxesAsTheOriginal(axes);
			Vector3 local = {};
			for (uint32 k = 0; k < 3; ++k)
			{
				const float d = memory.getFloat(target + (Field::POSITION + k) * 4) - world.get(*self, Field::POSITION + k);
				for (size_t j = 0; j < 3; ++j)
					local[j] = (k == 0) ? inverse[j] * d + 0.0f : inverse[k * 3 + j] * d + local[j];
			}
			normalizeVectorSingle(local);
			const Vector3 angles = vectorToAngles(local);
			int32 done = 0;
			if ((flags & 1) && turnAngle(world, *self, Field::ANGLES + 2, angles[2], step))
				done = 1;
			if ((flags & 2) && turnAngle(world, *self, Field::ANGLES, angles[0], step))
				done |= 2;
			return done == flags;
		}

		// RotateToClamp (0x420c20): (target, flags, max, min): RotateTo, then the angles turned clamped to max, then min
		bool rotateTowardsClamped(World& world, ScriptMachine& m)
		{
			const int32 flags = scriptTruncate(m.argumentFloat(1));
			const float high = m.argumentFloat(2), low = m.argumentFloat(3);
			const bool done = rotateTowards(world, m, flags);
			const Entity& self = world.scriptEntity(m.self());
			for (const auto& [bit, field] : { std::pair { 1, Field::ANGLES + 2 }, std::pair { 2, Field::ANGLES } })
			{
				if (!(flags & bit))
					continue;
				if (world.get(self, field) > high)
					world.set(self, field, high);
				if (world.get(self, field) < low)
					world.set(self, field, low);
			}
			return done;
		}

		// Shoot (0x420190): (weapon, tag, direction), only while in view, not leaving and alive. The weapon's missile at
		// the tag (side 4, as old position too), its direction normalised as its angles, a model pushed forward by its
		// box's -min y, the velocity × the weapon's speed; its spawn handler and its parts' (one level, not activated),
		// one think; its damage × g_damage_factor unless a player's helicopter shot it. Then the weapon's flash, attached
		// at the tag (oriented by it, counted)
		void shoot(World& world, ScriptMachine& m)
		{
			Entity& self = world.scriptEntity(m.self());
			if (!(self.mFlags & EntityFlags::IN_VIEW) || self.mState == EntityState::Leaving || world.get(self, Field::DEAD) != 0.0f)
				return;
			const std::string tag(m.string(m.argument(1)));
			const Vector3 muzzle = world.tagPosition(self, tag);
			const WeaponDef* weapon = world.findWeapon(m.string(m.argument(0)));
			if (nullptr == weapon)
				return;
			if (Entity* shot = world.initObject(weapon->mMissile, { 0.0f, 0.0f, 0.0f }))
			{
				world.set(*shot, Field::SIDE, 4.0f);
				world.setVector(*shot, Field::POSITION, muzzle);
				world.setVector(*shot, Field::OLD_POSITION, muzzle);
				const uint32 at = m.argument(2);
				Vector3 velocity = { m.memory().getFloat(at), m.memory().getFloat(at + 4), m.memory().getFloat(at + 8) };
				normalizeVectorSingle(velocity);
				world.setVector(*shot, Field::ANGLES, vectorToAngles(velocity));
				if (m.memory().at(shot->mBlock + Field::TYPE * 4) == 0)
				{
					// (no model: the original's bounds call writes nothing and the muzzle's y is read instead)
					const float back = -((nullptr != shot->mModel) ? shot->mModel->mMins[1] : muzzle[1]);
					Vector3 position = muzzle;
					for (size_t i = 0; i < 3; ++i)
						position[i] = velocity[i] * back + position[i];
					world.setVector(*shot, Field::POSITION, position);
				}
				for (float& component : velocity)
					component = component * weapon->mSpeed;
				world.setVector(*shot, Field::VELOCITY, velocity);
				world.runEvent(*shot, ScriptEvent::Spawn);
				for (std::unique_ptr<Entity>& part : shot->mChildren)
					world.runEvent(*part, ScriptEvent::Spawn);
				world.think(*shot, true);

				const Entity* one = world.playerEntity(0);
				const Entity* two = world.playerEntity(1);
				const bool byPlayer = (&self == one) || (world.multiplayer() && &self == two);
				if (!byPlayer)
					world.set(*shot, Field::DAMAGE, world.get(*shot, Field::DAMAGE) * world.damageFactor());
				if (world.multiplayer())		// the shot's player: whose helicopter fired, else the shooter's
				{
					const int32 flags = scriptTruncate(world.get(*shot, Field::FLAGS));
					if (&self == one)
						world.set(*shot, Field::FLAGS, float(flags | 0x2000));
					else if (&self == two)
						world.set(*shot, Field::FLAGS, float(flags | 0x4000));
					shot->mPlayer = (&self == one) ? 0 : (&self == two) ? 1 : self.mPlayer;
				}
			}
			if (Entity* flash = world.initObject(weapon->mFlash, { 0.0f, 0.0f, 0.0f }))
			{
				flash->mParent = &self;
				flash->mTag = tag;
				flash->mFlags |= EntityFlags::ACTIVE;
				flash->mRelative = true;
				flash->mCounted = true;
				++rootOf(self)->mAttachedCount;
				world.runEvent(*flash, ScriptEvent::Spawn);
			}
		}

		// RadialDamage / RadialDamagePlayer (0x4206b0, 0x420840): (centre, radius, damage) per second, to one entity within
		// the radius: frame time × damage × distance / radius (the farther, the more: as the original divides) ×
		// g_damage_factor; credited to player 2 in multiplayer unless the caller's flags have 0x2000
		void radialDamage(World& world, ScriptMachine& m, Entity& e)
		{
			if ((e.mFlags & EntityFlags::REMOVED) || !(0.0f < world.get(e, Field::HEALTH)))
				return;
			const uint32 at = m.argument(0);
			const Vector3 p = world.getVector(e, Field::POSITION);
			const Vector3 d = { p[0] - m.memory().getFloat(at), p[1] - m.memory().getFloat(at + 4), p[2] - m.memory().getFloat(at + 8) };
			const float distance = float(std::sqrt((d[1] * d[1] + d[0] * d[0]) + d[2] * d[2]));
			const float radius = m.argumentFloat(1);
			if (radius < distance)
				return;
			const int player = (world.multiplayer() && !(scriptTruncate(m.memory().getFloat(m.self() + Field::FLAGS * 4)) & 0x2000)) ? 1 : 0;
			world.damage(e, ((m.frameTime() * m.argumentFloat(2)) * (distance / radius)) * world.damageFactor(), player);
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
				Entity* e = w->spawnEntity(type, position, true);
				if (nullptr == e)
				{
					m.setReturn(0.0f);
					return;
				}
				const Entity& self = selfEntity(*w, m);
				w->setVector(*e, Field::ANGLES, w->getVector(self, Field::ANGLES));
				e->mPlayer = self.mPlayer;
				w->activate(*e);
				w->turnShadow(*e);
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
		for (const char* name : { "RotateTo", "lRotateTo" })
			vm.defineFunction(name, [w](ScriptMachine& m) { m.setDone(rotateTowards(*w, m, scriptTruncate(m.argumentFloat(1)))); });
		for (const char* name : { "RotateToClamp", "lRotateToClamp" })
			vm.defineFunction(name, [w](ScriptMachine& m) { m.setDone(rotateTowardsClamped(*w, m)); });
		vm.defineFunction("Shoot", [w](ScriptMachine& m) { shoot(*w, m); });
		vm.defineFunction("RadialDamage", [w](ScriptMachine& m)		// enemies and civilians
			{
				for (Entity* e : w->entities())
				{
					const float side = w->get(*e, Field::SIDE);
					if (side == 2.0f || side == 5.0f)
						radialDamage(*w, m, *e);
				}
			});
		vm.defineFunction("Lightning", [w](ScriptMachine& m)		// (radius); shortcut: AirStrike 3D's not read
			{
				w->lightning(selfEntity(*w, m), m.argumentFloat(0));
			});
		// The sounds (0x420ee0, 0x420f60, 0x420f30): the name registered as a 3D sample if new, played at the caller;
		// a loop's voice kept in the caller (+0x7c), stopped by the next StartLoopingSound or StopLoopingSound only
		vm.defineFunction("StartSound", [w](ScriptMachine& m)
			{
				if (Sound* sound = w->sound())
					sound->playAt(sound->registerSound(m.string(m.argument(0)), false), &selfEntity(*w, m), false);
			});
		vm.defineFunction("StartLoopingSound", [w](ScriptMachine& m)
			{
				Entity& self = selfEntity(*w, m);
				Sound* sound = w->sound();
				if (self.mLoopSound != 0 && nullptr != sound)
					sound->stop(self.mLoopSound);
				self.mLoopSound = 0;
				if (nullptr != sound)
					self.mLoopSound = sound->playAt(sound->registerSound(m.string(m.argument(0)), false), &self, true);
			});
		vm.defineFunction("StopLoopingSound", [w](ScriptMachine& m)
			{
				Entity& self = selfEntity(*w, m);
				if (self.mLoopSound != 0 && nullptr != w->sound())
					w->sound()->stop(self.mLoopSound);
				self.mLoopSound = 0;
			});
		vm.defineFunction("PushPlayer", [w](ScriptMachine& m)		// 0x4214a0: the caller's player's helicopter, away in x / y
			{
				const Entity& self = selfEntity(*w, m);
				const Entity* helicopter = w->playerEntity(self.mPlayer);
				if (nullptr == helicopter)		// (the original reads through the `player` variable regardless)
					return;
				Vector3 away = { w->get(*helicopter, Field::POSITION) - w->get(self, Field::POSITION),
					w->get(*helicopter, Field::POSITION + 1) - w->get(self, Field::POSITION + 1), 0.0f };
				normalizeVectorSingle(away);
				const float push = m.frameTime() * 4000.0f;
				for (uint32 i = 0; i < 3; ++i)
					w->set(*helicopter, Field::VELOCITY + i, push * away[i] + w->get(*helicopter, Field::VELOCITY + i));
			});
		vm.defineFunction("RadialDamagePlayer", [w](ScriptMachine& m)
			{
				for (int player = 0; player < 2; ++player)
				{
					if (Entity* helicopter = w->playerEntity(player))
						radialDamage(*w, m, *helicopter);
				}
			});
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

		vm.defineFunction("TraceLine", [w](ScriptMachine& m)		// (from, to, touch bits): the first hit's block, else 0
			{ m.setReturnBits(w->traceLine(argumentVector(m, 0), argumentVector(m, 1), uint32(scriptTruncate(m.argumentFloat(2))))); });
		vm.defineFunction("TraceLineDamage", [w](ScriptMachine& m)	// (from, to, damage)
			{ w->traceLineDamage(selfEntity(*w, m), argumentVector(m, 0), argumentVector(m, 1), m.argumentFloat(2)); });

		// The renderer's
		vm.defineFunction("PlaceLight", [w](ScriptMachine& m)		// (position, colour, radius)
			{
				const Vector3 color = argumentVector(m, 1);
				w->placeLight(argumentVector(m, 0), color, m.argumentFloat(2));
			});
		vm.defineFunction("TerraMorph", [w](ScriptMachine& m)		// (position, morph map)
			{ w->terraMorph(argumentVector(m, 0), m.string(m.argument(1))); });
		vm.defineFunction("debug", [](ScriptMachine&) {});		// (an empty function in every build)

		// The game's
		vm.defineFunction("EndLevel", [w](ScriptMachine&) { w->endLevel(); });
		vm.defineFunction("GameOver", [w](ScriptMachine&) { w->endGame(); });
		vm.defineFunction("CameraQuake", [w](ScriptMachine& m) { w->cameraQuake(m.argumentFloat(0)); });

		// Any built-in still undefined (none now): done at once, returning 0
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
