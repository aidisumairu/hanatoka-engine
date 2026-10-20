#include "airstrike/world/Marks.h"

#include <algorithm>
#include <cmath>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr size_t MARK_VERTICES = 0x300;		// a build stops adding polygons at this many vertices

		// d = a x + b y + c: inside where d > 0. An axis plane (axis 0 / 1) puts its crossings exactly on its value
		struct ClipPlane
		{
			float mA = 0.0f, mB = 0.0f, mC = 0.0f;
			int mAxis = -1;
			float mValue = 0.0f;
		};

		using Polygon = std::vector<Vector3>;

		// One plane of the clip (0x431240 / 0x432180): all points outside, none; none outside, unchanged; else each point
		// kept unless outside, and where the next point lies on the other side (not on the plane), the crossing
		Polygon clipPolygon(const Polygon& in, const ClipPlane& plane)
		{
			const size_t n = in.size();
			std::vector<float> d(n);
			std::vector<int> side(n);			// 0 inside, 1 outside, 2 on the plane
			size_t outside = 0;
			for (size_t i = 0; i < n; ++i)
			{
				d[i] = in[i][0] * plane.mA + in[i][1] * plane.mB + plane.mC;
				side[i] = (d[i] > 0.0f) ? 0 : (d[i] < 0.0f) ? 1 : 2;
				outside += (side[i] == 1) ? 1 : 0;
			}
			if (outside == n)
				return {};
			if (outside == 0)
				return in;
			Polygon out;
			for (size_t i = 0; i < n; ++i)
			{
				const size_t j = (i + 1) % n;
				if (side[i] != 1)
					out.push_back(in[i]);
				if (side[j] != 2 && side[j] != side[i])
				{
					const float t = d[i] / (d[i] - d[j]);
					Vector3 crossing;
					for (size_t k = 0; k < 3; ++k)
						crossing[k] = in[i][k] - (in[i][k] - in[j][k]) * t;
					if (plane.mAxis >= 0)
						crossing[size_t(plane.mAxis)] = plane.mValue;
					out.push_back(crossing);
				}
			}
			return out;
		}

		// The terrain's cells under a box (x, y), each as its two triangles (v, v + 1, v + W + 1) and (v, v + W + 1,
		// v + W), clipped by the planes, fanned (0, i, i + 1) into the list with texture coordinates per point
		template <typename TexCoords>
		std::vector<MarkVertex> buildOnCells(const Terrain& terrain, float minX, float minY, float maxX, float maxY,
			const std::array<ClipPlane, 4>& planes, TexCoords texCoords)
		{
			// The cells from floor(min / 40) to ceil(max / 40), the start at least 0, the end at most the vertex columns;
			// the row end's clamp sets the column end instead (the original's slip, kept)
			int32 column0 = int32(std::floor(minX / TERRAIN_CELL_SIZE));
			int32 row0 = int32(std::floor(minY / TERRAIN_CELL_SIZE));
			int32 column1 = int32(std::ceil(maxX / TERRAIN_CELL_SIZE));
			const int32 row1 = int32(std::ceil(maxY / TERRAIN_CELL_SIZE));
			column0 = std::max(column0, 0);
			row0 = std::max(row0, 0);
			if (column1 > int32(terrain.mColumns))
				column1 = int32(terrain.mColumns);
			if (row1 > int32(terrain.mRows))
				column1 = int32(terrain.mRows);

			std::vector<MarkVertex> out;
			const auto vertex = [&](int32 column, int32 row) { return terrain.mPositions[size_t(row) * terrain.mColumns + size_t(column)]; };
			for (int32 column = column0; column < column1; ++column)
			{
				for (int32 row = row0; row < row1; ++row)
				{
					// shortcut: a cell past the last column or row reads beyond the vertex rows in the original; skipped
					if (uint32(column) + 1 >= terrain.mColumns || uint32(row) + 1 >= terrain.mRows)
						continue;
					const Vector3 v = vertex(column, row), right = vertex(column + 1, row);
					const Vector3 up = vertex(column, row + 1), across = vertex(column + 1, row + 1);
					for (const Polygon& triangle : { Polygon{ v, right, across }, Polygon{ v, across, up } })
					{
						Polygon polygon = triangle;
						for (const ClipPlane& plane : planes)
						{
							polygon = clipPolygon(polygon, plane);
							if (polygon.empty())
								break;
						}
						if (polygon.empty() || out.size() + polygon.size() >= MARK_VERTICES)
							continue;
						for (size_t i = 1; i + 1 < polygon.size(); ++i)
						{
							for (const Vector3& p : { polygon[0], polygon[i], polygon[i + 1] })
								out.push_back({ p, texCoords(p) });
						}
					}
				}
			}
			return out;
		}
	}

	std::vector<MarkVertex> buildMark(const Terrain& terrain, float minX, float minY, float maxX, float maxY)
	{
		// The planes x >= min x, y >= min y, x <= max x, y <= max y
		const std::array<ClipPlane, 4> planes = { ClipPlane{ 1.0f, 0.0f, -minX, 0, minX }, ClipPlane{ 0.0f, 1.0f, -minY, 1, minY },
			ClipPlane{ -1.0f, 0.0f, maxX, 0, maxX }, ClipPlane{ 0.0f, -1.0f, maxY, 1, maxY } };
		const float width = 1.0f / (maxX - minX), length = 1.0f / (maxY - minY);
		return buildOnCells(terrain, minX, minY, maxX, maxY, planes, [&](const Vector3& p)
			{ return std::array<float, 2>{ (p[0] - minX) * width, (p[1] - minY) * length }; });
	}

	std::vector<MarkVertex> buildTurnedMark(const Terrain& terrain, float minX, float minY, float maxX, float maxY,
		const Vector3& position, float yaw)
	{
		// The corners (max, max), (min, max), (min, min), (max, min) turned and moved; the yaw in radians as the x87 at
		// 24 bits rounds it
		const double radians = double(float(double(float(double(yaw) * 3.141592653589793)) / 180.0));
		const float s = float(std::sin(radians)), c = float(std::cos(radians));
		const float px = position[0], py = position[1];
		const std::array<float, 2> p0 = { (maxX * c - s * maxY) + px, (maxY * c + s * maxX) + py };
		const std::array<float, 2> p1 = { px + (minX * c - s * maxY), (maxY * c + minX * s) + py };
		const std::array<float, 2> p2 = { (minX * c - minY * s) + px, (minX * s + minY * c) + py };
		const std::array<float, 2> p3 = { (c * maxX - minY * s) + px, (py + minY * c) + s * maxX };

		// The edges' planes, inside towards the rectangle: from p0 towards p1 (x <= max), p1 towards p2 (y <= max), p2
		// towards p3 (x >= min), p3 towards p0 (y >= min)
		const float width = maxX - minX, length = maxY - minY;
		const auto plane = [](const std::array<float, 2>& from, const std::array<float, 2>& to, float size)
		{
			ClipPlane p;
			p.mA = (to[0] - from[0]) / size;
			p.mB = (to[1] - from[1]) / size;
			p.mC = -p.mA * from[0] - p.mB * from[1];
			return p;
		};
		const std::array<ClipPlane, 4> planes = { plane(p0, p1, width), plane(p1, p2, length), plane(p2, p3, width),
			plane(p3, p0, length) };

		float boxMinX = p0[0], boxMinY = p0[1], boxMaxX = p0[0], boxMaxY = p0[1];
		for (const std::array<float, 2>& p : { p1, p2, p3 })
		{
			boxMinX = std::min(boxMinX, p[0]);
			boxMinY = std::min(boxMinY, p[1]);
			boxMaxX = std::max(boxMaxX, p[0]);
			boxMaxY = std::max(boxMaxY, p[1]);
		}
		const float inverseWidth = 1.0f / width, inverseLength = 1.0f / length;
		const ClipPlane& across = planes[2];
		const ClipPlane& along = planes[1];
		return buildOnCells(terrain, boxMinX, boxMinY, boxMaxX, boxMaxY, planes, [&](const Vector3& p)
			{
				const float dx = p[0] - p2[0], dy = p[1] - p2[1];
				return std::array<float, 2>{ (across.mB * dy + dx * across.mA) * inverseWidth,
					(-(along.mA * dx) - along.mB * dy) * inverseLength };
			});
	}

}
