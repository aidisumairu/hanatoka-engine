/*
*	Drawing a map's tile layer (docs/formats/maps.md) into an image: each tile a frame of the layer's tile set, 32 × 32
*	pixels, frame 0 empty, magenta keyed. The game and the dev mode's Files panel draw maps with it.
*
*	  drawLayer(image, layer, tileSet, -int(layer.mValues[0]), -int(layer.mValues[1]));	// at its saved scroll
*/

#pragma once

#include "pizzapanic/formats/GfxImage.h"
#include "pizzapanic/formats/MapFile.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Framebuffer.h"


namespace hanatoka::pizzapanic
{

	inline constexpr int MAP_TILE_SIZE = 32;

	// The layer's top left at (x, y) in the image, clipped to it
	void drawLayer(Framebuffer& image, const MapLayer& layer, const GfxImage& tileSet, int x, int y);

}
