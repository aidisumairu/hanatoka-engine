/*
*	Pizza Panic's maps (`Maps/<name>`, docs/formats/maps.md): the levels, the races and the menus alike. A `MRDT` `LEVL`
*	file: tile layers (each on a `.gfx` tile set) and objects (by type name, with a position, a path and optional
*	values), as the game's `Map_Load` reads them. Fields whose use isn't read yet keep neutral names (P4).
*
*	  MapFile map;
*	  std::string error;
*	  if (!parseMap("Maps/Level01", bytes, map, error))
*	      report(error);
*	  for (const MapLayer& layer : map.mLayers)
*	      draw(layer.mTileSet, layer.mTiles);			// layer.mWidth × layer.mHeight tile numbers
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::pizzapanic
{

	struct MapLayer
	{
		std::string mName;							// BG1 … BG3, Back, Main, Front, …
		int32 mValueA = 0;							// −1 in every layer
		int32 mValueB = 0;							// 0 in every layer
		std::string mTileSet;						// "TileSets/Tiles.gfx"
		uint32 mWidth = 0;							// in tiles (32 × 32 pixels)
		uint32 mHeight = 0;
		std::array<float, 4> mValues {};			// the scroll when saved (x, y), the scroll factors (x, y): BG1 29, 48, 1, 0.25
		int32 mWrapX = 0;							// non-zero: repeats left to right (no scroll limit)
		int32 mWrapY = 0;							// non-zero: repeats top to bottom
		std::vector<uint16> mTiles;					// row by row: frame numbers of the tile set, 0 empty
	};

	struct MapPoint
	{
		float mX = 0.0f;
		float mY = 0.0f;
	};

	struct MapObject
	{
		std::string mType;							// a registered type: "Skater", "Cone", "Decor17", "Level", …
		float mX = 0.0f;
		float mY = 0.0f;
		int32 mValue = 0;							// non-zero: drawn mirrored (−1 on the skater)
		float mX2 = 0.0f;							// object version 2
		float mY2 = 0.0f;
		int32 mValue2 = 0;
		std::vector<MapPoint> mPoints;				// a path (lifts, fire posts, the exit)
		int32 mValue3 = 0;							// the path: 0 there and back, else a loop
		std::array<int32, 2> mLinks { -1, -1 };		// the world map's levels chain by the first; second ≥ 0: not made
		uint32 mOptional = 0;						// which of mInts (bits 0-3) and mFloats (4-7) the file holds
		std::array<int32, 4> mInts {};
		std::array<float, 4> mFloats {};
	};

	struct MapFile
	{
		int32 mVersion = 0;							// 1 (the menus) or 2 (the levels, the races, the world map)
		int32 mHeaderValue = -1;					// version > 0: 0, 3 … 6 or −1 (the music's tune? P4)
		std::vector<MapLayer> mLayers;
		int32 mObjectVersion = 0;					// 1 or 2
		std::vector<MapObject> mObjects;
		int32 mStartObject = -1;					// ≥ 0: the object made current (past the end: the first)
		int32 mStartPoint = -1;						// ≥ 0: its current point
		std::string mPicture;						// version 2: an image loaded with the map (empty in every file)
	};

	// False with `error` for a file that isn't a map or is cut short
	bool parseMap(std::string_view fileName, const std::vector<uint8>& data, MapFile& map, std::string& error);

}
