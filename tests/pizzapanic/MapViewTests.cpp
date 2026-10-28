/*
*	A map layer drawn: tiles at 32-pixel steps from the scroll, by their frame's flags (1 keyed, 2 opaque, 0 not drawn),
*	clipped or wrapped; the scroll kept inside the layer; the Main layer found.
*/

#include "framework/Test.h"
#include "pizzapanic/game/MapView.h"

#include <tuple>


using namespace hanatoka;
using namespace hanatoka::pizzapanic;
using namespace hanatoka::test;


namespace
{
	// A 96 × 32 sheet: frame 1 red (keyed), frame 2 green (opaque), frame 3 blue (flags 0); each top-left pixel keyed
	GfxImage makeTiles()
	{
		GfxImage tiles;
		tiles.mWidth = 96;
		tiles.mHeight = 32;
		tiles.mPixels.assign(96 * 32 * 4, 0);
		for (size_t n = 0; n < 96 * 32; ++n)
		{
			uint8* pixel = &tiles.mPixels[n * 4];
			pixel[(n % 96) / 32] = 0xff;
			pixel[3] = (n % 32 == 0 && n < 96) ? 0 : 0xff;
		}
		tiles.mFrames.resize(4);
		tiles.mFrames[1] = { 0, 0, 32, 32, 0, 0, 32, 32, 1 };
		tiles.mFrames[2] = { 32, 0, 32, 32, 0, 0, 32, 32, 2 };
		tiles.mFrames[3] = { 64, 0, 32, 32, 0, 0, 32, 32, 0 };
		return tiles;
	}
}


HANATOKA_TEST(MapView_DrawLayer)
{
	const GfxImage tiles = makeTiles();
	MapLayer layer;
	layer.mWidth = 4;
	layer.mHeight = 1;
	layer.mTiles = { 1, 0, 2, 3 };

	Framebuffer image(80, 40);
	image.fill(0x123456);
	drawLayer(image, layer, tiles, 10, -10);
	HANATOKA_CHECK_EQUAL(image.getRow(9)[0], 0x123456u);		// above the layer
	HANATOKA_CHECK_EQUAL(image.getRow(10)[0], 0xff0000u);		// tile 1, its column 10
	HANATOKA_CHECK_EQUAL(image.getRow(10)[21], 0xff0000u);
	HANATOKA_CHECK_EQUAL(image.getRow(10)[22], 0x123456u);		// tile 0: empty
	HANATOKA_CHECK_EQUAL(image.getRow(39)[54], 0x00ff00u);		// tile 2 from x 54, clipped below
	HANATOKA_CHECK_EQUAL(image.getRow(10)[54], 0x00ff00u);		// opaque: its keyed pixel drawn too
	HANATOKA_CHECK_EQUAL(image.getRow(39)[79], 0x00ff00u);

	image.fill(0x123456);
	drawLayer(image, layer, tiles, 0, 0);
	HANATOKA_CHECK_EQUAL(image.getRow(0)[0], 0x123456u);		// keyed: the transparent pixel left
	HANATOKA_CHECK_EQUAL(image.getRow(0)[1], 0xff0000u);

	image.fill(0x123456);
	drawLayer(image, layer, tiles, 96, 0);						// tile 3 has flags 0: never drawn
	HANATOKA_CHECK_EQUAL(image.getRow(5)[5], 0x123456u);

	layer.mWrapX = -1;											// repeats: past the end comes tile 1 again
	drawLayer(image, layer, tiles, 96, 0);
	HANATOKA_CHECK_EQUAL(image.getRow(5)[40], 0xff0000u);
	image.fill(0x123456);
	drawLayer(image, layer, tiles, -64, 0);						// before the start: tiles 2 and 3, then 1
	HANATOKA_CHECK_EQUAL(image.getRow(5)[5], 0x00ff00u);
	HANATOKA_CHECK_EQUAL(image.getRow(5)[40], 0x123456u);
	HANATOKA_CHECK_EQUAL(image.getRow(5)[70], 0xff0000u);
}

HANATOKA_TEST(MapView_ClampScroll)
{
	MapLayer layer;
	layer.mWidth = 30;											// 960 × 640 pixels
	layer.mHeight = 20;
	auto [x, y] = clampScroll(layer, 500.0f, -20.0f, 640, 480);
	HANATOKA_CHECK(x == 320.0f && y == 0.0f);					// the view stays inside
	std::tie(x, y) = clampScroll(layer, 100.0f, 100.0f, 640, 480);
	HANATOKA_CHECK(x == 100.0f && y == 100.0f);
	layer.mWrapX = -1;
	std::tie(x, y) = clampScroll(layer, 5000.0f, 5000.0f, 640, 480);
	HANATOKA_CHECK(x == 5000.0f && y == 160.0f);				// no limit along a wrapping side
	std::tie(x, y) = clampScroll(layer, -5.0f, 0.0f, 640, 480);
	HANATOKA_CHECK(x == 0.0f);									// but never below 0

	layer.mWidth = 10;											// smaller than the view: 0
	layer.mWrapX = 0;
	std::tie(x, y) = clampScroll(layer, 50.0f, 0.0f, 640, 480);
	HANATOKA_CHECK(x == 0.0f);

	MapFile map;
	HANATOKA_CHECK_EQUAL(findMainLayer(map), size_t(0));
	map.mLayers.resize(3);
	map.mLayers[0].mName = "BG1";
	map.mLayers[2].mName = "Front";
	HANATOKA_CHECK_EQUAL(findMainLayer(map), size_t(2));		// no Main: the last
	map.mLayers[1].mName = "Main";
	HANATOKA_CHECK_EQUAL(findMainLayer(map), size_t(1));
}
