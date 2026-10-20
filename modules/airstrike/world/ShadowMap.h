/*
*	The sequels' shadow maps (`R_RegisterShadow` 0x41a0f0, made by 0x4366f0; docs/game/rendering.md, Shadows): a
*	model's silhouette seen along the sun (`SHADOW_PROJECTED`, modes 1 … 3) or straight down (`SHADOW_PLANAR_PROJECTED`,
*	7 … 9), as a grey texture: 0x99 where the model covers, white elsewhere, drawn multiplied over the ground.
*
*	  const ShadowShape shape = shadowShape(model, mode, angle, sun);
*	  const std::vector<uint32> texels = renderShadowMap(model, shape, skin);		// shape.mWidth × shape.mHeight
*
*	The original draws the silhouette with Direct3D into a 512 × 512 render target at twice the texture's size and
*	filters it down; here it is rasterised on the CPU the same way (pixel centres on whole coordinates, the top-left
*	fill rule, depth tested, alpha blended by the skin's alpha), so no backend needs render targets.
*/

#pragma once

#include "airstrike/Vector.h"
#include "airstrike/formats/ModelFile.h"
#include "airstrike/formats/TgaImage.h"

#include <vector>


namespace hanatoka::airstrike
{

	struct ShadowShape
	{
		int mKind = 0;					// the mode reduced: 1 projected along the sun, 4, 7 planar; 0 none
		float mSunX = 0.0f;				// the shift of x and y per unit of z: -sun x / sun z (planar: 0)
		float mSunY = 0.0f;
		float mCos = 1.0f;				// the angle's turn
		float mSin = 0.0f;
		float mMinX = 9999.0f;			// the silhouette's box in whole units (+0x14, +0x18, +0x28, +0x2c)
		float mMinY = 9999.0f;
		float mMaxX = -9999.0f;
		float mMaxY = -9999.0f;
		int mWidth = 0;					// the texture's size (powers of two; 0: none)
		int mHeight = 0;
	};

	// The mode (the definition's `shadow`), the angle (30° steps: the map object's direction; 0 for the planar ones,
	// which turn as they draw) and the level's sun direction
	ShadowShape shadowShape(const Model& model, int mode, int angle, const Vector3& sun);

	// The texels (0xAARRGGBB, row 0 at min y) for the shape; the skin's alpha masks the silhouette (null: opaque)
	std::vector<uint32> renderShadowMap(const Model& model, const ShadowShape& shape, const TgaImage* skin);

}
