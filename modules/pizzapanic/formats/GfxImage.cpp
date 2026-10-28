/*
*	`.gfx` images (see GfxImage.h); the rules are the game's `Gfx_Load` (0x41a410) and `Img_Reload` (0x41b310): the
*	known chunks are read field by field whatever their size says, the others skipped by it, up to ENDF.
*/

#include "pizzapanic/formats/GfxImage.h"
#include "hanatoka/ByteReader.h"

#include <algorithm>
#include <format>


namespace hanatoka::pizzapanic
{

	namespace
	{
		constexpr uint32 tag(const char (&name)[5])
		{
			return (uint32(uint8(name[0])) << 24) | (uint32(uint8(name[1])) << 16) | (uint32(uint8(name[2])) << 8) | uint8(name[3]);
		}

		constexpr size_t PALETTE_SIZE = 256 * 3;
		constexpr size_t FRAME_SIZE = 10 * 4;

		uint8 expand5(uint32 value)		{ return uint8((value << 3) | (value >> 2)); }
		uint8 expand6(uint32 value)		{ return uint8((value << 2) | (value >> 4)); }

		void putRgb(uint8* out, uint8 red, uint8 green, uint8 blue)
		{
			// The key is compared in the 16-bit screen format
			const uint16 rgb565 = uint16(((red & 0xf8) << 8) | ((green & 0xfc) << 3) | (blue >> 3));
			out[0] = red;
			out[1] = green;
			out[2] = blue;
			out[3] = (rgb565 == GFX_COLOR_KEY_565) ? 0 : 255;
		}
	}

