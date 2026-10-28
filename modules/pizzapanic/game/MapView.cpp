#include "pizzapanic/game/MapView.h"

#include <algorithm>


namespace hanatoka::pizzapanic
{

	void drawLayer(Framebuffer& image, const MapLayer& layer, const GfxImage& tileSet, int x, int y)
	{
		for (uint32 ty = 0; ty < layer.mHeight; ++ty)
		{
			const int tileY = y + int(ty) * MAP_TILE_SIZE;
			if (tileY >= image.getHeight() || tileY + MAP_TILE_SIZE <= 0)
				continue;
			for (uint32 tx = 0; tx < layer.mWidth; ++tx)
			{
				const int tileX = x + int(tx) * MAP_TILE_SIZE;
				if (tileX >= image.getWidth() || tileX + MAP_TILE_SIZE <= 0)
					continue;
				const uint16 tile = layer.mTiles[size_t(ty) * layer.mWidth + tx];
				if (tile == 0 || tile >= tileSet.mFrames.size())
					continue;
				const GfxFrame& frame = tileSet.mFrames[tile];
				// The frame's part inside both the sheet and the image
				const int x0 = std::max({ 0, -tileX, -frame.mX });
				const int y0 = std::max({ 0, -tileY, -frame.mY });
				const int x1 = std::min({ frame.mWidth, image.getWidth() - tileX, int(tileSet.mWidth) - frame.mX });
				const int y1 = std::min({ frame.mHeight, image.getHeight() - tileY, int(tileSet.mHeight) - frame.mY });
				for (int py = y0; py < y1; ++py)
				{
					uint32* out = image.getRow(tileY + py) + tileX;
					const uint8* in = &tileSet.mPixels[(size_t(frame.mY + py) * tileSet.mWidth + size_t(frame.mX)) * 4];
					for (int px = x0; px < x1; ++px)
					{
						const uint8* pixel = in + size_t(px) * 4;
						if (pixel[3] != 0)
							out[px] = (uint32(pixel[0]) << 16) | (uint32(pixel[1]) << 8) | pixel[2];
					}
				}
			}
		}
	}

}
