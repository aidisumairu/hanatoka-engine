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

	// The sequels' VectorNormalize (0x416d40) at the FPU's 24 bits (Direct3D 8's setting: CreateDevice without
	// FPU_PRESERVE): every step in float; returns the length, a zero vector is left alone
	inline float normalizeVectorSingle(Vector3& v)
	{
		const float length = float(std::sqrt((v[1] * v[1] + v[0] * v[0]) + v[2] * v[2]));
		if (length != 0.0f)
		{
			const float scale = 1.0f / length;
			for (float& component : v)
				component = component * scale;
		}
		return length;
	}

	// The sequels' VectorSetLength (0x416dc0) at the FPU's 24 bits: scaled by length / its length, a zero vector left alone
	inline void setVectorLengthSingle(Vector3& v, float length)
	{
		const float current = float(std::sqrt((v[1] * v[1] + v[0] * v[0]) + v[2] * v[2]));
		if (current == 0.0f)
			return;
		const float scale = length / current;
		for (float& component : v)
			component = component * scale;
	}

	// PerpendicularVector (0x416c50) of a unit vector: the axis of its smallest component under 1 in size (x unless y
	// or z is smaller), less its part along the vector, normalised; in float as the FPU runs
	inline Vector3 perpendicularVector(const Vector3& v)
	{
		size_t axis = 0;
		float smallest = 1.0f;
		for (size_t i = 0; i < 3; ++i)
		{
			if (std::fabs(v[i]) < smallest)
			{
				smallest = std::fabs(v[i]);
				axis = i;
			}
		}
		Vector3 result = {};
		result[axis] = 1.0f;
		const float along = (result[0] * v[0] + result[1] * v[1]) + result[2] * v[2];
		for (size_t i = 0; i < 3; ++i)
			result[i] = result[i] - along * v[i];
		normalizeVectorSingle(result);
		return result;
	}

	inline float toDegrees(double radians)		{ return float(double(float(double(float(radians)) * 180.0)) / 3.141592653589793); }
	inline float positiveDegrees(float degrees)	{ return (degrees < 0.0f) ? float(double(degrees) + 360.0) : degrees; }

	// 0x416e40: into 0 … 360 by whole turns
	inline float angleMod360(float degrees)
	{
		while (degrees < 0.0f)
			degrees = float(double(degrees) + 360.0);
		while (degrees > 360.0f)
			degrees = float(double(degrees) - 360.0);
		return degrees;
	}

	// vectoangles (0x417010): (-pitch, 0, yaw - 90) in degrees, pitch and yaw 0 … 360; straight up or down: yaw 0
	inline Vector3 vectorToAngles(const Vector3& v)
	{
		float yaw = 0.0f, pitch = 0.0f;
		if (v[1] == 0.0f && v[0] == 0.0f)
			pitch = (v[2] > 0.0f) ? 90.0f : 270.0f;
		else
		{
			yaw = positiveDegrees(toDegrees(std::atan2(v[1], v[0])));
			const float forward = float(std::sqrt(v[0] * v[0] + v[1] * v[1]));
			pitch = positiveDegrees(toDegrees(std::atan2(v[2], forward)));
		}
		return { -pitch, 0.0f, float(double(yaw) - 90.0) };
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

	// 0x417250: the inverse by cofactors over the determinant, in the sequels' single precision, **with the original's
	// slip in element 7**: (a6·a1 - a0·a8) where the cofactor is (a6·a1 - a0·a7). Kept: RotateTo depends on it
	inline Axes invertAxesAsTheOriginal(const Axes& a)
	{
		const float c0 = a[8] * a[4] - a[7] * a[5];
		const float c1 = a[8] * a[3] - a[6] * a[5];
		const float c2 = a[7] * a[3] - a[6] * a[4];
		const float determinant = (a[0] * c0 - c1 * a[1]) + a[2] * c2;
		const float inverse = 1.0f / determinant;
		return { c0 * inverse, (a[2] * a[7] - a[8] * a[1]) * inverse, (a[5] * a[1] - a[2] * a[4]) * inverse,
			(a[6] * a[5] - a[8] * a[3]) * inverse, (a[0] * a[8] - a[2] * a[6]) * inverse, (a[2] * a[3] - a[5] * a[0]) * inverse,
			c2 * inverse, (a[6] * a[1] - a[0] * a[8]) * inverse, (a[0] * a[4] - a[3] * a[1]) * inverse };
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
