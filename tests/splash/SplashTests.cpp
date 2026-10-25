#include "framework/Test.h"

#include "hanatoka/audio/Mixer.h"
#include "hanatoka/splash/Splash.h"

#include <cmath>


using namespace hanatoka;
using splash::Splash;

HANATOKA_TEST(splash_reads_its_embedded_logo_and_jingle)
{
	const Splash splash;
	HANATOKA_CHECK(splash.hasLogo());				// the 20 layers by their ids
	HANATOKA_CHECK(nullptr != splash.jingle());
	HANATOKA_CHECK_EQUAL(splash.jingle()->mRate, 48000);
	HANATOKA_CHECK(splash.jingle()->frames() > size_t(48000 * 4));
}

HANATOKA_TEST(splash_timeline_follows_remotions)
{
	// The spring from rest: 0 until its delay, over 1 once (underdamped), settled at 1
	HANATOKA_CHECK_EQUAL(Splash::spring(0.0f, 14.0f, 100.0f), 0.0f);
	HANATOKA_CHECK(Splash::spring(10.0f, 9.0f, 110.0f) > 1.0f);
	HANATOKA_CHECK(std::abs(Splash::spring(90.0f, 14.0f, 100.0f) - 1.0f) < 1e-3f);

	// Frame 0: only the purple; the last frame: every layer in place, the logo breathed to 1.025
	for (const Splash::Pose& pose : Splash::poses(0.0f))
		HANATOKA_CHECK_EQUAL(pose.mOpacity, 0.0f);
	for (const Splash::Pose& pose : Splash::poses(96.0f))
	{
		HANATOKA_CHECK_EQUAL(pose.mOpacity, 1.0f);
		HANATOKA_CHECK(std::abs(pose.mScale - 1.0f) < 0.02f && std::abs(pose.mAngle) < 0.5f);
		HANATOKA_CHECK(std::abs(pose.mDx) < 1.0f && std::abs(pose.mDy) < 1.0f);
	}
	HANATOKA_CHECK(std::abs(Splash::breathe(96.0f) - 1.025f) < 1e-6f);
	HANATOKA_CHECK_EQUAL(Splash::poses(5.0f)[0].mOpacity, 1.0f / 6.0f);	// the "0" fading in from frame 4 over 6

	// The fades: in over the first 0.5 s, out over the last 0.5 s before the end
	HANATOKA_CHECK_EQUAL(Splash::fadeIn(0.25f), 0.5f);
	HANATOKA_CHECK_EQUAL(Splash::fadeOut(4.25f, Splash::LENGTH), 0.5f);
	HANATOKA_CHECK_EQUAL(Splash::fadeOut(1.0f, Splash::LENGTH), 1.0f);
}
