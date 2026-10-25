/*
*	The AirStrike engine's view of a frame as its collision code uses it (AirStrike 3D II's R_SetupScene 0x430a20,
*	R_SetupFrustum 0x41ca10, R_ProjectPoint 0x41cee0, R_ProjectBox 0x41cfd0, the screen and frustum tests, the terrain
*	tree's visible bounds and G_SegmentInRect 0x417650; docs/game/entities.md, Collision): touching is decided on the
*	window's pixels, so the world needs the original's matrices, not a renderer.
*
*	  View view = setupView(settings);
*	  const Vector3 pixel = projectPoint(view, position);	// x right, y **up** from the window's bottom, z view depth
*
*	Matrices are Direct3D's: rows, a point times the matrix; the projection is D3DXMatrixPerspectiveFovRH. In single
*	precision; the original's D3DX picks its code by the processor, so the last bit isn't the original's promise.
*/

#pragma once

#include "airstrike/Vector.h"
#include "hanatoka/Hanahanu.h"

#include <algorithm>
#include <array>


namespace hanatoka::airstrike
{

	struct Model;

	using Matrix4 = std::array<float, 16>;

	// The camera's view record (the camera record + 0x28) as G_UpdateCamera leaves it
	struct ViewSettings
	{
		std::array<int32, 4> mViewport = { 0, 0, 640, 480 };	// x, y, width, height
		int32 mWindowWidth = 640;								// the window's client area (0x49f878 / 0x49f87c)
		int32 mWindowHeight = 480;
		float mFieldOfView = 60.0f;			// vertical, degrees
		Vector3 mPosition = {};
		Vector3 mAngles = {};				// pitch, yaw, roll in degrees (cells 18, 19, 20)
		float mFar = 2000.0f;				// 2000, or with fog its far distance but at least 1000
	};

	struct View
	{
		ViewSettings mSettings;
		Matrix4 mView = {};
		Matrix4 mProjection = {};
		Matrix4 mViewProjection = {};		// view × projection (0x2106278)
		std::array<std::array<float, 4>, 6> mPlanes = {};	// normalised: w - x, w + x, w + y, w - y, w - z, w + z
	};

	inline constexpr float VIEW_NEAR = 4.0f;

	View setupView(const ViewSettings& settings);

	// Degrees to radians as the originals' x87 at 24 bits rounds them: × π, then / 180
	float toRadians(float degrees);

	// a × b (0x41c800, D3DXMatrixMultiply alike): ((a_r0·b_0c + a_r1·b_1c) + a_r2·b_2c) + a_r3·b_3c
	Matrix4 multiply(const Matrix4& a, const Matrix4& b);

	// R_ProjectPoint: window pixels (x right, y up), the view-space z
	Vector3 projectPoint(const View& view, const Vector3& point);

	// R_ProjectBox: a model's box (× scale, through the axes, at the position) as a window rectangle; z of both is the
	// position's view-space z. Each corner lowers the minimum **or else** raises the maximum (as the original). Without
	// a model: the position as a point, minimum and maximum alike
	void projectBox(const View& view, const Vector3& position, const Axes& axes, const Model* model, const Vector3& scale,
		Vector3& min, Vector3& max);

	bool pointOnScreen(const View& view, const Vector3& point);					// 0 ≤ x < width, 0 ≤ y < height
	bool rectOnScreen(const View& view, const Vector3& min, const Vector3& max);	// overlaps the window

	// Hanatoka's Aspect Ratio (the Widescreen enhancement): the 2D layer's 800 × 600 kept 4:3, centred in a wider (or
	// taller) image while the 3D view fills it; its rectangle in the image's pixels (the whole of a 4:3 image)
	struct Rect2D
	{
		int32 mX = 0, mY = 0, mWidth = 0, mHeight = 0;
	};
	inline Rect2D layer2DRect(int32 width, int32 height)
	{
		const int32 w = std::min(width, int32(int64(height) * 4 / 3)), h = std::min(height, int32(int64(w) * 3 / 4));
		return { (width - w) / 2, (height - h) / 2, w, h };
	}

	bool sphereInFrustum(const View& view, const Vector3& center, float radius);	// 0x41d310: inside every plane by more than -radius
	bool boxInFrustum(const View& view, const Vector3& min, const Vector3& max);	// 0x41d360: some corner inside every plane

	// G_KeepInView (0x41d4b0): x kept between the left and right planes (at the position's y and z) by the margin
	void keepInView(const View& view, Vector3& position, float margin);

	// The terrain's visible box (0x437c60): over the terrain tree's leaves (rows halved until at most 8 rows, from y 0 to
	// the map's length × 40) whose box (x 0 … 1280, z hmin … hmax) is in the frustum: x 0 … 1280, their y range, z hmin
	// … hmax; none visible: ±99,999 (nothing is within)
	struct ViewBounds
	{
		Vector3 mMin = { 99999.0f, 99999.0f, 99999.0f };
		Vector3 mMax = { -99999.0f, -99999.0f, -99999.0f };
	};
	ViewBounds visibleTerrainBounds(const View& view, float length, float heightMin, float heightMax);

	// G_SegmentInRect: a screen segment (from `from` to `to`, x / y) against a rectangle: up to √0.5 pixels long its
	// midpoint, else clipped against the edges in turn (x min, x max, y min, y max)
	bool segmentInRect(const Vector3& from, const Vector3& to, const Vector3& min, const Vector3& max);

}
