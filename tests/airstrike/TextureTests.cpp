/*
*	Textures: the TGA variants the games use, unsupported and broken files, the extension cut, and the lookup of each
*	engine branch (AirStrike 3D through the archives, the sequels loose files only).
*/

#include "framework/Test.h"
#include "airstrike/TestArchive.h"
#include "airstrike/formats/FileSystem.h"
#include "airstrike/formats/Texture.h"

#include <initializer_list>


using namespace hanatoka::airstrike;
using namespace hanatoka::test;

namespace
{
	std::vector<uint8> tgaHeader(uint8 type, uint16 width, uint16 height, uint8 bits, uint8 descriptor,
		uint8 colorMapType = 0, uint16 colorMapLength = 0, uint8 colorMapBits = 0, uint8 idLength = 0)
	{
		return { idLength, colorMapType, type, 0, 0, uint8(colorMapLength), uint8(colorMapLength >> 8), colorMapBits,
			0, 0, 0, 0, uint8(width), uint8(width >> 8), uint8(height), uint8(height >> 8), bits, descriptor };
	}

	std::vector<uint8> concat(std::vector<uint8> bytes, std::initializer_list<uint8> more)
	{
		bytes.insert(bytes.end(), more);
		return bytes;
	}

	std::vector<uint8> makeTga24()
	{
		// 2 × 1, BGR: blue, then red
		return concat(tgaHeader(2, 2, 1, 24, 0), { 255, 0, 0, 0, 0, 255 });
	}
}


HANATOKA_TEST(Tga_Types)
{
	TgaImage image;
	std::string error;
	std::vector<std::string> warnings;

	HANATOKA_CHECK(parseTga("t", makeTga24(), image, error, &warnings));
	HANATOKA_CHECK(warnings.empty());
	HANATOKA_CHECK(image.mWidth == 2 && image.mHeight == 1 && image.mFormat == TextureFormat::Rgb);
	HANATOKA_CHECK(image.mPixels == std::vector<uint8>({ 0, 0, 255, 255, 255, 0, 0, 255 }));

	// 32 bits: the alpha is kept
	HANATOKA_CHECK(parseTga("t", concat(tgaHeader(2, 1, 1, 32, 8), { 1, 2, 3, 128 }), image, error));
	HANATOKA_CHECK(image.mFormat == TextureFormat::Rgba && image.mAlphaBits == 8);
	HANATOKA_CHECK(image.mPixels == std::vector<uint8>({ 3, 2, 1, 128 }));

	// Colour-mapped: a 24-bit BGR palette of 2, 8-bit indices (the data's descriptor says 8 alpha bits: ignored)
	HANATOKA_CHECK(parseTga("t", concat(tgaHeader(1, 3, 1, 8, 8, 1, 2, 24), { 10, 20, 30, 40, 50, 60, 1, 0, 1 }), image, error));
	HANATOKA_CHECK(image.mFormat == TextureFormat::Rgb);
	HANATOKA_CHECK(image.mPixels == std::vector<uint8>({ 60, 50, 40, 255, 30, 20, 10, 255, 60, 50, 40, 255 }));

	// Grey
	HANATOKA_CHECK(parseTga("t", concat(tgaHeader(3, 1, 1, 8, 8), { 77 }), image, error));
	HANATOKA_CHECK(image.mFormat == TextureFormat::Luminance);
	HANATOKA_CHECK(image.mPixels == std::vector<uint8>({ 77, 77, 77, 255 }));

	// Top-down (none in the data): flipped to bottom row first; an image ID is skipped
	warnings.clear();
	HANATOKA_CHECK(parseTga("t", concat(tgaHeader(3, 1, 2, 8, 0x20, 0, 0, 0, 2), { 0xEE, 0xEE, 1, 2 }), image, error, &warnings));
	HANATOKA_CHECK(image.mPixels[0] == 2 && image.mPixels[4] == 1);
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(2));
}

