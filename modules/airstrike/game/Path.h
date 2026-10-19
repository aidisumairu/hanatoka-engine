/*
*	A map object's path as the AirStrike engine samples and follows it (AirStrike 3D II's G_InitPath 0x40db10 and
*	G_PathPosition 0x40cf20; docs/game/entities.md): between consecutive points (the last back to the first on a loop)
*	a cubic Bézier through the points' x / y with their handles, sampled every 8 units of length. Each sample keeps the
*	curve parameter it was taken at (segment + t), the yaw towards the next sample and the yaw's change to the next.
*
*	  Path path;
*	  samplePath(object.mPath, object.mPathFlag, path);
*	  const int segment = pathPosition(path, distance, position, yaw, turn);
*
*	In the sequels' single precision, one operation at a time.
*/

#pragma once

#include "airstrike/Vector.h"
#include "airstrike/formats/LevelMap.h"

#include <vector>


namespace hanatoka::airstrike
{

	inline constexpr float PATH_SAMPLE_SPACING = 8.0f;

	struct Path
	{
		const std::vector<MapPathPoint>* mPoints = nullptr;
		bool mLoop = false;
		bool mFinished = false;					// a path that isn't a loop, run to its end (MoveToNextWP)
		std::vector<float> mParameters;			// per sample: segment + the curve's parameter
		std::vector<float> mYaws;				// per sample: degrees, 0 … 360, towards the next sample
		std::vector<float> mTurns;				// per sample: the yaw's change to the next one, ±180
	};

	// G_InitPath. Fewer than 2 points: no samples (the original leaves the record empty)
	void samplePath(const std::vector<MapPathPoint>& points, bool loop, Path& path);

	// G_PathPosition: x and y (z is left) at `distance` along the path, the yaw there; `turn` only when the yaw changes
	// between the two samples (the original leaves its caller's value otherwise). Returns the segment (the point before)
	int pathPosition(const Path& path, float distance, Vector3& position, float& yaw, float& turn);

}
