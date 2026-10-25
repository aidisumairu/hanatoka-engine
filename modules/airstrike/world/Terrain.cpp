/*
*	The terrain (see Terrain.h). AirStrike 3D II: R_BuildTerrain 0x41bd90 (resampling 0x41c5d0, normals 0x41b2e0,
*	sunlight 0x41b580, generated textures 0x41ab30, tiles 0x41b020, water 0x41ba70 / 0x41bb60). AirStrike 3D:
*	R_BuildTerrain 0x416fd0 (resampling 0x4185b0, generated textures 0x4167f0, tiles 0x416d00), with its own normals and
*	sunlight.
*/

#include "airstrike/world/Terrain.h"

#include <algorithm>
#include <cmath>
#include <format>


namespace hanatoka::airstrike
{

	namespace
	{
		// The x87 store of a rounded value to a byte (FISTP, round to nearest even, then the low 8 bits)
		uint8 roundToByte(double value)
		{
			return uint8(std::lrint(value) & 0xff);
		}

		Vector3 subtract(const Vector3& a, const Vector3& b)
		{
			return { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
		}

		Vector3 cross(const Vector3& a, const Vector3& b)
		{
			return { float(double(a[1]) * b[2] - double(a[2]) * b[1]), float(double(b[0]) * a[2] - double(a[0]) * b[2]),
				float(double(a[0]) * b[1] - double(b[0]) * a[1]) };
		}

		// AirStrike 3D II: central differences over the neighbouring vertices (0 at the edges), two slopes combined
		void buildNormalsFromSlopes(Terrain& terrain)
		{
			const uint32 columns = terrain.mColumns;
			for (uint32 row = 0; row < terrain.mRows; ++row)
			{
				for (uint32 column = 0; column < columns; ++column)
				{
					const size_t v = size_t(row) * columns + column;
					float dx = 0.0f;
					float dy = 0.0f;
					if (column != 0 && column != columns - 1)
						dx = float((double(terrain.mPositions[v + 1][2]) - terrain.mPositions[v - 1][2]) * 0.5 / 40.0);
					if (row != 0 && row != terrain.mRows - 1)
						dy = float((double(terrain.mPositions[v + columns][2]) - terrain.mPositions[v - columns][2]) * 0.5 / 40.0);
					Vector3 alongX = { -dx, 0.0f, 1.0f };
					Vector3 alongY = { 0.0f, -dy, 1.0f };
					normalizeVector(alongX);
					normalizeVector(alongY);
					Vector3 normal = { alongY[0] + alongX[0], alongY[1] + alongX[1], alongY[2] + alongX[2] };
					normalizeVector(normal);
					terrain.mNormals[v] = normal;
				}
			}
		}

		// AirStrike 3D: two triangles per cell, (v, v+1, v+W+1) and (v, v+W+1, v+W); a vertex's normal averages the
		// angles (acos of each component, then cos of the mean) of the triangles that touch it
		void buildNormalsFromTriangles(Terrain& terrain)
		{
			const uint32 columns = terrain.mColumns;
			const uint32 rows = terrain.mRows;
			const std::vector<Vector3>& p = terrain.mPositions;
			std::vector<Vector3> faces(size_t(columns - 1) * (rows - 1) * 2);
			for (uint32 row = 0; row + 1 < rows; ++row)
			{
				for (uint32 column = 0; column + 1 < columns; ++column)
				{
					const size_t v = size_t(row) * columns + column;
					const size_t f = (size_t(row) * (columns - 1) + column) * 2;
					faces[f] = cross(subtract(p[v + 1], p[v]), subtract(p[v + columns + 1], p[v]));
					faces[f + 1] = cross(subtract(p[v + columns + 1], p[v]), subtract(p[v + columns], p[v]));
					normalizeVector(faces[f]);
					normalizeVector(faces[f + 1]);
				}
			}

			for (uint32 row = 0; row < rows; ++row)
			{
				for (uint32 column = 0; column < columns; ++column)
				{
					Vector3 sum = {};
					int count = 0;
					const auto add = [&](size_t face)
					{
						for (size_t k = 0; k < 3; ++k)
							sum[k] = float(double(sum[k]) + float(std::acos(double(faces[face][k]))));
						++count;
					};
					// In the game's order: its own cell, the cell to the left, below-left, below
					const ptrdiff_t b = (ptrdiff_t(row) * (columns - 1) + column) * 2;
					const ptrdiff_t below = 2 * ptrdiff_t(columns);
					if (column + 1 < columns && row + 1 < rows)
					{
						add(size_t(b));
						add(size_t(b + 1));
					}
					if (column > 0)
					{
						if (row + 1 < rows)
							add(size_t(b - 2));
						if (row > 0)
						{
							add(size_t(b - below + 1));
							add(size_t(b - below));
						}
					}
					if (column + 1 < columns && row > 0)
						add(size_t(b - below + 3));

					Vector3 normal = {};
					if (count != 0)
					{
						for (size_t k = 0; k < 3; ++k)
							normal[k] = float(std::cos(double(float(double(sum[k]) / count))));
						normalizeVector(normal);
					}
					terrain.mNormals[size_t(row) * columns + column] = normal;
				}
			}
		}

		void buildSunlight(Terrain& terrain, const LevelDef& level, EngineVersion version)
		{
			const std::array<float, 3> color = { level.mSun[0], level.mSun[1], level.mSun[2] };
			Vector3 direction = { level.mSun[3], level.mSun[4], level.mSun[5] };
			const std::array<float, 3> ambient = { level.mSun[6], level.mSun[7], level.mSun[8] };
			normalizeVector(direction);

			float water = 1.0f;
			for (size_t v = 0; v < terrain.mPositions.size(); ++v)
			{
				const Vector3& n = terrain.mNormals[v];
				const float z = terrain.mPositions[v][2];
				// Darker towards hmin below the water line
				if (terrain.mWater)
				{
					water = (terrain.mWaterHeight <= z) ? 1.0f
						: float((double(z) - level.mHeightMin) / (double(terrain.mWaterHeight) - level.mHeightMin));
				}
				float light = float(double(n[2]) * direction[2] + double(n[0]) * direction[0] + double(n[1]) * direction[1]);

				std::array<uint8, 3>& out = terrain.mColors[v];
				if (version == EngineVersion::AirStrike3D)
				{
					// Facing away from the sun: the ambient value itself, unscaled (round(0.3) = 0: black)
					if (!(light > 1.0f || light > 0.0f))
					{
						for (size_t k = 0; k < 3; ++k)
							out[k] = roundToByte(ambient[k]);
						continue;
					}
					light = std::min(light, 1.0f);
					for (size_t k = 0; k < 3; ++k)
					{
						const double value = (double(color[k]) * light + ambient[k]) * 255.0 * water;
						out[k] = roundToByte(std::min(value, 255.0));
					}
				}
				else
				{
					light = std::clamp(light, 0.0f, 1.0f);
					for (size_t k = 0; k < 3; ++k)
					{
						const double value = (double(color[k]) * light + ambient[k]) * water * 255.0;
						out[k] = roundToByte(std::min(value, 255.0));
					}
				}
			}
		}

		// The sequels' water: alpha per vertex (0x41bb60); the vertex rows its 8-row blocks don't reach keep -1
		void buildWaterAlpha(Terrain& terrain, uint32 mapLength)
		{
			terrain.mWaterAlpha.assign(terrain.mPositions.size(), -1.0f);
			terrain.mWaterStrips.assign(mapLength / 8, {});
			const uint32 columns = terrain.mColumns;
			const float height = terrain.mWaterHeight;
			const auto above = [&](size_t v) { return height < terrain.mPositions[v][2]; };
			for (uint32 block = 0; block < mapLength / 8; ++block)
			{
				for (int k = 7; k >= 0; --k)
				{
					const uint32 row = block * 8 + uint32(k);
					if (row + 1 >= terrain.mRows)
						continue;
					std::vector<uint32> strip;
					for (uint32 column = 0; column < columns; ++column)
					{
						const size_t v = size_t(row) * columns + column;
						const float z = terrain.mPositions[v][2];
						float alpha = 0.0f;
						if (z <= height)
							alpha = std::min(float((double(height) - z) / 16.0), 1.0f);
						terrain.mWaterAlpha[v] = alpha;
						// A strip runs while a cell has a corner at or below the water; it ends (with this column's pair) at
						// a cell wholly above it or at the last column
						const bool end = (column + 1 == columns) || (above(v + columns) && above(v + columns + 1) && above(v) && above(v + 1));
						if (!end)
						{
							strip.insert(strip.end(), { uint32(v + columns), uint32(v) });
							continue;
						}
						if (!strip.empty())
						{
							strip.insert(strip.end(), { uint32(v + columns), uint32(v) });
							terrain.mWaterStrips[block].push_back(std::move(strip));
							strip.clear();
						}
					}
				}
			}
		}

	}


