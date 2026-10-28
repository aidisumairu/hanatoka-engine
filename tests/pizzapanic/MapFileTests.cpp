/*
*	Maps on synthetic files: a version 2 level (a layer, objects with a path and optional values, the start), a
*	version 1 menu, and broken files.
*/

#include "framework/Test.h"
#include "pizzapanic/formats/MapFile.h"

#include <bit>
#include <initializer_list>


using namespace hanatoka::pizzapanic;
using namespace hanatoka::test;

namespace
{
	struct MapWriter
	{
		std::vector<uint8> mBytes;

		void i32(int32 value)
		{
			for (int i = 0; i < 4; ++i)
				mBytes.push_back(uint8(uint32(value) >> (i * 8)));
		}
		void f32(float value)				{ i32(std::bit_cast<int32>(value)); }
		void text(const char* value)
		{
			for (; *value != 0; ++value)
				mBytes.push_back(uint8(*value));
			mBytes.push_back(0);
		}
		void header(int32 version)
		{
			i32(0x5444524d);
			i32(0x4c45564c);
			i32(version);
			if (version > 0)
				i32(4);
		}
	};
}


HANATOKA_TEST(Map_Level)
{
	MapWriter file;
	file.header(2);
	file.i32(1);							// one layer: 2 × 1 tiles
	file.text("Main");
	file.i32(0);
	file.i32(-1);
	file.i32(0);
	file.text("TileSets/Tiles.gfx");
	file.i32(2);
	file.i32(1);
	for (float value : { 29.0f, 192.0f, 1.0f, 0.25f })
		file.f32(value);
	file.i32(0);
	file.i32(0);
	file.mBytes.insert(file.mBytes.end(), { 5, 0, 0x34, 0x12 });

	file.i32(2);							// objects, version 2
	file.i32(2);
	file.f32(176.0f);						// the skater
	file.f32(639.0f);
	file.i32(-1);
	file.f32(0.0f);
	file.f32(0.0f);
	file.i32(0);
	file.text("Skater");
	file.i32(0);
	file.i32(0);
	file.i32(-1);
	file.i32(-1);
	file.i32(0);
	file.f32(1520.0f);						// a fire post: one point, one optional float (bit 4) and int (bit 1)
	file.f32(560.0f);
	file.i32(0);
	file.f32(0.0f);
	file.f32(0.0f);
	file.i32(0);
	file.text("FirePost");
	file.i32(1);
	file.f32(10.0f);
	file.f32(20.0f);
	file.i32(0);
	file.i32(3);
	file.i32(-1);
	file.i32(0x12);
	file.i32(7);
	file.f32(0.7f);
	file.i32(1);							// the start: object 1, point 0
	file.i32(0);
	file.text("");

	MapFile map;
	std::string error;
	HANATOKA_CHECK(parseMap("t", file.mBytes, map, error));
	HANATOKA_CHECK(map.mVersion == 2 && map.mHeaderValue == 4 && map.mObjectVersion == 2);
	HANATOKA_CHECK_EQUAL(map.mLayers.size(), size_t(1));
	const MapLayer& layer = map.mLayers[0];
	HANATOKA_CHECK(layer.mName == "Main" && layer.mTileSet == "TileSets/Tiles.gfx" && layer.mValueA == -1);
	HANATOKA_CHECK(layer.mWidth == 2 && layer.mHeight == 1 && layer.mValues[3] == 0.25f);
	HANATOKA_CHECK(layer.mTiles == std::vector<uint16>({ 5, 0x1234 }));
	HANATOKA_CHECK_EQUAL(map.mObjects.size(), size_t(2));
	HANATOKA_CHECK(map.mObjects[0].mType == "Skater" && map.mObjects[0].mValue == -1 && map.mObjects[0].mX == 176.0f);
	const MapObject& post = map.mObjects[1];
	HANATOKA_CHECK(post.mType == "FirePost" && post.mPoints.size() == 1 && post.mPoints[0].mY == 20.0f);
	HANATOKA_CHECK(post.mLinks[0] == 3 && post.mLinks[1] == -1 && post.mOptional == 0x12);
	HANATOKA_CHECK(post.mInts[0] == 0 && post.mInts[1] == 7 && post.mInts[2] == 0 && post.mFloats[0] == 0.7f);
	HANATOKA_CHECK(map.mStartObject == 1 && map.mStartPoint == 0 && map.mPicture.empty());
}

HANATOKA_TEST(Map_Menu)
{
	// Version 1 (the menus): no picture name; objects version 1: no second position
	MapWriter file;
	file.header(1);
	file.i32(0);
	file.i32(1);
	file.i32(1);
	file.f32(1.0f);
	file.f32(2.0f);
	file.i32(0);
	file.text("Decor0");
	file.i32(0);
	file.i32(0);
	file.i32(-1);
	file.i32(-1);
	file.i32(0);
	file.i32(-1);
	file.i32(-1);

	MapFile map;
	std::string error;
	HANATOKA_CHECK(parseMap("t", file.mBytes, map, error));
	HANATOKA_CHECK(map.mLayers.empty() && map.mObjects.size() == 1 && map.mObjects[0].mType == "Decor0");

	// Cut short, or not a map
	file.mBytes.resize(file.mBytes.size() - 2);
	HANATOKA_CHECK(!parseMap("t", file.mBytes, map, error));
	HANATOKA_CHECK_EQUAL(error, "'t': cut short");
	HANATOKA_CHECK(!parseMap("t", { 1, 2, 3, 4, 5, 6, 7, 8 }, map, error));
	HANATOKA_CHECK_EQUAL(error, "'t': not a map (MRDT LEVL)");
}