HANATOKA_TEST(Tga_Errors)
{
	TgaImage image;
	std::string error;

	HANATOKA_CHECK(!parseTga("t", std::vector<uint8>(10, 0), image, error));
	HANATOKA_CHECK_EQUAL(error, "'t': truncated header");
	HANATOKA_CHECK(!parseTga("t", tgaHeader(10, 1, 1, 24, 0), image, error));		// RLE
	HANATOKA_CHECK_EQUAL(error, "'t': type 10: not supported");
	HANATOKA_CHECK(!parseTga("t", tgaHeader(2, 1, 1, 16, 0), image, error));
	HANATOKA_CHECK(!parseTga("t", tgaHeader(1, 1, 1, 8, 0), image, error));			// no palette
	HANATOKA_CHECK(!parseTga("t", tgaHeader(2, 9000, 1, 24, 0), image, error));

	// Truncated pixels: zeros and a warning
	std::vector<std::string> warnings;
	std::vector<uint8> data = makeTga24();
	data.pop_back();
	HANATOKA_CHECK(parseTga("t", data, image, error, &warnings));
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(1));
	HANATOKA_CHECK_EQUAL(warnings[0], "'t': truncated, 1 bytes missing (read as zeros)");
	HANATOKA_CHECK(image.mPixels[4] == 0 && image.mPixels[6] == 0);
}

HANATOKA_TEST(Texture_StripExtension)
{
	HANATOKA_CHECK_EQUAL(stripExtension("textures\\jeep.tga"), "textures\\jeep");
	HANATOKA_CHECK_EQUAL(stripExtension("textures\\jeep.psd"), "textures\\jeep");
	HANATOKA_CHECK_EQUAL(stripExtension("a.b.c"), "a.b");
	HANATOKA_CHECK_EQUAL(stripExtension("jeep."), "jeep");
	HANATOKA_CHECK_EQUAL(stripExtension("jeep.tg"), "jeep");
	HANATOKA_CHECK_EQUAL(stripExtension("maps.v2\\jeep"), "maps.v2\\jeep");			// not past a separator
	HANATOKA_CHECK_EQUAL(stripExtension("maps.v2/jeep"), "maps.v2/jeep");
	HANATOKA_CHECK_EQUAL(stripExtension(".tga"), ".tga");							// not at the first character
	HANATOKA_CHECK_EQUAL(stripExtension("x"), "x");
	HANATOKA_CHECK_EQUAL(stripExtension(""), "");
}

HANATOKA_TEST(Texture_Lookup)
{
	TempFolder game;
	const std::filesystem::path data = game.getPath() / "data";
	const std::vector<uint8> tga = makeTga24();
	const std::string tgaText(tga.begin(), tga.end());
	const std::vector<uint8> archive = buildApk({ { "textures\\a.tga", tgaText, false }, { "textures\\b.tga", tgaText, false } },
		makeTestKey(5));
	writeFile(data / "pak0.apk", archive.data(), archive.size());
	writeFile(data / "textures" / "b.tga", tga.data(), tga.size());
	writeFile(data / "textures" / "c.jpg", "not really");

	FileSystem files;
	HANATOKA_CHECK(files.mount(game.getPath()));

	// AirStrike 3D: always <name without extension>.tga, archives included
	const EngineVersion first = EngineVersion::AirStrike3D;
	HANATOKA_CHECK(findTexture(files, "textures\\a.psd", first) == "textures\\a.tga");
	HANATOKA_CHECK(findTexture(files, "textures\\a", first) == "textures\\a.tga");
	HANATOKA_CHECK(!findTexture(files, "textures\\c.jpg", first));
	HANATOKA_CHECK(!findTexture(files, "", first));

	// The sequels: loose files only; as given, then .tga, then .jpg
	const EngineVersion sequel = EngineVersion::AirStrike3DII;
	HANATOKA_CHECK(!findTexture(files, "textures\\a.tga", sequel));					// only in the archive
	HANATOKA_CHECK(findTexture(files, "textures\\b.psd", sequel) == "textures\\b.tga");
	HANATOKA_CHECK(findTexture(files, "TEXTURES\\B.TGA", sequel) == "TEXTURES\\B.TGA");
	HANATOKA_CHECK(findTexture(files, "textures\\c", sequel) == "textures\\c.jpg");

	TgaImage image;
	std::string path;
	std::string error;
	HANATOKA_CHECK(loadTexture(files, "textures\\a.psd", first, image, path, error));
	HANATOKA_CHECK(path == "textures\\a.tga" && image.mWidth == 2);
	HANATOKA_CHECK(!loadTexture(files, "textures\\c", sequel, image, path, error));	// JPEG: not yet
	HANATOKA_CHECK(!loadTexture(files, "textures\\none", sequel, image, path, error));
	HANATOKA_CHECK_EQUAL(error, "texture 'textures\\none' not found");
}
