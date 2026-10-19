/*
*	The world: map objects spawned as the camera scrolls, the waiting / active / leaving states and the activation zone,
*	removal and the pool, damage and the death item, attachments carried by their parent; the players' items, their
*	input and the game over.
*/

#include "framework/Test.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/game/World.h"

#include <cmath>


using namespace hanatoka::airstrike;

namespace
{
	ObjectTable makeObjects()
	{
		ObjectTable table;
		std::vector<std::string> warnings;
		table.parse("test.obj",
			"tank { type TYPE_MODEL enemy health 10 score 155 }\n"
			"star { type TYPE_MODEL item }\n"
			"smoke { type TYPE_SPRITE flag FL_TEMPORARY }\n"
			"heli { type TYPE_MODEL player }\n", warnings);
		return table;
	}

	MapObject makeObject(int type, uint16 x, uint16 y, int item = 0)
	{
		MapObject object;
		object.mType = uint16(type);
		object.mX = x;
		object.mY = y;
		object.mDirection = 3;
		object.mItem = item;
		return object;
	}

	struct Level
	{
		ObjectTable mObjects = makeObjects();
		LevelDef mLevel;
		LevelMap mMap;
		Terrain mTerrain;
		FileSystem mFiles;			// nothing mounted: no scripts or models are read

		Level()
		{
			mLevel.mHeightMin = -100.0f;
			mMap.mWidth = 32;
			mMap.mLength = 64;
			mMap.mHeights.assign(size_t(32) * 64, 0);
			mMap.mTiles.resize(size_t(32) * 64);
		}
	};

	int countType(World& world, int type)
	{
		int count = 0;
		for (const Entity* e : world.entities())
			count += (e->mType == type) ? 1 : 0;
		return count;
	}

	void runSeconds(World& world, float seconds)
	{
		for (int frame = 0; frame < int(seconds * 60.0f); ++frame)
			world.runFrame(1.0f / 60.0f);
	}
}

HANATOKA_TEST(world_spawns_map_objects_as_it_scrolls)
{
	Level level;
	const int tank = level.mObjects.find("tank");
	level.mMap.mObjects = { makeObject(tank, 5, 10), makeObject(tank, 5, 40) };
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.startLevel(level.mLevel, level.mMap, level.mTerrain);

	// Row 10 is within the far edge (32 + 1000 = 1032, row 25.8): spawned at (x × 40 + 20, y × 40 - 20), yaw 3 × 30
	HANATOKA_CHECK_EQUAL(countType(world, tank), 1);
	const Entity& first = *world.entities().front();
	HANATOKA_CHECK_EQUAL(world.get(first, Field::POSITION), 220.0f);
	HANATOKA_CHECK_EQUAL(world.get(first, Field::POSITION + 1), 380.0f);
	HANATOKA_CHECK_EQUAL(world.get(first, Field::ANGLES + 2), 90.0f);
	HANATOKA_CHECK_EQUAL(world.get(first, Field::SCORE), 150.0f);			// truncated to tens
	HANATOKA_CHECK(first.mState == EntityState::Active);					// in the zone at once (first think)
	HANATOKA_CHECK_EQUAL(world.levelEnemies(), 0);							// the first view's aren't counted

	// The back edge passes viewNear + 80 at g_map_pos 364: leaving; behind viewNear at 444: removed, then freed
	runSeconds(world, 8.5f);
	HANATOKA_CHECK(first.mState == EntityState::Leaving);
	runSeconds(world, 2.0f);
	HANATOKA_CHECK_EQUAL(countType(world, tank), 0);

	// Row 40 comes within the far edge at g_map_pos 600
	runSeconds(world, 3.5f);
	HANATOKA_CHECK(world.mapPosition() > 600.0f);
	HANATOKA_CHECK_EQUAL(countType(world, tank), 1);
	HANATOKA_CHECK_EQUAL(world.levelEnemies(), 1);
}

HANATOKA_TEST(world_damage_kills_and_drops_the_item)
{
	Level level;
	const int tank = level.mObjects.find("tank");
	const int star = level.mObjects.find("star");
	level.mMap.mObjects = { makeObject(tank, 5, 10, star) };
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.startLevel(level.mLevel, level.mMap, level.mTerrain);
	Entity& e = *world.entities().front();

	world.damage(e, 4.0f, 0);												// health 10 × 0.75 (difficulty 2)
	HANATOKA_CHECK_EQUAL(world.get(e, Field::HEALTH), 3.5f);
	HANATOKA_CHECK_EQUAL(world.get(e, Field::DEAD), 0.0f);
	e.mFlags |= EntityFlags::INVULNERABLE;
	world.damage(e, 100.0f, 0);
	HANATOKA_CHECK_EQUAL(world.get(e, Field::HEALTH), 3.5f);
	e.mFlags &= ~EntityFlags::INVULNERABLE;
	world.damage(e, 10.0f, 0);
	HANATOKA_CHECK_EQUAL(world.get(e, Field::DEAD), 1.0f);
	HANATOKA_CHECK_EQUAL(countType(world, star), 1);						// at the tank's position
	HANATOKA_CHECK_EQUAL(world.get(*world.entities().front(), Field::POSITION + 1), 380.0f);
	world.damage(e, 10.0f, 0);												// dead: nothing more
	HANATOKA_CHECK_EQUAL(countType(world, star), 1);
}

