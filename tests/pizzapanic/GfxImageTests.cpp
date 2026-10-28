/*
*	`.gfx` images on synthetic files: 16-bit and 8-bit pixels, the colour key, the frame table, per-frame palettes,
*	skipped chunks and the loader's failures.
*/

#include "framework/Test.h"
#include "pizzapanic/formats/GfxImage.h"

#include <initializer_list>


using namespace hanatoka::pizzapanic;
using namespace hanatoka::test;

namespace
{
	struct GfxWriter
	{
		std::vector<uint8> mBytes { '1', 'X', 'F', 'G' };

		void u32(uint32 value)
		{
			for (int i = 0; i < 4; ++i)
				mBytes.push_back(uint8(value >> (i * 8)));
		}
		void tag(const char* name)			{ mBytes.insert(mBytes.end(), { uint8(name[3]), uint8(name[2]), uint8(name[1]), uint8(name[0]) }); }
		void chunk(const char* name, std::initializer_list<uint8> bytes)
		{
			tag(name);
			u32(uint32(bytes.size()));
			mBytes.insert(mBytes.end(), bytes);
		}
		void info(uint32 width, uint32 height, uint32 bits, uint32 paletteCount = 0, uint32 flags = 0)
		{
			tag("INFO");
			u32(32);
			for (uint32 value : { width, height, bits, 0xff00ffu, 0u, paletteCount, flags, 0u })
				u32(value);
		}
		void palette(std::initializer_list<uint8> colours)
		{
			tag("CMAP");
			u32(768);
			std::vector<uint8> entries(768, 0);
			std::copy(colours.begin(), colours.end(), entries.begin());
			mBytes.insert(mBytes.end(), entries.begin(), entries.end());
		}
		void frames(std::initializer_list<std::initializer_list<uint32>> entries)
		{
			tag("CTBL");
			u32(uint32(entries.size() * 40));
			u32(uint32(entries.size()));
			for (const auto& entry : entries)
				for (uint32 value : entry)
					u32(value);
		}
		void end()							{ chunk("ENDF", {}); }
	};
}


HANATOKA_TEST(Gfx_16Bits)
{
	GfxWriter file;
	file.chunk("DESC", { 0, 0, 0, 0 });
	file.info(2, 1, 16);
	file.chunk("IMGE", { 0x1f, 0xf8, 0xe0, 0x07 });		// magenta (the key), pure green
	file.frames({ { 0, 0, 2, 1, 3, 4, 8, 9, 1, 2 } });
	file.end();

	GfxImage image;
	std::string error;
	std::vector<std::string> warnings;
	HANATOKA_CHECK(parseGfx("t", file.mBytes, image, error, &warnings));
	HANATOKA_CHECK(warnings.empty());
	HANATOKA_CHECK(image.mWidth == 2 && image.mHeight == 1 && image.mBits == 16 && image.mColorKey == 0xff00ff);
	HANATOKA_CHECK(image.mPixels == std::vector<uint8>({ 255, 0, 255, 0, 0, 255, 0, 255 }));
	HANATOKA_CHECK_EQUAL(image.mFrames.size(), size_t(1));
	const GfxFrame& frame = image.mFrames[0];
	HANATOKA_CHECK(frame.mWidth == 2 && frame.mOffsetX == 3 && frame.mOffsetY == 4 && frame.mFullWidth == 8 && frame.mFullHeight == 9);
	HANATOKA_CHECK(frame.mFlags == 1 && frame.mProperty == 2);
}

HANATOKA_TEST(Gfx_8Bits)
{
	// One palette: index 1 is magenta (keyed), index 2 a colour kept at 8 bits per channel
	GfxWriter file;
	file.info(3, 1, 8);
	file.chunk("IMGE", { 0, 1, 2 });
	file.palette({ 0, 0, 0, 255, 0, 255, 10, 20, 30 });
	file.end();

	GfxImage image;
	std::string error;
	HANATOKA_CHECK(parseGfx("t", file.mBytes, image, error));
	HANATOKA_CHECK(image.mPixels == std::vector<uint8>({ 0, 0, 0, 255, 255, 0, 255, 0, 10, 20, 30, 255 }));

	// A palette per frame: frame n through palette n, outside the frames black
	GfxWriter perFrame;
	perFrame.info(3, 1, 8, 2);
	perFrame.chunk("IMGE", { 1, 1, 1 });
	perFrame.palette({ 0, 0, 0, 1, 2, 3 });
	perFrame.palette({ 0, 0, 0, 4, 5, 6 });
	perFrame.frames({ { 0, 0, 1, 1, 0, 0, 1, 1, 0, 0 }, { 1, 0, 1, 1, 0, 0, 1, 1, 0, 0 } });
	perFrame.end();
	HANATOKA_CHECK(parseGfx("t", perFrame.mBytes, image, error));
	HANATOKA_CHECK(image.mPixels == std::vector<uint8>({ 1, 2, 3, 255, 4, 5, 6, 255, 0, 0, 0, 255 }));
}

HANATOKA_TEST(Gfx_Errors)
{
	GfxImage image;
	std::string error;
	std::vector<std::string> warnings;

	HANATOKA_CHECK(!parseGfx("t", { 'G', 'F', 'X', '1' }, image, error));
	HANATOKA_CHECK_EQUAL(error, "'t': not a GFX1 file");

	GfxWriter noImage;
	noImage.info(1, 1, 16);
	noImage.end();
	HANATOKA_CHECK(!parseGfx("t", noImage.mBytes, image, error));
	HANATOKA_CHECK_EQUAL(error, "'t': no IMGE chunk");

	GfxWriter noPalette;
	noPalette.info(1, 1, 8);
	noPalette.chunk("IMGE", { 0 });
	noPalette.end();
	HANATOKA_CHECK(!parseGfx("t", noPalette.mBytes, image, error));
	HANATOKA_CHECK_EQUAL(error, "'t': 8 bits without a palette");

	GfxWriter doubled;
	doubled.info(1, 1, 16, 0, 2);
	doubled.chunk("IMGE", { 0, 0 });
	doubled.end();
	HANATOKA_CHECK(!parseGfx("t", doubled.mBytes, image, error));

	// Short pixels and a missing ENDF: warnings, the rest zeros
	GfxWriter shortImage;
	shortImage.info(2, 1, 16);
	shortImage.chunk("IMGE", { 0xff, 0xff });
	HANATOKA_CHECK(parseGfx("t", shortImage.mBytes, image, error, &warnings));
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(2));
	HANATOKA_CHECK(image.mPixels[4] == 0 && image.mPixels[7] == 255);
}
