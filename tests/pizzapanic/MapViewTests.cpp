/*
*	A map layer drawn: tiles at 32-pixel steps from the scroll, by their frame's flags (1 keyed, 2 opaque, 0 not drawn),
*	clipped or wrapped; the scroll kept inside the layer; the Main layer found. A sprite placed by its origin, mirrored;
*	the map's objects in drawing order, the decors by cell.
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

HANATOKA_TEST(MapView_DrawSprite)
{
	// An 8 × 4 sheet with a mirrored copy, red = 16 × x, green = 16 × y; frame 0: 4 × 2 at (2, 0), placed at (1, 1) of an
	// 8 × 4 box; its pixel (3, 1) keyed
	GfxImage sheet;
	sheet.mWidth = 8;
	sheet.mHeight = 4;
	sheet.mFlags = 1;
	sheet.mPixels.assign(8 * 4 * 4, 0);
	for (uint32 n = 0; n < 8 * 4; ++n)
	{
		uint8* pixel = &sheet.mPixels[n * 4];
		pixel[0] = uint8((n % 8) * 16);
		pixel[1] = uint8((n / 8) * 16);
		pixel[3] = (n == 8 + 3) ? 0 : 0xff;
	}
	sheet.mFrames = { { 2, 0, 4, 2, 1, 1, 8, 4, 0 } };
	const uint32 background = 0x123456;
	auto color = [](uint32 x, uint32 y) { return ((x * 16) << 16) | ((y * 16) << 8); };

	// The origin (0.5, 0.5) of the full box at (25, 22) with the camera at (5, 2): x 20 − 4 + 1, y 20 − 2 + 1
	Framebuffer image(40, 30);
	image.fill(background);
	drawSprite(image, sheet, 0, 25.9f, 22.0f, 0.5f, 0.5f, false, 5, 2);
	HANATOKA_CHECK_EQUAL(image.getRow(19)[16], background);
	HANATOKA_CHECK_EQUAL(image.getRow(19)[17], color(2, 0));
	HANATOKA_CHECK_EQUAL(image.getRow(20)[20], color(5, 1));
	HANATOKA_CHECK_EQUAL(image.getRow(20)[18], background);		// keyed
	HANATOKA_CHECK_EQUAL(image.getRow(21)[17], background);

	// Mirrored: the box flipped round the origin (x 20 − 4 − 1 − 4 + 8), the pixels reversed
	image.fill(background);
	drawSprite(image, sheet, 0, 25.0f, 22.0f, 0.5f, 0.5f, true, 5, 2);
	HANATOKA_CHECK_EQUAL(image.getRow(19)[19], color(5, 0));
	HANATOKA_CHECK_EQUAL(image.getRow(19)[22], color(2, 0));
	HANATOKA_CHECK_EQUAL(image.getRow(20)[21], background);		// keyed (3, 1)

	// A frame of flags bit 0 keeps its pixels; a sheet without a mirrored copy draws as unmirrored
	sheet.mFrames[0].mFlags = 1;
	image.fill(background);
	drawSprite(image, sheet, 0, 25.0f, 22.0f, 0.5f, 0.5f, true, 5, 2);
	HANATOKA_CHECK_EQUAL(image.getRow(19)[19], color(2, 0));
	sheet.mFlags = 0;
	image.fill(background);
	drawSprite(image, sheet, 0, 25.0f, 22.0f, 0.5f, 0.5f, true, 5, 2);
	HANATOKA_CHECK_EQUAL(image.getRow(19)[17], color(2, 0));

	// Clipped at the image's edges, no frame past the table
	image.fill(background);
	drawSprite(image, sheet, 0, 2.0f, 1.0f, 0.5f, 0.5f, false, 0, 0);
	HANATOKA_CHECK_EQUAL(image.getRow(0)[0], color(3, 0));
	drawSprite(image, sheet, 1, 20.0f, 20.0f, 0.5f, 0.5f, false, 0, 0);
	HANATOKA_CHECK_EQUAL(image.getRow(19)[17], background);

	// A clip's top: rows above it left out; above the image (a negative clip top) still nothing outside the image
	image.fill(background);
	drawSprite(image, sheet, 0, 25.0f, 22.0f, 0.5f, 0.5f, false, 5, 2, INT_MAX, 20);
	HANATOKA_CHECK_EQUAL(image.getRow(19)[17], background);
	HANATOKA_CHECK_EQUAL(image.getRow(20)[20], color(5, 1));
	image.fill(background);
	drawSprite(image, sheet, 0, 2.0f, 1.0f, 0.5f, 0.5f, false, 0, 0, INT_MAX, -50);
	HANATOKA_CHECK_EQUAL(image.getRow(0)[0], color(3, 0));

	// Flashing: the frame's pixels all the flash colour, the keyed ones left
	image.fill(background);
	drawSprite(image, sheet, 0, 25.0f, 22.0f, 0.5f, 0.5f, false, 5, 2, INT_MAX, 0, true);
	HANATOKA_CHECK_EQUAL(image.getRow(19)[17], FLASH_COLOUR);
	HANATOKA_CHECK_EQUAL(image.getRow(20)[18], background);
}

HANATOKA_TEST(MapView_ListMapSprites)
{
	HANATOKA_CHECK_EQUAL(findObjectType("MapObject27")->mFrame, 120);		// registered again: numbered
	HANATOKA_CHECK_EQUAL(findObjectType("Leaves3")->mFrame, 129);
	HANATOKA_CHECK_EQUAL(findObjectType("Decor49")->mFrame, 289);
	HANATOKA_CHECK(findObjectType("Nothing") == nullptr);

	MapFile map;
	map.mLayers.resize(1);
	map.mLayers[0].mName = "Main";
	map.mLayers[0].mWidth = 40;										// 1280 × 480: two cells
	map.mLayers[0].mHeight = 15;
	auto add = [&](const char* type, float x, int32 link)
	{
		MapObject object;
		object.mType = type;
		object.mX = x;
		object.mLinks[1] = link;
		map.mObjects.push_back(object);
	};
	add("Cone", 1.0f, -1);
	add("Decor0", 700.0f, -1);
	add("DropOffPoint", 2.0f, -1);
	add("Skater", 3.0f, -1);
	add("Decor1", 10.0f, -1);
	add("Cone", 4.0f, -1);
	add("Cone", 5.0f, 0);												// a second link: not made
	add("Decor2", 2000.0f, -1);											// outside the cells: dropped
	add("Unknown", 6.0f, -1);

	// Order 50: the drop-off point (made after _DrawDecors) then the decors by cell; 100: the last cone first; 200
	const std::vector<MapSprite> sprites = listMapSprites(map, true, 640, 480);
	const std::vector<std::pair<std::string, float>> expected { { "DropOffPoint", 2.0f }, { "Decor1", 10.0f },
		{ "Decor0", 700.0f }, { "Cone", 4.0f }, { "Cone", 1.0f }, { "Skater", 3.0f } };
	HANATOKA_CHECK_EQUAL(sprites.size(), expected.size());
	for (size_t n = 0; n < std::min(sprites.size(), expected.size()); ++n)
	{
		HANATOKA_CHECK_EQUAL(sprites[n].mType->mName, expected[n].first);
		HANATOKA_CHECK_EQUAL(sprites[n].mX, expected[n].second);
	}
	HANATOKA_CHECK(isSpriteShown(sprites[2], 0, 0, 640, 480));		// the next cell
	HANATOKA_CHECK(isSpriteShown(sprites[3], 5000, 0, 640, 480));	// objects always

	// Not a level: no decors
	HANATOKA_CHECK_EQUAL(listMapSprites(map, false, 640, 480).size(), size_t(4));
}