HANATOKA_TEST(world_temporary_objects_never_wait_and_the_pool_is_reused)
{
	Level level;
	const int smoke = level.mObjects.find("smoke");
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.startLevel(level.mLevel, level.mMap, level.mTerrain);

	Entity* e = world.spawnEntity(smoke, { 100.0f, 10.0f, 0.0f });
	HANATOKA_CHECK(nullptr != e);
	const uint32 block = e->mBlock;
	HANATOKA_CHECK(world.findEntity(block) == e);
	world.remove(*e);
	world.runFrame(0.01f);												// freed
	HANATOKA_CHECK(world.findEntity(block) == nullptr);
	Entity* again = world.spawnEntity(smoke, { 100.0f, 10.0f, 0.0f });
	HANATOKA_CHECK_EQUAL(again->mBlock, block);							// the freed record first, as the original's list

	int made = 1;
	while (nullptr != world.spawnEntity(smoke, { 100.0f, 10.0f, 0.0f }))
		++made;
	HANATOKA_CHECK_EQUAL(made, int(ENTITY_POOL_SIZE));					// a full pool: the spawn fails
}

HANATOKA_TEST(world_players_cycle_their_items_as_the_original)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame({ 1, 0, 2, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	ScriptMemory& memory = world.machine().memory();
	const uint32 record = world.playerRecord(0);
	HANATOKA_CHECK(nullptr != world.playerEntity(0));
	HANATOKA_CHECK_EQUAL(memory.getFloat(record + PlayerRecord::LIVES), 2.0f);
	HANATOKA_CHECK_EQUAL(memory.getFloat(record + PlayerRecord::WEAPON), 2.0f);		// the last upgrade owned

	// Weapons cycle through the owned upgrades, mod 9
	world.nextWeapon(0);
	HANATOKA_CHECK_EQUAL(memory.getFloat(record + PlayerRecord::WEAPON), 0.0f);

	// Power-ups: cycling never lands on 6, 7 or 9; the last one used moves on, then none
	auto powerUps = [&](int kind) -> uint32& { return memory.at(record + PlayerRecord::POWER_UPS + uint32(kind) * 4); };
	auto current = [&] { return int32(memory.at(record + PlayerRecord::POWER_UP)); };
	HANATOKA_CHECK_EQUAL(current(), -1);											// G_SpawnPlayer's reset
	powerUps(5) = 1;
	powerUps(6) = 3;
	powerUps(8) = 2;
	memory.at(record + PlayerRecord::POWER_UP) = 5;
	world.nextPowerUp(0);
	HANATOKA_CHECK_EQUAL(current(), 8);
	world.nextPowerUp(0);
	HANATOKA_CHECK_EQUAL(current(), 5);
	HANATOKA_CHECK(world.usePowerUp(0));											// the last 5: on to the next
	HANATOKA_CHECK_EQUAL(powerUps(5), 0u);
	HANATOKA_CHECK_EQUAL(current(), 8);
	HANATOKA_CHECK(world.usePowerUp(0));
	HANATOKA_CHECK(world.usePowerUp(0));
	HANATOKA_CHECK_EQUAL(current(), 6);												// past the wrap: 8 + 14 isn't skipped
	powerUps(6) = 1;
	HANATOKA_CHECK(world.usePowerUp(0));
	HANATOKA_CHECK_EQUAL(current(), -1);											// none left
	HANATOKA_CHECK(!world.usePowerUp(0));

	// A script's request (p_action 0x200) is done and cleared in the next frame
	powerUps(3) = 1;
	powerUps(6) = 1;
	memory.at(record + PlayerRecord::POWER_UP) = 6;
	world.setPlayerAction(0, PlayerAction::NEXT_POWER_UP | PlayerAction::AHEAD);
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK_EQUAL(current(), 3);
	HANATOKA_CHECK_EQUAL(memory.getFloat(record + PlayerRecord::ACTION), float(PlayerAction::AHEAD));
}

HANATOKA_TEST(world_players_input_and_game_over)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame({ 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	ScriptMemory& memory = world.machine().memory();
	const uint32 accel = world.playerRecord(0) + PlayerRecord::ACCELERATION;

	world.setPlayerAction(0, PlayerAction::AHEAD);
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK_EQUAL(memory.getFloat(accel), 0.0f);
	HANATOKA_CHECK_EQUAL(memory.getFloat(accel + 4), 1.0f);
	world.setPlayerAction(0, PlayerAction::LEFT | PlayerAction::BACK);				// a diagonal: length 1
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK(std::fabs(memory.getFloat(accel) + 0.70710678f) < 1e-6f);
	HANATOKA_CHECK(std::fabs(memory.getFloat(accel + 4) + 0.70710678f) < 1e-6f);
	memory.at(world.playerRecord(0) + PlayerRecord::ACTIONS_DISABLED) = 1;
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK_EQUAL(memory.getFloat(accel), 0.0f);

	HANATOKA_CHECK(!world.gameOver());
	memory.setFloat(world.playerRecord(0) + PlayerRecord::LIVES, -1.0f);
	const float before = world.mapPosition();
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK(world.gameOver());
	HANATOKA_CHECK(world.mapPosition() > before);									// that frame still scrolled
	const float stopped = world.mapPosition();
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK_EQUAL(world.mapPosition(), stopped);
}
