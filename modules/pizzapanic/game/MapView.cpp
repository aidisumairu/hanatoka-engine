#include "pizzapanic/game/MapView.h"

#include <algorithm>
#include <cstdlib>


namespace hanatoka::pizzapanic
{

	namespace
	{
		int floorDiv(int value, int divisor)	{ return (value >= 0) ? value / divisor : -((-value + divisor - 1) / divisor); }
		int wrap(int value, int size)			{ return ((value % size) + size) % size; }
	}

	void drawLayer(Framebuffer& image, const MapLayer& layer, const GfxImage& tileSet, int scrollX, int scrollY,
		std::span<const uint16> remap)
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
				uint16 tile = layer.mTiles[size_t(ty) * layer.mWidth + size_t(tx)];
				if (tile == 0 || tile >= tileSet.mFrames.size())
					continue;
				if (tile < remap.size())
					tile = remap[tile];
				if (tile >= tileSet.mFrames.size())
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

	std::vector<MapSprite> listMapSprites(const MapFile& map, bool level, int viewWidth, int viewHeight)
	{
		struct Made
		{
			int32 mOrder;
			int mIndex;								// −1: _DrawDecors, made first
			MapSprite mSprite;
		};
		std::vector<Made> made;
		std::vector<MapSprite> decors;
		// 0x423540: screen-sized cells over the main layer (its tiles in 32-pixel units of the screen)
		const MapLayer* main = map.mLayers.empty() ? nullptr : &map.mLayers[findMainLayer(map)];
		const int cellTilesX = viewWidth / MAP_TILE_SIZE;
		const int cellTilesY = viewHeight / MAP_TILE_SIZE;
		const int cellsX = (nullptr != main) ? (int(main->mWidth) + cellTilesX - 1) / cellTilesX : 1;
		const int cellsY = (nullptr != main) ? (int(main->mHeight) + cellTilesY - 1) / cellTilesY : 1;
		for (size_t n = 0; n < map.mObjects.size(); ++n)
		{
			const MapObject& object = map.mObjects[n];
			const ObjectType* type = findObjectType(object.mType);
			if (nullptr == type || object.mLinks[1] >= 0)
				continue;
			MapSprite sprite { type, object.mX, object.mY, object.mValue != 0 };
			if (type->mKind != ObjectKind::Decor)
			{
				made.push_back({ type->mOrder, int(n), sprite });
				continue;
			}
			// Truncated as the game's, so a decor just left or above the map falls in the first cell
			sprite.mDecor = true;
			sprite.mCellX = int(object.mX) / viewWidth;
			sprite.mCellY = int(object.mY) / viewHeight;
			if (sprite.mCellX >= 0 && sprite.mCellX < cellsX && sprite.mCellY >= 0 && sprite.mCellY < cellsY)
				decors.push_back(sprite);
		}
		std::stable_sort(decors.begin(), decors.end(), [](const MapSprite& a, const MapSprite& b)
			{ return (a.mCellX != b.mCellX) ? a.mCellX < b.mCellX : a.mCellY < b.mCellY; });
		if (level)
			made.push_back({ findObjectType("_DrawDecors")->mOrder, -1, {} });
		std::sort(made.begin(), made.end(), [](const Made& a, const Made& b)
			{ return (a.mOrder != b.mOrder) ? a.mOrder < b.mOrder : a.mIndex > b.mIndex; });

		std::vector<MapSprite> sprites;
		for (const Made& entry : made)
		{
			if (entry.mIndex >= 0)
				sprites.push_back(entry.mSprite);
			else
				sprites.insert(sprites.end(), decors.begin(), decors.end());
		}
		return sprites;
	}

	bool isSpriteShown(const MapSprite& sprite, int cameraX, int cameraY, int viewWidth, int viewHeight)
	{
		return !sprite.mDecor || (std::abs(sprite.mCellX - cameraX / viewWidth) <= 1 && std::abs(sprite.mCellY - cameraY / viewHeight) <= 1);
	}

	void blitFrame(Framebuffer& image, const GfxImage& sheet, int frameNumber, int x, int y, int width, int height)
	{
		if (frameNumber < 0 || frameNumber >= int(sheet.mFrames.size()))
			return;
		const GfxFrame& frame = sheet.mFrames[size_t(frameNumber)];
		width = (width < 0) ? frame.mWidth : width;
		height = (height < 0) ? frame.mHeight : height;
		const int x0 = std::max({ 0, -x, -frame.mX });
		const int y0 = std::max({ 0, -y, -frame.mY });
		const int x1 = std::min({ width, image.getWidth() - x, int(sheet.mWidth) - frame.mX });
		const int y1 = std::min({ height, image.getHeight() - y, int(sheet.mHeight) - frame.mY });
		for (int py = y0; py < y1; ++py)
		{
			uint32* out = image.getRow(y + py) + x;
			const uint8* in = &sheet.mPixels[(size_t(frame.mY + py) * sheet.mWidth + size_t(frame.mX)) * 4];
			for (int px = x0; px < x1; ++px)
			{
				const uint8* pixel = in + size_t(px) * 4;
				if (pixel[3] != 0)
					out[px] = (uint32(pixel[0]) << 16) | (uint32(pixel[1]) << 8) | pixel[2];
			}
		}
	}

