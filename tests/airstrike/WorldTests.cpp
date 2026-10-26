/*
*	The world: map objects spawned as the camera scrolls, the waiting / active / leaving states and the activation zone,
*	removal and the pool, damage and the death item, attachments carried by their parent; the players' items, their
*	input and the game over; the camera keeping the helicopter in view, its shake; the level's end.
*/

#include "framework/Test.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/game/World.h"
#include "airstrike/script/ScriptDisassembler.h"

#include <bit>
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
			"heli { type TYPE_MODEL player health 500 }\n"
			"bullet { type TYPE_SPRITE flag FL_TEMPORARY damage 10 }\n"
			"flash { type TYPE_SPRITE flag FL_TEMPORARY }\n"
			"pickup { type TYPE_MODEL item touch TOUCH_PLAYER }\n"
			"score_num { type TYPE_SPRITE flag FL_TEMPORARY }\n"
			"wavegun_hit { type TYPE_SPRITE flag FL_TEMPORARY }\n", warnings);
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

	// Runs one built-in as `self` would from its script: arguments in s0 …, strings from the caller's pool; a latent
	// call (CallWait) reports whether it's done
	struct Call
	{
		World& mWorld;
		std::string mStrings;

		bool operator()(const Entity& self, const char* name, std::vector<uint32> arguments)
		{
			ScriptMachine& vm = mWorld.machine();
			ScriptFile file;
			file.mVersion = RCSL_VERSION;
			file.mSlotCount = 20;
			file.mEntries[size_t(ScriptEvent::Main)] = 0;
			file.mCode = { { uint8(ScriptOpcode::CallWait), 0, { -1, 19, 0 } },		// done: stops past it, before the end
				{ uint8(ScriptOpcode::Move), SCRIPT_FLAG_B_IMMEDIATE, { 18, 0, 0 } }, { uint8(ScriptOpcode::End), 0, { 0, 0, 0 } } };
			file.mFunctions = { name };
			file.mStrings.assign(mStrings.begin(), mStrings.end());
			ScriptThread thread = vm.createThread(vm.loadScript(std::move(file), std::string(name) + ".scr"));
			for (size_t i = 0; i < arguments.size(); ++i)
				vm.memory().at(thread.mSlots + uint32(i) * 4) = arguments[i];
			vm.run(thread, ScriptEvent::Main, self.mBlock, self.mPlayer);
			const bool done = thread.mIp != 0;
			vm.freeThread(thread);
			return done;
		}
	};

	uint32 bits(float value)	{ return std::bit_cast<uint32>(value); }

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
	auto it = world.entities().begin();
	HANATOKA_CHECK_EQUAL(world.get(**std::next(it, 3), Field::POSITION + 1), 380.0f);

	// Player 1's hit: the tank's score (155 → 150) to p_scores, and its digits 12 apart, centred on x 220, 8 above
	HANATOKA_CHECK_EQUAL(world.machine().memory().getFloat(world.playerRecord(0) + PlayerRecord::SCORES), 150.0f);
	HANATOKA_CHECK_EQUAL(countType(world, level.mObjects.find("score_num")), 3);
	const float digits[3][2] = { { 0.0f, 232.0f }, { 5.0f, 220.0f }, { 1.0f, 208.0f } };	// newest first
	for (const auto& [frame, x] : digits)
	{
		HANATOKA_CHECK_EQUAL(world.get(**it, Field::FRAME), frame);
		HANATOKA_CHECK_EQUAL(world.get(**it, Field::POSITION), x);
		HANATOKA_CHECK_EQUAL(world.get(**it, Field::POSITION + 2), world.get(e, Field::POSITION + 2) + 8.0f);
		++it;
	}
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
	world.newGame(0, { 1, 0, 2, 0, 0, 0, 0, 0, 0 });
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
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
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
	world.setCursorOffset(3.0f, -4.0f);												// a key held: the mouse ignored
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK(std::fabs(memory.getFloat(accel) + 0.70710678f) < 1e-6f);
	world.setPlayerAction(0, 0);													// none: the cursor's offset at length 2
	world.setCursorOffset(3.0f, -4.0f);
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK(std::fabs(memory.getFloat(accel) - 1.2f) < 1e-6f);
	HANATOKA_CHECK(std::fabs(memory.getFloat(accel + 4) + 1.6f) < 1e-6f);
	world.runFrame(1.0f / 60.0f);													// used once (back at the centre)
	HANATOKA_CHECK_EQUAL(memory.getFloat(accel), 0.0f);
	memory.at(world.playerRecord(0) + PlayerRecord::ACTIONS_DISABLED) = 1;
	world.setCursorOffset(3.0f, -4.0f);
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

