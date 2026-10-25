/*
*	The terrain: the height resampling, positions, both branches' normals and sunlight, the sequels' water alpha, the
*	generated textures, tile texture coordinates.
*/

#include "framework/Test.h"
#include "airstrike/world/Terrain.h"

#include <cmath>


using namespace hanatoka::airstrike;

namespace
{
	bool near(float a, float b)				{ return std::fabs(a - b) < 1e-4f; }

	LevelMap makeMap(uint32 width, uint32 length, std::vector<uint8> heights)
	{
		LevelMap map;
		map.mWidth = width;
		map.mLength = length;
		map.mHeights = std::move(heights);
		map.mTiles.resize(size_t(width) * length);
		return map;
	}

	LevelDef makeLevel(float sunZ)
	{
		LevelDef level;
		level.mHeightMin = 0.0f;
		level.mHeightMax = 255.0f;
		level.mSun = { 0.5f, 0.5f, 0.5f, 0.0f, 0.0f, sunZ, 0.25f, 0.25f, 0.25f };
		return level;
	}

	TgaImage makeImage(uint8 value)
	{
		TgaImage image;
		image.mWidth = image.mHeight = 256;
		image.mPixels.assign(size_t(256) * 256 * 4, value);
		return image;
	}
}


HANATOKA_TEST(Terrain_Resample)
{
	// 2 x 2 to 3 x 3: halfway values, each step rounded to even
	const std::vector<uint8> source = { 0, 100, 200, 50 };
	const std::vector<uint8> out = resampleHeights(source.data(), 2, 2, 3, 3);
	HANATOKA_CHECK(out == std::vector<uint8>({ 0, 50, 100, 100, 88, 75, 200, 125, 50 }));

	// 3 cells to 4 vertices: the cells stretch over the extra vertex
	const std::vector<uint8> ramp = { 0, 120, 240 };
	HANATOKA_CHECK(resampleHeights(ramp.data(), 3, 1, 4, 2) == std::vector<uint8>({ 0, 80, 160, 240, 0, 80, 160, 240 }));
}

HANATOKA_TEST(Terrain_FlatAndSunlight)
{
	const LevelMap map = makeMap(2, 2, { 255, 255, 255, 255 });
	LevelDef level = makeLevel(1.0f);
	level.mHeightMax = 100.0f;
	for (EngineVersion version : { EngineVersion::AirStrike3D, EngineVersion::AirStrike3DII })
	{
		const Terrain terrain = buildTerrain(map, level, version);
		HANATOKA_CHECK(terrain.mColumns == 3 && terrain.mRows == 3);
		HANATOKA_CHECK(terrain.mPositions[5][0] == 80.0f && terrain.mPositions[5][1] == 40.0f);
		HANATOKA_CHECK(terrain.mPositions[5][2] == 100.0f);
		HANATOKA_CHECK(terrain.mTexCoords[8][0] == 0.0625f && terrain.mDetailTexCoords[8][1] == 0.5f);
		HANATOKA_CHECK(near(terrain.mNormals[4][2], 1.0f) && near(terrain.mNormals[0][2], 1.0f));
		HANATOKA_CHECK(terrain.mColors[4][0] == 191);			// (0.5 + 0.25) x 255 = 191.25
		HANATOKA_CHECK(!terrain.mWater && terrain.mWaterAlpha.empty());
	}

	// Facing away from the sun: AirStrike 3D takes the ambient value unscaled (black), the sequels clamp the light at 0
	level.mSun[5] = -1.0f;
	HANATOKA_CHECK_EQUAL(buildTerrain(map, level, EngineVersion::AirStrike3D).mColors[4][1], uint8(0));
	HANATOKA_CHECK_EQUAL(buildTerrain(map, level, EngineVersion::AirStrike3DII).mColors[4][1], uint8(64));
}

HANATOKA_TEST(Terrain_Normals)
{
	// Heights rising 80 per vertex across: z = x * 2
	const LevelMap map = makeMap(3, 2, { 0, 120, 240, 0, 120, 240 });
	const LevelDef level = makeLevel(1.0f);

	// AirStrike 3D II: slopes from the neighbours, (-2, 0, 1) and (0, 0, 1) combined; none at the edge
	const Terrain sequel = buildTerrain(map, level, EngineVersion::AirStrike3DII);
	const Vector3& middle = sequel.mNormals[4 + 1];				// row 1, column 1
	HANATOKA_CHECK(near(middle[0], -0.525731f) && near(middle[1], 0.0f) && near(middle[2], 0.850651f));
	HANATOKA_CHECK(near(sequel.mNormals[4][0], 0.0f) && near(sequel.mNormals[4][2], 1.0f));

	// AirStrike 3D: the plane's own normal everywhere
	const Terrain first = buildTerrain(map, level, EngineVersion::AirStrike3D);
	for (size_t v : { size_t(0), size_t(5), size_t(11) })
		HANATOKA_CHECK(near(first.mNormals[v][0], -0.894427f) && near(first.mNormals[v][1], 0.0f) && near(first.mNormals[v][2], 0.447214f));
}

