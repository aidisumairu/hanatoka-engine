/*
*	Pizza Panic's `.gfx` images (docs/formats/gfx.md): the sprite sheets, tile sets and full-screen pictures, an IFF-like
*	chunk file (INFO, IMGE, CMAP, CTBL) with 8-bit (palette) or 16-bit (RGB565) pixels and a frame table. The pixels come
*	out as RGBA, top row first, magenta (0xF81F in RGB565, the game's colour key) with alpha 0.
*
*	  GfxImage image;
*	  std::string error;
*	  if (!parseGfx("Graphics/Dog.gfx", bytes, image, error))
*	      report(error);
*	  const GfxFrame& frame = image.mFrames[0];		// a rectangle of image.mPixels
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::pizzapanic
{

	inline constexpr uint32 GFX_MAX_SIZE = 8192;			// per side; the data's largest is 640 × 544
	inline constexpr uint16 GFX_COLOR_KEY_565 = 0xF81F;		// magenta: transparent

	// One CTBL entry: a rectangle of the sheet and where it sits in the sprite's full box
	struct GfxFrame
	{
		int32 mX = 0;
		int32 mY = 0;
		int32 mWidth = 0;
		int32 mHeight = 0;
		int32 mOffsetX = 0;							// the rectangle's place in the full box (a trimmed sprite)
		int32 mOffsetY = 0;
		int32 mFullWidth = 0;
		int32 mFullHeight = 0;
		uint32 mFlags = 0;							// sheets: bit 0, no mirrored copy; tile sets: 1 keyed, 2 opaque, else not drawn
		int32 mProperty = 0;						// tile sets: the sides it stops (bits): 1 walls, 2 floor (from above), 4 ceiling
	};

	struct GfxImage
	{
		uint32 mWidth = 0;
		uint32 mHeight = 0;
		uint32 mBits = 0;							// as stored: 8 (palette) or 16 (RGB565)
		uint32 mColorKey = 0;						// INFO's, as stored (the game always keys magenta)
		int32 mInfoValue = 0;						// INFO's fifth dword: −1 on the animals' sheets, else 0 (to read)
		uint32 mPaletteCount = 0;					// > 0: one CMAP per frame (MapSprites, Sprites), else one
		uint32 mFlags = 0;							// bit 0: a mirrored copy is made; bit 1: pixels doubled
		std::vector<GfxFrame> mFrames;
		std::vector<uint8> mPixels;					// RGBA, mWidth × mHeight, top row first
	};

	// False with `error` as the game's loader fails (no INFO, no IMGE, an 8-bit image without palette) and for what
	// the data doesn't have (other bit depths, the pixel doubling); `warnings` for truncated data and skipped chunks
	bool parseGfx(std::string_view fileName, const std::vector<uint8>& data, GfxImage& image, std::string& error,
		std::vector<std::string>* warnings = nullptr);

}