HANATOKA_TEST(world_airstrike3d_mouse_sets_the_direction_bits)
{
	// AirStrike 3D's mouse control (0x40b550): the cursor (the mouse over the image) against the helicopter's window
	// rectangle's centre (y up from the bottom), 20 past it: right sets RIGHT, left LEFT, above AHEAD; within: none
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3D);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	world.setScreenSize(800, 600);
	Entity& heli = *world.playerEntity(0);
	const auto frame = [&](float x, float y)
	{
		heli.mScreenMin = { 380.0f, 180.0f, 0.0f };		// (the centre (400, 200) up: 400 from the top)
		heli.mScreenMax = { 420.0f, 220.0f, 0.0f };
		world.setCursor(x, y);
		world.runFrame(1.0f / 60.0f);
		return uint32(world.machine().memory().getFloat(world.playerRecord(0) + PlayerRecord::ACTION));
	};
	HANATOKA_CHECK_EQUAL(frame(430.0f, 400.0f), PlayerAction::RIGHT);
	HANATOKA_CHECK_EQUAL(frame(385.0f, 375.0f), PlayerAction::AHEAD);
	HANATOKA_CHECK_EQUAL(frame(375.0f, 400.0f), PlayerAction::LEFT);
	HANATOKA_CHECK_EQUAL(frame(400.0f, 400.0f), 0u);								// within
}

HANATOKA_TEST(world_mouse_movement_swapped)
{
	// (Hanatoka's Mouse Movement) the sequels steering with the cursor: the bits as AirStrike 3D's, the motion unused;
	// AirStrike 3D with the sequels' motion: its velocity + 2000 a second along it, the cursor not drawn
	Level level;
	World sequel(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	sequel.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	sequel.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	sequel.setScreenSize(800, 600);
	sequel.setCursorSteering(true);
	Entity& heli = *sequel.playerEntity(0);
	heli.mScreenMin = { 380.0f, 180.0f, 0.0f };
	heli.mScreenMax = { 420.0f, 220.0f, 0.0f };
	sequel.setCursor(430.0f, 400.0f);
	sequel.setCursorOffset(0.0f, 5.0f);
	sequel.runFrame(1.0f / 60.0f);
	const uint32 accel = sequel.playerRecord(0) + PlayerRecord::ACCELERATION;
	HANATOKA_CHECK_EQUAL(sequel.machine().memory().getFloat(accel), 1.0f);
	HANATOKA_CHECK_EQUAL(sequel.machine().memory().getFloat(accel + 4), 0.0f);

	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3D);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	world.setCursorSteering(false);
	world.setCursor(430.0f, 400.0f);
	float x = 0.0f, y = 0.0f;
	HANATOKA_CHECK(!world.cursor2D(x, y));
	Entity& heli3d = *world.playerEntity(0);
	world.setCursorOffset(3.0f, 4.0f);
	world.runFrame(0.1f);
	HANATOKA_CHECK(world.get(heli3d, Field::VELOCITY) > 0.0f);
	HANATOKA_CHECK(world.get(heli3d, Field::VELOCITY + 1) > world.get(heli3d, Field::VELOCITY));
}

