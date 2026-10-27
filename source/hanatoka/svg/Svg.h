/*
*	SVG images rasterised by resvg (cmake/HanatokaResvg.cmake; user, 2026-10-27): our own art, the splash's logo and the
*	games' touch controls, filters and clipping included. Coordinates are the image's: its view box mapped to its size
*	(the width and height, else the view box's), from the top left.
*
*	  std::vector<uint32> pixels = rasterizeSvg(svgBytes, 128, 128);            // fitted
*	  std::vector<uint32> layer = rasterizeSvg(svgBytes, w, h, scale, -x0 * scale, -y0 * scale);   // a part of it
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <array>
#include <optional>
#include <span>
#include <vector>


namespace hanatoka
{

	// 0xAARRGGBB (straight alpha), top row first, width × height: the image fitted in, its aspect kept and centred.
	// Empty if the SVG can't be read
	std::vector<uint32> rasterizeSvg(std::span<const uint8> svg, int width, int height);
	// The same with the image's units × scale, moved by (x, y) pixels
	std::vector<uint32> rasterizeSvg(std::span<const uint8> svg, int width, int height, float scale, float x, float y);
	// Its shapes' bounds in its units (x0, y0, x1, y1; fills, no strokes or filters); none if empty or unreadable
	std::optional<std::array<float, 4>> svgBounds(std::span<const uint8> svg);

}