HANATOKA_TEST(Terrain_WaterAlpha)
{
	const LevelMap map = makeMap(1, 8, std::vector<uint8>(8, 40));
	LevelDef level = makeLevel(1.0f);
	level.mWaterTexture = "water\\water.tga";
	level.mWaterHeight = 50.0f;
	const Terrain terrain = buildTerrain(map, level, EngineVersion::AirStrike3DII);
	HANATOKA_CHECK(terrain.mWater && terrain.mWaterHeight == 50.0f);
	HANATOKA_CHECK_EQUAL(terrain.mWaterAlpha[0], 0.625f);
	HANATOKA_CHECK_EQUAL(terrain.mWaterAlpha[2 * 7 + 1], 0.625f);	// row 7
	HANATOKA_CHECK_EQUAL(terrain.mWaterAlpha[2 * 8], -1.0f);		// row 8: past the last 8-row block, keeps -1
	// Below the water line the sunlight darkens towards hmin: 0.75 x 40 / 50 x 255
	HANATOKA_CHECK_EQUAL(terrain.mColors[0][0], uint8(153));
	HANATOKA_CHECK(buildTerrain(map, level, EngineVersion::AirStrike3D).mWaterAlpha.empty());
}

HANATOKA_TEST(Terrain_GeneratedTexture)
{
	const TgaImage layer0 = makeImage(0);
	const TgaImage layer1 = makeImage(80);
	const TgaImage layer2 = makeImage(160);
	const TgaImage layer3 = makeImage(240);
	const std::array<const TgaImage*, 4> layers = { &layer0, &layer1, &layer2, &layer3 };

	// Height 43: halfway from texture1 to texture2
	LevelMap map = makeMap(1, 64, std::vector<uint8>(64, 43));
	HANATOKA_CHECK_EQUAL(terrainTextureCount(map), uint32(2));
	std::vector<uint8> texture = buildTerrainTexture(map, 1, layers);
	HANATOKA_CHECK_EQUAL(texture.size(), size_t(256 * 256 * 3));
	HANATOKA_CHECK(texture[0] == 40 && texture[texture.size() - 1] == 40);

	// Height 86: texture2 exactly; 255: texture3 to texture4, 0.965 of the way
	map.mHeights.assign(64, 86);
	HANATOKA_CHECK_EQUAL(buildTerrainTexture(map, 0, layers)[100], uint8(80));
	map.mHeights.assign(64, 255);
	HANATOKA_CHECK_EQUAL(buildTerrainTexture(map, 0, layers)[100], uint8(237));

	// A missing texture reads black
	const std::array<const TgaImage*, 4> missing = { &layer0, &layer1, &layer2, nullptr };
	HANATOKA_CHECK_EQUAL(buildTerrainTexture(map, 0, missing)[100], uint8(6));
	HANATOKA_CHECK(buildTerrainTexture(map, 2, layers)[0] == 0);	// past the map
}

HANATOKA_TEST(Terrain_Tiles)
{
	HANATOKA_CHECK_EQUAL(tileSheetPath(5), "tiles\\tiles5.tga");
	HANATOKA_CHECK_EQUAL(tileSheetPath(0xff), "tiles\\tiles-1.tga");

	// A 256 x 128 sheet: 4 x 2 tiles; index 5 is the second row's second piece
	MapTile tile = { 1, 5, 0 };
	auto coords = computeTileTexCoords(tile, 256, 128, EngineVersion::AirStrike3DII);
	HANATOKA_CHECK(coords.has_value());
	HANATOKA_CHECK((*coords)[0][0] == 0.251953125f && (*coords)[0][1] == 0.00390625f);	// half a texel in
	HANATOKA_CHECK((*coords)[2][0] == 0.498046875f && (*coords)[2][1] == 0.49609375f);
	coords = computeTileTexCoords(tile, 256, 128, EngineVersion::AirStrike3D);
	HANATOKA_CHECK((*coords)[0][0] == 0.25f && (*coords)[0][1] == 0.0f && (*coords)[2][0] == 0.5f && (*coords)[2][1] == 0.5f);

	// Quarter turns: corner 0 takes the next corner's coordinates round the tile
	tile.mRotation = 3;
	coords = computeTileTexCoords(tile, 256, 128, EngineVersion::AirStrike3D);
	HANATOKA_CHECK((*coords)[0][0] == 0.25f && (*coords)[0][1] == 0.5f && (*coords)[1][1] == 0.0f);
	tile.mRotation = 6;
	coords = computeTileTexCoords(tile, 256, 128, EngineVersion::AirStrike3D);
	HANATOKA_CHECK((*coords)[0][0] == 0.5f && (*coords)[0][1] == 0.5f && (*coords)[2][0] == 0.25f && (*coords)[2][1] == 0.0f);
	tile.mRotation = 9;
	coords = computeTileTexCoords(tile, 256, 128, EngineVersion::AirStrike3D);
	HANATOKA_CHECK((*coords)[0][0] == 0.5f && (*coords)[0][1] == 0.0f && (*coords)[3][0] == 0.25f);
	tile.mRotation = 49;													// as some cells have: no turn
	coords = computeTileTexCoords(tile, 256, 128, EngineVersion::AirStrike3D);
	HANATOKA_CHECK((*coords)[0][0] == 0.25f && (*coords)[0][1] == 0.0f);

	// Past the sheet (index 54 of 8, as in the data): outside 0 ... 1; a negative index; a sheet narrower than a tile
	tile = { 2, 54, 0 };
	coords = computeTileTexCoords(tile, 256, 128, EngineVersion::AirStrike3D);
	HANATOKA_CHECK((*coords)[0][0] == 0.5f && (*coords)[0][1] == -6.0f);
	tile = { 2, 0xff, 0 };
	coords = computeTileTexCoords(tile, 256, 128, EngineVersion::AirStrike3D);
	HANATOKA_CHECK((*coords)[0][0] == -0.25f && (*coords)[0][1] == 0.5f);
	HANATOKA_CHECK(!computeTileTexCoords(tile, 32, 128, EngineVersion::AirStrike3D));
}