	std::vector<uint8> resampleHeights(const uint8* source, uint32 width, uint32 length, uint32 outWidth, uint32 outLength)
	{
		std::vector<uint8> out(size_t(outWidth) * outLength, 0);
		if (width == 0 || length == 0 || outWidth < 2 || outLength < 2)
			return out;
		const uint32 stepX = uint32((uint64(width - 1) << 16) / (outWidth - 1));
		const uint32 stepY = uint32((uint64(length - 1) << 16) / (outLength - 1));
		uint32 fy = 0;
		for (uint32 y = 0; y < outLength; ++y, fy += stepY)
		{
			const uint32 iy = fy >> 16;
			const double fracY = double(fy & 0xffff) / 65536.0;
			uint32 fx = 0;
			for (uint32 x = 0; x < outWidth; ++x, fx += stepX)
			{
				const uint32 ix = fx >> 16;
				const uint8* p = source + size_t(iy) * width + ix;
				const bool down = (iy < length - 1);
				uint8 a = p[0];
				uint8 b = a;
				uint8 c = a;
				uint8 d = a;
				if (ix < width - 1)
				{
					b = p[1];
					d = b;
					if (down)
					{
						c = p[width];
						d = p[width + 1];
					}
				}
				else if (down)
				{
					c = p[width];
					d = c;
				}
				const double fracX = double(fx & 0xffff) / 65536.0;
				const uint8 top = roundToByte(a * (1.0 - fracX) + b * fracX);
				const uint8 bottom = roundToByte(c * (1.0 - fracX) + d * fracX);
				out[size_t(y) * outWidth + x] = roundToByte(top * (1.0 - fracY) + bottom * fracY);
			}
		}
		return out;
	}

