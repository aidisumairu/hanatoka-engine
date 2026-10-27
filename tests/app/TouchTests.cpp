/*
*	libhanahanu's touch router: a finger owns the control it landed on until it lifts (a button held off its art, the
*	stick past its rim), the stick's clamp and dead zone, two fingers at once, everything released on cancel, the
*	mouse's and pen's fingers ignored, the layout unit's 48 dp floor.
*/

#include "framework/Test.h"
#include "hanahanu/platform/Touch.h"

#include <SDL3/SDL.h>

#include <cmath>


using namespace hanatoka;

HANATOKA_TEST(touch_controls_route_fingers_by_id)
{
	platform::TouchControls touch;
	const int stick = touch.addStick(100.0f, 300.0f, 50.0f);
	const int fire = touch.addButton(500.0f, 300.0f, 40.0f);

	HANATOKA_CHECK(!touch.fingerDown(1, 300.0f, 100.0f));		// on nothing
	HANATOKA_CHECK(touch.fingerDown(2, 545.0f, 300.0f));		// inside the hit area, past the art
	HANATOKA_CHECK(touch.getControl(fire).mHeld && touch.getControl(fire).mPressed);
	HANATOKA_CHECK(touch.fingerMove(2, 700.0f, 100.0f));		// drifts off: still held
	HANATOKA_CHECK(touch.getControl(fire).mHeld);

	HANATOKA_CHECK(touch.fingerDown(3, 100.0f, 300.0f));		// a second finger on the stick
	HANATOKA_CHECK(touch.fingerMove(3, 300.0f, 300.0f));		// far past the rim: full right, the handle at the rim
	HANATOKA_CHECK(std::abs(touch.getControl(stick).mStickX - 1.0f) < 1e-5f);
	HANATOKA_CHECK(std::abs(touch.getControl(stick).mHandleX - 50.0f) < 1e-5f);
	HANATOKA_CHECK(touch.fingerMove(3, 100.0f, 305.0f));		// inside the dead zone
	HANATOKA_CHECK_EQUAL(touch.getControl(stick).mStickY, 0.0f);
	HANATOKA_CHECK(touch.fingerMove(3, 100.0f, 300.0f - (7.5f + 42.5f / 2.0f)));	// half way past the dead zone: up 0.5
	HANATOKA_CHECK(std::abs(touch.getControl(stick).mStickY + 0.5f) < 1e-4f);

	HANATOKA_CHECK(touch.fingerUp(2));							// the button's finger lifts; the stick keeps its own
	HANATOKA_CHECK(!touch.getControl(fire).mHeld && touch.getControl(fire).mReleased);
	HANATOKA_CHECK(touch.getControl(stick).mHeld);
	touch.endFrame();
	HANATOKA_CHECK(!touch.getControl(fire).mPressed && !touch.getControl(fire).mReleased);

	SDL_Event event = {};
	event.type = SDL_EVENT_FINGER_DOWN;
	event.tfinger.touchID = SDL_MOUSE_TOUCHID;					// the mouse's finger: not a touch
	event.tfinger.x = 500.0f / 800.0f;
	event.tfinger.y = 300.0f / 600.0f;
	HANATOKA_CHECK(!touch.handleEvent(event, 800.0f, 600.0f));
	event.tfinger.touchID = 7;
	event.tfinger.fingerID = 9;
	HANATOKA_CHECK(touch.handleEvent(event, 800.0f, 600.0f));
	HANATOKA_CHECK(touch.getControl(fire).mHeld);

	event.type = SDL_EVENT_FINGER_CANCELED;						// everything let go
	HANATOKA_CHECK(!touch.handleEvent(event, 800.0f, 600.0f));
	HANATOKA_CHECK(!touch.isAnyHeld());
	HANATOKA_CHECK_EQUAL(touch.getControl(stick).mStickX, 0.0f);

	// The fingers on no control are the frame's free events, in order (finger 1's down went with the endFrame above)
	const std::vector<platform::TouchEvent>& free = touch.getFreeEvents();
	HANATOKA_CHECK(free.size() == 1 && free[0].mKind == platform::TouchEventKind::Cancel);
	touch.endFrame();
	HANATOKA_CHECK(touch.getFreeEvents().empty());
	HANATOKA_CHECK(!touch.fingerDown(1, 300.0f, 100.0f));
	HANATOKA_CHECK(!touch.fingerUp(1, 320.0f, 130.0f));
	HANATOKA_CHECK(free.size() == 2 && free[0].mKind == platform::TouchEventKind::Down && free[0].mFinger == 1
		&& free[0].mX == 300.0f && free[1].mKind == platform::TouchEventKind::Up && free[1].mY == 130.0f);
}

HANATOKA_TEST(touch_unit_keeps_the_48_dp_floor)
{
	HANATOKA_CHECK_EQUAL(platform::touchUnit(1080.0f, 1.0f), 1080.0f * 0.09f);
	HANATOKA_CHECK_EQUAL(platform::touchUnit(720.0f, 2.75f), 48.0f * 2.75f);	// a dense phone: the floor wins
}
