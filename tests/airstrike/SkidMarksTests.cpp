/*
*	Skid marks: points every 1 / 2.4 seconds beside the entity on the terrain, the last one following it in between,
*	the 24th slot past 23 points, the front dropping at 10 seconds, the alpha by age.
*/

#include "framework/Test.h"
#include "airstrike/game/SkidMarks.h"

#include <cmath>


using namespace hanatoka::airstrike;

namespace
{
	float flat(float, float)		{ return 10.0f; }
}

HANATOKA_TEST(skid_marks_place_edges_beside_the_entity)
{
	SkidMark mark;
	mark.mX = 3.0f;			// across
	mark.mY = -5.0f;		// along
	mark.mWidth = 4.0f;
	ageSkidMark(mark, 0.1f);
	extendSkidMark(mark, { 100.0f, 200.0f, 50.0f }, IDENTITY_AXES, flat);
	HANATOKA_CHECK_EQUAL(mark.mCount, 1);
	const SkidPoint& p = mark.mPoints[0];
	HANATOKA_CHECK_EQUAL(p.mLeft[0], 101.0f);
	HANATOKA_CHECK_EQUAL(p.mRight[0], 105.0f);
	HANATOKA_CHECK_EQUAL(p.mLeft[1], 195.0f);
	HANATOKA_CHECK_EQUAL(p.mLeft[2], 12.0f);
	// The length from the origin (the record starts there), then along the way
	HANATOKA_CHECK(std::fabs(p.mDistance - std::sqrt(100.0f * 100.0f + 200.0f * 200.0f + 50.0f * 50.0f)) < 1e-2f);
	ageSkidMark(mark, 0.1f);
	extendSkidMark(mark, { 100.0f, 230.0f, 50.0f }, IDENTITY_AXES, flat);
	HANATOKA_CHECK_EQUAL(mark.mCount, 1);			// not yet a step: the last point follows
	HANATOKA_CHECK_EQUAL(mark.mPoints[0].mY, 230.0f);
	ageSkidMark(mark, 0.3f);
	extendSkidMark(mark, { 100.0f, 260.0f, 50.0f }, IDENTITY_AXES, flat);
	HANATOKA_CHECK_EQUAL(mark.mCount, 2);
}

HANATOKA_TEST(skid_marks_keep_23_points_and_drop_old_ones)
{
	SkidMark mark;
	mark.mWidth = 1.0f;
	for (int i = 0; i < 30; ++i)
	{
		ageSkidMark(mark, 0.42f);
		extendSkidMark(mark, { 0.0f, float(i) * 10.0f, 0.0f }, IDENTITY_AXES, flat);
	}
	HANATOKA_CHECK_EQUAL(mark.mCount, SKID_MARK_POINTS);
	HANATOKA_CHECK_EQUAL(mark.mPoints[size_t(SKID_MARK_POINTS)].mY, 290.0f);	// the newest waits in the 24th slot
	HANATOKA_CHECK_EQUAL(mark.mPoints[size_t(SKID_MARK_POINTS - 1)].mY, 280.0f);
	ageSkidMark(mark, 20.0f);
	HANATOKA_CHECK_EQUAL(mark.mCount, 0);
	HANATOKA_CHECK_EQUAL(skidPointAlpha(4.0f), 1.0f);
	HANATOKA_CHECK(std::fabs(skidPointAlpha(7.5f) - 0.5f) < 1e-6f);
	HANATOKA_CHECK_EQUAL(skidPointAlpha(10.5f), 0.0f);
}
