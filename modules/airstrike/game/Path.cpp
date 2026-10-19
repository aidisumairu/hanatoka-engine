#include "airstrike/game/Path.h"

#include <algorithm>
#include <array>
#include <cmath>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr double PARAMETER_STEP = 0.001;
		constexpr double RADIANS_TO_DEGREES = 57.29577951308232;

		// One coordinate of the Bézier from p0 (its handle h0) to p3 (h1): ((p0·u³ + 3h0·u²t) + 3h1·ut²) + p3·t³
		float bezier(float p0, float h0, float h1, float p3, float t, float u)
		{
			const float a = h0 * 3.0f, b = h1 * 3.0f;
			return ((((p0 * u) * u) * u + ((a * u) * u) * t) + ((b * u) * t) * t) + ((p3 * t) * t) * t;
		}

		// Handles: the first point's values 2 and 3 (x, y), the second's 0 and 1
		Vector3 curvePoint(const MapPathPoint& from, const MapPathPoint& to, float t)
		{
			const float u = 1.0f - t;
			return { bezier(float(from.mX), from.mValues[2], to.mValues[0], float(to.mX), t, u),
				bezier(float(from.mY), from.mValues[3], to.mValues[1], float(to.mY), t, u), 0.0f };
		}

		// 0x40da80: acos of the direction's x, mirrored when it points to -y, less 90
		float yawTowards(const Vector3& from, const Vector3& to)
		{
			Vector3 d = { to[0] - from[0], to[1] - from[1], to[2] - from[2] };
			normalizeVectorSingle(d);
			float yaw = float(double(float(std::acos(double(d[0])))) * RADIANS_TO_DEGREES);
			if (d[1] < 0.0f)
				yaw = float(360.0 - double(yaw));
			return angleMod360(float(double(yaw) - 90.0));
		}

		float wrap180(float degrees)
		{
			if (degrees > 180.0f)
				degrees = float(double(degrees) - 360.0);
			if (degrees < -180.0f)
				degrees = float(double(degrees) + 360.0);
			return degrees;
		}

		// shortcut: the original reads past the array at the last sample (only with a fraction of 0, so it cancels
		// unless the memory there isn't finite)
		size_t sampleIndex(const std::vector<float>& values, int i)
		{
			return std::min(size_t(std::max(i, 0)), values.size() - 1);
		}

		float interpolate(const std::vector<float>& values, int k, float fraction)
		{
			const float a = values[sampleIndex(values, k)], b = values[sampleIndex(values, k + 1)];
			return a + (b - a) * fraction;
		}
	}

	void samplePath(const std::vector<MapPathPoint>& points, bool loop, Path& path)
	{
		path = {};
		path.mPoints = &points;
		path.mLoop = loop;
		const int count = int(points.size());
		if (count < 2)
			return;

		// Each segment's parameter steps by 0.001; a sample is taken once the curve's length since the last reaches 8,
		// at the parameter already stepped past the point just reached (as the original)
		std::vector<float>& parameters = path.mParameters;
		std::vector<float>& yaws = path.mYaws;
		float t = 0.0f, length = 0.0f;
		bool skip = false;				// a segment's start isn't sampled again
		Vector3 current = { float(points[0].mX), float(points[0].mY), 0.0f }, previous = current;
		std::array<Vector3, 2> recent = { current, Vector3 {} };		// the last two curve points
		size_t slot = 1;
		const int segments = loop ? count : count - 1;
		for (int i = 0; i < segments; ++i)
		{
			const MapPathPoint& from = points[size_t(i)];
			const MapPathPoint& to = points[size_t((i + 1) % count)];
			while (t < 1.0f)
			{
				if (skip)
					skip = false;
				else
				{
					parameters.push_back(float(i) + t);
					if (parameters.size() > 1)
						yaws.push_back(yawTowards(previous, current));
					previous = current;
				}
				if (length >= PATH_SAMPLE_SPACING)
				{
					length = length - PATH_SAMPLE_SPACING;
					continue;
				}
				do
				{
					current = curvePoint(from, to, t);
					recent[slot] = current;
					const Vector3 d = { recent[0][0] - recent[1][0], recent[0][1] - recent[1][1], recent[0][2] - recent[1][2] };
					length = length + float(std::sqrt((d[1] * d[1] + d[0] * d[0]) + d[2] * d[2]));
					slot ^= 1;
					t = float(double(t) + PARAMETER_STEP);
				} while (t < 1.0f && length < PATH_SAMPLE_SPACING);
				if (t >= 1.0f)
				{
					skip = true;
					break;
				}
				length = length - PATH_SAMPLE_SPACING;
			}
			t = float(double(t) - 1.0);
		}

		// The last sample's yaw: a loop's first, else the one before; its turn is what the original's buffer still holds
		// there (the sample's parameter)
		const size_t n = parameters.size();
		yaws.push_back(loop ? (yaws.empty() ? 0.0f : yaws[0]) : ((n >= 2) ? yaws[n - 2] : 0.0f));
		path.mTurns.resize(n);
		for (size_t k = 0; k + 1 < n; ++k)
			path.mTurns[k] = wrap180(yaws[k + 1] - yaws[k]);
		path.mTurns[n - 1] = parameters[n - 1];
	}

	int pathPosition(const Path& path, float distance, Vector3& position, float& yaw, float& turn)
	{
		const std::vector<MapPathPoint>& points = *path.mPoints;
		const float s = float(double(distance) * 0.125);			// samples are 8 apart
		const int k = int(std::floor(s));
		const float fraction = s - float(k);
		const float parameter = interpolate(path.mParameters, k, fraction);

		const float from = path.mYaws[sampleIndex(path.mYaws, k)];
		const float change = wrap180(path.mYaws[sampleIndex(path.mYaws, k + 1)] - from);
		yaw = from + change * fraction;
		if (change != 0.0f)
			turn = interpolate(path.mTurns, k, fraction);

		const int segment = int(std::floor(parameter));
		const int count = int(points.size());
		const Vector3 p = curvePoint(points[size_t(segment % count)], points[size_t((segment + 1) % count)],
			parameter - float(segment));
		position[0] = p[0];
		position[1] = p[1];
		return segment;
	}

}
