/*
*	The view the collisions use: the projection to window pixels (y up), the frustum, the terrain's visible bounds, the
*	segment test; checked against the camera's geometry (height 270, 45° down, a 60° vertical field of view).
*/

#include "framework/Test.h"
#include "airstrike/formats/ModelFile.h"
#include "airstrike/game/View.h"

#include <cmath>


using namespace hanatoka::airstrike;

namespace
{
	View levelView()
	{
		ViewSettings settings;
		settings.mPosition = { 640.0f, 1000.0f, 270.0f };
		settings.mAngles = { -45.0f, 0.0f, 0.0f };
		return setupView(settings);
	}

	bool near(float a, float b, float tolerance)		{ return std::fabs(a - b) < tolerance; }
}

HANATOKA_TEST(view_projects_ahead_and_down_to_the_window)
{
	const View view = levelView();
	const Vector3 centre = projectPoint(view, { 640.0f, 1270.0f, 0.0f });		// 45° down, straight ahead
	HANATOKA_CHECK(near(centre[0], 320.0f, 0.01f) && near(centre[1], 240.0f, 0.01f));
	HANATOKA_CHECK(centre[2] < 0.0f);											// in front: -z (right-handed)

	// The window's bottom and top edges meet the ground 270 / tan 75° and 270 / tan 15° ahead; y counts up
	HANATOKA_CHECK(near(projectPoint(view, { 640.0f, 1000.0f + 72.346f, 0.0f })[1], 0.0f, 0.1f));
	HANATOKA_CHECK(near(projectPoint(view, { 640.0f, 1000.0f + 1007.661f, 0.0f })[1], 480.0f, 0.1f));
	HANATOKA_CHECK(projectPoint(view, { 700.0f, 1270.0f, 0.0f })[0] > 320.0f);	// +x to the right

	HANATOKA_CHECK(pointOnScreen(view, centre));
	HANATOKA_CHECK(!pointOnScreen(view, { 640.0f, 480.0f, 0.0f }));				// the top edge is out
	HANATOKA_CHECK(sphereInFrustum(view, { 640.0f, 1270.0f, 0.0f }, 1.0f));
	HANATOKA_CHECK(!sphereInFrustum(view, { 640.0f, 900.0f, 0.0f }, 1.0f));		// behind the bottom edge
	HANATOKA_CHECK(sphereInFrustum(view, { 640.0f, 900.0f, 0.0f }, 200.0f));		// … but large enough to reach in (166 out)

	// The terrain's visible leaves (8 rows, 320 units): those the view's ground range 1072 … 2008 meets
	const ViewBounds bounds = visibleTerrainBounds(view, 64.0f * 40.0f * 2.0f, -50.0f, 100.0f);
	HANATOKA_CHECK_EQUAL(bounds.mMin[0], 0.0f);
	HANATOKA_CHECK_EQUAL(bounds.mMax[0], 1280.0f);
	HANATOKA_CHECK(bounds.mMin[1] <= 1072.0f && bounds.mMin[1] > 600.0f);
	HANATOKA_CHECK(bounds.mMax[1] >= 2008.0f && bounds.mMax[1] < 2600.0f);
	HANATOKA_CHECK_EQUAL(bounds.mMin[2], -50.0f);
}

HANATOKA_TEST(view_projects_a_box_and_tests_segments)
{
	const View view = levelView();
	Model model;
	model.mMins = { -10.0f, -10.0f, -10.0f };
	model.mMaxs = { 10.0f, 10.0f, 10.0f };
	Vector3 min, max;
	projectBox(view, { 640.0f, 1270.0f, 0.0f }, IDENTITY_AXES, &model, { 1.0f, 1.0f, 1.0f }, min, max);
	HANATOKA_CHECK(min[0] < 320.0f && max[0] > 320.0f && min[1] < 240.0f && max[1] > 240.0f);
	HANATOKA_CHECK(rectOnScreen(view, min, max));
	Vector3 pointMin, pointMax;
	projectBox(view, { 640.0f, 1270.0f, 0.0f }, IDENTITY_AXES, nullptr, { 1.0f, 1.0f, 1.0f }, pointMin, pointMax);
	HANATOKA_CHECK(near(pointMin[0], 320.0f, 0.01f) && pointMin[0] == pointMax[0]);	// no model: the point

	const Vector3 rectMin = { 100.0f, 100.0f, 0.0f }, rectMax = { 200.0f, 200.0f, 0.0f };
	HANATOKA_CHECK(segmentInRect({ 50.0f, 150.0f, 0.0f }, { 250.0f, 150.0f, 0.0f }, rectMin, rectMax));	// straight through
	HANATOKA_CHECK(!segmentInRect({ 50.0f, 50.0f, 0.0f }, { 250.0f, 60.0f, 0.0f }, rectMin, rectMax));		// below it
	HANATOKA_CHECK(segmentInRect({ 50.0f, 50.0f, 0.0f }, { 250.0f, 250.0f, 0.0f }, rectMin, rectMax));	// diagonally
	HANATOKA_CHECK(!segmentInRect({ 0.0f, 120.0f, 0.0f }, { 120.0f, 0.0f, 0.0f }, rectMin, rectMax));		// past the corner
	HANATOKA_CHECK(segmentInRect({ 150.0f, 150.0f, 0.0f }, { 150.2f, 150.2f, 0.0f }, rectMin, rectMax));	// short: its midpoint
	HANATOKA_CHECK(!segmentInRect({ 99.0f, 99.0f, 0.0f }, { 99.2f, 99.2f, 0.0f }, rectMin, rectMax));
}

HANATOKA_TEST(view_layer_2d_stays_4_3_in_the_middle)
{
	// Aspect Ratio: a 4:3 image is the layer's whole; 16:9 and wider pillarbox it, a taller one letterboxes it
	const Rect2D full = layer2DRect(1024, 768);
	HANATOKA_CHECK(full.mX == 0 && full.mY == 0 && full.mWidth == 1024 && full.mHeight == 768);
	const Rect2D wide = layer2DRect(1920, 1080);
	HANATOKA_CHECK(wide.mX == 240 && wide.mY == 0 && wide.mWidth == 1440 && wide.mHeight == 1080);
	const Rect2D ultra = layer2DRect(3441, 1440);
	HANATOKA_CHECK(ultra.mX == 760 && ultra.mWidth == 1920 && ultra.mHeight == 1440);
	const Rect2D tall = layer2DRect(800, 900);
	HANATOKA_CHECK(tall.mX == 0 && tall.mY == 150 && tall.mWidth == 800 && tall.mHeight == 600);
}
