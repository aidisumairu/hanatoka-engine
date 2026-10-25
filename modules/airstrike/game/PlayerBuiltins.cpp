/*
*	The built-ins that act on the players (AirStrike 3D II 0x421550 … 0x421ba0; docs/game/entities.md, Players). Each
*	acts on the player of the running script's entity (its +0x80), except where it compares with the helicopters.
*/

#include "airstrike/game/World.h"


namespace hanatoka::airstrike
{

	namespace
	{
		int selfPlayer(World& world, ScriptMachine& m)		{ return world.scriptEntity(m.self()).mPlayer; }

		int32& recordInt(World& world, uint32 address)		{ return reinterpret_cast<int32&>(world.machine().memory().at(address)); }

		// G_AddPowerUp / G_AddMissiles (kind, count): at most 99 (an unsigned compare: a negative total gives 99 too); the
		// kind becomes the current one when there is none
		void addItems(World& world, ScriptMachine& m, uint32 counts, uint32 current, int kinds)
		{
			const int32 count = scriptTruncate(m.argumentFloat(1));
			const int32 kind = scriptTruncate(m.argumentFloat(0));
			if (uint32(kind) >= uint32(kinds))
				return;
			const uint32 record = world.playerRecord(selfPlayer(world, m));
			int32& have = recordInt(world, record + counts + uint32(kind) * 4);
			const uint32 total = uint32(count) + uint32(have);
			have = (total < 99) ? int32(total) : 99;
			if (int32& now = recordInt(world, record + current); now < 0)
				now = kind;
		}

		// G_SetPowerUpCount (kind, count): not below 0. Shortcut: the original doesn't check the kind (it writes past the
		// counts into the record); ignored here
		void setItemCount(World& world, ScriptMachine& m, uint32 counts, int kinds)
		{
			const int32 count = scriptTruncate(m.argumentFloat(1));
			const int32 kind = scriptTruncate(m.argumentFloat(0));
			if (uint32(kind) < uint32(kinds))
				recordInt(world, world.playerRecord(selfPlayer(world, m)) + counts + uint32(kind) * 4) = (count < 0) ? 0 : count;
		}

		void returnInt(World& world, ScriptMachine& m, uint32 field)
		{
			m.setReturn(float(recordInt(world, world.playerRecord(selfPlayer(world, m)) + field)));
		}

		bool isHelicopter(World& world, uint32 block, int player)
		{
			const Entity* helicopter = world.playerEntity(player);
			return nullptr != helicopter && helicopter->mBlock == block;
		}
	}