HANATOKA_TEST(world_airstrike3d_analog_movement)
{
	// (Hanatoka's Analog Movement) a gamepad's stick sets AirStrike 3D's helicopter's velocity per axis toward 150 × the
	// stick at 670 a second, the script's decay (330 a second) added ahead; its bits stay clear; off: nothing
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3D);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	world.setMousePlayer(-1);
	Entity& heli = *world.playerEntity(0);
	world.setPadMove(0, 0.6f, -0.8f);
	world.runFrame(0.1f);
	HANATOKA_CHECK_EQUAL(world.get(heli, Field::VELOCITY), 0.0f);
	world.setAnalogMovement(true);
	world.runFrame(0.1f);
	HANATOKA_CHECK(std::fabs(world.get(heli, Field::VELOCITY) - 100.0f) < 0.01f);			// 67 + 33
	HANATOKA_CHECK(std::fabs(world.get(heli, Field::VELOCITY + 1) + 100.0f) < 0.01f);
	world.set(heli, Field::VELOCITY, 90.0f);												// the target 90: held there
	world.runFrame(0.1f);
	HANATOKA_CHECK(std::fabs(world.get(heli, Field::VELOCITY) - 123.0f) < 0.01f);
	HANATOKA_CHECK_EQUAL(uint32(world.machine().memory().getFloat(world.playerRecord(0) + PlayerRecord::ACTION)), 0u);
}

HANATOKA_TEST(world_airstrike3d_next_level_resets_the_weapons)
{
	// AirStrike 3D's G_NewGame (0x408b50) at every level: the 20 slots cleared, the first at 1, p_weapon 0; the sequels
	// carry their upgrades to the next level
	for (const EngineVersion version : { EngineVersion::AirStrike3D, EngineVersion::AirStrike3DII })
	{
		Level level;
		World world(level.mFiles, level.mObjects, version);
		world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
		world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
		ScriptMemory& memory = world.machine().memory();
		const uint32 slots = world.playerRecord(0) + PlayerRecord::UPGRADES;
		memory.at(slots + 8 * 4) = 2;
		memory.setFloat(world.playerRecord(0) + PlayerRecord::WEAPON, 8.0f);
		world.carryOver(1);
		const bool reset = version == EngineVersion::AirStrike3D;
		HANATOKA_CHECK_EQUAL(memory.at(slots + 8 * 4), reset ? 0u : 2u);
		HANATOKA_CHECK_EQUAL(memory.at(slots), 1u);
		HANATOKA_CHECK_EQUAL(memory.getFloat(world.playerRecord(0) + PlayerRecord::WEAPON), reset ? 0.0f : 8.0f);
	}
	HANATOKA_CHECK_EQUAL(PlayerRecord::UPGRADES + PlayerRecord::UPGRADE_SLOTS * 4, PlayerRecord::BYTES);
}

HANATOKA_TEST(world_rotate_to_turns_at_the_turn_speed)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.startLevel(level.mLevel, level.mMap, level.mTerrain);
	Entity& turret = *world.spawnEntity(level.mObjects.find("tank"), { 100.0f, 100.0f, 0.0f });
	const Entity& target = *world.spawnEntity(level.mObjects.find("star"), { 200.0f, 100.0f, 0.0f });
	world.set(turret, Field::TURN_SPEED, 90.0f);
	world.machine().setFrameTime(0.5f);
	Call call { world, {} };

	// +x from a yaw of 0 is -90 in the entity's own axes: two steps of 45, the second landing on it, then done
	HANATOKA_CHECK(!call(turret, "RotateTo", { target.mBlock, bits(1.0f) }));
	HANATOKA_CHECK_EQUAL(world.get(turret, Field::ANGLES + 2), -45.0f);
	world.think(turret, false);											// the axes from the new angles
	HANATOKA_CHECK(!call(turret, "RotateTo", { target.mBlock, bits(1.0f) }));
	HANATOKA_CHECK(std::fabs(world.get(turret, Field::ANGLES + 2) + 90.0f) < 1e-3f);
	world.think(turret, false);
	HANATOKA_CHECK(call(turret, "RotateTo", { target.mBlock, bits(1.0f) }));
	HANATOKA_CHECK(!call(turret, "RotateTo", { target.mBlock, bits(5.0f) }));	// another flag: never done
	HANATOKA_CHECK(!call(turret, "RotateTo", { 0, bits(1.0f) }));				// no target: not done

	// RotateToClamp (target, flags, max, min): the yaw kept within -30 … 30
	world.set(turret, Field::ANGLES + 2, 0.0f);
	world.think(turret, false);
	call(turret, "RotateToClamp", { target.mBlock, bits(1.0f), bits(30.0f), bits(-30.0f) });
	HANATOKA_CHECK_EQUAL(world.get(turret, Field::ANGLES + 2), -30.0f);
}

