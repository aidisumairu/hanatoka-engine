/*
*	Pizza Panic's touch controls: the preview's places over the game's rectangle, the stick into the cursor keys, jump
*	into shift, the pause under the pizzas (pressed once), hidden controls taking no finger; drawn from the art.
*/

#include "framework/Test.h"
#include "pizzapanic/game/Objects.h"
#include "pizzapanic/game/TouchPlay.h"

#include <cmath>
#include <string_view>


using namespace hanatoka;
using namespace hanatoka::pizzapanic;

HANATOKA_TEST(PizzaPanic_TouchPlay)
{
	// A 1708 × 961 window (the preview's), the game's rectangle all of it, an 854 × 480 image
	constexpr std::string_view CIRCLE = R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10"><circle cx="5" cy="5" r="5" fill="#ff0000"/></svg>)";
	const std::span<const uint8> circle(reinterpret_cast<const uint8*>(CIRCLE.data()), CIRCLE.size());
	TouchPlay play;
	play.setArt(std::vector<std::span<const uint8>>(TouchPlay::ART_COUNT, circle));
	platform::TouchControls touch;
	TouchPlay::Frame frame;
	frame.mWidth = frame.mSafeWidth = frame.mRectWidth = 1708.0f;
	frame.mHeight = frame.mSafeHeight = frame.mRectHeight = 961.0f;
	frame.mImageWidth = 854;
	frame.mImageHeight = 480;
	frame.mPauseX = 846.0f;
	frame.mPauseY = 38.0f;
	play.layout(touch, frame);
	HANATOKA_CHECK_EQUAL(touch.getCount(), int(TouchPlay::COUNT));
	const platform::TouchControl& stick = touch.getControl(TouchPlay::Stick);
	const platform::TouchControl& jump = touch.getControl(TouchPlay::Jump);
	const platform::TouchControl& pause = touch.getControl(TouchPlay::Pause);
	HANATOKA_CHECK(std::abs(stick.mX - 200.0f) < 0.01f && std::abs(stick.mY - 760.0f) < 0.01f);
	HANATOKA_CHECK(std::abs(jump.mX - 1538.0f) < 0.01f && std::abs(jump.mY - 780.0f) < 0.01f);
	// The pause under the pizzas' right end (the image twice as big on the screen)
	HANATOKA_CHECK(pause.mX < 1692.0f && pause.mX > 1640.0f && pause.mY > 84.0f);

	// Hidden: no finger taken
	HANATOKA_CHECK(!touch.fingerDown(1, stick.mX, stick.mY));
	play.update(touch, true);
	HANATOKA_CHECK(touch.fingerDown(2, stick.mX, stick.mY));
	HANATOKA_CHECK(touch.fingerMove(2, stick.mX - 500.0f, stick.mY + 500.0f));
	HANATOKA_CHECK(touch.fingerDown(3, jump.mX, jump.mY));
	HANATOKA_CHECK_EQUAL(play.buttons(touch), BUTTON_LEFT | BUTTON_DOWN | BUTTON_SHIFT);
	HANATOKA_CHECK(touch.fingerDown(4, pause.mX, pause.mY) && play.pausePressed(touch));
	touch.endFrame();
	HANATOKA_CHECK(!play.pausePressed(touch));

	// Drawn: the stick's art at its place, nothing far from the controls
	Framebuffer overlay(1708, 961);
	play.draw(touch, overlay);
	HANATOKA_CHECK((overlay.getRow(760)[200] >> 24) == 255);
	HANATOKA_CHECK((overlay.getRow(480)[854] >> 24) == 0);
	play.update(touch, false);
	play.draw(touch, overlay);
	HANATOKA_CHECK((overlay.getRow(760)[200] >> 24) == 0);
}
