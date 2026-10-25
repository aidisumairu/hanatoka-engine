/*
*	The AirStrike engine's terrain, built from a level map and its level-list entry as the game builds it at level load
*	(`R_BuildTerrain`; docs/formats/terrain.md): a grid of vertices one more than the map's cells each way, 40 units
*	apart, heights resampled from the map, sunlight baked into vertex colours; per 32 map rows a generated 256 × 256
*	texture blending the level's four terrain textures by height; tiles from the map's per-cell tile bytes.
*
*	  Terrain terrain = buildTerrain(map, level, version);
*	  for (uint32 chunk = 0; chunk < terrainTextureCount(map); ++chunk)
*	      upload(buildTerrainTexture(map, chunk, textures));		// the level's texture1 … texture4
*
*	Renderer-agnostic: no draw order, strips or culling here (the page describes the game's).
*/

#pragma once

#include "airstrike/EngineVersion.h"
#include "airstrike/Vector.h"
#include "airstrike/formats/LevelList.h"
#include "airstrike/formats/LevelMap.h"
#include "airstrike/formats/TgaImage.h"

#include <array>
#include <optional>
#include <string>
#include <vector>


namespace hanatoka::airstrike
{

	inline constexpr float TERRAIN_CELL_SIZE = 40.0f;		// world units between vertices
	inline constexpr uint32 TERRAIN_TEXTURE_SIZE = 256;		// the generated textures, square
	inline constexpr uint32 TERRAIN_TEXTURE_ROWS = 32;		// map rows per generated texture
	inline constexpr uint32 TERRAIN_TEXTURE_LAYERS = 4;		// texture1 … texture4
	inline constexpr uint32 TERRAIN_TILE_SIZE = 64;			// pixels per tile in a tile sheet

	struct Terrain
	{
		uint32 mColumns = 0;						// the map's width + 1
		uint32 mRows = 0;							// the map's length + 1
		std::vector<uint8> mHeights;				// resampled, mColumns × mRows, row by row
		std::vector<Vector3> mPositions;			// x = column × 40, y = row × 40, z between hmin and hmax
		std::vector<Vector3> mNormals;
		std::vector<std::array<float, 2>> mTexCoords;		// column / 32, row / 32: the generated texture of row / 32 (repeating)
		std::vector<std::array<float, 2>> mDetailTexCoords;	// column / 4, row / 4: detail.tga
		std::vector<std::array<uint8, 3>> mColors;	// the sunlight, RGB
		bool mWater = false;						// the level names a water texture
		float mWaterHeight = 0.0f;
		std::vector<float> mWaterAlpha;				// the sequels: per vertex, 0 above the water to 1 at 16 units below
		// The sequels: per 8-row block its water strips (vertex indices, pairs (v + columns, v) along a row; its rows from
		// the last to the first), where a cell reaches the water (0x41bb60)
		std::vector<std::vector<std::vector<uint32>>> mWaterStrips;
	};

	// The game's resampling (fixed point 16.16, bilinear, edges clamped; each step rounded to a byte)
	std::vector<uint8> resampleHeights(const uint8* source, uint32 width, uint32 length, uint32 outWidth, uint32 outLength);

	Terrain buildTerrain(const LevelMap& map, const LevelDef& level, EngineVersion version);

	// G_TerrainHeight (AirStrike 3D II 0x41a1e0): the vertices' z, bilinear (x first, then y; float steps), 0 below 0 or
	// past columns × 40 / rows × 40. A point in the last column reads the next row's first vertex as the original does
	// (shortcut: past the last row the original reads beyond its array; this reads 0 there)
	float terrainHeight(const Terrain& terrain, float x, float y);

	// The sequels' waves (R_WaterWaves 0x41d8d0): a water vertex's z at the clock `time`; with alpha under 0.0001 (above the
	// water, or a row no block reaches) or on the first or last row, the terrain's z
	float waveHeight(const Terrain& terrain, size_t vertex, float time);

	// G_WaterHeight (0x41d530): the waves' z at (x, y), bilinear as terrainHeight; without water the terrain's height
	// (shortcut: the original reads the wave grid as the last draw of that leaf left it; this computes it at `time`)
	float waterSurfaceHeight(const Terrain& terrain, float x, float y, float time);

	// G_TerrainAxes / G_WaterAxes (0x41a360 / 0x41d6d0): the axes of a thing standing on a surface: up the normal of the
	// heights at (x − 10, y + 15), (x + 10, y + 15), (x, y − 25); forward the yaw's (degrees, + 90°) along that plane;
	// the side forward × up; each normalised (the sequels' single precision)
	template<typename Height>
	Axes surfaceAxes(const Height& height, float x, float y, float yaw)
	{
		const float left = x - 10.0f, right = x + 10.0f, front = y + 15.0f, back = y - 25.0f;
		const float hBack = height(x, back);
		const float dLeft = height(left, front) - hBack, dRight = height(right, front) - hBack;
		const float ax = left - x, bx = right - x, dy = front - back;
		Vector3 up = { dLeft * dy - dy * dRight, ax * dRight - bx * dLeft, bx * dy - ax * dy };
		normalizeVectorSingle(up);
		const double angle = (double(yaw) + 90.0) * 0.017453292519943295;
		const float c = float(std::cos(angle)), s = float(std::sin(angle));
		const float along = c * up[0] + s * up[1] + up[2] * 0.0f;
		Vector3 forward = { c - along * up[0], s - up[1] * along, 0.0f - along * up[2] };
		normalizeVectorSingle(forward);
		Vector3 side = { forward[1] * up[2] - forward[2] * up[1], up[0] * forward[2] - forward[0] * up[2],
			forward[0] * up[1] - up[0] * forward[1] };
		normalizeVectorSingle(side);
		return { side[0], side[1], side[2], forward[0], forward[1], forward[2], up[0], up[1], up[2] };
	}

	// How many generated textures a map has (one per 32 rows)
	uint32 terrainTextureCount(const LevelMap& map);

	// The level's terrain textures, i = 1 … 4 (`<textures>\texture<i>.tga`, read through the file system), and detail
	std::string terrainTexturePath(const LevelDef& level, uint32 index);
	std::string terrainDetailPath(const LevelDef& level);

	// Generated texture `chunk`: 256 × 256 RGB, row 0 at texture coordinate v = 0 (the map's first row of the chunk). Each
	// texel blends two of the four textures by the resampled map height h: h / 86 picks the pair and the mix. A texture
	// missing or smaller than 256 × 256 reads as black where it has no pixel.
	std::vector<uint8> buildTerrainTexture(const LevelMap& map, uint32 chunk,
		const std::array<const TgaImage*, TERRAIN_TEXTURE_LAYERS>& textures);

	// `tiles\tiles<set>.tga`, the set read signed as the game formats it
	std::string tileSheetPath(uint8 set);

	// A tile's texture coordinates for the cell's corners (x, y), (x + 1, y), (x + 1, y + 1), (x, y + 1), in the
	// OpenGL convention (v = 0 at the image's bottom row; index 0 is the sheet's top-left piece). Indices past the
	// sheet's pieces give coordinates outside 0 … 1 (the game relies on wrapping). Nothing for a sheet narrower or
	// lower than one tile.
	using TileTexCoords = std::array<std::array<float, 2>, 4>;
	std::optional<TileTexCoords> computeTileTexCoords(const MapTile& tile, uint32 sheetWidth, uint32 sheetHeight,
		EngineVersion version);

}
