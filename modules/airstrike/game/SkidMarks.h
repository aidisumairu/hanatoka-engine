/*
*	The AirStrike engine's skid marks (AirStrike 3D II: made by G_InitObject from the definition's `skid_mark` lines,
*	kept by 0x414850 after the entities each frame, drawn by 0x430280 / 0x4300e0; docs/game/rendering.md, Skid marks):
*	a track left on the ground behind an entity, a strip of up to 23 points, each a left and a right edge on the
*	terrain, that fade from 5 to 10 seconds old.
*
*	  ageSkidMark(mark, seconds);		// every mark, then (with its entity) …
*	  extendSkidMark(mark, worldPosition, axes, terrainHeight);
*/

#pragma once

#include "airstrike/Vector.h"
#include "hanatoka/Hanahanu.h"

#include <array>
#include <functional>
#include <string>


namespace hanatoka::airstrike
{

	struct Entity;

	inline constexpr size_t MAX_SKID_MARKS = 63;			// the record pool (0x20c5da8 …)
	inline constexpr int32 SKID_MARK_POINTS = 23;
	inline constexpr float SKID_MARK_STEP = 0.41666666f;	// seconds between points (0x48f768: 1 / 2.4)

	struct SkidPoint					// 0x3c bytes
	{
		float mAge = 0.0f;
		float mDistance = 0.0f;			// the mark's length when it was placed (the texture's v × width)
		float mX = 0.0f, mY = 0.0f;		// the entity's place
		Vector3 mLeft = {};
		Vector3 mRight = {};
	};

	struct SkidMark						// 0x64c bytes
	{
		Entity* mEntity = nullptr;		// +0x08: null once the entity is freed (the mark then fades out)
		float mTimer = 0.0f;			// +0x0c
		Vector3 mLast = {};				// +0x10: the entity's last place (the origin at first)
		std::string mTexture;			// +0x1c
		float mX = 0.0f;				// +0x20: across, from the entity's x axis
		float mY = 0.0f;				// +0x24: along its y axis
		float mWidth = 0.0f;			// +0x28: the track's width (and the texture's repeat along it)
		float mDistance = 0.0f;			// +0x2c: how far the entity has moved
		int32 mCount = 0;				// +0x30
		// +0x34: the points; a 24th slot takes the newest point once all 23 are in use, drawn after the next shift
		std::array<SkidPoint, SKID_MARK_POINTS + 1> mPoints = {};
	};

	// Every point ages; those 10 seconds old or more drop off the front (the later ones shift down; the slots past them
	// keep what they held)
	void ageSkidMark(SkidMark& mark, float seconds);

	// Every SKID_MARK_STEP a new point (its age as the slot left it; past 23 the points shift and the 24th slot, its age
	// 0, takes it), else the last point moves along: the entity's place, the length so far, the edges at (x ∓ width / 2)
	// across and y along the entity's axes (flattened, normalised), 2 above the terrain
	void extendSkidMark(SkidMark& mark, const Vector3& position, const Axes& axes,
		const std::function<float(float, float)>& terrainHeight);

	// The draw's alpha by age: 1 up to 5 seconds, to 0 at 10
	float skidPointAlpha(float age);

}