	bool parseGfx(std::string_view fileName, const std::vector<uint8>& data, GfxImage& image, std::string& error,
		std::vector<std::string>* warnings)
	{
		image = GfxImage {};
		ByteReader reader(data);
		const auto fail = [&](std::string_view message)
		{
			error = std::format("'{}': {}", fileName, message);
			return false;
		};
		const auto warn = [&](std::string_view message)
		{
			if (warnings != nullptr)
				warnings->push_back(std::format("'{}': {}", fileName, message));
		};

		if (!reader.has(4) || reader.u32() != tag("GFX1"))
			return fail("not a GFX1 file");

		bool hasInfo = false;
		bool hasImage = false;
		bool ended = false;
		std::vector<uint8> pixels;
		std::vector<uint8> palettes;				// 768 bytes each, RGB
		while (!ended)
		{
			if (!reader.has(8))
			{
				warn("no ENDF chunk");
				break;
			}
			const uint32 chunk = reader.u32();
			const uint32 size = reader.u32();
			switch (chunk)
			{
				case tag("INFO"):
					if (!reader.has(32))
						return fail("truncated INFO");
					image.mWidth = reader.u32();
					image.mHeight = reader.u32();
					image.mBits = reader.u32();
					image.mColorKey = reader.u32();
					image.mInfoValue = reader.i32();
					image.mPaletteCount = reader.u32();
					image.mFlags = reader.u32();
					reader.u32();
					hasInfo = true;
					break;

				case tag("IMGE"):
					pixels.resize(size);
					if (reader.readPadded(pixels.data(), size) != 0)
						warn("truncated IMGE (read as zeros)");
					hasImage = true;
					break;

				case tag("CMAP"):
				{
					// The palette count says how many the game keeps; one more overwrites the last
					const size_t at = palettes.size();
					palettes.resize(at + PALETTE_SIZE);
					if (reader.readPadded(&palettes[at], PALETTE_SIZE) != 0)
						warn("truncated CMAP (read as zeros)");
					break;
				}

				case tag("CTBL"):
				{
					// The size counts the entries only, not the count before them
					if (!reader.has(4))
						return fail("truncated CTBL");
					const uint32 count = reader.u32();
					if (!reader.has(size_t(count) * FRAME_SIZE))
						return fail(std::format("truncated CTBL ({} frames)", count));
					image.mFrames.resize(count);
					for (GfxFrame& frame : image.mFrames)
					{
						frame.mX = reader.i32();
						frame.mY = reader.i32();
						frame.mWidth = reader.i32();
						frame.mHeight = reader.i32();
						frame.mOffsetX = reader.i32();
						frame.mOffsetY = reader.i32();
						frame.mFullWidth = reader.i32();
						frame.mFullHeight = reader.i32();
						frame.mFlags = reader.u32();
						frame.mProperty = reader.i32();
					}
					break;
				}

				case tag("VECT"):
					// Read by the game (points and links), in no file of the data
					return fail("VECT chunk: not supported (none in the data)");

				case tag("ENDF"):
					ended = true;
					break;

				default:
					// DESC (32 zero bytes in every file) and anything else
					if (!reader.has(size))
						return fail("truncated chunk");
					reader.take(size);
					break;
			}
		}

		if (!hasInfo)
			return fail("no INFO chunk");
		if (!hasImage)
			return fail("no IMGE chunk");
		if (image.mBits != 8 && image.mBits != 16)
			return fail(std::format("{} bits per pixel: not supported (the data has 8 and 16)", image.mBits));
		if (image.mBits == 8 && palettes.empty() && image.mPaletteCount == 0)
			return fail("8 bits without a palette");
		if ((image.mFlags & 2) != 0)
			return fail("doubled pixels (INFO flag 2): not supported (none in the data)");
		if (image.mWidth > GFX_MAX_SIZE || image.mHeight > GFX_MAX_SIZE)
			return fail(std::format("{} x {} pixels: too large", image.mWidth, image.mHeight));

		const size_t pixelCount = size_t(image.mWidth) * image.mHeight;
		const size_t needed = pixelCount * (image.mBits / 8);
		if (pixels.size() < needed)
		{
			warn(std::format("IMGE holds {} of {} bytes (the rest read as zeros)", pixels.size(), needed));
			pixels.resize(needed, 0);
		}

		image.mPixels.assign(pixelCount * 4, 0);
		if (image.mBits == 16)
		{
			for (size_t i = 0; i < pixelCount; ++i)
			{
				const uint32 value = pixels[i * 2] | (uint32(pixels[i * 2 + 1]) << 8);
				uint8* out = &image.mPixels[i * 4];
				out[0] = expand5(value >> 11);
				out[1] = expand6((value >> 5) & 0x3f);
				out[2] = expand5(value & 0x1f);
				out[3] = (value == GFX_COLOR_KEY_565) ? 0 : 255;
			}
		}
		else if (image.mPaletteCount == 0)
		{
			for (size_t i = 0; i < pixelCount; ++i)
			{
				const uint8* entry = &palettes[size_t(pixels[i]) * 3];
				putRgb(&image.mPixels[i * 4], entry[0], entry[1], entry[2]);
			}
		}
		else
		{
			// One palette per frame, frame n's rectangle through palette n; the rest stays black (the game's zeroed
			// 24-bit copy)
			for (size_t i = 0; i < pixelCount; ++i)
				image.mPixels[i * 4 + 3] = 255;
			if (palettes.size() / PALETTE_SIZE < image.mFrames.size())
				warn(std::format("{} palettes for {} frames (the others black)", palettes.size() / PALETTE_SIZE, image.mFrames.size()));
			palettes.resize(std::max(palettes.size(), image.mFrames.size() * PALETTE_SIZE), 0);
			for (size_t n = 0; n < image.mFrames.size(); ++n)
			{
				const GfxFrame& frame = image.mFrames[n];
				for (int32 y = std::max(frame.mY, 0); y < std::min<int64>(int64(frame.mY) + frame.mHeight, image.mHeight); ++y)
				{
					for (int32 x = std::max(frame.mX, 0); x < std::min<int64>(int64(frame.mX) + frame.mWidth, image.mWidth); ++x)
					{
						const size_t i = size_t(y) * image.mWidth + size_t(x);
						const uint8* entry = &palettes[n * PALETTE_SIZE + size_t(pixels[i]) * 3];
						putRgb(&image.mPixels[i * 4], entry[0], entry[1], entry[2]);
					}
				}
			}
		}
		return true;
	}

}
