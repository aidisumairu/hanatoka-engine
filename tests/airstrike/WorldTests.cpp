/*
*	The world: map objects spawned as the camera scrolls, the waiting / active / leaving states and the activation zone,
*	removal and the pool, damage and the death item, attachments carried by their parent.
*/

#include "framework/Test.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/game/World.h"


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
			"smoke { type TYPE_SPRITE flag FL_TEMPORARY }\n", warnings);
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
	HANATOKA_CHECK_EQUAL(world.levelEnemies(), 1);

	// The back edge passes viewNear + 80 at g_map_pos 364: leaving; behind viewNear at 444: removed, then freed
	runSeconds(world, 8.5f);
	HANATOKA_CHECK(first.mState == EntityState::Leaving);
	runSeconds(world, 2.0f);
	HANATOKA_CHECK_EQUAL(countType(world, tank), 0);

	// Row 40 comes within the far edge at g_map_pos 600
	runSeconds(world, 3.5f);
	HANATOKA_CHECK(world.mapPosition() > 600.0f);
	HANATOKA_CHECK_EQUAL(countType(world, tank), 1);
	HANATOKA_CHECK_EQUAL(world.levelEnemies(), 2);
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

	world.damage(e, 4.0f, 0);
	HANATOKA_CHECK_EQUAL(world.get(e, Field::HEALTH), 6.0f);
	HANATOKA_CHECK_EQUAL(world.get(e, Field::DEAD), 0.0f);
	e.mFlags |= EntityFlags::INVULNERABLE;
	world.damage(e, 100.0f, 0);
	HANATOKA_CHECK_EQUAL(world.get(e, Field::HEALTH), 6.0f);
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