	void definePlayerBuiltins(World& world)
	{
		using namespace PlayerRecord;
		ScriptMachine& vm = world.machine();
		World* w = &world;

		vm.defineFunction("G_AddPowerUp", [w](ScriptMachine& m) { addItems(*w, m, POWER_UPS, POWER_UP, POWER_UP_KINDS); });
		vm.defineFunction("G_GetPowerUp", [w](ScriptMachine& m) { returnInt(*w, m, POWER_UP); });		// the current kind
		vm.defineFunction("G_UsePowerUp", [w](ScriptMachine& m) { m.setReturn(w->usePowerUp(selfPlayer(*w, m)) ? 1.0f : 0.0f); });
		vm.defineFunction("G_SetPowerUpCount", [w](ScriptMachine& m) { setItemCount(*w, m, POWER_UPS, POWER_UP_KINDS); });
		vm.defineFunction("G_AddMissiles", [w](ScriptMachine& m) { addItems(*w, m, MISSILES, MISSILE, MISSILE_KINDS); });
		vm.defineFunction("G_GetMissiles", [w](ScriptMachine& m) { returnInt(*w, m, MISSILE); });		// the current kind
		vm.defineFunction("G_UseMissile", [w](ScriptMachine& m) { m.setReturn(w->useMissile(selfPlayer(*w, m)) ? 1.0f : 0.0f); });
		vm.defineFunction("G_GetUpgrade", [w](ScriptMachine& m)
			{
				const int32 kind = scriptTruncate(m.argumentFloat(0));
				m.setReturn((kind >= 0 && kind < w->upgradeKinds())
					? float(recordInt(*w, w->playerRecord(selfPlayer(*w, m)) + UPGRADES + uint32(kind) * 4)) : 0.0f);
			});
		vm.defineFunction("G_SetUpgrade", [w](ScriptMachine& m)
			{
				const int32 kind = scriptTruncate(m.argumentFloat(0));
				if (kind >= 0 && kind < w->upgradeKinds())
					recordInt(*w, w->playerRecord(selfPlayer(*w, m)) + UPGRADES + uint32(kind) * 4) = scriptTruncate(m.argumentFloat(1));
			});

		vm.defineFunction("PlayerFreezeHealth", [w](ScriptMachine& m)		// a count: + 1 for non-zero, - 1 for 0
			{ recordInt(*w, w->playerRecord(selfPlayer(*w, m)) + FREEZE_HEALTH) += (m.argumentFloat(0) != 0.0f) ? 1 : -1; });
		vm.defineFunction("PlayerDisableAction", [w](ScriptMachine& m)		// disabling clears p_action
			{
				const uint32 record = w->playerRecord(selfPlayer(*w, m));
				const bool disable = m.argumentFloat(0) != 0.0f;
				w->machine().memory().at(record + ACTIONS_DISABLED) = disable ? 1 : 0;
				if (disable)
					w->machine().memory().setFloat(record + ACTION, 0.0f);
			});
		vm.defineFunction("GetPlayerAccel", [w](ScriptMachine& m)		// (v): for a player's helicopter, its movement input
			{
				ScriptMemory& memory = m.memory();
				for (int player = 0; player < 2; ++player)
				{
					if (!isHelicopter(*w, m.self(), player))
						continue;
					for (uint32 i = 0; i < 3; ++i)
						memory.at(m.argument(0) + i * 4) = memory.at(w->playerRecord(player) + ACCELERATION + i * 4);
				}
			});
		vm.defineFunction("RespawnPlayer", [w](ScriptMachine& m)		// for a player's helicopter: a new one (G_SpawnPlayer)
			{
				const uint32 self = m.self();
				for (int player = 0; player < 2; ++player)
				{
					if (isHelicopter(*w, self, player))
						w->spawnPlayer(player);
				}
			});
		vm.defineFunction("IsMultiplayer", [w](ScriptMachine& m) { m.setReturn(w->multiplayer() ? 1.0f : 0.0f); });
		vm.defineFunction("ShowTutorialHint", [w](ScriptMachine& m) { w->showHint(m.string(m.argument(0))); });	// (0x4218b0)
		vm.defineFunction("IsPlayerInGame", [w](ScriptMachine& m)
			{ m.setReturn((nullptr != w->playerEntity(scriptTruncate(m.argumentFloat(0)))) ? 1.0f : 0.0f); });
		vm.defineFunction("GetMapPosOfs", [w](ScriptMachine& m) { m.setReturn(w->cameraOffset()); });
		vm.defineFunction("GetPlayersDistance", [w](ScriptMachine& m)	// in multiplayer with both in the game: y apart, else -1
			{
				ScriptMemory& memory = m.memory();
				const Entity* one = w->playerEntity(0);
				const Entity* two = w->playerEntity(1);
				float distance = -1.0f;
				if (w->multiplayer() && nullptr != one && nullptr != two && !(memory.getFloat(w->playerRecord(0) + LIVES) < 0.0f)
					&& !(memory.getFloat(w->playerRecord(1) + LIVES) < 0.0f))
				{
					const float y1 = w->get(*one, Field::POSITION + 1), y2 = w->get(*two, Field::POSITION + 1);
					if (m.self() == one->mBlock)
						distance = y1 - y2;
					else if (m.self() == two->mBlock)
						distance = y2 - y1;
				}
				m.setReturn(distance);
			});
	}

}
