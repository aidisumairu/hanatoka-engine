/*
*	Level maps (HMAP): header checks, name tables, terrain, objects with scripts, items and paths, the sort, errors.
*/

#include "framework/Test.h"
#include "airstrike/formats/LevelMap.h"

#include <cstring>


using namespace hanatoka::airstrike;

namespace
{
	class MapBuilder
	{
	public:
		void u8(uint8 value)				{ mBytes.push_back(value); }
		void u16(uint16 value)				{ u8(uint8(value)); u8(uint8(value >> 8)); }
		void u32(uint32 value)				{ u16(uint16(value)); u16(uint16(value >> 16)); }
		void f32(float value)				{ uint32 bits; std::memcpy(&bits, &value, 4); u32(bits); }
		void name(std::string_view text)	{ u8(uint8(text.size() + 1)); for (char c : text) u8(uint8(c)); u8(0); }

		void object(uint16 type, uint16 x, uint16 y, uint8 direction, uint8 item, std::string_view script, uint16 flag,
			uint16 points)
		{
			u16(type); u16(x); u16(y); u8(direction); u8(item); u16(points);
			if (script.empty())
				u8(0);
			else
				name(script);
			u16(flag);
		}

		std::vector<uint8> mBytes;
	};

	ObjectTable makeObjects()
	{
		ObjectTable objects;
		std::vector<std::string> warnings;
		objects.parse("t", "tree { }\ntank { }\nitem_star { }\nitem_life { }\n", warnings);
		return objects;
	}

	// 2 x 3 cells, objects: a tank on a path with a script, a tree, a second tree carrying a star
	std::vector<uint8> makeMap()
	{
		MapBuilder map;
		map.u32(HMAP_MAGIC); map.u32(2); map.u32(2); map.u32(3);
		map.u32(3);						// objects
		map.u32(2);						// types
		map.u32(2);						// items
		map.name("tank"); map.name("tree");
		map.name("item_life"); map.name("item_star");
		for (int cell = 0; cell < 6; ++cell)
		{
			map.u8(uint8(10 * cell));	// height
			map.u8(1); map.u8(2); map.u8(uint8(cell));
		}
		map.object(0, 1, 2, 4, 1, "scripts\\tanks\\tank.scr", 0, 2);
		map.u32(1); map.u32(2); map.u32(1); map.f32(0.5f); map.f32(1.0f); map.f32(-1.0f); map.f32(2.0f); map.f32(100.0f);
		map.u32(0); map.u32(0); map.u32(0); map.f32(0.0f); map.f32(0.0f); map.f32(0.0f); map.f32(0.0f); map.f32(50.0f);
		map.object(1, 0, 2, 0, 0, "", 0xFFFF, 0);
		map.object(1, 1, 1, 15, 2, "", 9318, 0);		// a junk flag, as some maps have
		return map.mBytes;
	}
}


HANATOKA_TEST(LevelMap_Read)
{
	const ObjectTable objects = makeObjects();
	LevelMap map;
	std::string error;
	std::vector<std::string> warnings;
	HANATOKA_CHECK(parseLevelMap("maps\\t.hsc", makeMap(), objects, map, error, &warnings));
	HANATOKA_CHECK(warnings.empty());
	HANATOKA_CHECK(map.mWidth == 2 && map.mLength == 3);
	HANATOKA_CHECK_EQUAL(map.mTypeNames[1], "tree");
	HANATOKA_CHECK_EQUAL(map.mHeights[5], uint8(50));
	HANATOKA_CHECK(map.mTiles[5].mSet == 1 && map.mTiles[5].mIndex == 2 && map.mTiles[5].mRotation == 5);
	HANATOKA_CHECK_EQUAL(map.mStarCount, 1);

	// Sorted by the cell along the level, equal ones in file order: (y 1) tree+star, (y 2) tank, (y 2) tree
	HANATOKA_CHECK_EQUAL(map.mObjects.size(), size_t(3));
	const MapObject& first = map.mObjects[0];
	HANATOKA_CHECK(first.mY == 1 && first.mType == objects.find("tree") && first.mItem == objects.find("item_star"));
	HANATOKA_CHECK_EQUAL(first.mDirection, uint8(15));
	HANATOKA_CHECK(!first.mHasPath && !first.mPathFlag);

	const MapObject& tank = map.mObjects[1];
	HANATOKA_CHECK(tank.mType == objects.find("tank") && tank.mX == 1 && tank.mY == 2);
	HANATOKA_CHECK_EQUAL(tank.mItem, objects.find("item_life"));
	HANATOKA_CHECK_EQUAL(tank.mScript, "scripts\\tanks\\tank.scr");
	HANATOKA_CHECK(tank.mHasPath && !tank.mPathFlag && tank.mPath.size() == 2);
	const MapPathPoint& point = tank.mPath[0];
	HANATOKA_CHECK(point.mX == 60 && point.mY == 100);			// cells × 40 + 20
	HANATOKA_CHECK_EQUAL(point.mKind, 1);
	HANATOKA_CHECK(point.mValues[0] == 40.0f && point.mValues[1] == 60.0f && point.mValues[2] == -20.0f);
	HANATOKA_CHECK_EQUAL(point.mLast, 100.0f);					// not scaled
	HANATOKA_CHECK(tank.mPath[1].mX == 20 && tank.mPath[1].mLast == 50.0f);

	HANATOKA_CHECK(map.mObjects[2].mType == objects.find("tree") && map.mObjects[2].mX == 0);
}

HANATOKA_TEST(LevelMap_Errors)
{
	const ObjectTable objects = makeObjects();
	LevelMap map;
	std::string error;
	const std::vector<uint8> good = makeMap();

	std::vector<uint8> bad = good;
	bad[0] = 'X';
	HANATOKA_CHECK(!parseLevelMap("m", bad, objects, map, error));
	HANATOKA_CHECK_EQUAL(error, "'m': File header corrupted.");

	bad = good;
	bad[4] = 3;
	HANATOKA_CHECK(!parseLevelMap("m", bad, objects, map, error));
	HANATOKA_CHECK_EQUAL(error, "'m': Illegal file version.");

	bad = good;
	bad[16] = 0x01; bad[17] = 0x40;								// 0x4001 objects
	HANATOKA_CHECK(!parseLevelMap("m", bad, objects, map, error));
	HANATOKA_CHECK_EQUAL(error, "'m': Too many map objects.");

	bad = good;
	bad.resize(bad.size() - 3);
	HANATOKA_CHECK(!parseLevelMap("m", bad, objects, map, error));

	HANATOKA_CHECK(!parseLevelMap("m", std::vector<uint8>(10, 0), objects, map, error));

	// An unknown object name is a warning and object number 0, as the game logs it
	ObjectTable fewer;
	std::vector<std::string> warnings;
	fewer.parse("t", "tree { }\nitem_star { }\nitem_life { }\n", warnings);
	HANATOKA_CHECK(parseLevelMap("m", good, fewer, map, error, &warnings));
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(1));
	HANATOKA_CHECK_EQUAL(warnings[0], "ERROR: Unknown object 'tank'.");
	HANATOKA_CHECK_EQUAL(map.mObjects[1].mType, uint16(0));
}
