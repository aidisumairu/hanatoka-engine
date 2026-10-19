/*
*	Paths: G_InitPath's samples (every 8 units along the Bézier, the yaws towards the next sample, the last sample's
*	values) and G_PathPosition along them.
*/

#include "framework/Test.h"
#include "airstrike/game/Path.h"

#include <cmath>


using namespace hanatoka::airstrike;

namespace
{
	// A point with its handles a third of the way to its neighbours: a straight line at even speed
	MapPathPoint point(int32 x, int32 y, float inX, float inY, float outX, float outY, float delay = 0.0f)
	{
		MapPathPoint p;
		p.mX = x;
		p.mY = y;
		p.mValues = { inX, inY, outX, outY };
		p.mLast = delay;
		return p;
	}

	// 0 within the rounding of a curve's constant x (the yaw lands just below 360 or just above 0)
	bool aheadYaw(float yaw)	{ return std::fabs(yaw) < 0.01f || std::fabs(yaw - 360.0f) < 0.01f; }
}

HANATOKA_TEST(path_samples_every_8_units_along_the_curve)
{
	// 400 units straight ahead (+y)
	const std::vector<MapPathPoint> points = { point(20, 20, 0, 0, 20, 153.33333f), point(20, 420, 20, 286.66667f, 0, 0, 50.0f) };
	Path path;
	samplePath(points, false, path);
	const size_t n = path.mParameters.size();
	HANATOKA_CHECK(n >= 49 && n <= 51);
	HANATOKA_CHECK_EQUAL(path.mYaws.size(), n);
	HANATOKA_CHECK_EQUAL(path.mTurns.size(), n);
	HANATOKA_CHECK_EQUAL(path.mParameters[0], 0.0f);
	for (size_t k = 1; k < n; ++k)
	{
		HANATOKA_CHECK(path.mParameters[k] > path.mParameters[k - 1]);
		HANATOKA_CHECK(std::fabs((path.mParameters[k] - path.mParameters[k - 1]) - 0.02f) < 0.0015f);	// 8 / 400
	}
	for (size_t k = 0; k + 1 < n; ++k)
	{
		HANATOKA_CHECK(aheadYaw(path.mYaws[k]));					// ahead: acos(0) = 90, less 90
		HANATOKA_CHECK(std::fabs(path.mTurns[k]) < 0.01f);
	}
	HANATOKA_CHECK_EQUAL(path.mYaws[n - 1], path.mYaws[n - 2]);		// not a loop: the one before
	HANATOKA_CHECK_EQUAL(path.mTurns[n - 1], path.mParameters[n - 1]);	// what the original's buffer still holds

	Vector3 position = { 0.0f, 0.0f, 7.0f };
	float yaw = -1.0f, turn = -1.0f;
	const int segment = pathPosition(path, 200.0f, position, yaw, turn);
	HANATOKA_CHECK_EQUAL(segment, 0);
	HANATOKA_CHECK(std::fabs(position[0] - 20.0f) < 1e-4f);
	HANATOKA_CHECK(std::fabs(position[1] - 220.0f) < 1.0f);
	HANATOKA_CHECK_EQUAL(position[2], 7.0f);						// z is the entity's own
	HANATOKA_CHECK(aheadYaw(yaw));
	HANATOKA_CHECK_EQUAL(turn, -1.0f);								// the yaw doesn't change: left alone
}

HANATOKA_TEST(path_yaws_turn_and_loop)
{
	// A loop: 400 to the right (+x, yaw 270), then back along a parallel line 200 up
	const std::vector<MapPathPoint> points = { point(20, 20, 20, 86.66667f, 153.33333f, 20), point(420, 20, 286.66667f, 20, 420, 86.66667f),
		point(420, 220, 420, 153.33333f, 286.66667f, 220), point(20, 220, 153.33333f, 220, 20, 153.33333f) };
	Path path;
	samplePath(points, true, path);
	const size_t n = path.mParameters.size();
	HANATOKA_CHECK(n > 100);
	HANATOKA_CHECK_EQUAL(path.mYaws[0], 270.0f);					// +x: acos(1) = 0, less 90, into 0 … 360
	HANATOKA_CHECK_EQUAL(path.mYaws[n - 1], path.mYaws[0]);			// a loop: the first
	HANATOKA_CHECK(path.mParameters[n - 1] > 3.9f && path.mParameters[n - 1] < 4.0f);	// four segments
	for (size_t k = 0; k + 1 < n; ++k)
		HANATOKA_CHECK(std::fabs(path.mTurns[k]) <= 180.0f);

	// Every corner turns left; from +x (270) to +y (0) that's a turn wrapped into ±180, not -270
	bool wrapped = false;
	for (size_t k = 0; k + 1 < n; ++k)
	{
		HANATOKA_CHECK(path.mTurns[k] > -1.0f);						// (straight stretches wobble by rounding)
		if (path.mYaws[k] - path.mYaws[k + 1] > 180.0f)
		{
			HANATOKA_CHECK_EQUAL(path.mTurns[k], (path.mYaws[k + 1] - path.mYaws[k]) + 360.0f);
			wrapped = true;
		}
	}
	HANATOKA_CHECK(wrapped);
}
