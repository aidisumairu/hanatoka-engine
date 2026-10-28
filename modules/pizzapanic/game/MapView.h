/*
*	Drawing a map's tile layers (docs/formats/maps.md) as the game's view does (`Game_ViewDraw`): each tile a frame of the
*	layer's tile set, 32 × 32 pixels, drawn by the frame's flags (1 keyed, 2 opaque, else not at all); a layer scrolls
*	to the camera times its factors, kept inside the layer unless it wraps. The game and the dev mode's Files panel
*	draw maps with it.
*
*	  const MapLayer& main = map.mLayers[findMainLayer(map)];
*	  const auto [cx, cy] = clampScroll(main, cameraX, cameraY, 640, 480);		// Camera_Set
*	  const auto [x, y] = clampScroll(layer, float(int(cx)) * layer.mValues[2], float(int(cy)) * layer.mValues[3], 640, 480);
*	  drawLayer(image, layer, tileSet, int(x), int(y));
*/

#pragma once

#include "pizzapanic/formats/GfxImage.h"
#include "pizzapanic/formats/MapFile.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Framebuffer.h"

#include <utility>


namespace hanatoka::pizzapanic
{

	inline constexpr int MAP_TILE_SIZE = 32;

	// The layer's pixel (scrollX, scrollY) at the image's top left; a wrapping layer repeats, others are clipped
	void drawLayer(Framebuffer& image, const MapLayer& layer, const GfxImage& tileSet, int scrollX, int scrollY);

	// `Layer_SetScroll`: a scroll kept so a view of viewWidth × viewHeight stays inside the layer (not along a wrapping
	// side), then not below 0
	std::pair<float, float> clampScroll(const MapLayer& layer, float x, float y, int viewWidth, int viewHeight);

	// The layer the camera stays in: "Main", else the last one (0 without layers)
	size_t findMainLayer(const MapFile& map);

}
