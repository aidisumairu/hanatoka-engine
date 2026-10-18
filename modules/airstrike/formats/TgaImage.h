/*
*	TGA images, the AirStrike engine's textures (docs/formats/tga.md): uncompressed colour-mapped (type 1), true-colour
*	(type 2, 24 or 32 bits) and grey (type 3), as AirStrike 3D's loader reads them; the sequels hand the same files to
*	D3DX. The pixels come out as RGBA, bottom row first, as the game uploads them to OpenGL.
*
*	  TgaImage image;
*	  std::string error;
*	  if (!parseTga("textures\\sky.tga", bytes, image, error))
*	      report(error);
*/

#pragma once

#include "hanatoka/core/Types.h"

#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	inline constexpr size_t TGA_HEADER_SIZE = 18;
	inline constexpr uint32 TGA_MAX_SIZE = 8192;			// per side; the data's largest is 512

	// How the game hands the image to the graphics API (AirStrike 3D: by bits per pixel, GL_LUMINANCE / GL_RGB / GL_RGBA)
	enum class TextureFormat
	{
		Luminance,									// type 3
		Rgb,										// type 1 (24-bit palette), type 2 with 24 bits
		Rgba										// type 2 with 32 bits
	};

	struct TgaImage
	{
		uint32 mWidth = 0;
		uint32 mHeight = 0;
		uint8 mType = 0;							// 1, 2 or 3
		uint8 mBits = 0;							// the file's bits per pixel (8 for types 1 and 3)
		uint8 mAlphaBits = 0;						// the descriptor's alpha bits, as stored (not used by AirStrike 3D)
		TextureFormat mFormat = TextureFormat::Rgb;
		std::vector<uint8> mPixels;					// RGBA, mWidth × mHeight, bottom row first; alpha 255 unless Rgba
	};

	// False with `error` for what the game can't load (RLE and other types, unsupported bit depths); `warnings` for
	// truncated pixel data (zeros) and fields AirStrike 3D ignores
	bool parseTga(std::string_view fileName, const std::vector<uint8>& data, TgaImage& image, std::string& error,
		std::vector<std::string>* warnings = nullptr);

}
