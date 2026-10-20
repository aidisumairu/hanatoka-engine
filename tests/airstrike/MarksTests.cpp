/*
*	Marks and shadow maps on synthetic data: a flat 2 × 2-cell terrain under axis-aligned and turned rectangles (the
*	clipped triangles cover the rectangle exactly, texture coordinates across it), and a one-triangle model's shadow
*	map (its box, size and silhouette).
*/

#include "framework/Test.h"
#include "airstrike/world/Marks.h"
#include "airstrike/world/ShadowMap.h"

#include <cmath>


using namespace hanatoka::airstrike;

namespace
{
	Terrain flatTerrain()
	{
		Terrain terrain;
		terrain.mColumns = 3;
		terrain.mRows = 3;
		for (uint32 row = 0; row < 3; ++row)
		{
			for (uint32 column = 0; column < 3; ++column)
				terrain.mPositions.push_back({ float(column) * 40.0f, float(row) * 40.0f, 0.0f });
		}
		return terrain;
	}

	// The triangles' area, counted with their winding (the terrain's: counter-clockwise from above)
	float area(const std::vector<MarkVertex>& mark)
	{
		float sum = 0.0f;
		for (size_t i = 0; i + 2 < mark.size(); i += 3)
		{
			const Vector3& a = mark[i].mPosition;
			const Vector3& b = mark[i + 1].mPosition;
			const Vector3& c = mark[i + 2].mPosition;
			sum += ((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])) * 0.5f;
		}
		return sum;
	}

	bool near(float a, float b)		{ return std::fabs(a - b) < 0.01f; }
}

HANATOKA_TEST(mark_covers_its_box_with_coordinates_across_it)
{
	const Terrain terrain = flatTerrain();
	const std::vector<MarkVertex> mark = buildMark(terrain, 10.0f, 10.0f, 50.0f, 30.0f);
	HANATOKA_CHECK(mark.size() % 3 == 0 && !mark.empty());
	HANATOKA_CHECK(near(area(mark), 40.0f * 20.0f));
	for (const MarkVertex& v : mark)
	{
		HANATOKA_CHECK(v.mPosition[0] >= 10.0f && v.mPosition[0] <= 50.0f && v.mPosition[1] >= 10.0f && v.mPosition[1] <= 30.0f);
		HANATOKA_CHECK(near(v.mTexCoords[0], (v.mPosition[0] - 10.0f) / 40.0f) && near(v.mTexCoords[1], (v.mPosition[1] - 10.0f) / 20.0f));
	}
	HANATOKA_CHECK(buildMark(terrain, 200.0f, 200.0f, 240.0f, 240.0f).empty());		// off the terrain
}

HANATOKA_TEST(turned_mark_covers_the_turned_box)
{
	// A 20 × 10 box turned 90°: 10 across, 20 along, centred at (40, 40)
	const Terrain terrain = flatTerrain();
	const std::vector<MarkVertex> mark = buildTurnedMark(terrain, -10.0f, -5.0f, 10.0f, 5.0f, { 40.0f, 40.0f, 0.0f }, 90.0f);
	HANATOKA_CHECK(near(area(mark), 200.0f));
	for (const MarkVertex& v : mark)
	{
		// Local x is the world's y (turned 90° counter-clockwise), local y the world's -x
		const float localX = v.mPosition[1] - 40.0f, localY = 40.0f - v.mPosition[0];
		HANATOKA_CHECK(near(v.mTexCoords[0], (localX + 10.0f) / 20.0f) && near(v.mTexCoords[1], (localY + 5.0f) / 10.0f));
	}
}

HANATOKA_TEST(shadow_map_of_a_triangle)
{
	Model model;
	model.mVertices = { { 0.0f, 0.0f, 0.0f }, { 10.0f, 0.0f, 0.0f }, { 0.0f, 10.0f, 0.0f } };
	model.mTexCoords = { { 0.0f, 0.0f } };
	model.mFaces = { ModelFace{ { 0, 1, 2 }, { 0, 0, 0 } } };

	// Planar (straight down): the box 0 … 10, 2 ^ round(log2 10) = 8 texels each way; low halves, high doubles
	const ShadowShape shape = shadowShape(model, 7, 0, { 1.0f, 0.0f, -1.0f });
	HANATOKA_CHECK(shape.mKind == 7 && shape.mMinX == 0.0f && shape.mMaxX == 10.0f && shape.mMinY == 0.0f && shape.mMaxY == 10.0f);
	HANATOKA_CHECK(shape.mWidth == 8 && shape.mHeight == 8);
	HANATOKA_CHECK(shadowShape(model, 8, 0, {}).mWidth == 4 && shadowShape(model, 9, 0, {}).mKind == 7);
	HANATOKA_CHECK(shadowShape(model, 9, 0, {}).mWidth == 16);
	HANATOKA_CHECK(shadowShape(model, 0, 0, {}).mKind == 0);

	// The silhouette grey (0x99) at the right angle's corner, white past the long side
	const std::vector<uint32> texels = renderShadowMap(model, shape, nullptr);
	HANATOKA_CHECK(texels.size() == 64);
	HANATOKA_CHECK(texels[0] == 0xff999999u);
	HANATOKA_CHECK(texels[63] == 0xffffffffu);

	// Projected along the sun: a raised vertex moves against the light's x
	model.mVertices[2] = { 0.0f, 10.0f, 10.0f };
	const ShadowShape projected = shadowShape(model, 1, 0, { 1.0f, 0.0f, -1.0f });
	HANATOKA_CHECK(projected.mKind == 1 && projected.mMaxX == 10.0f && projected.mMinX == 0.0f);
	HANATOKA_CHECK(shadowShape(model, 1, 0, { -1.0f, 0.0f, -1.0f }).mMinX == -10.0f);
}