	Terrain buildTerrain(const LevelMap& map, const LevelDef& level, EngineVersion version)
	{
		Terrain terrain;
		if (map.mWidth == 0 || map.mLength == 0 || map.mHeights.size() < size_t(map.mWidth) * map.mLength)
			return terrain;
		terrain.mColumns = map.mWidth + 1;
		terrain.mRows = map.mLength + 1;
		terrain.mHeights = resampleHeights(map.mHeights.data(), map.mWidth, map.mLength, terrain.mColumns, terrain.mRows);

		const size_t count = size_t(terrain.mColumns) * terrain.mRows;
		terrain.mPositions.resize(count);
		terrain.mNormals.resize(count);
		terrain.mTexCoords.resize(count);
		terrain.mDetailTexCoords.resize(count);
		terrain.mColors.resize(count);
		const double range = double(level.mHeightMax) - level.mHeightMin;
		for (uint32 row = 0; row < terrain.mRows; ++row)
		{
			for (uint32 column = 0; column < terrain.mColumns; ++column)
			{
				const size_t v = size_t(row) * terrain.mColumns + column;
				terrain.mPositions[v] = { float(int(TERRAIN_CELL_SIZE) * int(column)), float(int(TERRAIN_CELL_SIZE) * int(row)),
					float(range * (terrain.mHeights[v] / 255.0) + level.mHeightMin) };
				terrain.mTexCoords[v] = { float(column) * 0.03125f, float(row) * 0.03125f };
				terrain.mDetailTexCoords[v] = { float(column) * 0.25f, float(row) * 0.25f };
			}
		}

		terrain.mWater = !level.mWaterTexture.empty();
		terrain.mWaterHeight = level.mWaterHeight;
		if (version == EngineVersion::AirStrike3D)
			buildNormalsFromTriangles(terrain);
		else
			buildNormalsFromSlopes(terrain);
		buildSunlight(terrain, level, version);
		if (version != EngineVersion::AirStrike3D && terrain.mWater)
			buildWaterAlpha(terrain, map.mLength);
		return terrain;
	}

	uint32 terrainTextureCount(const LevelMap& map)
	{
		return map.mLength / TERRAIN_TEXTURE_ROWS;
	}

	std::string terrainTexturePath(const LevelDef& level, uint32 index)
	{
		return std::format("{}\\texture{}.tga", level.mTextures, index);
	}

	std::string terrainDetailPath(const LevelDef& level)
	{
		return std::format("{}\\detail.tga", level.mTextures);
	}

	std::vector<uint8> buildTerrainTexture(const LevelMap& map, uint32 chunk,
		const std::array<const TgaImage*, TERRAIN_TEXTURE_LAYERS>& textures)
	{
		constexpr uint32 size = TERRAIN_TEXTURE_SIZE;
		std::vector<uint8> out(size_t(size) * size * 3, 0);
		const size_t first = size_t(chunk) * TERRAIN_TEXTURE_ROWS * map.mWidth;
		if (map.mWidth == 0 || first + size_t(TERRAIN_TEXTURE_ROWS) * map.mWidth > map.mHeights.size())
			return out;
		const std::vector<uint8> heights = resampleHeights(map.mHeights.data() + first, map.mWidth, TERRAIN_TEXTURE_ROWS,
			size, size);

		const auto texel = [&](uint32 layer, size_t index, size_t channel) -> double
		{
			const TgaImage* image = textures[layer];
			if (image == nullptr || index >= size_t(image->mWidth) * image->mHeight)
				return 0.0;
			return image->mPixels[index * 4 + channel];
		};
		for (size_t i = 0; i < heights.size(); ++i)
		{
			const float t = float(double(heights[i]) / 86.0);
			const float low = std::floor(t);
			const uint32 lowLayer = uint32(low);
			const uint32 highLayer = uint32(std::ceil(t));
			const float mix = t - low;
			const float keep = 1.0f - mix;
			for (size_t k = 0; k < 3; ++k)
				out[i * 3 + k] = roundToByte(texel(lowLayer, i, k) * keep + texel(highLayer, i, k) * mix);
		}
		return out;
	}