HANATOKA_TEST(world_shoot_fires_the_missile_and_the_flash)
{
	Level level;
	std::vector<std::string> warnings;
	WeaponTable weapons;
	weapons.parse("t.wpn", "gun { missile \"bullet\" flash \"flash\" speed 100 }", level.mObjects, warnings);
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.setWeapons(weapons);
	world.startLevel(level.mLevel, level.mMap, level.mTerrain);
	Entity& tank = *world.spawnEntity(level.mObjects.find("tank"), { 100.0f, 300.0f, 5.0f });
	world.think(tank, false);											// its world position
	ScriptMemory& memory = world.machine().memory();
	const uint32 direction = memory.allocate(3);
	memory.setFloat(direction, 0.0f);
	memory.setFloat(direction + 4, -3.0f);
	memory.setFloat(direction + 8, 0.0f);
	Call call { world, std::string("gun\0origin\0", 11) };				// strings at 0 and 4

	tank.mFlags &= ~EntityFlags::IN_VIEW;
	call(tank, "Shoot", { 0, 4, direction });
	HANATOKA_CHECK_EQUAL(countType(world, level.mObjects.find("bullet")), 0);		// only while in view
	tank.mFlags |= EntityFlags::IN_VIEW;
	call(tank, "Shoot", { 0, 4, direction });
	const int bullet = level.mObjects.find("bullet");
	HANATOKA_CHECK_EQUAL(countType(world, bullet), 1);
	const Entity* shot = nullptr;
	const Entity* flash = nullptr;
	for (const Entity* e : world.entities())
	{
		shot = (e->mType == bullet) ? e : shot;
		flash = (e->mType == level.mObjects.find("flash")) ? e : flash;
	}
	HANATOKA_CHECK_EQUAL(world.get(*shot, Field::SIDE), 4.0f);
	HANATOKA_CHECK_EQUAL(world.get(*shot, Field::POSITION + 1), 300.0f);		// the muzzle (no model: its origin)
	HANATOKA_CHECK_EQUAL(world.get(*shot, Field::VELOCITY + 1), -100.0f);		// normalised × the speed
	HANATOKA_CHECK_EQUAL(world.get(*shot, Field::ANGLES + 2), 180.0f);			// -y: 270, less 90
	HANATOKA_CHECK_EQUAL(world.get(*shot, Field::DAMAGE), 8.0f);				// an enemy's: × 0.8 (difficulty 2)
	HANATOKA_CHECK(nullptr != flash && flash->mParent == &tank && flash->mRelative);
	HANATOKA_CHECK_EQUAL(tank.mAttachedCount, 1);

	call(tank, "Shoot", { 1, 4, direction });										// "un": no such weapon
	HANATOKA_CHECK_EQUAL(countType(world, bullet), 1);
}

HANATOKA_TEST(world_touch_is_decided_on_the_screen)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	Entity& helicopter = *world.playerEntity(0);
	world.setVector(helicopter, Field::POSITION, { 640.0f, 300.0f, 0.0f });

	// An item whose touch handler sets s16; with no model both are points on the screen
	Entity& item = *world.spawnEntity(level.mObjects.find("pickup"), { 640.0f, 300.0f, 0.0f });
	ScriptMachine& vm = world.machine();
	ScriptFile file;
	file.mVersion = RCSL_VERSION;
	file.mSlotCount = 20;
	file.mEntries[size_t(ScriptEvent::Touch)] = 0;
	file.mCode = { { uint8(ScriptOpcode::Move), SCRIPT_FLAG_B_IMMEDIATE, { 16, std::bit_cast<int32>(1.0f), 0 } },
		{ uint8(ScriptOpcode::End), 0, { 0, 0, 0 } } };
	item.mThread = vm.createThread(vm.loadScript(std::move(file), "touch.scr"));
	item.mHasThread = true;
	const uint32 touched = item.mThread.mSlots + 16 * 4;		// past s0 … s15, which handlers put back

	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK(item.mFlags & EntityFlags::IN_VIEW);
	HANATOKA_CHECK_EQUAL(vm.memory().getFloat(touched), 1.0f);

	// Off the window (behind the camera): not in view, no touch
	vm.memory().setFloat(touched, 0.0f);
	world.setVector(item, Field::POSITION, { 640.0f, -400.0f, 0.0f });
	world.setVector(helicopter, Field::POSITION, { 640.0f, -400.0f, 0.0f });
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK(!(item.mFlags & EntityFlags::IN_VIEW));
	HANATOKA_CHECK_EQUAL(vm.memory().getFloat(touched), 0.0f);
}