HANATOKA_TEST(Terrain_Height)
{
	Terrain terrain;
	terrain.mColumns = 2;
	terrain.mRows = 2;
	terrain.mPositions = { { 0, 0, 0 }, { 40, 0, 40 }, { 0, 40, 80 }, { 40, 40, 120 } };
	HANATOKA_CHECK_EQUAL(terrainHeight(terrain, 20.0f, 20.0f), 60.0f);		// (0 + 20) and (80 + 20), then halfway
	HANATOKA_CHECK_EQUAL(terrainHeight(terrain, 0.0f, 0.0f), 0.0f);
	HANATOKA_CHECK_EQUAL(terrainHeight(terrain, 20.0f, 0.0f), 20.0f);
	HANATOKA_CHECK_EQUAL(terrainHeight(terrain, -1.0f, 10.0f), 0.0f);
	HANATOKA_CHECK_EQUAL(terrainHeight(terrain, 100.0f, 10.0f), 0.0f);		// past columns × 40
}

HANATOKA_TEST(Terrain_Waves)
{
	// 3 × 3 flat ground at 0, water at 20: alpha 1 everywhere; only the middle row moves
	Terrain terrain;
	terrain.mColumns = 3;
	terrain.mRows = 3;
	for (uint32 v = 0; v < 9; ++v)
		terrain.mPositions.push_back({ float(v % 3) * 40.0f, float(v / 3) * 40.0f, 0.0f });
	terrain.mWater = true;
	terrain.mWaterHeight = 20.0f;
	terrain.mWaterAlpha.assign(9, 1.0f);
	HANATOKA_CHECK_EQUAL(waveHeight(terrain, 1, 0.0f), 0.0f);				// the first row: the terrain's z
	HANATOKA_CHECK_EQUAL(waveHeight(terrain, 7, 0.0f), 0.0f);				// the last row
	HANATOKA_CHECK(near(waveHeight(terrain, 3, 0.0f), float(20.0 + std::sin(0.75) * 8.0)));
	HANATOKA_CHECK(near(waveHeight(terrain, 4, 1.0f), float(20.0 + (std::sin(1.75) + std::sin(2.0)) * 8.0)));
	terrain.mWaterAlpha[4] = 0.0f;											// above the water
	HANATOKA_CHECK_EQUAL(waveHeight(terrain, 4, 1.0f), 0.0f);
	HANATOKA_CHECK(near(waterSurfaceHeight(terrain, 0.0f, 40.0f, 0.0f), waveHeight(terrain, 3, 0.0f)));
	terrain.mWater = false;
	HANATOKA_CHECK_EQUAL(waterSurfaceHeight(terrain, 0.0f, 40.0f, 0.0f), 0.0f);

	// Level ground: the angles' axes for yaw 0 (side x, forward y, up z); a slope rising along x tilts up towards −x
	const Axes flat = surfaceAxes([](float, float) { return 0.0f; }, 100.0f, 100.0f, 0.0f);
	HANATOKA_CHECK(near(flat[0], 1.0f) && near(flat[4], 1.0f) && near(flat[8], 1.0f));
	const Axes slope = surfaceAxes([](float x, float) { return x; }, 100.0f, 100.0f, 0.0f);
	HANATOKA_CHECK(near(slope[6], -std::sqrt(0.5f)) && near(slope[8], std::sqrt(0.5f)) && near(slope[4], 1.0f));
}
