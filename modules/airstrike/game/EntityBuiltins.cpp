/*
*	The built-ins that act on the world's entities (AirStrike 3D II 0x41f7d0 … 0x420160, 0x420630, 0x420d50 …;
*	docs/game/entities.md). Scripts pass an entity as its script block; our entities' cell 0 holds the block too, so
*	`getentity(index(e, 0))` gives the block back as in the original.
*/

#include "airstrike/game/World.h"
#include "airstrike/script/ScriptBuiltins.h"

#include <format>


namespace hanatoka::airstrike
{

	namespace
	{
		// The original follows the block's cell 0 to the entity: a block that is none crashes it
		Entity& entityAt(World& world, uint32 block)
		{
			Entity* e = world.findEntity(block);
			if (nullptr == e)
				throw ScriptFault(std::format("A built-in was given no entity (0x{:x}).", block));
			return *e;
		}

		Entity& argumentEntity(World& world, ScriptMachine& m, int index)	{ return entityAt(world, m.argument(index)); }
		Entity& selfEntity(World& world, ScriptMachine& m)					{ return entityAt(world, m.self()); }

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