HANATOKA_TEST(world_lightning_strikes_enemies_in_view_within_the_radius)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	Entity& helicopter = *world.playerEntity(0);
	world.setVector(helicopter, Field::POSITION, { 640.0f, 300.0f, 0.0f });
	const int tank = level.mObjects.find("tank");
	Entity& near = *world.spawnEntity(tank, { 640.0f, 380.0f, 0.0f });		// 80 away in y
	Entity& far = *world.spawnEntity(tank, { 760.0f, 380.0f, 0.0f });		// 144 away
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK(near.mFlags & EntityFlags::IN_VIEW);
	HANATOKA_CHECK(far.mFlags & EntityFlags::IN_VIEW);

	world.set(helicopter, Field::DAMAGE, 60.0f);
	const float health = world.get(near, Field::HEALTH);
	near.mEffectTimer = 0.25f;
	world.lightning(helicopter, 100.0f);
	HANATOKA_CHECK_EQUAL(world.beams().size(), size_t(1));
	HANATOKA_CHECK_EQUAL(world.beams()[0].mFrom[1], 300.0f);
	HANATOKA_CHECK_EQUAL(world.beams()[0].mTo[1], 380.0f);
	// 60 × 1/60 × g_damage_factor
	HANATOKA_CHECK(std::fabs(health - world.get(near, Field::HEALTH) - world.damageFactor()) < 1e-4f);
	HANATOKA_CHECK_EQUAL(world.get(far, Field::HEALTH), health);
	HANATOKA_CHECK_EQUAL(near.mEffectTimer, 0.0f);			// its hit effect spawned
	HANATOKA_CHECK_EQUAL(countType(world, level.mObjects.find("wavegun_hit")), 1);

	// Only x and y count: high above, still within the radius
	world.setVector(far, Field::POSITION, { 700.0f, 300.0f, 0.0f });
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK(world.beams().empty());					// a frame's
	world.setVector(far, Field::POSITION, { 700.0f, 300.0f, 40.0f });
	world.lightning(helicopter, 100.0f);
	HANATOKA_CHECK_EQUAL(world.beams().size(), size_t(2));
}

HANATOKA_TEST(world_camera_keeps_the_helicopter_in_view_and_shakes)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	Entity& heli = *world.playerEntity(0);
	ScriptMemory& memory = world.machine().memory();

	// Far left: x onto the left plane + 10 of the view the frame before, at the helicopter's y and z
	world.set(heli, Field::POSITION, -500.0f);
	Vector3 expected = world.getVector(heli, Field::POSITION);
	keepInView(world.view(), expected, 10.0f);
	HANATOKA_CHECK(expected[0] > -500.0f && expected[0] < 640.0f);
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK_EQUAL(world.get(heli, Field::POSITION), expected[0]);
	Vector3 inside = { 640.0f, world.get(heli, Field::POSITION + 1), world.get(heli, Field::POSITION + 2) };
	keepInView(world.view(), inside, 10.0f);
	HANATOKA_CHECK_EQUAL(inside[0], 640.0f);									// the middle stays

	// CameraQuake(2): yaw 2a·e^-2t·sin 24t, roll a·e^-2t·sin 12t, fov 60 + a·e^-2t·sin 18t, for 3 seconds
	Call call{ world };
	call(heli, "CameraQuake", { bits(2.0f) });
	world.runFrame(1.0f / 60.0f);												// t = 0
	HANATOKA_CHECK_EQUAL(world.view().mSettings.mAngles[1], 0.0f);
	HANATOKA_CHECK_EQUAL(world.view().mSettings.mFieldOfView, 60.0f);
	world.runFrame(1.0f / 60.0f);												// t = 1/60
	const double t = 1.0 / 60.0, decay = std::exp(-2.0 * t);
	HANATOKA_CHECK(std::fabs(world.view().mSettings.mAngles[1] - 4.0 * decay * std::sin(24.0 * t)) < 1e-5);
	HANATOKA_CHECK(std::fabs(world.view().mSettings.mAngles[2] - 2.0 * decay * std::sin(12.0 * t)) < 1e-5);
	HANATOKA_CHECK(std::fabs(world.view().mSettings.mFieldOfView - (60.0 + 2.0 * decay * std::sin(18.0 * t))) < 1e-4);
	HANATOKA_CHECK_EQUAL(world.view().mSettings.mAngles[0], -45.0f);
	runSeconds(world, 3.0f);
	HANATOKA_CHECK_EQUAL(world.view().mSettings.mAngles[1], 0.0f);
	HANATOKA_CHECK_EQUAL(world.view().mSettings.mFieldOfView, 60.0f);
	HANATOKA_CHECK_EQUAL(memory.getFloat(world.playerRecord(0) + PlayerRecord::LIVES), 2.0f);
}

