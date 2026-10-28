#include "pizzapanic/game/MapView.h"

#include <algorithm>


namespace hanatoka::pizzapanic
{

	namespace
	{
		int floorDiv(int value, int divisor)	{ return (value >= 0) ? value / divisor : -((-value + divisor - 1) / divisor); }
		int wrap(int value, int size)			{ return ((value % size) + size) % size; }
	}

	void drawLayer(Framebuffer& image, const MapLayer& layer, const GfxImage& tileSet, int scrollX, int scrollY)
	{
		if (layer.mWidth == 0 || layer.mHeight == 0)
			return;
		const int firstX = floorDiv(scrollX, MAP_TILE_SIZE);
		const int firstY = floorDiv(scrollY, MAP_TILE_SIZE);
		const int columns = image.getWidth() / MAP_TILE_SIZE + 2;
		const int rows = image.getHeight() / MAP_TILE_SIZE + 2;
		for (int row = 0; row < rows; ++row)
		{
			int ty = firstY + row;
			if (layer.mWrapY != 0)
				ty = wrap(ty, int(layer.mHeight));
			else if (ty < 0 || ty >= int(layer.mHeight))
				continue;
			const int tileY = (firstY + row) * MAP_TILE_SIZE - scrollY;
			for (int column = 0; column < columns; ++column)
			{
				int tx = firstX + column;
				if (layer.mWrapX != 0)
					tx = wrap(tx, int(layer.mWidth));
				else if (tx < 0 || tx >= int(layer.mWidth))
					continue;
				const uint16 tile = layer.mTiles[size_t(ty) * layer.mWidth + size_t(tx)];
				if (tile == 0 || tile >= tileSet.mFrames.size())
					continue;
				const GfxFrame& frame = tileSet.mFrames[tile];
				const bool opaque = (frame.mFlags == 2);
				if (!opaque && frame.mFlags != 1)
					continue;
				const int tileX = (firstX + column) * MAP_TILE_SIZE - scrollX;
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
						if (opaque || pixel[3] != 0)
							out[px] = (uint32(pixel[0]) << 16) | (uint32(pixel[1]) << 8) | pixel[2];
					}
				}
			}
		}
	}

	std::pair<float, float> clampScroll(const MapLayer& layer, float x, float y, int viewWidth, int viewHeight)
	{
		const float width = float(layer.mWidth * MAP_TILE_SIZE);
		const float height = float(layer.mHeight * MAP_TILE_SIZE);
		if (layer.mWrapX == 0 && width <= float(viewWidth) + x)
			x = width - float(viewWidth);
		if (layer.mWrapY == 0 && height <= float(viewHeight) + y)
			y = height - float(viewHeight);
		return { std::max(x, 0.0f), std::max(y, 0.0f) };
	}

	size_t findMainLayer(const MapFile& map)
	{
		for (size_t n = 0; n < map.mLayers.size(); ++n)
		{
			if (map.mLayers[n].mName == "Main")
				return n;
		}
		return map.mLayers.empty() ? 0 : map.mLayers.size() - 1;
	}

}
