/*
*	The touch controls in play: the preview's places in the safe area, the buttons and the stick into the bindings' rows,
*	hidden controls released, the pause button, the fade's records; and an SVG rasterised (the art's path).
*/

#include "framework/Test.h"
#include "airstrike/game/TouchPlay.h"
#include "hanatoka/svg/Svg.h"

#include <cmath>
#include <string_view>


using namespace hanatoka;
using namespace hanatoka::airstrike;

HANATOKA_TEST(touch_play_maps_controls_to_rows)
{
	platform::TouchControls touch;
	TouchPlay play;
	play.layout(touch, 1280.0f, 720.0f, { 0.0f, 0.0f, 1280.0f, 720.0f }, 1.0f, {});
	HANATOKA_CHECK_EQUAL(touch.getCount(), int(TouchPlay::COUNT));
	play.update(touch, true, 0.1f);
	const float scale = 720.0f / 721.0f;

	// Fire at the preview's place from the bottom right corner
	const platform::TouchControl& fire = touch.getControl(TouchPlay::Fire);
	HANATOKA_CHECK(std::abs(fire.mX - (1280.0f - 105.0f * scale)) < 0.01f && std::abs(fire.mY - (720.0f - 111.0f * scale)) < 0.01f);
	HANATOKA_CHECK(touch.fingerDown(1, fire.mX, fire.mY));
	// The stick pushed far right
	const platform::TouchControl& stick = touch.getControl(TouchPlay::Stick);
	HANATOKA_CHECK(touch.fingerDown(2, stick.mX, stick.mY));
	HANATOKA_CHECK(touch.fingerMove(2, stick.mX + 500.0f, stick.mY));
	std::array<float, TouchPlay::ROWS> depth = play.depths(touch);
	HANATOKA_CHECK_EQUAL(depth[0], 1.0f);
	HANATOKA_CHECK_EQUAL(depth[2], 0.0f);
	HANATOKA_CHECK(std::abs(depth[9] - 1.0f) < 1e-5f);
	HANATOKA_CHECK_EQUAL(depth[8], 0.0f);
	HANATOKA_CHECK_EQUAL(depth[6], 0.0f);

	// The same layout kept (the fingers too); hidden: everything released
	play.layout(touch, 1280.0f, 720.0f, { 0.0f, 0.0f, 1280.0f, 720.0f }, 1.0f, {});
	HANATOKA_CHECK(touch.getControl(TouchPlay::Fire).mHeld);
	play.update(touch, false, 0.1f);
	touch.endFrame();
	depth = play.depths(touch);
	HANATOKA_CHECK_EQUAL(depth[0], 0.0f);
	HANATOKA_CHECK_EQUAL(depth[9], 0.0f);
	HANATOKA_CHECK(!touch.isAnyEnabled());

	// Pause at the top centre
	play.update(touch, true, 0.1f);
	const platform::TouchControl& pause = touch.getControl(TouchPlay::Pause);
	HANATOKA_CHECK(std::abs(pause.mX - 640.0f) < 0.01f);
	HANATOKA_CHECK(touch.fingerDown(3, pause.mX, pause.mY));
	HANATOKA_CHECK(play.pausePressed(touch));
	touch.endFrame();
	HANATOKA_CHECK(!play.pausePressed(touch));
}

HANATOKA_TEST(touch_play_fades_its_records)
{
	platform::TouchControls touch;
	TouchPlay play;
	play.layout(touch, 1280.0f, 720.0f, { 40.0f, 0.0f, 1200.0f, 720.0f }, 1.0f, {});
	Layer2D layer;
	play.addQuads(layer, touch, {});
	HANATOKA_CHECK(layer.quads().empty());						// not shown yet
	play.update(touch, true, TouchPlay::FADE * 0.5f);
	play.addQuads(layer, touch, { 0.5f, 10.0f, 0.5f, 0.0f });
	HANATOKA_CHECK_EQUAL(layer.quads().size(), size_t(TouchPlay::COUNT + 1));	// the stick's knob too
	const Quad2D& base = layer.quads().front();
	HANATOKA_CHECK(base.mTexture == touchArt(TouchArt::StickBase, false));
	HANATOKA_CHECK(std::abs(base.mColor[3] - 0.5f * TouchPlay::OPACITY) < 1e-5f);
	const platform::TouchControl& stick = touch.getControl(TouchPlay::Stick);
	HANATOKA_CHECK(std::abs(base.mX + base.mWidth * 0.5f - (stick.mX * 0.5f + 10.0f)) < 1e-3f);	// centred, mapped
	HANATOKA_CHECK(stick.mX > 40.0f);										// inside the safe area
}