HANATOKA_TEST(world_intermission_camera_from_the_level_record_and_no_players)
{
	Level level;
	level.mLevel.mIntermission = true;
	level.mLevel.mIntermissionValues = { 500.0f, 300.0f, 200.0f, -30.0f, 10.0f, 5.0f };
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	HANATOKA_CHECK(nullptr == world.playerEntity(0));

	// Pitch + sin(t / 2) / 2, yaw as given, roll + 1.4 sin(3t / 4), fov 60; no scroll
	const float mapPos = world.mapPosition();
	runSeconds(world, 2.0f);
	const double t = double(world.clock());
	const ViewSettings& view = world.view().mSettings;
	HANATOKA_CHECK_EQUAL(view.mPosition[0], 500.0f);
	HANATOKA_CHECK_EQUAL(view.mPosition[1], 300.0f);
	HANATOKA_CHECK_EQUAL(view.mPosition[2], 200.0f);
	HANATOKA_CHECK(std::fabs(view.mAngles[0] - (std::sin(t * 0.5) * 0.5 - 30.0)) < 1e-4);
	HANATOKA_CHECK_EQUAL(view.mAngles[1], 10.0f);
	HANATOKA_CHECK(std::fabs(view.mAngles[2] - (std::sin(t * 0.75) * 1.4 + 5.0)) < 1e-4);
	HANATOKA_CHECK_EQUAL(view.mFieldOfView, 60.0f);
	HANATOKA_CHECK_EQUAL(world.mapPosition(), mapPos);
	HANATOKA_CHECK(!world.gameOver());
}

