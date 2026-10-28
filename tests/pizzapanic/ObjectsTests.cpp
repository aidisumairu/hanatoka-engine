/*
*	The objects: a map object's path there and back or round, the spline through its points, the list in drawing order
*	(by order, the last made first among equals; links ≥ 0 not made), the ticks running the types' functions, the frame
*	animation going round, the pool's 512.
*/

#include "framework/Test.h"
#include "pizzapanic/game/Objects.h"

#include <cmath>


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

	// 34 ticks: the parrot's frame 42 + 34 × 0.03; the eyes look left and up at the skater, clamped
	for (int n = 0; n < 34; ++n)
		world.tick(0.0f, 0.0f);
	HANATOKA_CHECK_EQUAL(world.getTickCount(), 34u);
	HANATOKA_CHECK_EQUAL(int(parrot.mFrame), 43);
	HANATOKA_CHECK(near(eyes.mVars[0], -2.0f) && near(eyes.mVars[1], -1.0f) && near(eyes.mVars[2], -1.0f));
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
		world.tick(0.0f, 0.0f);
	HANATOKA_CHECK(world.getObjects().empty());
}
