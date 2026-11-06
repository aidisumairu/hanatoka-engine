/*
*	The objects: a map object's path there and back or round, the spline through its points, the list in drawing order
*	(by order, the last made first among equals; links ≥ 0 not made), the ticks running the types' functions, the frame
*	animation going round, the pool's 512.
*/

#include "framework/Test.h"
#include "pizzapanic/game/Objects.h"
#include "pizzapanic/formats/SettingsFile.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>


using namespace hanatoka;
using namespace hanatoka::pizzapanic;
using namespace hanatoka::test;


namespace
{
	bool near(float a, float b)		{ return std::abs(a - b) < 0.001f; }

	MapObject makeObject(const char* type, float x, float y)
	{
		MapObject object;
		object.mType = type;
		object.mX = x;
		object.mY = y;
		return object;
	}
}


HANATOKA_TEST(Objects_Path)
{
	MapObject object = makeObject("FirePost", 0.0f, 0.0f);
	object.mPoints = { { 10.0f, 0.0f }, { 20.0f, 0.0f } };

	// There and back: start, the points, back to the start (control points round it)
	ObjectPath path = buildPath(object);
	HANATOKA_CHECK_EQUAL(path.mSegments, 4);
	HANATOKA_CHECK_EQUAL(path.mPoints.size(), size_t(7));
	const float back[] = { 10.0f, 0.0f, 10.0f, 20.0f, 10.0f, 0.0f, 10.0f };
	for (size_t n = 0; n < 7; ++n)
		HANATOKA_CHECK(near(path.mPoints[n].mX, back[n]));
	HANATOKA_CHECK(near(path.mLength, 40.0f));

	// A loop: from the last point straight back to the start
	object.mValue3 = 1;
	path = buildPath(object);
	HANATOKA_CHECK_EQUAL(path.mSegments, 3);
	const float round[] = { 20.0f, 0.0f, 10.0f, 20.0f, 0.0f, 10.0f };
	for (size_t n = 0; n < 6; ++n)
		HANATOKA_CHECK(near(path.mPoints[n].mX, round[n]));
	HANATOKA_CHECK(near(path.mLength, 40.0f));

	HANATOKA_CHECK(buildPath(makeObject("Skater", 0.0f, 0.0f)).mSegments == 0);

	// The spline passes its middle points
	HANATOKA_CHECK(near(catmullRom(0.0f, 10.0f, 20.0f, 30.0f, 0.0f), 10.0f));
	HANATOKA_CHECK(near(catmullRom(0.0f, 10.0f, 20.0f, 30.0f, 1.0f), 20.0f));
	HANATOKA_CHECK(near(catmullRom(0.0f, 10.0f, 20.0f, 30.0f, 0.5f), 15.0f));
}

