/*
*	A map layer drawn: tiles at 32-pixel steps from the layer's position, frame 0 and keyed pixels left, clipped.
*/

#include "framework/Test.h"
#include "pizzapanic/game/MapView.h"


using namespace hanatoka;
using namespace hanatoka::pizzapanic;
using namespace hanatoka::test;


HANATOKA_TEST(MapView_DrawLayer)
{
	// A 64 × 32 sheet: frame 1 red with a keyed top-left pixel, frame 2 green
	GfxImage tiles;
	tiles.mWidth = 64;
	tiles.mHeight = 32;
	tiles.mPixels.assign(64 * 32 * 4, 0);
	for (size_t n = 0; n < 64 * 32; ++n)
	{
		uint8* pixel = &tiles.mPixels[n * 4];
		pixel[(n % 64 < 32) ? 0 : 1] = 0xff;
		pixel[3] = (n == 0) ? 0 : 0xff;
	}
	tiles.mFrames.resize(3);
	tiles.mFrames[1] = { 0, 0, 32, 32 };
	tiles.mFrames[2] = { 32, 0, 32, 32 };

	MapLayer layer;
	layer.mWidth = 3;
	layer.mHeight = 1;
	layer.mTiles = { 1, 0, 2 };

	Framebuffer image(80, 40);
	image.fill(0x123456);
	drawLayer(image, layer, tiles, -10, 10);
	HANATOKA_CHECK_EQUAL(image.getRow(9)[0], 0x123456u);		// above the layer
	HANATOKA_CHECK_EQUAL(image.getRow(10)[0], 0xff0000u);		// tile 1, its column 10
	HANATOKA_CHECK_EQUAL(image.getRow(10)[21], 0xff0000u);
	HANATOKA_CHECK_EQUAL(image.getRow(10)[22], 0x123456u);		// tile 0: empty
	HANATOKA_CHECK_EQUAL(image.getRow(39)[54], 0x00ff00u);		// tile 2 from x 54, clipped below
	HANATOKA_CHECK_EQUAL(image.getRow(39)[79], 0x00ff00u);		// and at the right

	drawLayer(image, layer, tiles, 0, 0);
	HANATOKA_CHECK_EQUAL(image.getRow(0)[0], 0x123456u);		// the keyed pixel
	HANATOKA_CHECK_EQUAL(image.getRow(0)[1], 0xff0000u);
}
