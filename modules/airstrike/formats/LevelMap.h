/*
*	The AirStrike engine's level maps (`maps\*.hsc`, magic `HMAP`, version 2; `G_LoadMap`; docs/formats/hmap.md): the
*	terrain (a height and a tile per cell) and every object placed in the level, sorted along the level as the game
*	sorts them. One format for both engine branches.
*
*	  LevelMap map;
*	  std::string error;
*	  if (!loadLevelMap(files, "maps\\level2.hsc", objects, map, error))
*	      report(error);
*/

#pragma once

#include "airstrike/formats/ObjectDefinitions.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	inline constexpr uint32 HMAP_MAGIC = 0x50414d48;		// "HMAP"
	inline constexpr uint32 HMAP_VERSION = 2;
	inline constexpr size_t MAX_MAP_OBJECTS = 0x4000;
	inline constexpr size_t MAX_MAP_TYPES = 1024;
	inline constexpr size_t MAX_MAP_ITEMS = 256;
	inline constexpr float MAP_CELL_SIZE = 40.0f;			// world units per cell

	// A path point as the game holds it after loading: the file's cell values times 40 plus 20 (a cell's centre)
	struct MapPathPoint
	{
		int32 mX = 0;
		int32 mY = 0;
		int32 mKind = 0;							// 0, 1 or 2 in the data; unchanged
		std::array<float, 4> mValues = {};			// scaled and offset like the position
		float mLast = 0.0f;							// unchanged (e.g. 100 or 50 in the data)
	};

	// A cell's tile: a 64 × 64 piece of `tiles\tiles<set>.tga` laid over the terrain (docs/formats/hmap.md, terrain.md)
	struct MapTile
	{
		uint8 mSet = 0;								// 0 = no tile; the game formats it signed (`tiles%i`)
		uint8 mIndex = 0;							// the piece, row by row from the sheet's top left; read signed
		uint8 mRotation = 0;						// 3, 6 or 9: quarter turns (as on a clock); anything else: none
	};

	struct MapObject
	{
		uint16 mType = 0;							// object number (the low 16 bits, as the game keeps it)
		uint16 mX = 0;								// cell across the level
		uint16 mY = 0;								// cell along the level; the objects are sorted by it
		uint8 mDirection = 0;						// 0 … 15 in the data (meaning to confirm)
		int mItem = 0;								// object number of the item it leaves, 0 for none
		std::string mScript;						// compiled script to run, empty for none
		bool mHasPath = false;
		bool mPathFlag = false;						// the file's 16-bit flag, non-zero (only kept with a path)
		std::vector<MapPathPoint> mPath;
	};

	struct LevelMap
	{
		uint32 mWidth = 0;							// cells across (32 in the data)
		uint32 mLength = 0;							// cells along (256 or 128)
		std::vector<std::string> mTypeNames;		// as stored; resolved to object numbers on load
		std::vector<std::string> mItemNames;
		std::vector<uint8> mHeights;				// mWidth × mLength, row by row
		std::vector<MapTile> mTiles;				// mWidth × mLength, row by row
		std::vector<MapObject> mObjects;			// sorted by mY (stable), as the game sorts them
		int mStarCount = 0;							// objects leaving `item_star`
	};

	// Unknown object names are listed in `warnings` ("ERROR: Unknown object '%s'."); false with `error` on a missing
	// or broken file (the original stops the game there)
	bool parseLevelMap(std::string_view fileName, const std::vector<uint8>& data, const ObjectTable& objects, LevelMap& map,
		std::string& error, std::vector<std::string>* warnings = nullptr);

	bool loadLevelMap(FileSystem& files, std::string_view path, const ObjectTable& objects, LevelMap& map, std::string& error,
		std::vector<std::string>* warnings = nullptr);

}