HANATOKA_TEST(touch_play_takes_the_players_layout)
{
	platform::TouchControls touch;
	TouchPlay play;
	const TouchPlay::SafeArea safe = { 0.0f, 0.0f, 1280.0f, 720.0f };
	const float scale = 720.0f / 721.0f;
	TouchPlay::Custom custom;
	custom.mSize = 1.5f;
	custom.mOffsets[TouchPlay::Fire] = { -100.0f, 0.0f };
	play.layout(touch, 1280.0f, 720.0f, safe, 1.0f, custom);
	// Fire from the corner at 1.5 × the preview's scale, moved 100 of its pixels left
	const platform::TouchControl& fire = touch.getControl(TouchPlay::Fire);
	HANATOKA_CHECK(std::abs(fire.mX - (1280.0f - 205.0f * scale * 1.5f)) < 0.01f);

	// The edit view: shown but not pressed; Fire grabbed off its centre and dragged, kept in the safe area
	play.update(touch, true, 0.1f, false);
	HANATOKA_CHECK(!touch.isAnyEnabled());
	HANATOKA_CHECK(!play.grab(touch, 640.0f, 360.0f));
	HANATOKA_CHECK(play.grab(touch, fire.mX + 10.0f, fire.mY));
	HANATOKA_CHECK_EQUAL(play.grabbed(), int(TouchPlay::Fire));
	const std::array<float, 2> moved = play.dragOffset(fire.mX + 10.0f - 30.0f * scale * 1.5f, fire.mY);
	HANATOKA_CHECK(std::abs(moved[0] + 130.0f) < 0.01f && std::abs(moved[1]) < 0.01f);
	const std::array<float, 2> past = play.dragOffset(5000.0f, 5000.0f);
	custom.mOffsets[TouchPlay::Fire] = past;
	play.layout(touch, 1280.0f, 720.0f, safe, 1.0f, custom);
	HANATOKA_CHECK(std::abs(touch.getControl(TouchPlay::Fire).mX - 1280.0f) < 0.01f);
	HANATOKA_CHECK(std::abs(touch.getControl(TouchPlay::Fire).mY - 720.0f) < 0.01f);
	// Back in play: the grab dropped
	play.update(touch, true, 0.1f);
	HANATOKA_CHECK_EQUAL(play.grabbed(), -1);
}

HANATOKA_TEST(svg_rasterised_at_a_size)
{
	constexpr std::string_view SVG = R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="20" viewBox="0 0 10 20">)"
		R"(<rect width="10" height="10" fill="#ff0000"/><rect y="10" width="10" height="10" fill="#0000ff" opacity="0.5"/></svg>)";
	const std::span<const uint8> bytes(reinterpret_cast<const uint8*>(SVG.data()), SVG.size());
	const std::vector<uint32> pixels = rasterizeSvg(bytes, 20, 20);			// fitted: 10 wide, centred
	HANATOKA_CHECK_EQUAL(pixels.size(), size_t(400));
	HANATOKA_CHECK_EQUAL(pixels[size_t(5 * 20 + 10)], 0xffff0000u);			// the red half's middle
	HANATOKA_CHECK_EQUAL(pixels[size_t(5 * 20 + 2)] >> 24, 0u);				// left of the fitted image: clear
	const uint32 blue = pixels[size_t(15 * 20 + 10)];
	HANATOKA_CHECK(std::abs(int(blue >> 24) - 128) <= 2 && (blue & 0xff) == 0xff);	// half-transparent blue, straight alpha
	HANATOKA_CHECK(rasterizeSvg({}, 4, 4).empty());
}
