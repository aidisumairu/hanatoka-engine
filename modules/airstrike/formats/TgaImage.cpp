/*
*	TGA images (see TgaImage.h); the rules are AirStrike 3D's loader's (0x4187e0 in AirStrike3D.orig.exe), with D3DX's
*	handling of the fields it ignores (the image ID, the top-down origin), which no file in the data uses.
*/

#include "airstrike/formats/TgaImage.h"
#include "airstrike/formats/ByteReader.h"

#include <algorithm>
#include <format>


namespace hanatoka::airstrike
{

	bool parseTga(std::string_view fileName, const std::vector<uint8>& data, TgaImage& image, std::string& error,
		std::vector<std::string>* warnings)
	{
		image = TgaImage {};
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

		if (!reader.has(TGA_HEADER_SIZE))
			return fail("truncated header");
		const uint8 idLength = reader.u8();
		const uint8 colorMapType = reader.u8();
		image.mType = reader.u8();
		const uint16 colorMapFirst = reader.u16();
		const uint16 colorMapLength = reader.u16();
		const uint8 colorMapBits = reader.u8();
		reader.u16();								// x origin
		reader.u16();								// y origin
		image.mWidth = reader.u16();
		image.mHeight = reader.u16();
		image.mBits = reader.u8();
		const uint8 descriptor = reader.u8();
		image.mAlphaBits = descriptor & 0x0f;

		if (image.mWidth > TGA_MAX_SIZE || image.mHeight > TGA_MAX_SIZE)
			return fail(std::format("{} x {} pixels: too large", image.mWidth, image.mHeight));

		// AirStrike 3D reads the pixels straight after the header; D3DX skips the image ID first
		if (idLength != 0)
		{
			warn(std::format("{}-byte image ID (AirStrike 3D would read it as pixels)", idLength));
			reader.take(std::min<size_t>(idLength, reader.remaining()));
		}

		const size_t pixelCount = size_t(image.mWidth) * image.mHeight;
		image.mPixels.resize(pixelCount * 4);
		uint8* out = image.mPixels.data();
		size_t missing = 0;
		std::vector<uint8> bytes;
		const auto readPixels = [&](size_t count)
		{
			bytes.resize(count);
			missing += reader.readPadded(bytes.data(), count);
			return bytes.data();
		};

		switch (image.mType)
		{
			case 1:
			{
				// 8-bit indices into a BGR(A) palette; AirStrike 3D ignores the palette's first index
				if (colorMapType != 1 || (colorMapBits != 24 && colorMapBits != 32) || image.mBits != 8)
					return fail(std::format("colour-mapped with a {}-bit palette and {}-bit pixels: not supported",
						colorMapBits, image.mBits));
				if (colorMapFirst != 0)
					warn(std::format("palette starts at index {} (AirStrike 3D ignores it)", colorMapFirst));
				const size_t entrySize = colorMapBits / 8;
				std::vector<uint8> palette(size_t(256) * entrySize, 0);
				const size_t paletteBytes = size_t(colorMapLength) * entrySize;
				std::vector<uint8> stored(paletteBytes);
				missing += reader.readPadded(stored.data(), paletteBytes);
				std::copy_n(stored.begin(), std::min(paletteBytes, palette.size()), palette.begin());

				image.mFormat = (colorMapBits == 32) ? TextureFormat::Rgba : TextureFormat::Rgb;
				const uint8* indices = readPixels(pixelCount);
				for (size_t i = 0; i < pixelCount; ++i, out += 4)
				{
					const uint8* entry = &palette[size_t(indices[i]) * entrySize];
					out[0] = entry[2];
					out[1] = entry[1];
					out[2] = entry[0];
					out[3] = (entrySize == 4) ? entry[3] : 255;
				}
				break;
			}

			case 2:
			{
				// BGR or BGRA
				if (image.mBits != 24 && image.mBits != 32)
					return fail(std::format("{}-bit true-colour: not supported", image.mBits));
				image.mFormat = (image.mBits == 32) ? TextureFormat::Rgba : TextureFormat::Rgb;
				const size_t pixelSize = image.mBits / 8;
				const uint8* in = readPixels(pixelCount * pixelSize);
				for (size_t i = 0; i < pixelCount; ++i, in += pixelSize, out += 4)
				{
					out[0] = in[2];
					out[1] = in[1];
					out[2] = in[0];
					out[3] = (pixelSize == 4) ? in[3] : 255;
				}
				break;
			}

			case 3:
			{
				if (image.mBits != 8)
					return fail(std::format("{}-bit grey: not supported", image.mBits));
				image.mFormat = TextureFormat::Luminance;
				const uint8* in = readPixels(pixelCount);
				for (size_t i = 0; i < pixelCount; ++i, out += 4)
				{
					out[0] = out[1] = out[2] = in[i];
					out[3] = 255;
				}
				break;
			}

			default:
				// RLE (9 / 10 / 11) and the rest: AirStrike 3D's loader gives up (D3DX would read RLE; none in the data)
				return fail(std::format("type {}: not supported", image.mType));
		}

		if (missing != 0)
			warn(std::format("truncated, {} bytes missing (read as zeros)", missing));

		// Bottom row first, as the file normally has it; a top-down file is flipped (D3DX honours the bit, AirStrike 3D
		// doesn't: such a texture would show upside down there)
		if ((descriptor & 0x20) != 0)
		{
			warn("top-down origin (AirStrike 3D would show it upside down)");
			const size_t rowSize = size_t(image.mWidth) * 4;
			for (size_t top = 0, bottom = image.mHeight; top + 1 < bottom; ++top, --bottom)
				std::swap_ranges(&image.mPixels[top * rowSize], &image.mPixels[top * rowSize] + rowSize, &image.mPixels[(bottom - 1) * rowSize]);
		}
		if ((descriptor & 0x10) != 0)
			warn("right-to-left pixel order (ignored)");
		return true;
	}

}
