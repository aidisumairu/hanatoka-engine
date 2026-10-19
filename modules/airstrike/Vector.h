/*
*	3-component float vectors as the AirStrike engine keeps them (positions, normals), and its VectorNormalize
*	(0x41e220 in AirStrike 3D, 0x416d40 in AirStrike 3D II): a zero vector is left alone; the axes (3 × 3, row by row) from
*	angles in degrees (AnglesToAxis 0x416eb0) and their product (0x417170), in the original's order of operations.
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

	using Axes = std::array<float, 9>;
	inline constexpr Axes IDENTITY_AXES = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };

	// AnglesToAxis: (x, y, z) in degrees, each converted to radians in float first
	inline Axes anglesToAxis(const Vector3& angles)
	{
		auto radians = [](float degrees) { return float(double(degrees) * 0.017453292519943295); };
		const float x = radians(angles[0]), y = radians(angles[1]), z = radians(angles[2]);
		const float sr = float(std::sin(double(x))), cr = float(std::cos(double(x)));
		const float sp = float(std::sin(double(y))), cp = float(std::cos(double(y)));
		const float sy = float(std::sin(double(z))), cy = float(std::cos(double(z)));
		const float spsr = sp * sr, spcr = sp * cr;
		return { cy * cp, sy * cp, sp,
			spsr * cy - sy * cr, cy * cr + sy * spsr, -sr * cp,
			-sr * sy - cy * spcr, cy * sr - sy * spcr, cp * cr };
	}

	// a × b, row by row; each element (a[i1]·b[1j] + a[i0]·b[0j]) + a[i2]·b[2j], the first (a0·b0 + a1·b3) + a2·b6
	inline Axes multiplyAxes(const Axes& a, const Axes& b)
	{
		Axes out;
		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				const float a0 = a[i * 3] * b[j], a1 = a[i * 3 + 1] * b[3 + j], a2 = a[i * 3 + 2] * b[6 + j];
				out[i * 3 + j] = (i == 0 && j == 0) ? (a0 + a1) + a2 : (a1 + a0) + a2;
			}
		}
		return out;
	}

}
