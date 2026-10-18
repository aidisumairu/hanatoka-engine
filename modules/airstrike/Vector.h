/*
*	3-component float vectors as the AirStrike engine keeps them (positions, normals), and its VectorNormalize
*	(0x41e220 in AirStrike 3D, 0x416d40 in AirStrike 3D II): a zero vector is left alone.
*/

#pragma once

#include <array>
#include <cmath>


namespace hanatoka::airstrike
{

	using Vector3 = std::array<float, 3>;

	inline void normalizeVector(Vector3& v)
	{
		const float length = float(std::sqrt(double(v[0]) * v[0] + double(v[1]) * v[1] + double(v[2]) * v[2]));
		if (length == 0.0f)
			return;
		const float scale = float(1.0 / length);
		for (float& component : v)
			component = float(double(scale) * component);
	}

}