HANATOKA_TEST(world_end_level_keeps_the_players_totals_for_the_next)
{
	Level level;
	level.mMap.mObjects = { makeObject(level.mObjects.find("tank"), 5, 26) };	// past the first view: its score counts
	level.mMap.mStarCount = 4;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	runSeconds(world, 1.0f);
	ScriptMemory& memory = world.machine().memory();
	const uint32 record = world.playerRecord(0);
	memory.setFloat(record + PlayerRecord::SCORES, 75.0f);						// of the level's 150
	memory.setFloat(record + PlayerRecord::STARS, 1.0f);						// of 4

	Call call{ world };
	call(*world.playerEntity(0), "EndLevel", {});
	HANATOKA_CHECK(world.levelEnded());
	HANATOKA_CHECK_EQUAL(world.nextLevel(), 1);
	const float stopped = world.mapPosition();
	world.runFrame(1.0f / 60.0f);
	HANATOKA_CHECK_EQUAL(world.mapPosition(), stopped);

	// The next level carries on: lives, the score added up, the rating (75 / 150 × 0.5 + 1 / 4)
	world.newGame(1, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	HANATOKA_CHECK_EQUAL(memory.getFloat(record + PlayerRecord::SAVED_LIVES), 2.0f);
	HANATOKA_CHECK_EQUAL(int32(memory.at(record + PlayerRecord::SAVED_SCORE)), 75);
	HANATOKA_CHECK_EQUAL(memory.getFloat(record + PlayerRecord::SAVED_RATING), 0.5f);
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	HANATOKA_CHECK(!world.levelEnded());

	// Any other start level: a new game
	world.newGame(3, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	HANATOKA_CHECK_EQUAL(int32(memory.at(record + PlayerRecord::SAVED_SCORE)), 0);
	HANATOKA_CHECK_EQUAL(memory.getFloat(record + PlayerRecord::SAVED_RATING), 0.0f);
	HANATOKA_CHECK_EQUAL(world.nextLevel(), -1);
}

HANATOKA_TEST(world_keys_set_and_clear_their_bits_unless_actions_are_disabled)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.newGame(0, { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
	world.startLevel(level.mLevel, level.mMap, level.mTerrain, { "heli" });
	ScriptMemory& memory = world.machine().memory();
	const uint32 action = world.playerRecord(0) + PlayerRecord::ACTION;

	world.keyAction(0, PlayerAction::FIRE, true);
	world.keyAction(0, PlayerAction::AHEAD, true);
	HANATOKA_CHECK_EQUAL(memory.getFloat(action), float(PlayerAction::FIRE | PlayerAction::AHEAD));
	world.keyAction(0, PlayerAction::FIRE, false);
	HANATOKA_CHECK_EQUAL(memory.getFloat(action), float(PlayerAction::AHEAD));
	memory.at(world.playerRecord(0) + PlayerRecord::ACTIONS_DISABLED) = 1;			// neither down nor up
	world.keyAction(0, PlayerAction::MISSILE, true);
	world.keyAction(0, PlayerAction::AHEAD, false);
	HANATOKA_CHECK_EQUAL(memory.getFloat(action), float(PlayerAction::AHEAD));
}

HANATOKA_TEST(world_trace_line_finds_and_damages_on_the_screen)
{
	Level level;
	World world(level.mFiles, level.mObjects, EngineVersion::AirStrike3DII);
	world.startLevel(level.mLevel, level.mMap, level.mTerrain);
	Entity& tank = *world.spawnEntity(level.mObjects.find("tank"), { 100.0f, 300.0f, 0.0f });
	Entity& caster = *world.spawnEntity(level.mObjects.find("star"), { 100.0f, 100.0f, 0.0f });
	tank.mFlags |= EntityFlags::IN_VIEW;
	tank.mScreenMin = { -1e6f, -1e6f, 0.0f };		// any segment meets it
	tank.mScreenMax = { 1e6f, 1e6f, 0.0f };
	const Vector3 from = { 100.0f, 100.0f, 0.0f }, to = { 100.0f, 500.0f, 0.0f };

	// The sequels: no bits, nothing; enemies (side 2) found, not as civilians; with no health, missed
	HANATOKA_CHECK_EQUAL(world.traceLine(from, to, 0), 0u);
	HANATOKA_CHECK_EQUAL(world.traceLine(from, to, TouchFlags::ENEMIES), tank.mBlock);
	HANATOKA_CHECK_EQUAL(world.traceLine(from, to, TouchFlags::CIVILIAN), 0u);

	// Damage by the caster's touch bits, no factor
	const float health = world.get(tank, Field::HEALTH);
	caster.mTouch = TouchFlags::ENEMIES;
	world.traceLineDamage(caster, from, to, 3.0f);
	HANATOKA_CHECK_EQUAL(world.get(tank, Field::HEALTH), health - 3.0f);
	caster.mTouch = TouchFlags::CIVILIAN;
	world.traceLineDamage(caster, from, to, 3.0f);
	HANATOKA_CHECK_EQUAL(world.get(tank, Field::HEALTH), health - 3.0f);

	world.set(tank, Field::HEALTH, 0.0f);
	HANATOKA_CHECK_EQUAL(world.traceLine(from, to, TouchFlags::ENEMIES), 0u);

	// PlaceLight: a point light this frame, 32 at most
	for (int i = 0; i < 40; ++i)
		world.placeLight(from, { 1.0f, 0.5f, 0.0f }, 80.0f);
	HANATOKA_CHECK_EQUAL(world.lights().size(), size_t(32));
	HANATOKA_CHECK(!world.lights().front().mSpot && world.lights().front().mRadius == 80.0f);
}
