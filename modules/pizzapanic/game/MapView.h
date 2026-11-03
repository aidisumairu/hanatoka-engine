/*
*	Drawing a map's tile layers (docs/formats/maps.md) as the game's view does (`Game_ViewDraw`): each tile a frame of the
*	layer's tile set, 32 × 32 pixels, drawn by the frame's flags (1 keyed, 2 opaque, else not at all); a layer scrolls
*	to the camera times its factors, kept inside the layer unless it wraps. The game and the dev mode's Files panel
*	draw maps with it. The objects come after the last layer: each type's frame (ObjectTypes.h) placed by its origin,
*	mirrored by the map object's value, in the order of `Obj_DrawAll`'s list; a level's decors at `_DrawDecors`' place.
*
*	  const MapLayer& main = map.mLayers[findMainLayer(map)];
*	  const auto [cx, cy] = clampScroll(main, cameraX, cameraY, 640, 480);		// Camera_Set
*	  const auto [x, y] = clampScroll(layer, float(int(cx)) * layer.mValues[2], float(int(cy)) * layer.mValues[3], 640, 480);
*	  drawLayer(image, layer, tileSet, int(x), int(y));
*	  for (const MapSprite& sprite : listMapSprites(map, true, 640, 480))
*	      if (isSpriteShown(sprite, int(cx), int(cy), 640, 480))
*	          drawSprite(image, sheet(sprite.mType->mGfx), sprite.mType->mFrame, sprite.mX, sprite.mY,
*	              sprite.mType->mOriginX, sprite.mType->mOriginY, sprite.mMirrored, int(cx), int(cy));
*/

#pragma once

#include "pizzapanic/formats/GfxImage.h"
#include "pizzapanic/formats/MapFile.h"
#include "pizzapanic/game/ObjectTypes.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Framebuffer.h"

#include <climits>
#include <span>
#include <utility>
#include <vector>


namespace hanatoka::pizzapanic
{

	inline constexpr int MAP_TILE_SIZE = 32;

	// The layer's pixel (scrollX, scrollY) at the image's top left; a wrapping layer repeats, others are clipped; a tile
	// below remap's size drawn as the frame it names (the tile set's remap, 0x4c: Layer_BuildGrid)
	void drawLayer(Framebuffer& image, const MapLayer& layer, const GfxImage& tileSet, int scrollX, int scrollY,
		std::span<const uint16> remap = {});

	// `Layer_SetScroll`: a scroll kept so a view of viewWidth × viewHeight stays inside the layer (not along a wrapping
	// side), then not below 0
	std::pair<float, float> clampScroll(const MapLayer& layer, float x, float y, int viewWidth, int viewHeight);

	// The layer the camera stays in: "Main", else the last one (0 without layers)
	size_t findMainLayer(const MapFile& map);

	// A map object drawn with its type's first frame
	struct MapSprite
	{
		const ObjectType* mType = nullptr;
		float mX = 0.0f;
		float mY = 0.0f;
		bool mMirrored = false;						// the map object's value non-zero
		bool mDecor = false;						// drawn only near the camera: its cell (screen-sized, over Main)
		int mCellX = 0;
		int mCellY = 0;
	};

	// `Map_Begin`, `Obj_Insert`: the objects made from the map (those whose second link is −1) in drawing order, the order
	// value's lowest first, the last made first among equals; a level (`_DrawDecors` made first, order 50) draws the
	// decors in its place, cell by cell (columns, then rows), in the map's order in each; other maps don't draw them
	std::vector<MapSprite> listMapSprites(const MapFile& map, bool level, int viewWidth, int viewHeight);

	// `_DrawDecors`: a decor's cell is the camera's or next to it; objects always
	bool isSpriteShown(const MapSprite& sprite, int cameraX, int cameraY, int viewWidth, int viewHeight);

	// `Obj_DrawFrame`: a frame keyed into the image, its full box's (originX, originY) fraction at the map's (x, y); mirrored
	// from the sheet's mirrored copy (each frame mirrored in place but those of flags bit 0) when it has one; nothing at
	// or below the image's row clipBottom, nor above clipTop (`Gfx_SetClip`); flashing (`Obj_DrawFrameFlash`), its pixels
	// all FLASH_COLOUR
	inline constexpr uint32 FLASH_COLOUR = 0xf7f3f7;		// 240, 240, 240 in the screen's RGB565

	// Gfx_BltKeyed of a frame's rectangle (its first width × height; −1 all), its top left at (x, y) on the image, no
	// offset: the menus' and panels' pieces (0x424b00)
	void blitFrame(Framebuffer& image, const GfxImage& sheet, int frame, int x, int y, int width = -1, int height = -1);

	// Gfx_BltOpaque of a whole sheet at the top left (the menus' backgrounds: sheets without frames)
	void blitImage(Framebuffer& image, const GfxImage& sheet);

	// 0x421750: a box of a sheet's 3 × 3 frames from first (rows `stride` apart: corners, edges repeated, the middle tiled)
	void drawBox(Framebuffer& image, const GfxImage& sheet, int x, int y, int width, int height, int first, int stride);
	void drawSprite(Framebuffer& image, const GfxImage& sheet, int frame, float x, float y, float originX, float originY,
		bool mirrored, int cameraX, int cameraY, int clipBottom = INT_MAX, int clipTop = 0, bool flash = false, int clipRight = INT_MAX);

}