	std::string tileSheetPath(uint8 set)
	{
		return std::format("tiles\\tiles{}.tga", int(int8(set)));
	}

	std::optional<TileTexCoords> computeTileTexCoords(const MapTile& tile, uint32 sheetWidth, uint32 sheetHeight,
		EngineVersion version)
	{
		const int columns = int(sheetWidth) / int(TERRAIN_TILE_SIZE);
		const int rows = int(sheetHeight) / int(TERRAIN_TILE_SIZE);
		if (columns == 0 || rows == 0)
			return std::nullopt;
		const int index = int8(tile.mIndex);
		const float stepU = float(1.0 / columns);
		const float stepV = float(1.0 / rows);
		const float u0 = float(double(stepU) * (index % columns));
		const float v0 = float((1.0 - stepV) - double(index / columns) * stepV);

		float left, right, bottom, top;
		if (version == EngineVersion::AirStrike3D)
		{
			// Meant to inset by a texel (1 / width, 2 / width less per step) but in integer division: 0
			left = u0;
			right = float(double(u0) + stepU);
			bottom = v0;
			top = float(double(v0) + stepV);
		}
		else
		{
			// Half a texel in from each edge
			const float halfU = float(0.5 / int(sheetWidth));
			const float halfV = float(0.5 / int(sheetHeight));
			left = float(double(halfU) + u0);
			right = float((double(u0) + stepU) - halfU);
			bottom = float(double(v0) + halfV);
			top = float((double(v0) + stepV) - halfV);
		}

		switch (tile.mRotation)
		{
			case 3:		return TileTexCoords { { { left, top }, { left, bottom }, { right, bottom }, { right, top } } };
			case 6:		return TileTexCoords { { { right, top }, { left, top }, { left, bottom }, { right, bottom } } };
			case 9:		return TileTexCoords { { { right, bottom }, { right, top }, { left, top }, { left, bottom } } };
			default:	return TileTexCoords { { { left, bottom }, { right, bottom }, { right, top }, { left, top } } };
		}
	}

	namespace
	{
		// Bilinear on the vertex grid (x first, then y), the vertex's z from `vertexZ`
		template<typename VertexZ>
		float gridHeight(const Terrain& terrain, float x, float y, const VertexZ& vertexZ)
		{
			if (x < 0.0f || y < 0.0f || float(terrain.mColumns) * TERRAIN_CELL_SIZE < x || float(terrain.mRows) * TERRAIN_CELL_SIZE < y)
				return 0.0f;
			const float cellX = x / TERRAIN_CELL_SIZE;
			const float cellY = y / TERRAIN_CELL_SIZE;
			const int column = int(std::floor(cellX));
			const int row = int(std::floor(cellY));
			auto z = [&](int c, int r)
			{
				const size_t index = size_t(r) * terrain.mColumns + size_t(c);
				return (index < terrain.mPositions.size()) ? vertexZ(index) : 0.0f;
			};
			const float fx = cellX - float(column);
			const float h0 = z(column, row) + (z(column + 1, row) - z(column, row)) * fx;
			const float h1 = z(column, row + 1) + (z(column + 1, row + 1) - z(column, row + 1)) * fx;
			return h0 + (h1 - h0) * (cellY - float(row));
		}
	}

	float terrainHeight(const Terrain& terrain, float x, float y)
	{
		return gridHeight(terrain, x, y, [&](size_t v) { return terrain.mPositions[v][2]; });
	}

	float waveHeight(const Terrain& terrain, size_t vertex, float time)
	{
		const uint32 row = uint32(vertex / terrain.mColumns), column = uint32(vertex % terrain.mColumns);
		const float alpha = (vertex < terrain.mWaterAlpha.size()) ? terrain.mWaterAlpha[vertex] : -1.0f;
		if (alpha < 0.0001f || row < 1 || row + 1 >= terrain.mRows)
			return terrain.mPositions[vertex][2];
		// 0x2103cb4: 16, the alpha's depth (0x41bea8)
		const double waves = std::sin(double(row) * 6.0 * 0.125 + time) + std::sin(double(column) + time);
		return float(waves * 16.0 * alpha * 0.5 + terrain.mWaterHeight);
	}

	float waterSurfaceHeight(const Terrain& terrain, float x, float y, float time)
	{
		if (!terrain.mWater)
			return terrainHeight(terrain, x, y);
		return gridHeight(terrain, x, y, [&](size_t v) { return waveHeight(terrain, v, time); });
	}

}