	void blitImage(Framebuffer& image, const GfxImage& sheet)
	{
		const int width = std::min(image.getWidth(), int(sheet.mWidth));
		for (int y = 0; y < std::min(image.getHeight(), int(sheet.mHeight)); ++y)
		{
			uint32* out = image.getRow(y);
			const uint8* in = &sheet.mPixels[size_t(y) * sheet.mWidth * 4];
			for (int x = 0; x < width; ++x, in += 4)
				out[x] = (uint32(in[0]) << 16) | (uint32(in[1]) << 8) | in[2];
		}
	}

	void drawBox(Framebuffer& image, const GfxImage& sheet, int x, int y, int width, int height, int first, int stride)
	{
		const auto size = [&](int frame) -> std::pair<int, int>
		{
			return (frame >= 0 && frame < int(sheet.mFrames.size()))
				? std::pair { sheet.mFrames[size_t(frame)].mWidth, sheet.mFrames[size_t(frame)].mHeight } : std::pair { 1, 1 };
		};
		if (width <= 0 || height <= 0)
			return;
		// A row (0x421550): its left frame, its right one at the end, the middle one repeated between (the last cut)
		const auto row = [&](int px, int py, int length, int left)
		{
			blitFrame(image, sheet, left, px, py);
			px += size(left).first;
			length -= size(left).first;
			blitFrame(image, sheet, left + 2, px - size(left + 2).first + length, py);
			length -= size(left + 2).first;
			for (int step = size(left + 1).first; length > 0 && step > 0; px += step, length -= step)
				blitFrame(image, sheet, left + 1, px, py, std::min(step, length), -1);
		};
		// A column (0x421650): its top frame, its bottom one (rows below) at the end, the middle one repeated between
		const auto column = [&](int px, int py, int length, int top)
		{
			blitFrame(image, sheet, top, px, py);
			py += size(top).second;
			length -= size(top).second;
			blitFrame(image, sheet, top + stride * 2, px, py - size(top + stride * 2).second + length);
			length -= size(top + stride * 2).second;
			for (int step = size(top + stride).second; length > 0 && step > 0; py += step, length -= step)
				blitFrame(image, sheet, top + stride, px, py, -1, std::min(step, length));
		};
		row(x, y, width, first);
		row(x, y - size(first + stride * 2).second + height, width, first + stride * 2);
		column(x, y, height, first);
		column(x - size(first + 2).first + width, y, height, first + 2);
		// The middle tiled (0x421440), cut at the edges
		const int middle = first + stride + 1;
		const int left = x + size(first).first;
		const int top = y + size(first).second;
		const int right = x + width - size(first + 2).first;
		const int bottom = y + height - size(first + stride * 2).second;
		const auto [tileWidth, tileHeight] = size(middle);
		for (int ty = top; ty < bottom; ty += tileHeight)
			for (int tx = left; tx < right; tx += tileWidth)
				blitFrame(image, sheet, middle, tx, ty, std::min(tileWidth, right - tx), std::min(tileHeight, bottom - ty));
	}

	void drawSprite(Framebuffer& image, const GfxImage& sheet, int frameNumber, float x, float y, float originX, float originY,
		bool mirrored, int cameraX, int cameraY, int clipBottom, int clipTop, bool flash, int clipRight)
	{
		if (frameNumber < 0 || frameNumber >= int(sheet.mFrames.size()))
			return;
		const GfxFrame& frame = sheet.mFrames[size_t(frameNumber)];
		mirrored = mirrored && (sheet.mFlags & 1) != 0;
		// The origin rounded in the full box; the frame's own pixels flip only when its flags allow
		const int left = mirrored
			? int(x) - int(float(frame.mFullWidth - 1) * (1.0f - originX) + 0.5f) - frame.mOffsetX - frame.mWidth + frame.mFullWidth - cameraX
			: frame.mOffsetX - int(float(frame.mFullWidth - 1) * originX + 0.5f) - cameraX + int(x);
		const int top = frame.mOffsetY - int(float(frame.mFullHeight - 1) * originY + 0.5f) - cameraY + int(y);
		const bool flip = mirrored && (frame.mFlags & 1) == 0;
		// The frame's columns inside the sheet, then inside the image
		const int sheetX0 = std::max(0, -frame.mX);
		const int sheetX1 = std::min(frame.mWidth, int(sheet.mWidth) - frame.mX);
		const int x0 = std::max({ 0, -left, flip ? frame.mWidth - sheetX1 : sheetX0 });
		const int y0 = std::max({ 0, -top, clipTop - top, -frame.mY });
		const int x1 = std::min({ std::min(image.getWidth(), clipRight) - left, flip ? frame.mWidth - sheetX0 : sheetX1 });
		const int y1 = std::min({ frame.mHeight, std::min(image.getHeight(), clipBottom) - top, int(sheet.mHeight) - frame.mY });
		for (int py = y0; py < y1; ++py)
		{
			uint32* out = image.getRow(top + py) + left;
			const uint8* in = &sheet.mPixels[(size_t(frame.mY + py) * sheet.mWidth + size_t(frame.mX)) * 4];
			for (int px = x0; px < x1; ++px)
			{
				const uint8* pixel = in + size_t(flip ? frame.mWidth - 1 - px : px) * 4;
				if (pixel[3] != 0)
					out[px] = flash ? FLASH_COLOUR : (uint32(pixel[0]) << 16) | (uint32(pixel[1]) << 8) | pixel[2];
			}
		}
	}

}