HANATOKA_TEST(Objects_World)
{
	MapFile map;
	map.mObjects.push_back(makeObject("Skater", 100.0f, 50.0f));
	map.mObjects.push_back(makeObject("LookingEyes", 300.0f, 100.0f));
	map.mObjects.push_back(makeObject("AnimDecor_Parrot", 0.0f, 0.0f));
	map.mObjects.push_back(makeObject("LookingEyes", 0.0f, 0.0f));
	map.mObjects.push_back(makeObject("Chili", 0.0f, 0.0f));
	map.mObjects.back().mLinks[1] = 0;						// not made
	ObjectWorld world;
	world.begin(map, false, 640, 480, [](const std::string&) { return nullptr; });

	// Parrot (order 40), eyes (75, the last made first), skater (200)
	const std::list<GameObject>& objects = world.getObjects();
	HANATOKA_CHECK_EQUAL(objects.size(), size_t(4));
	auto it = objects.begin();
	HANATOKA_CHECK(it->mType->mName == "AnimDecor_Parrot");
	const GameObject& parrot = *it;
	HANATOKA_CHECK((++it)->mMapObject == &map.mObjects[3]);
	const GameObject& eyes = *(++it);
	HANATOKA_CHECK(eyes.mMapObject == &map.mObjects[1]);
	HANATOKA_CHECK((++it)->mType->mName == "Skater");
	HANATOKA_CHECK(world.getPlayer() == &*it);

	// 34 ticks: the parrot's frame 42 + 34 × 0.03; the eyes look left and up at the skater, clamped (it falls, nothing
	// below: 0.02 faster a tick; the eyes, before it in the list, saw it after 33)
	for (int n = 0; n < 34; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(world.getTickCount(), 34u);
	HANATOKA_CHECK_EQUAL(int(parrot.mFrame), 43);
	const float fallen = 50.0f + 0.02f * 33.0f * 34.0f / 2.0f;
	HANATOKA_CHECK(near(eyes.mVars[0], -2.0f) && near(eyes.mVars[1], -1.0f) && near(eyes.mVars[2], (fallen - 100.0f) * 0.02f));
}

HANATOKA_TEST(Objects_AnimateAndPool)
{
	GameObject object;
	object.mFrame = 0.0f;
	HANATOKA_CHECK(!ObjectWorld::animate(object, 86.0f, 2.0f, 0.03f));		// outside: back to the first
	HANATOKA_CHECK(near(object.mFrame, 86.03f));
	object.mFrame = 87.99f;
	HANATOKA_CHECK(ObjectWorld::animate(object, 86.0f, 2.0f, 0.03f));		// round
	HANATOKA_CHECK(near(object.mFrame, 86.02f));

	const MapFile empty;
	ObjectWorld world;
	world.begin(empty, false, 640, 480, [](const std::string&) { return nullptr; });
	const ObjectType& drop = *findObjectType("_WaterDrop");
	for (size_t n = 0; n < MAX_OBJECTS; ++n)
		HANATOKA_CHECK(world.create(drop, 0.0f, 0.0f, false) != nullptr);
	HANATOKA_CHECK(world.create(drop, 0.0f, 0.0f, false) == nullptr);

	// The drops fall until 50 pixels below the screen: all gone
	for (int n = 0; n < 1000; ++n)
		world.tick();
	HANATOKA_CHECK(world.getObjects().empty());
}

HANATOKA_TEST(Objects_Skater)
{
	// Main: 20 × 10 tiles, a floor along row 8 (y 256) and a wall at column 15 (x 480) on rows 6 and 7
	GfxImage tiles;
	tiles.mFrames.resize(2);
	tiles.mFrames[1].mProperty = SIDE_WALLS | SIDE_FLOOR | SIDE_CEILING;
	MapFile map;
	MapLayer& main = map.mLayers.emplace_back();
	main.mName = "Main";
	main.mTileSet = "Tiles";
	main.mWidth = 20;
	main.mHeight = 10;
	main.mTiles.assign(200, 0);
	for (size_t x = 0; x < 20; ++x)
		main.mTiles[8 * 20 + x] = 1;
	main.mTiles[6 * 20 + 15] = 1;
	main.mTiles[7 * 20 + 15] = 1;
	map.mObjects.push_back(makeObject("Skater", 100.0f, 100.0f));
	ObjectWorld world;
	world.begin(map, false, 640, 480, [&](const std::string& path) { return (path == "Tiles") ? &tiles : nullptr; });
	const GameObject& skater = *world.getPlayer();

	// Falls onto the floor: its box's bottom (1 below its place) on the tile's top
	for (int n = 0; n < 300; ++n)
		world.tick();
	HANATOKA_CHECK(near(skater.mY, 255.0f) && skater.mSpeedY == 0.0f && skater.mSpeedX == 0.0f);

	// Right held: speeds up towards 1 a tick, then the wall throws it back (its box's right on the wall's left)
	float furthest = 0.0f;
	bool thrown = false;
	world.setButtons(BUTTON_RIGHT, BUTTON_RIGHT);
	for (int n = 0; n < 1000 && !thrown; ++n)
	{
		world.tick();
		furthest = std::max(furthest, skater.mX);
		thrown = skater.mSpeedX < 0.0f;
	}
	HANATOKA_CHECK(thrown && near(furthest, 460.0f) && near(skater.mY, 255.0f));

	// Up pressed: jumps, held higher, lands again
	world.setButtons(BUTTON_UP, BUTTON_UP);
	world.tick();
	HANATOKA_CHECK(skater.mSpeedY < 0.0f);
	float highest = skater.mY;
	for (int n = 0; n < 1000; ++n)
	{
		world.tick();
		highest = std::min(highest, skater.mY);
	}
	HANATOKA_CHECK(highest < 255.0f - 100.0f && near(skater.mY, 255.0f));
}

HANATOKA_TEST(Objects_Coins)
{
	// A coin (tile 304, 50 points) at column 3, row 2 (x 96 … 127, y 64 … 95); the skater falls through it
	MapFile map;
	MapLayer& main = map.mLayers.emplace_back();
	main.mName = "Main";
	main.mWidth = 10;
	main.mHeight = 10;
	main.mTiles.assign(100, 0);
	main.mTiles[2 * 10 + 3] = 304;
	map.mObjects.push_back(makeObject("Skater", 100.0f, 0.0f));
	ObjectWorld world;
	world.begin(map, false, 640, 480, [](const std::string&) { return nullptr; });
	for (int n = 0; n < 150; ++n)
		world.tick();

	// Taken once: cleared from the working copy (the map's own kept), the points scored, its popup and sparks at the
	// tile's centre
	HANATOKA_CHECK_EQUAL(world.getCoins(), 1u);
	HANATOKA_CHECK_EQUAL(world.getScore(), 50);
	HANATOKA_CHECK_EQUAL(world.getTileAt(112.0f, 80.0f), uint16(0));
	HANATOKA_CHECK_EQUAL(map.mLayers[0].mTiles[2 * 10 + 3], uint16(304));
	const GameObject* popup = nullptr;
	for (const GameObject& object : world.getObjects())
		if (object.mType->mName == "_ScorePopup")
			popup = &object;
	HANATOKA_CHECK(popup != nullptr && popup->mX == 112.0f && popup->mY < 80.0f && popup->mVars[0] == 50.0f);

	// The popup rises for 200 ticks, then sparks; the sparks gone after 113 more
	for (int n = 0; n < 400; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(world.getObjects().size(), size_t(1));
}

HANATOKA_TEST(Objects_ChiliTaken)
{
	// The skater falls through a chili: taken, it blinks 700 ticks, then smoke (no points) and a ring of stars in its place
	MapFile map;
	map.mObjects.push_back(makeObject("Skater", 100.0f, 0.0f));
	map.mObjects.push_back(makeObject("Chili", 100.0f, 150.0f));
	ObjectWorld world;
	world.begin(map, false, 640, 480, [](const std::string&) { return nullptr; });
	const auto count = [&](const char* type)
	{
		return std::count_if(world.getObjects().begin(), world.getObjects().end(),
			[&](const GameObject& object) { return object.mType->mName == type; });
	};
	int ticks = 0;
	while (!world.isChiliTaken() && ticks < 1000)
		world.tick(), ++ticks;
	HANATOKA_CHECK(world.isChiliTaken() && ticks < 200);
	for (int n = 0; n < 690; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(count("Chili"), 1);
	for (int n = 0; n < 20; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(count("Chili"), 0);
	HANATOKA_CHECK_EQUAL(count("_EnemySmoke"), 1);
	HANATOKA_CHECK_EQUAL(count("_EnemyStars"), 1);
	HANATOKA_CHECK_EQUAL(world.getScore(), 0);

	// The puff gone after its 16 frames, the stars after theirs
	for (int n = 0; n < 520; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(world.getObjects().size(), size_t(1));
}

HANATOKA_TEST(Objects_Delivery)
{
	// The skater falls through the first customer (frame 51, DropOffPoint7), then onto the exit far below: the pizza
	// delivered, the skater held, the receipt 450 ticks later, its coins at 900, then the next customer current, the
	// exit open and reached
	MapFile map;
	map.mObjects.push_back(makeObject("Skater", 100.0f, 0.0f));
	map.mObjects.push_back(makeObject("DropOffPoint7", 100.0f, 150.0f));
	map.mObjects.push_back(makeObject("Exit", 90.0f, 3600.0f));
	ObjectWorld world;
	world.begin(map, true, 640, 480, [](const std::string&) { return nullptr; });
	const LevelState& level = world.getLevel();
	HANATOKA_CHECK_EQUAL(level.mDropOffs, 1);
	HANATOKA_CHECK_EQUAL(level.mTipsNeeded, 3);
	const auto count = [&](const char* type)
	{
		return std::count_if(world.getObjects().begin(), world.getObjects().end(),
			[&](const GameObject& object) { return object.mType->mName == type; });
	};

	int ticks = 0;
	while (count("_DeliveredPizza") == 0 && ticks < 1000)
		world.tick(), ++ticks;
	HANATOKA_CHECK(ticks < 200 && level.mDelivering && level.mHold == 1449 && level.mCurrent != nullptr);		// the skater, after it, already ran
	HANATOKA_CHECK(level.mPizza != nullptr && level.mLookX == 100.0f && level.mLookY == 150.0f);
	for (int n = 0; n < 451; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(count("_DeliveredPizza"), 0);
	HANATOKA_CHECK_EQUAL(count("_Reciept"), 1);
	HANATOKA_CHECK_EQUAL(level.mCustomer, -1);
	HANATOKA_CHECK_EQUAL(level.mBonusCoins, 5);

	// The coins at the receipt's 900th tick, then rolled up after 1000: the next customer, the skater free
	for (int n = 0; n < 905; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(count("_BonusCoins") + count("_FlyingCoin"), 5);
	while (count("_Reciept") != 0 && ticks < 5000)
		world.tick(), ++ticks;
	HANATOKA_CHECK_EQUAL(level.mCustomer, 1);
	HANATOKA_CHECK_EQUAL(level.mDropOffs, 0);
	HANATOKA_CHECK_EQUAL(level.mDelivered, 1);
	HANATOKA_CHECK(!level.mDelivering && level.mHold == 0 && level.mReceipt == nullptr);

	// The exit opens (the arrow on it) and ends the level when the skater falls into it
	world.tick();
	HANATOKA_CHECK(level.mArrowX == 90 && level.mArrowY == 3600);
	for (int n = 0; n < 3000 && !level.mExitReached; ++n)
		world.tick();
	HANATOKA_CHECK(level.mExitReached);
}

HANATOKA_TEST(Objects_Tips)
{
	// A coin flies to the HUD for 180 ticks, then the tips count in one every 25 ticks
	MapFile map;
	ObjectWorld world;
	world.begin(map, true, 640, 480, [](const std::string&) { return nullptr; });
	world.create(*findObjectType("_FlyingCoin"), 300.0f, 200.0f, false);
	world.create(*findObjectType("_FlyingCoin"), 300.0f, 200.0f, false);
	for (int n = 0; n < 181; ++n)
		world.tick();
	const LevelState& level = world.getLevel();
	HANATOKA_CHECK_EQUAL(level.mTipsPending + level.mTips, 2);
	HANATOKA_CHECK_EQUAL(level.mTipsBlink, 319);		// set by the coin, counted down the same tick
	for (int n = 0; n < 30; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(level.mTips, 2);
	HANATOKA_CHECK_EQUAL(world.getObjects().size(), size_t(1));		// _DrawDecors
}

HANATOKA_TEST(Objects_EnemyLandedOn)
{
	// The skater falls onto a fish (list 4) leaping up at it: the fish gone in smoke worth 50, the skater bouncing off
	MapFile map;
	map.mObjects.push_back(makeObject("Skater", 100.0f, 0.0f));
	map.mObjects.push_back(makeObject("Fish", 100.0f, 300.0f));
	map.mObjects.back().mFloats[0] = 2.0f;
	ObjectWorld world;
	world.begin(map, true, 640, 480, [](const std::string&) { return nullptr; });
	const auto count = [&](const char* type)
	{
		return std::count_if(world.getObjects().begin(), world.getObjects().end(),
			[&](const GameObject& object) { return object.mType->mName == type; });
	};
	int ticks = 0;
	while (count("Fish") == 1 && ticks < 1000)
		world.tick(), ++ticks;
	HANATOKA_CHECK(ticks < 400);
	HANATOKA_CHECK_EQUAL(count("_EnemySmoke"), 1);
	HANATOKA_CHECK_EQUAL(world.getScore(), 50);
	HANATOKA_CHECK(world.getPlayer() != nullptr && world.getPlayer()->mSpeedY < 0.0f);
	HANATOKA_CHECK_EQUAL(world.getLevel().mTips, 0);
}

HANATOKA_TEST(Objects_SkaterHurt)
{
	// An enemy beside the skater (its top above the skater's feet) hurts it: a tip lost (falling), blinking, then safe
	MapFile map;
	map.mObjects.push_back(makeObject("Skater", 100.0f, 0.0f));
	map.mObjects.push_back(makeObject("Fish", 100.0f, -30.0f));
	ObjectWorld world;
	world.begin(map, true, 640, 480, [](const std::string&) { return nullptr; });
	world.getLevel().mTips = 2;
	world.tick();
	const LevelState& level = world.getLevel();
	HANATOKA_CHECK_EQUAL(level.mTips, 1);
	HANATOKA_CHECK_EQUAL(level.mSafe, 250);
	const GameObject* player = world.getPlayer();
	HANATOKA_CHECK(player != nullptr && player->mVars[9] == 500.0f && player->mFlash == 16);
	const GameObject* coin = nullptr;
	for (const GameObject& object : world.getObjects())
		if (object.mType->mName == "_LostCoin")
			coin = &object;
	HANATOKA_CHECK(coin != nullptr && coin->mY == -75.0f);

	// Still touching: no second hurt while safe
	world.tick();
	HANATOKA_CHECK_EQUAL(level.mTips, 1);
}

HANATOKA_TEST(Objects_Platforms)
{
	// A lift of mode 1 moves along its path only while ridden; the skater lands on it
	MapFile map;
	map.mObjects.push_back(makeObject("Skater", 100.0f, 0.0f));
	map.mObjects.push_back(makeObject("Lift2", 100.0f, 200.0f));
	map.mObjects.back().mPoints = { { 300.0f, 200.0f } };
	map.mObjects.back().mInts[0] = 1;
	map.mObjects.back().mFloats[0] = 0.5f;
	ObjectWorld world;
	world.begin(map, false, 640, 480, [](const std::string&) { return nullptr; });
	const GameObject* lift = world.findMadeFrom(1);
	HANATOKA_CHECK(lift != nullptr);
	for (int n = 0; n < 100; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(lift->mX, 100.0f);
	for (int n = 0; n < 300; ++n)
		world.tick();
	HANATOKA_CHECK(lift->mX > 100.0f && !lift->mMirrored);
	HANATOKA_CHECK(world.getPlayer() != nullptr && std::abs(world.getPlayer()->mY - 201.0f) < 2.0f);

	// The boat sinks under the skater landing on it, then springs back up
	MapFile water;
	water.mObjects.push_back(makeObject("Skater", 100.0f, 0.0f));
	water.mObjects.push_back(makeObject("Boat", 100.0f, 300.0f));
	world.begin(water, false, 640, 480, [](const std::string&) { return nullptr; });
	const GameObject* boat = world.findMadeFrom(1);
	float lowest = 0.0f;
	for (int n = 0; n < 600; ++n)
	{
		world.tick();
		lowest = std::max(lowest, boat->mY);
	}
	HANATOKA_CHECK(lowest > 320.0f);
}

HANATOKA_TEST(Objects_Sounds)
{
	// The calls the objects make, recorded
	struct Recorder : SoundOut
	{
		std::vector<std::string> mPlayed;
		std::vector<std::pair<int32, int32>> mVolumes;
		std::vector<int32> mStopped;
		int32 play(std::string_view sample, bool, int32, int32, int32) override
		{
			mPlayed.emplace_back(sample);
			return int32(mPlayed.size());
		}
		void stop(int32 channel) override							{ mStopped.push_back(channel); }
		void setVolume(int32 channel, int32 volume) override		{ mVolumes.emplace_back(channel, volume); }
		void setFrequency(int32, int32) override					{}
	};
	MapFile map;
	map.mObjects.push_back(makeObject("Skater", 1000.0f, 100.0f));
	ObjectWorld world;
	Recorder sounds;
	world.setSoundOut(&sounds);
	world.begin(map, true, 640, 480, [](const std::string&) { return nullptr; });

	// The distance's volume: across 0.7 of the way (100 → 70), up and down whole (40): 80 away, 255 − 40; 0 from 510
	HANATOKA_CHECK_EQUAL(world.soundVolume(1100.0f, 140.0f), 255 - 40);
	HANATOKA_CHECK_EQUAL(world.soundVolume(1000.0f, 700.0f), 0);

	// A loop's maker near: the loop played at 255 − half the nearest distance on its turn (the drill's the first), then
	// stopped on its next turn without one
	world.keepLoopNear(SoundLoop::Drill, 300.0f);
	world.keepLoopNear(SoundLoop::Drill, 100.0f);
	world.tick();
	HANATOKA_CHECK(std::find(sounds.mPlayed.begin(), sounds.mPlayed.end(), "EnemyDrillLoop") != sounds.mPlayed.end());
	const int32 channel = int32(std::find(sounds.mPlayed.begin(), sounds.mPlayed.end(), "EnemyDrillLoop") - sounds.mPlayed.begin()) + 1;
	HANATOKA_CHECK(std::find(sounds.mVolumes.begin(), sounds.mVolumes.end(), std::pair { channel, 205 }) != sounds.mVolumes.end());
	for (int n = 0; n < 9; ++n)
		world.tick();
	HANATOKA_CHECK(std::find(sounds.mStopped.begin(), sounds.mStopped.end(), channel) != sounds.mStopped.end());
}

HANATOKA_TEST(Objects_LevelMessages)
{
	// Level 2: its name (text 97) at tick 150, sliding up over 100 ticks, held 1000, down over 100, then gone; no coins in
	// the level: text 49 at once
	std::vector<std::string> words(100);
	words[49] = "ALL COINS";
	words[97] = "LEVEL TWO";
	MapFile map;
	ObjectWorld world;
	world.setWords(&words);
	world.begin(map, true, 640, 480, [](const std::string&) { return nullptr; });
	world.getLevel().mNumber = 2;
	world.tick();
	HANATOKA_CHECK_EQUAL(world.getLevel().mMessage, std::string("ALL COINS"));
	while (world.getTickCount() <= 150)
		world.tick();
	const LevelState& level = world.getLevel();
	HANATOKA_CHECK_EQUAL(level.mMessage, std::string("LEVEL TWO"));
	HANATOKA_CHECK_EQUAL(level.mMessageTicks, 1000);
	for (int n = 0; n < 101; ++n)
		world.tick();
	HANATOKA_CHECK(level.mMessageSlide >= 1.0f && level.mMessageTicks > 990 && level.mMessageTicks < 1000);
	int held = 0;
	while (level.mMessageTicks > 0 && held < 2000)
	{
		world.tick();
		++held;
	}
	HANATOKA_CHECK(held > 990 && held < 1000);
	int down = 0;
	while (level.mMessageTicks == 0 && down < 2000)
	{
		world.tick();
		++down;
	}
	HANATOKA_CHECK(down > 99 && down < 103 && level.mMessageTicks == -1);
}

HANATOKA_TEST(Objects_Fade)
{
	// Leaving a level: faded out (0.2 a tick from 24 until the last cell, 18 behind, is black), the map switched to
	// with tune 12 on its begin, faded in, then the world map's tune
	MapFile map;
	ObjectWorld world;
	world.begin(map, true, 640, 480, [](const std::string&) { return nullptr; });
	world.leaveMap("Map");
	HANATOKA_CHECK(world.isFading());
	int ticks = 0;
	std::string next;
	while (next.empty() && ticks < 1000)
	{
		world.tick();
		++ticks;
		next = world.takePendingMap();
	}
	HANATOKA_CHECK_EQUAL(next, std::string("Map"));
	HANATOKA_CHECK(ticks >= 209 && ticks <= 211);
	world.setGameState(gameStateFor(next));
	world.begin(map, false, 640, 480, [](const std::string&) { return nullptr; });
	HANATOKA_CHECK_EQUAL(world.takeTune(), 12);
	while (world.isFading() && ticks < 2000)
	{
		world.tick();
		++ticks;
	}
	HANATOKA_CHECK(!world.isFading());
	HANATOKA_CHECK_EQUAL(world.takeTune(), 1);
	HANATOKA_CHECK(gameStateFor("Shop") == GameState::Shop && gameStateFor("Race51") == GameState::Level);
}

HANATOKA_TEST(Objects_RaceEndPanel)
{
	// A race's end: the panel's count rises 0.25 a tick past the coins once its place is in; a star at each threshold
	// reached; a button after 100 ticks: counted, back to the world map
	MapFile map;
	ObjectWorld world;
	world.begin(map, true, 640, 480, [](const std::string&) { return nullptr; });
	LevelState& level = world.getLevel();
	level.mRace = true;
	level.mStarCoins = { 2, 3, 100 };
	for (int n = 0; n < 3; ++n)
		world.addCoin();
	world.setRaceDone();
	HANATOKA_CHECK(level.mDone);
	int stars = 0;
	for (int n = 0; n < 600; ++n)
	{
		world.tick();
		for (const GameObject& object : world.getObjects())
			if (object.mType->mName == "_StarParticles" && object.mVars[0] == 0.08f)
				++stars;
	}
	HANATOKA_CHECK_EQUAL(level.mPanelCount, 3.75f);		// while below the coins + 0.7, shown truncated
	HANATOKA_CHECK_EQUAL(stars, 2);
	world.setButtons(BUTTON_SPACE, BUTTON_SPACE);
	world.tick();
	HANATOKA_CHECK(!level.mDone && world.isFading());
}

HANATOKA_TEST(Objects_ProfileResults)
{
	// A level's result kept in the profile in use: Level_Begin's counts in its slot, a race's end (the best coins, done,
	// once), its stars on leaving; a level served with the tips needed done; to the world map with none open: the end
	const auto none = [](const std::string&) { return nullptr; };
	MapFile map;
	ObjectWorld world;
	world.getSettings() = makeDefaultSettings("PLAYER");
	world.setProfile(1);
	SettingsProfile& profile = world.getProfile();
	auto& states = profile.mLevels[LEVEL_STATE];
	LevelState& level = world.getLevel();
	level.mNumber = 51;
	level.mRace = true;
	level.mStarCoins = { 2, 3, 100 };
	profile.mLevels[LEVEL_BEST_COINS][51] = 2;
	profile.mLevels[LEVEL_TIPS_POSSIBLE][51] = 7;
	world.begin(map, true, 640, 480, none);
	HANATOKA_CHECK(level.mRace && level.mNumber == 51 && level.mStarCoins[1] == 3);
	HANATOKA_CHECK(profile.mLevels[LEVEL_TIPS_POSSIBLE][51] == 0 && !world.isRaceDone());
	for (int n = 0; n < 3; ++n)
		world.addCoin();
	world.setRaceDone();
	world.setRaceDone();
	HANATOKA_CHECK(world.isRaceDone() && level.mBestCoins == 2 && profile.mLevels[LEVEL_BEST_COINS][51] == 3);
	HANATOKA_CHECK_EQUAL(states[51], 1);
	world.leaveMap("Map");
	HANATOKA_CHECK_EQUAL(profile.mLevels[LEVEL_RACE_STARS][51], 3);
	HANATOKA_CHECK_EQUAL(world.takeTune(), 0);

	// Level 2 open, served with the tips needed: done; then nothing open, a score: the end instead of the world map
	states[2] = 0;
	level = LevelState();
	level.mNumber = 2;
	world.begin(map, true, 640, 480, none);
	level.mTips = 3;
	level.mTipsNeeded = 3;
	world.addScore(10);
	world.leaveMap("Map");
	HANATOKA_CHECK_EQUAL(states[2], 1);
	HANATOKA_CHECK_EQUAL(profile.mValues[VALUE_SCORE], 10);
	HANATOKA_CHECK_EQUAL(world.takeTune(), 11);
	std::string next;
	for (int n = 0; n < 1000 && next.empty(); ++n)
	{
		world.tick();
		next = world.takePendingMap();
	}
	HANATOKA_CHECK_EQUAL(next, std::string("End"));
	HANATOKA_CHECK(world.getSettings().mProfiles[0].mValues[VALUE_SCORE] == 0);

	// The end begun: seen (tune 10), so the world map is the world map again
	world.setGameState(GameState::End);
	world.begin(map, false, 640, 480, none);
	HANATOKA_CHECK_EQUAL(profile.mValues[VALUE_END_SEEN], 1);
	HANATOKA_CHECK_EQUAL(world.takeTune(), 10);
	world.setGameState(GameState::Level);
	world.leaveMap("Map");
	HANATOKA_CHECK_EQUAL(world.takeTune(), -1);
}

HANATOKA_TEST(Objects_WorldMap)
{
	// Main 10 × 5 tiles, solid but a path along row 2 (columns 1-8) and a turning up at column 5; the skater at column 1,
	// a level marker (3) at column 8, another (4) up the turning, linked to the first: not shown until 3 is done
	GfxImage tiles;
	tiles.mFrames.resize(2);
	tiles.mFrames[1].mProperty = SIDE_WALLS | SIDE_FLOOR | SIDE_CEILING;
	MapFile map;
	MapLayer& main = map.mLayers.emplace_back();
	main.mName = "Main";
	main.mTileSet = "Tiles";
	main.mWidth = 10;
	main.mHeight = 5;
	main.mTiles.assign(50, 1);
	for (size_t x = 1; x <= 8; ++x)
		main.mTiles[2 * 10 + x] = 0;
	main.mTiles[1 * 10 + 5] = 0;
	MapObject& first = map.mObjects.emplace_back(makeObject("Level", 272.0f, 80.0f));
	first.mInts[0] = 3;
	MapObject& second = map.mObjects.emplace_back(makeObject("Level", 176.0f, 48.0f));
	second.mInts[0] = 4;
	second.mLinks[0] = 0;
	map.mObjects.push_back(makeObject("SkaterMini", 48.0f, 80.0f));
	ObjectWorld world;
	world.getSettings() = makeDefaultSettings("PLAYER");
	world.setProfile(0);
	SettingsProfile& profile = world.getProfile();
	profile.mLevels[LEVEL_STATE][2] = 1;
	world.setGameState(GameState::Map);
	world.begin(map, false, 640, 480, [&](const std::string& path) { return (path == "Tiles") ? &tiles : nullptr; });
	const GameObject& skater = *world.getPlayer();
	const auto marker = [&](int32 number) -> const GameObject&
	{
		return *std::find_if(world.getObjects().begin(), world.getObjects().end(),
			[&](const GameObject& o) { return o.mType->mName == "Level" && o.mMapObject->mInts[0] == number; });
	};
	HANATOKA_CHECK_EQUAL(world.getWorldMap().mStars, 3);		// slot 2 done: its tips and coins as many as possible (0), no chili
	HANATOKA_CHECK(profile.mLevels[LEVEL_STATE][3] == 0 && profile.mLevels[LEVEL_STATE][4] == 0);
	const auto walk = [&](uint32 button)
	{
		world.setButtons(button, button);
		world.tick();
		world.setButtons(0, 0);
		for (int n = 0; n < 1000; ++n)
			world.tick();
	};

	// Right: to the turning (a side opens), then on to the marker (its tile stops the scan)
	walk(BUTTON_RIGHT);
	HANATOKA_CHECK(near(skater.mX, 176.0f) && near(skater.mY, 80.0f));
	HANATOKA_CHECK(world.getWorldMap().mMarkerTiles.size() == 1 && !marker(4).mVisible);
	walk(BUTTON_RIGHT);
	HANATOKA_CHECK(near(skater.mX, 272.0f) && near(skater.mY, 80.0f) && world.getWorldMap().mStopped);
	HANATOKA_CHECK_EQUAL(profile.mValues[VALUE_MAP_X], 272);
	HANATOKA_CHECK(marker(3).mVars[4] != 0.0f);		// its name shown

	// Enter on it: the level chosen
	world.setButtons(BUTTON_ENTER, BUTTON_ENTER);
	world.tick();
	HANATOKA_CHECK(world.isFading() && world.getLevel().mNumber == 3 && !world.getLevel().mRace);
	std::string next;
	for (int n = 0; n < 1000 && next.empty(); ++n)
		next = (world.tick(), world.takePendingMap());
	HANATOKA_CHECK_EQUAL(next, std::string("Level03"));
}

HANATOKA_TEST(Objects_WorldMapObstacles)
{
	// A path of tile 20 along row 2 (columns 1-8); the skater at column 1, a cone at column 3 (removed with one level
	// done: slot 2 is), a cat's cage at column 6 (10 stars: locked)
	GfxImage tiles;
	tiles.mFrames.resize(21);
	tiles.mFrames[1].mProperty = SIDE_WALLS | SIDE_FLOOR | SIDE_CEILING;
	MapFile map;
	MapLayer& main = map.mLayers.emplace_back();
	main.mName = "Main";
	main.mTileSet = "Tiles";
	main.mWidth = 10;
	main.mHeight = 5;
	main.mTiles.assign(50, 1);
	for (size_t x = 1; x <= 8; ++x)
		main.mTiles[2 * 10 + x] = 20;
	map.mObjects.push_back(makeObject("SkaterMini", 48.0f, 80.0f));
	map.mObjects.emplace_back(makeObject("MapObject", 112.0f, 80.0f)).mInts[1] = 1;
	map.mObjects.emplace_back(makeObject("MapObject24", 208.0f, 80.0f)).mInts[0] = 10;
	ObjectWorld world;
	world.getSettings() = makeDefaultSettings("PLAYER");
	world.setProfile(0);
	SettingsProfile& profile = world.getProfile();
	profile.mLevels[LEVEL_STATE][2] = 1;
	world.setGameState(GameState::Map);
	const auto sheets = [&](const std::string& path) { return (path == "Tiles") ? &tiles : nullptr; };
	world.begin(map, false, 640, 480, sheets);
	const GameObject& skater = *world.getPlayer();
	const auto count = [&](std::string_view type)
	{
		return std::count_if(world.getObjects().begin(), world.getObjects().end(), [&](const GameObject& o) { return o.mType->mName == type; });
	};
	const auto click = [&](float x, float y)
	{
		world.setMouse(x - world.getCameraX(), y - world.getCameraY(), true);
		world.tick();
		world.setMouse(x - world.getCameraX(), y - world.getCameraY(), false);
		for (int n = 0; n < 1000; ++n)
			world.tick();
	};

	// A click at the end: the cone stops the skater before it and goes (kept removed in the profile)
	click(272.0f, 80.0f);
	HANATOKA_CHECK(near(skater.mX, 80.0f) && near(skater.mY, 80.0f));
	HANATOKA_CHECK_EQUAL(count("MapObject"), 0);
	HANATOKA_CHECK(profile.mObstacles[0] == 1 && profile.mObstacles[1] == 0);
	// Again: on past the locked cage (a click's walk isn't stopped by it) to the end
	click(272.0f, 80.0f);
	HANATOKA_CHECK(near(skater.mX, 272.0f) && world.getWorldMap().mClickWalk);
	// A key's walk back stops on the cage's tile, its text kept
	world.setButtons(BUTTON_LEFT, BUTTON_LEFT);
	world.tick();
	world.setButtons(0, 0);
	for (int n = 0; n < 1000; ++n)
		world.tick();
	HANATOKA_CHECK(near(skater.mX, 208.0f) && world.getWorldMap().mHint == 1);

	// Next visit with the cage opened before: the cone and the cage gone again at once, the cage's cat out
	profile.mObstacles[1] = 1;
	world.begin(map, false, 640, 480, sheets);
	for (int n = 0; n < 60; ++n)
		world.tick();
	HANATOKA_CHECK(count("MapObject") == 0 && count("MapObject24") == 0 && count("MapCat") == 1);
	// The cat wanders the path, turning back at its dead ends (none open but the way back), never into the walls
	const auto cat = std::find_if(world.getObjects().begin(), world.getObjects().end(), [](const GameObject& o) { return o.mType->mName == "MapCat"; });
	float leftmost = 1000.0f, rightmost = 0.0f;
	for (int n = 0; n < 8000; ++n)
	{
		world.tick();
		leftmost = std::min(leftmost, cat->mX);
		rightmost = std::max(rightmost, cat->mX);
		HANATOKA_CHECK(cat->mY > 64.0f && cat->mY < 96.0f);
	}
	HANATOKA_CHECK(leftmost >= 32.0f && rightmost <= 288.0f && rightmost - leftmost > 160.0f);
}

HANATOKA_TEST(Objects_Menus)
{
	// A first run: the title's Play names the first profile (typed, Enter), then its help leads to the shop
	MapFile empty;
	ObjectWorld world;
	world.getSettings() = makeDefaultSettings("PLAYER");
	world.setProfile(0);
	world.getMenu().mFirstRun = true;
	const auto none = [](const std::string&) -> const GfxImage* { return nullptr; };
	const auto open = [&](const char* name)
	{
		world.setGameState(gameStateFor(name));
		world.begin(empty, false, 640, 480, none);
		for (int n = 0; n < 2000 && world.isFading(); ++n)
			world.tick();
	};
	const auto leave = [&]
	{
		std::string next;
		for (int n = 0; n < 2000 && next.empty(); ++n)
			next = (world.tick(), world.takePendingMap());
		return next;
	};
	const auto click = [&](float x, float y)
	{
		world.setMouse(x, y, true, true);
		world.tick();
		world.setMouse(x, y, false, false);
	};
	open("Title");
	click(100.0f, 350.0f);
	HANATOKA_CHECK(world.getMenu().mTyping && world.getMenu().mTyped == "PLAYER 1");
	world.setTyped(std::string(8, '\b') + "Mo\b\bAnna\r");
	world.tick();
	HANATOKA_CHECK(!world.getMenu().mTyping && world.getSettings().mProfiles[0].mName == "Anna");
	HANATOKA_CHECK_EQUAL(leave(), std::string("Help"));
	open("Help");
	world.setButtons(BUTTON_SPACE, BUTTON_SPACE);
	world.tick();
	HANATOKA_CHECK_EQUAL(leave(), std::string("Shop"));

	// The profiles: the fifth's cross asks, Enter clears it; its pizza plays it (a score: the world map)
	SettingsProfile& fifth = world.getSettings().mProfiles[4];
	fifth.mName = "Bo";
	fifth.mValues[VALUE_SCORE] = 100;
	open("Profiles");
	click(226.0f + 136.0f, 264.0f + 101.0f);
	HANATOKA_CHECK(world.isFading() && world.getProfile().mName == "Bo");
	HANATOKA_CHECK_EQUAL(leave(), std::string("Map"));
	open("Profiles");
	click(226.0f + 163.0f, 264.0f + 29.0f);
	HANATOKA_CHECK(world.getMenu().mConfirmClear);
	world.setButtons(BUTTON_ENTER, BUTTON_ENTER);
	world.tick();
	HANATOKA_CHECK(!world.getMenu().mConfirmClear && fifth.mName == "PLAYER 5" && fifth.mValues[VALUE_SCORE] == 0);
}

HANATOKA_TEST(Objects_Shop)
{
	// Level 3 left with every tip (6 of 6), all its 4 coins and the chili: the shop keeps 4 stars, sums the money,
	// counts the summary to 4 stars, and a click at its end wipes to the world map
	MapFile empty;
	ObjectWorld world;
	world.getSettings() = makeDefaultSettings("PLAYER");
	world.setProfile(0);
	SettingsProfile& profile = world.getProfile();
	profile.mLevels[LEVEL_STATE][3] = 1;
	profile.mLevels[LEVEL_TIPS_POSSIBLE][3] = 6;
	profile.mLevels[LEVEL_COINS][3] = 4;
	profile.mLevels[LEVEL_TIPS][5] = 10;
	LevelState& level = world.getLevel();
	level.mNumber = 3;
	level.mTips = 6;
	level.mTipsNeeded = 6;
	level.mCoinsInLevel = 4;
	for (int n = 0; n < 4; ++n)
		world.addCoin();
	world.setChiliTaken();
	world.setGameState(GameState::Shop);
	world.begin(empty, false, 640, 480, [](const std::string&) -> const GfxImage* { return nullptr; });
	HANATOKA_CHECK(profile.mLevels[LEVEL_TIPS][3] == 6 && profile.mLevels[LEVEL_BEST_COINS][3] == 4 && profile.mLevels[LEVEL_CHILI][3] == 1);
	HANATOKA_CHECK_EQUAL(profile.mValues[VALUE_MONEY], 16);
	const GameObject* shop = nullptr;
	for (const GameObject& object : world.getObjects())
		if (object.mType->mName == "_Shop")
			shop = &object;
	HANATOKA_CHECK(nullptr != shop);
	for (int n = 0; n < 20000 && shop->mVars[2] < 12.0f; ++n)
		world.tick();
	HANATOKA_CHECK(shop->mVars[2] == 12.0f && shop->mVars[13] == 4.0f);
	// The camera stays still (only a level and the world map follow the player): the skater at the counter on screen
	HANATOKA_CHECK(world.getCameraX() == 0.0f && world.getCameraY() == 0.0f && world.getPlayer() != nullptr && int(world.getPlayer()->mX) == 370);
	for (int n = 0; n < 2000; ++n)
		world.tick();
	world.setMouse(10.0f, 10.0f, true, true);
	world.tick();
	std::string next;
	for (int n = 0; n < 3000 && next.empty(); ++n)
		next = (world.tick(), world.takePendingMap());
	HANATOKA_CHECK_EQUAL(next, std::string("Map"));
}

HANATOKA_TEST(Objects_StartPanelAndPause)
{
	// The start panel: its pieces in place after 75 ticks, over at 750
	MapFile map;
	ObjectWorld world;
	std::vector<std::string> words(94);
	words[92] = "220";
	words[93] = "75";
	world.setWords(&words);
	const auto none = [](const std::string&) -> const GfxImage* { return nullptr; };
	world.setMapName("Level01");
	world.begin(map, true, 640, 480, none);
	HANATOKA_CHECK(world.isMouseCaptured());
	LevelState& level = world.getLevel();
	for (int n = 0; n < 75; ++n)
		world.tick();
	HANATOKA_CHECK(std::fabs(level.mStartLeft - 320.0f) < 0.01f && level.mStartRight < 0.01f && level.mStartLine < 0.01f);
	for (int n = 75; n < 750; ++n)
		world.tick();
	HANATOKA_CHECK(level.mStartOver && level.mStartLeft < 0.01f && std::fabs(level.mStartLine - 250.0f) < 0.01f);

	// Escape pauses (the ticks stopped, the music quieter); the down key lights the next item; a click outside the box
	// hides it
	MenuState& menu = world.getMenu();
	const uint32 ticks = world.getTickCount();
	world.setTyped("\x1b");
	world.tick();
	world.tick();
	HANATOKA_CHECK(menu.mPaused && menu.mPauseMenu && menu.mMusicScale == 3 && world.getTickCount() == ticks + 1);
	HANATOKA_CHECK(!world.isMouseCaptured());
	world.setButtons(BUTTON_DOWN, BUTTON_DOWN);
	world.tick();
	HANATOKA_CHECK_EQUAL(menu.mPauseItem, 1);
	world.setMouse(10.0f, 10.0f, true);
	world.tick();
	HANATOKA_CHECK(!menu.mPaused && !menu.mPauseMenu);
	HANATOKA_CHECK(world.isMouseCaptured());

	// P, the up key round to the last item and back twice, Enter: restart (the music stopped, the same map again)
	world.setMouse(10.0f, 10.0f, false);
	world.setTyped("p");
	world.tick();
	for (int n = 0; n < 3; ++n)
	{
		world.setButtons(BUTTON_UP, BUTTON_UP);
		world.tick();
	}
	HANATOKA_CHECK_EQUAL(menu.mPauseItem, 1);
	world.setButtons(BUTTON_ENTER, BUTTON_ENTER);
	world.tick();
	HANATOKA_CHECK(menu.mPaused && !menu.mPauseMenu && menu.mMusicScale == 7 && world.isFading());
	HANATOKA_CHECK_EQUAL(world.takeTune(), 0);
	std::string next;
	for (int n = 0; n < 3000 && next.empty(); ++n)
		next = (world.tick(), world.takePendingMap());
	HANATOKA_CHECK_EQUAL(next, std::string("Level01"));

	// The world map's: continue, the main menu
	world.setGameState(GameState::Map);
	world.begin(map, false, 640, 480, none);
	HANATOKA_CHECK(!menu.mPaused && !world.isMouseCaptured());
	world.setTyped(" ");
	world.tick();
	world.setButtons(BUTTON_DOWN, BUTTON_DOWN);
	world.tick();
	world.setButtons(BUTTON_SPACE, BUTTON_SPACE);
	world.tick();
	next.clear();
	for (int n = 0; n < 3000 && next.empty(); ++n)
		next = (world.tick(), world.takePendingMap());
	HANATOKA_CHECK_EQUAL(next, std::string("Title"));
}

HANATOKA_TEST(Objects_SubwayAndWater)
{
	// A level with a Subway layer on Tiles2: the water's tile 1 one frame on every 16 ticks, round from 16 to 1; the
	// train still for 2500 ticks, then speeding up (0.0025 a tick) and moving the layer
	MapFile map;
	map.mLayers.resize(2);
	map.mLayers[0].mName = "Main";
	map.mLayers[0].mTileSet = "TileSets/Tiles2.gfx";
	map.mLayers[1].mName = "Subway";
	map.mLayers[1].mValues[0] = 100.0f;
	ObjectWorld world;
	const auto none = [](const std::string&) -> const GfxImage* { return nullptr; };
	world.setMapName("Level06");
	world.begin(map, true, 640, 480, none);
	HANATOKA_CHECK(world.getSubway() == &map.mLayers[1] && near(world.getSubwayX(), 100.0f));
	HANATOKA_CHECK_EQUAL(world.getTileRemap("TileSets/Tiles2.gfx")[1], uint16(1));
	HANATOKA_CHECK(world.getTileRemap("TileSets/Tiles3.gfx").empty());
	for (int n = 0; n < 17; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(world.getTileRemap("TileSets/Tiles2.gfx")[1], uint16(2));
	for (int n = 17; n < 16 * 16 + 1; ++n)
		world.tick();
	HANATOKA_CHECK_EQUAL(world.getTileRemap("TileSets/Tiles2.gfx")[1], uint16(1));
	for (int n = 16 * 16 + 1; n < 2501; ++n)
		world.tick();
	HANATOKA_CHECK(near(world.getSubwayX(), 100.0f));
	for (int n = 0; n < 100; ++n)
		world.tick();
	HANATOKA_CHECK(near(world.getSubwayX(), 100.0f + 0.0025f * 100.0f * 101.0f / 2.0f));
}

HANATOKA_TEST(Objects_HiddenPopup)
{
	// After a tip coin is taken the next _ScorePopup is hidden and not scored; the one after it is again
	MapFile map;
	ObjectWorld world;
	const auto none = [](const std::string&) -> const GfxImage* { return nullptr; };
	world.setMapName("Level01");
	world.begin(map, true, 640, 480, none);
	const int32 score = world.getScore();
	world.setPopupValue(75);
	world.setPopupHidden(true);
	world.create(*findObjectType("_ScorePopup"), 0.0f, 0.0f, false);
	HANATOKA_CHECK(world.getScore() == score && !world.isPopupHidden());
	world.create(*findObjectType("_ScorePopup"), 0.0f, 0.0f, false);
	HANATOKA_CHECK_EQUAL(world.getScore(), score + 75);
}

HANATOKA_TEST(Objects_Cheats)
{
	// SKATE typed on the world map (any case, a letter a frame): every marker shown, the map again
	MapFile map;
	ObjectWorld world;
	const auto none = [](const std::string&) -> const GfxImage* { return nullptr; };
	const auto type = [&](const char* text)
	{
		for (const char* c = text; *c != 0; ++c)
		{
			world.setTyped(std::string(1, *c));
			world.tick();
		}
	};
	world.setGameState(GameState::Map);
	world.setMapName("Map");
	world.begin(map, false, 640, 480, none);
	type("xsKate");
	HANATOKA_CHECK(world.getCheats().mShowAll && world.getCheats().mCheated && world.isFading() && !world.isFadeOver());
	std::string next;
	for (int n = 0; n < 3000 && next.empty(); ++n)
		next = (world.tick(), world.takePendingMap());
	HANATOKA_CHECK_EQUAL(next, std::string("Map"));
	world.begin(map, false, 640, 480, none);
	HANATOKA_CHECK(!world.isFadeOver());
	for (int n = 0; n < 3000 && world.isFading(); ++n)
		world.tick();
	HANATOKA_CHECK(world.isFadeOver());
	// Every key kept: one that is no character between the letters breaks the word
	type("ska");
	world.setTyped(std::string(1, KEY_OTHER));
	world.tick();
	type("te");
	HANATOKA_CHECK(world.getCheats().mShowAll && !world.isFading());
	// As the game's: P pauses (the input cleared) before the cheats read it, so SLIPPERY doesn't get through
	type("slip");
	HANATOKA_CHECK(world.getMenu().mPaused);
	type("pery");
	HANATOKA_CHECK(!world.getCheats().mSlippery && !world.getMenu().mPaused);
}

HANATOKA_TEST(Objects_GameRandom)
{
	// Sys_Random seeded with WinMain's 0.7: the first numbers (worked out apart from the code, from the same reading)
	GameRandom random(0.7);
	HANATOKA_CHECK(random.next() == 0x1.942c3958b4748p-2);
	HANATOKA_CHECK(random.next() == 0x1.116bd6f3bc440p-2);
	HANATOKA_CHECK(random.next() == 0x1.838f3d387a08cp-1);
	for (int n = 0; n < 10000; ++n)
	{
		const double value = random.next();
		HANATOKA_CHECK(value >= 0.0 && value < 1.0);
	}
}

HANATOKA_TEST(Objects_ListOrder)
{
	// The lists keep the order objects joined them (the last made is drawn first among equals); joining other lists
	// clears the box just set, as the game's Obj_SetBox
	MapFile map;
	ObjectWorld world;
	const auto none = [](const std::string&) -> const GfxImage* { return nullptr; };
	world.setMapName("Level02");
	world.begin(map, true, 640, 480, none);
	GameObject* first = world.create(*findObjectType("Cat"), 100.0f, 100.0f, false);
	GameObject* second = world.create(*findObjectType("Cat"), 100.0f, 100.0f, false);
	GameObject probe;
	probe.mX = 100.0f;
	probe.mY = 100.0f;
	probe.mBox = { -50.0f, -50.0f, 100.0f, 100.0f };
	HANATOKA_CHECK(world.findOverlap(probe, 4) == first);
	HANATOKA_CHECK(world.findOverlap(probe, 4, first) == second);
	ObjectWorld::setBox(*first, -5.0f, -5.0f, 10.0f, 10.0f, 2);
	HANATOKA_CHECK(first->mBox == (std::array<float, 4> {}) && first->mBoxLists == 2u);
	ObjectWorld::setBox(*first, -5.0f, -5.0f, 10.0f, 10.0f, 2);
	HANATOKA_CHECK(near(first->mBox[2], 10.0f));
}

HANATOKA_TEST(Objects_WidescreenSwitch)
{
	// The options' second switch (the original's joystick) is the widescreen's; the joystick flag in settings.bin stays
	MapFile map;
	ObjectWorld world;
	const auto none = [](const std::string&) -> const GfxImage* { return nullptr; };
	world.setGameState(GameState::Options);
	world.setMapName("Options");
	world.begin(map, false, 640, 480, none);
	const int32 joystick = world.getSettings().mValue;
	world.setMouse(100.0f, 420.0f, true, true);
	world.tick();
	HANATOKA_CHECK(world.getMenu().mAspect == 1 && world.getSettings().mValue == joystick);
	for (const int32 aspect : { 2, 0 })
	{
		world.setMouse(100.0f, 420.0f, false, false);
		world.tick();
		world.setMouse(100.0f, 420.0f, true, true);
		world.tick();
		HANATOKA_CHECK(world.getMenu().mAspect == aspect);
	}
	// The full screen bar's right end: the frame rate cap in turn (60 … 240, none, 60 again), the full screen left alone
	const int32 fullscreen = world.getSettings().mFullscreen;
	for (const int32 rate : { 120, 144, 180, 240, 0, 60 })
	{
		world.setMouse(300.0f, 340.0f, false, false);
		world.tick();
		world.setMouse(300.0f, 340.0f, true, true);
		world.tick();
		HANATOKA_CHECK(world.getMenu().mFrameRate == rate && world.getSettings().mFullscreen == fullscreen);
	}
	world.setMouse(100.0f, 340.0f, false, false);
	world.tick();
	world.setMouse(100.0f, 340.0f, true, true);
	world.tick();
	HANATOKA_CHECK(world.getSettings().mFullscreen != fullscreen && world.getMenu().mFrameRate == 60);
}

HANATOKA_TEST(Objects_HanatokaSplash)
{
	// The loading screen leads to Hanatoka's splash where the game can draw it, which fades to the title after its 4
	// seconds (or a press); else straight to the title
	const auto none = [](const std::string&) -> const GfxImage* { return nullptr; };
	const auto nextFrom = [&](const char* name, bool splash, uint32 pressed)
	{
		MapFile map;
		ObjectWorld world;
		world.getMenu().mSplash = splash;
		world.setGameState(gameStateFor(name));
		world.setMapName(name);
		world.begin(map, false, 640, 480, none);
		std::string next;
		for (int n = 0; n < 3000 && next.empty(); ++n)
		{
			world.setButtons(pressed, pressed);
			next = (world.tick(), world.takePendingMap());
		}
		return std::pair(next, world.getTickCount());
	};
	HANATOKA_CHECK_EQUAL(nextFrom("Loading", true, 0).first, std::string("Hanatoka"));
	HANATOKA_CHECK_EQUAL(nextFrom("Loading", false, 0).first, std::string("Title"));
	const auto [title, ticks] = nextFrom("Hanatoka", true, 0);
	HANATOKA_CHECK(title == "Title" && ticks > 1000);
	const auto [skipped, skippedTicks] = nextFrom("Hanatoka", true, BUTTON_ENTER);
	HANATOKA_CHECK(skipped == "Title" && skippedTicks < 1000);
}

HANATOKA_TEST(Objects_SmoothMotion)
{
	// Drawn between the last tick's start and now (a new object, or a jump past 64 pixels, where it is); put back after
	MapFile map;
	ObjectWorld world;
	const auto none = [](const std::string&) -> const GfxImage* { return nullptr; };
	world.setGameState(GameState::Map);
	world.begin(map, false, 640, 480, none);
	GameObject& walker = *world.create(*findObjectType("_ScorePopup"), 0.0f, 0.0f, false);
	GameObject& jumper = *world.create(*findObjectType("_ScorePopup"), 0.0f, 0.0f, false);
	world.blend(0.5f);
	HANATOKA_CHECK(near(walker.mX, 0.0f));
	world.unblend();
	world.tick();
	HANATOKA_CHECK(walker.mHasPrev);
	walker.mPrevX = 0.0f;
	walker.mX = 40.0f;
	jumper.mPrevX = 0.0f;
	jumper.mX = 100.0f;
	world.blend(0.25f);
	HANATOKA_CHECK(near(walker.mX, 10.0f) && near(jumper.mX, 100.0f));
	world.blend(0.5f);
	HANATOKA_CHECK(near(walker.mX, 20.0f));
	world.unblend();
	HANATOKA_CHECK(near(walker.mX, 40.0f) && near(jumper.mX, 100.0f));
}
