#include "airstrike/game/View.h"

#include "airstrike/formats/ModelFile.h"

#include <cmath>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr double PI = 3.141592653589793;
		constexpr float TERRAIN_WIDTH = 1280.0f;
		constexpr float TERRAIN_LEAF_LENGTH = 8.0f * 40.0f;		// 8 rows of the 40-unit spacing
		constexpr float NO_BOUND = 9999.0f;

		float toRadians(float degrees)		{ return float(double(float(double(degrees) * PI)) / 180.0); }

		Matrix4 identity()					{ return { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }; }

		// a × b (0x41c800): ((a_r0·b_0c + a_r1·b_1c) + a_r2·b_2c) + a_r3·b_3c
		Matrix4 multiply(const Matrix4& a, const Matrix4& b)
		{
			Matrix4 out;
			for (int r = 0; r < 4; ++r)
			{
				for (int c = 0; c < 4; ++c)
				{
					float sum = a[size_t(r * 4)] * b[size_t(c)] + a[size_t(r * 4 + 1)] * b[size_t(4 + c)];
					sum = sum + a[size_t(r * 4 + 2)] * b[size_t(8 + c)];
					out[size_t(r * 4 + c)] = sum + a[size_t(r * 4 + 3)] * b[size_t(12 + c)];
				}
			}
			return out;
		}

		// D3DXMatrixRotationYawPitchRoll: roll about z, then pitch about x, then yaw about y
		Matrix4 rotationYawPitchRoll(float yaw, float pitch, float roll)
		{
			const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
			const float cr = std::cos(roll), sr = std::sin(roll);
			const Matrix4 z = { cr, sr, 0, 0, -sr, cr, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
			const Matrix4 x = { 1, 0, 0, 0, 0, cp, sp, 0, 0, -sp, cp, 0, 0, 0, 0, 1 };
			const Matrix4 y = { cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1 };
			return multiply(multiply(z, x), y);
		}

		// D3DXMatrixPerspectiveFovRH (0x44d258)
		Matrix4 perspectiveFovRH(float fovY, float aspect, float zNear, float zFar)
		{
			const float half = fovY * 0.5f;
			const float sine = float(std::sin(double(half))), cosine = float(std::cos(double(half)));
			const float h = cosine / sine;
			const float q = zFar / (zNear - zFar);
			Matrix4 m = {};
			m[0] = h / aspect;
			m[5] = h;
			m[10] = q;
			m[11] = -1.0f;
			m[14] = q * zNear;
			return m;
		}

		// Clip coordinates of a point through m, column c: ((p.x·m_0c + m_1c·p.y) + m_2c·p.z) + m_3c
		float transform(const Matrix4& m, const Vector3& p, int c)
		{
			return ((p[0] * m[size_t(c)] + m[size_t(4 + c)] * p[1]) + m[size_t(8 + c)] * p[2]) + m[size_t(12 + c)];
		}

		Vector3 toWindow(const View& view, float x, float y, float w)
		{
			const ViewSettings& s = view.mSettings;
			return { ((float(s.mViewport[2]) * x) / w + float(s.mWindowWidth)) * 0.5f + float(s.mViewport[0]),
				((float(s.mViewport[3]) * y) / w + float(s.mWindowHeight)) * 0.5f + float(s.mViewport[1]), 0.0f };
		}

		// Column 3 plus or minus another, normalised by its x / y / z length
		std::array<float, 4> plane(const Matrix4& m, int column, bool plus)
		{
			std::array<float, 4> p;
			for (int r = 0; r < 4; ++r)
				p[size_t(r)] = plus ? m[size_t(r * 4 + column)] + m[size_t(r * 4 + 3)] : m[size_t(r * 4 + 3)] - m[size_t(r * 4 + column)];
			const float scale = 1.0f / float(std::sqrt((p[1] * p[1] + p[0] * p[0]) + p[2] * p[2]));
			for (float& value : p)
				value = value * scale;
			return p;
		}

		float distance(const std::array<float, 4>& plane, const Vector3& p)
		{
			return ((plane[1] * p[1] + plane[0] * p[0]) + plane[2] * p[2]) + plane[3];
		}

		void addLeaves(const View& view, float from, float to, float heightMin, float heightMax, ViewBounds& bounds)
		{
			if (!boxInFrustum(view, { 0.0f, from, heightMin }, { TERRAIN_WIDTH, to, heightMax }))
				return;
			if (TERRAIN_LEAF_LENGTH < to - from)
			{
				const float middle = (to - from) * 0.5f + from;
				addLeaves(view, from, middle, heightMin, heightMax, bounds);
				addLeaves(view, middle, to, heightMin, heightMax, bounds);
				return;
			}
			if (bounds.mMin[0] > 0.0f)
				bounds.mMin[0] = 0.0f;
			if (bounds.mMin[1] > from)
				bounds.mMin[1] = from;
			if (bounds.mMin[2] > heightMin)
				bounds.mMin[2] = heightMin;
			if (bounds.mMax[0] < TERRAIN_WIDTH)
				bounds.mMax[0] = TERRAIN_WIDTH;
			if (bounds.mMax[1] < to)
				bounds.mMax[1] = to;
			if (bounds.mMax[2] < heightMax)
				bounds.mMax[2] = heightMax;
		}
	}

	View setupView(const ViewSettings& settings)
	{
		View view;
		view.mSettings = settings;
		const float aspect = float(settings.mViewport[2]) / float(settings.mViewport[3]);
		view.mProjection = perspectiveFovRH(toRadians(settings.mFieldOfView), aspect, VIEW_NEAR, settings.mFar);
		Matrix4 translation = identity();
		for (size_t i = 0; i < 3; ++i)
			translation[12 + i] = -settings.mPosition[i];
		view.mView = multiply(multiply(identity(), translation),
			rotationYawPitchRoll(toRadians(settings.mAngles[1]), toRadians(settings.mAngles[0]), toRadians(settings.mAngles[2])));
		view.mViewProjection = multiply(view.mView, view.mProjection);
		const Matrix4& m = view.mViewProjection;
		view.mPlanes = { plane(m, 0, false), plane(m, 0, true), plane(m, 1, true), plane(m, 1, false), plane(m, 2, false),
			plane(m, 2, true) };
		return view;
	}

	Vector3 projectPoint(const View& view, const Vector3& point)
	{
		const Matrix4& m = view.mViewProjection;
		Vector3 out = toWindow(view, transform(m, point, 0), transform(m, point, 1), transform(m, point, 3));
		out[2] = transform(view.mView, point, 2);
		return out;
	}

	void projectBox(const View& view, const Vector3& position, const Axes& axes, const Model* model, const Vector3& scale,
		Vector3& min, Vector3& max)
	{
		if (nullptr == model)
		{
			min = max = projectPoint(view, position);
			return;
		}
		min = { NO_BOUND, NO_BOUND, 0.0f };
		max = { -NO_BOUND, -NO_BOUND, 0.0f };
		const Matrix4 world = { axes[0], axes[1], axes[2], 0, axes[3], axes[4], axes[5], 0, axes[6], axes[7], axes[8], 0,
			position[0], position[1], position[2], 1 };
		min[2] = max[2] = ((position[1] * view.mView[6] + view.mView[2] * position[0]) + position[2] * view.mView[10]) + view.mView[14];
		const Matrix4 m = multiply(world, view.mViewProjection);
		for (int corner = 0; corner < 8; ++corner)
		{
			const Vector3 p = { scale[0] * ((corner & 1) ? model->mMaxs[0] : model->mMins[0]),
				scale[1] * ((corner & 2) ? model->mMaxs[1] : model->mMins[1]),
				scale[2] * ((corner & 4) ? model->mMaxs[2] : model->mMins[2]) };
			const Vector3 pixel = toWindow(view, transform(m, p, 0), transform(m, p, 1), transform(m, p, 3));
			for (size_t i = 0; i < 2; ++i)
			{
				if (min[i] > pixel[i])
					min[i] = pixel[i];
				else if (max[i] < pixel[i])
					max[i] = pixel[i];
			}
		}
	}

	bool pointOnScreen(const View& view, const Vector3& point)
	{
		return 0.0f <= point[0] && point[0] < float(view.mSettings.mWindowWidth)
			&& 0.0f <= point[1] && point[1] < float(view.mSettings.mWindowHeight);
	}

	bool rectOnScreen(const View& view, const Vector3& min, const Vector3& max)
	{
		return 0.0f <= max[0] && min[0] < float(view.mSettings.mWindowWidth)
			&& 0.0f <= max[1] && min[1] < float(view.mSettings.mWindowHeight);
	}

	bool sphereInFrustum(const View& view, const Vector3& center, float radius)
	{
		for (const std::array<float, 4>& p : view.mPlanes)
		{
			if (!(distance(p, center) + radius > 0.0f))
				return false;
		}
		return true;
	}

	void keepInView(const View& view, Vector3& position, float margin)
	{
		// Where a side plane crosses the position's y and z
		const auto planeX = [&position](const std::array<float, 4>& p)
			{ return (-p[3] - position[1] * p[1] - p[2] * position[2]) / p[0]; };
		const float left = planeX(view.mPlanes[1]) + margin;
		if (position[0] < left)
		{
			position[0] = left;
			return;
		}
		const float right = planeX(view.mPlanes[0]) - margin;
		if (position[0] > right)
			position[0] = right;
	}

	bool boxInFrustum(const View& view, const Vector3& min, const Vector3& max)
	{
		for (const std::array<float, 4>& p : view.mPlanes)
		{
			bool inside = false;
			for (int corner = 0; corner < 8 && !inside; ++corner)
			{
				const Vector3 c = { (corner & 1) ? max[0] : min[0], (corner & 2) ? max[1] : min[1], (corner & 4) ? max[2] : min[2] };
				inside = !(distance(p, c) < 0.0f);
			}
			if (!inside)
				return false;
		}
		return true;
	}

	ViewBounds visibleTerrainBounds(const View& view, float length, float heightMin, float heightMax)
	{
		ViewBounds bounds;
		addLeaves(view, 0.0f, length, heightMin, heightMax, bounds);
		return bounds;
	}

	bool segmentInRect(const Vector3& from, const Vector3& to, const Vector3& min, const Vector3& max)
	{
		float ax = from[0], ay = from[1], bx = to[0], by = to[1];
		const float dx = bx - ax, dy = by - ay;
		if (double(dy * dy + dx * dx) < 0.5)
		{
			const float mx = (bx + ax) * 0.5f, my = (by + ay) * 0.5f;
			return !(max[0] < mx) && !(min[0] > mx) && !(max[1] < my) && !(min[1] > my);
		}

		// One edge: a and b are the ends' signed distances past it (inside ≥ 0); both outside: no hit; crossing it: the
		// outside end moves onto it
		auto clip = [&](float a, float b, bool alongX, float edge)
		{
			if (a < 0.0f && b < 0.0f)
				return false;
			if (a * b < 0.0f)
			{
				const bool moveTo = a > 0.0f;		// `from` inside: `to` moves
				const float t = a / (a - b);
				if (alongX)
				{
					const float y = ay - (ay - by) * t;
					(moveTo ? bx : ax) = edge;
					(moveTo ? by : ay) = y;
				}
				else
				{
					const float x = ax - (ax - bx) * t;
					(moveTo ? by : ay) = edge;
					(moveTo ? bx : ax) = x;
				}
			}
			return true;
		};
		if (!clip(ax - min[0], bx - min[0], true, min[0]) || !clip(max[0] - ax, max[0] - bx, true, max[0])
			|| !clip(ay - min[1], by - min[1], false, min[1]))
			return false;
		return !(ay - max[1] > 0.0f && by - max[1] > 0.0f);
	}

}
