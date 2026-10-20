/*
*	Marks: textured patches laid on the terrain, as the sequels build them (docs/game/rendering.md, Marks and
*	Shadows): the terrain's triangles under a rectangle, clipped to it, with texture coordinates across it. Craters and
*	other `TYPE_MARK` objects and the shadows projected along the sun are built once, where they spawn; the planar
*	shadows each frame under their entity.
*
*	  std::vector<MarkVertex> mark = buildMark(terrain, minX, minY, maxX, maxY);	// a triangle list
*/

#pragma once

#include "airstrike/Vector.h"
#include "airstrike/world/Terrain.h"

#include <array>
#include <vector>


namespace hanatoka::airstrike
{

	struct MarkVertex
	{
		Vector3 mPosition = {};
		std::array<float, 2> mTexCoords = {};		// Direct3D's: v = 0 at the image's top row
	};

	// AirStrike 3D II 0x431ef0: an axis-aligned rectangle; u = (x - min x) / width, v = (y - min y) / length
	std::vector<MarkVertex> buildMark(const Terrain& terrain, float minX, float minY, float maxX, float maxY);

	// AirStrike 3D II 0x432b80: the rectangle turned by yaw degrees about the origin, then moved to the position; u, v
	// across it from its (min x, min y) corner as above
	std::vector<MarkVertex> buildTurnedMark(const Terrain& terrain, float minX, float minY, float maxX, float maxY,
		const Vector3& position, float yaw);

}
