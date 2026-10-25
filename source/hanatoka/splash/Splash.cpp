#include "hanatoka/splash/Splash.h"

#include "hanatoka/audio/Mixer.h"
#include "hanatoka/gpu/Renderer.h"
#include "hanahanu/core/Log.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <span>
#include <string>

#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#ifdef _MSC_VER
	#pragma warning(push, 0)
	#pragma warning(disable: 4702)		// (nanosvg's own code)
#endif
#include <nanosvg.h>
#include <nanosvgrast.h>
#ifdef _MSC_VER
	#pragma warning(pop)
#endif


namespace hanatoka::embedded
{
	std::span<const uint8_t> splashLogo();				// assets/splash/logo.svg
	std::span<const uint8_t> splashJingle();			// assets/splash/jingle.wav
}

namespace hanatoka::splash
{

	using namespace gpu;

	namespace
	{
		// logo.ts: the shared space's view box and the background
		constexpr float VIEW_X = -108.0f, VIEW_Y = 0.0f, VIEW_WIDTH = 807.0f, VIEW_HEIGHT = 878.0f;
		constexpr uint32 BACKGROUND = 0x9e7bbf;
		constexpr float LOGO_SCALE = 0.6f;				// Splash.tsx: of the image's short side, at most 70 % of its height
		constexpr int PADDING = 2;						// texels around a layer (its antialiased edge, the linear filter)

		// The layers in Splash.tsx's drawing order: logo.svg's path ids and logo.ts' pivots (the letters have none)
		struct LayerDef { const char* mId; float mPivotX; float mPivotY; };
		constexpr LayerDef LAYER[Splash::LAYERS] = {
			{ "zero", 398.5f, 236.5f }, { "leafLow", 388.0f, 276.0f }, { "petalLeft", 384.0f, 252.0f },
			{ "petalRight", 414.0f, 248.0f }, { "petalTop", 397.0f, 248.0f }, { "one", 88.0f, 236.0f },
			{ "h0" }, { "h1" }, { "h2" }, { "h3" }, { "h4" }, { "h5" }, { "h6" }, { "h7" },
			{ "e0" }, { "e1" }, { "e2" }, { "e3" }, { "e4" }, { "e5" } };
		constexpr size_t FIRST_LETTER = 6, ENGINE_LETTERS = 14;

		// Remotion's interpolate over [x0, x1] → [y0, y1]: extended past the ends, or clamped
		float interpolate(float x, float x0, float x1, float y0, float y1, bool clamp)
		{
			float t = (x - x0) / (x1 - x0);
			if (clamp)
				t = std::clamp(t, 0.0f, 1.0f);
			return y0 + (y1 - y0) * t;
		}
	}

	struct Splash::Svg
	{
		NSVGimage* mImage = nullptr;
		std::vector<NSVGshape*> mShapes;				// per layer
		~Svg()											{ nsvgDelete(mImage); }
	};

	Splash::Splash() : mSvg(std::make_unique<Svg>())
	{
		const std::span<const uint8_t> logo = embedded::splashLogo();
		std::string text(reinterpret_cast<const char*>(logo.data()), logo.size());		// (nsvgParse writes into it)
		mSvg->mImage = nsvgParse(text.data(), "px", 96.0f);
		if (nullptr != mSvg->mImage)
		{
			for (const LayerDef& def : LAYER)
			{
				NSVGshape* found = nullptr;
				for (NSVGshape* shape = mSvg->mImage->shapes; nullptr != shape && nullptr == found; shape = shape->next)
					found = (0 == std::strcmp(shape->id, def.mId)) ? shape : nullptr;
				if (nullptr == found)
					break;
				// nanosvg's coordinates start at the view box's corner: back to logo units
				Shape s;
				s.mBounds = { found->bounds[0] + VIEW_X, found->bounds[1] + VIEW_Y, found->bounds[2] + VIEW_X, found->bounds[3] + VIEW_Y };
				mShapes.push_back(s);
				mSvg->mShapes.push_back(found);
			}
		}
		if (mShapes.size() != LAYERS)
		{
			HANAHANU_LOG_WARNING("Splash: the logo's layers couldn't be read (the purple alone)");
			mShapes.clear();
		}

		audio::PcmSound jingle;
		std::string error;
		if (audio::decodeWav(embedded::splashJingle(), jingle, error))
			mJingle = std::make_shared<const audio::PcmSound>(std::move(jingle));
		else
			HANAHANU_LOG_WARNING("Splash: the jingle: {}", error);
	}

	Splash::~Splash() = default;

	float Splash::fadeIn(float clock)
	{
		return std::clamp(clock / FADE, 0.0f, 1.0f);
	}

	float Splash::fadeOut(float clock, float end)
	{
		return std::clamp((end - clock) / FADE, 0.0f, 1.0f);
	}

	float Splash::spring(float frame, float damping, float stiffness, float mass)
	{
		// Remotion's spring (its wobble-style step, exact between frames, so closed-form at any time): from rest at 0
		// towards 1. Every config the splash uses is underdamped (ζ < 1)
		if (frame <= 0.0f)
			return 0.0f;
		const double t = double(frame) / FPS;
		const double omega0 = std::sqrt(double(stiffness) / mass);
		const double zeta = damping / (2.0 * std::sqrt(double(stiffness) * mass));
		const double omega1 = omega0 * std::sqrt(1.0 - zeta * zeta);
		return float(1.0 - std::exp(-zeta * omega0 * t) * (std::cos(omega1 * t) + zeta * omega0 / omega1 * std::sin(omega1 * t)));
	}

	std::array<Splash::Pose, Splash::LAYERS> Splash::poses(float frame)
	{
		// animation.ts' getFrameState: each piece's spring from its delay (default config 14 / 100 / 1) and its fade
		const auto fade = [frame](float start, float length) { return interpolate(frame, start, start + length, 0.0f, 1.0f, true); };
		std::array<Pose, LAYERS> p;

		const float zIn = spring(frame - 4.0f, 12.0f, 120.0f);			// the "0": in with a small twist
		p[0] = { fade(4.0f, 6.0f), interpolate(zIn, 0.0f, 1.0f, 0.35f, 1.0f, false), interpolate(zIn, 0.0f, 1.0f, -14.0f, 0.0f, false) };
		const float oIn = spring(frame - 14.0f, 16.0f, 100.0f);			// the "1": from the left
		p[5] = { fade(14.0f, 8.0f), 1.0f, 0.0f, interpolate(oIn, 0.0f, 1.0f, -150.0f, 0.0f, false) };

		// The flower: the petals grow out of their bases with a bouncy spring
		const auto petal = [&](float delay, float fromAngle)
		{
			const float s = spring(frame - delay, 9.0f, 110.0f);
			return Pose{ fade(delay, 4.0f), std::max(0.0f, s), interpolate(s, 0.0f, 1.0f, fromAngle, 0.0f, false) };
		};
		p[4] = petal(24.0f, 0.0f);
		p[2] = petal(28.0f, 40.0f);
		p[3] = petal(28.0f, -40.0f);
		p[1] = petal(33.0f, 30.0f);

		// The wordmark letter by letter, rising: HANATOKA from 46, ENGINE from 58, 2 frames apart
		for (size_t i = FIRST_LETTER; i < LAYERS; ++i)
		{
			const float delay = (i < ENGINE_LETTERS) ? 46.0f + float(i - FIRST_LETTER) * 2.0f : 58.0f + float(i - ENGINE_LETTERS) * 2.0f;
			const float l = spring(frame - delay, 18.0f, 120.0f);
			p[i] = { fade(delay, 7.0f), 1.0f, 0.0f, 0.0f, interpolate(l, 0.0f, 1.0f, 45.0f, 0.0f, false) };
		}
		return p;
	}

	float Splash::breathe(float frame)
	{
		return interpolate(frame, 74.0f, 96.0f, 1.0f, 1.025f, true);
	}

	void Splash::makeTextures(Renderer& renderer, float scale)
	{
		if (mRenderer == &renderer && mGeneration == platform::gpu::getGeneration() && mScale == scale)
			return;
		release(renderer);
		mRenderer = &renderer;
		mGeneration = platform::gpu::getGeneration();
		mScale = scale;

		// Each layer alone (its shape the image's only one for the call), white with the coverage as alpha
		NSVGrasterizer* rasterizer = nsvgCreateRasterizer();
		std::vector<uint8> rgba;
		std::vector<uint32> texels;
		for (size_t i = 0; i < mShapes.size() && nullptr != rasterizer; ++i)
		{
			Shape& shape = mShapes[i];
			const int width = int(std::ceil((shape.mBounds[2] - shape.mBounds[0]) * scale)) + 2 * PADDING;
			const int height = int(std::ceil((shape.mBounds[3] - shape.mBounds[1]) * scale)) + 2 * PADDING;
			rgba.assign(size_t(width) * size_t(height) * 4, 0);
			NSVGshape* svgShape = mSvg->mShapes[i];
			NSVGimage single = *mSvg->mImage;
			single.shapes = svgShape;
			NSVGshape* const next = svgShape->next;
			svgShape->next = nullptr;
			nsvgRasterize(rasterizer, &single, -(shape.mBounds[0] - VIEW_X) * scale + PADDING, -(shape.mBounds[1] - VIEW_Y) * scale + PADDING,
				scale, rgba.data(), width, height, width * 4);
			svgShape->next = next;
			texels.resize(size_t(width) * size_t(height));
			for (size_t t = 0; t < texels.size(); ++t)
				texels[t] = (uint32(rgba[t * 4 + 3]) << 24) | 0xffffffu;
			shape.mTexture = renderer.createTexture(width, height, texels.data(), false);
			const float pad = float(PADDING) / scale;
			shape.mQuad = { shape.mBounds[0] - pad, shape.mBounds[1] - pad, shape.mBounds[0] - pad + float(width) / scale,
				shape.mBounds[1] - pad + float(height) / scale };
		}
		nsvgDeleteRasterizer(rasterizer);
	}

	void Splash::release(Renderer& renderer)
	{
		const bool alive = mRenderer == &renderer && mGeneration == platform::gpu::getGeneration();
		for (Shape& shape : mShapes)
		{
			if (alive && NO_TEXTURE != shape.mTexture)
				renderer.destroyTexture(shape.mTexture);
			shape.mTexture = NO_TEXTURE;
		}
		mRenderer = nullptr;
	}

	void Splash::draw(Renderer& renderer, int width, int height, float clock, float end)
	{
		// Splash.tsx's fit: the logo LOGO_SCALE of the short side, never taller than 70 % of the image, centred
		const float logoWidth = std::min(float(std::min(width, height)) * LOGO_SCALE, float(height) * 0.7f * VIEW_WIDTH / VIEW_HEIGHT);
		const float scale = logoWidth / VIEW_WIDTH;
		const float left = (float(width) - logoWidth) * 0.5f, top = (float(height) - VIEW_HEIGHT * scale) * 0.5f;
		makeTextures(renderer, scale);

		// The fade as the colours' brightness: the purple cleared to, the white layers' rgb (blended over it by alpha)
		const float fade = std::min(fadeIn(clock), fadeOut(clock, end));
		const auto shade = [fade](uint32 rgb, int shift) { return uint32(float((rgb >> shift) & 0xff) * fade + 0.5f) << shift; };
		renderer.beginFrame(width, height);
		renderer.clear(true, 0xff000000u | shade(BACKGROUND, 16) | shade(BACKGROUND, 8) | shade(BACKGROUND, 0), true);
		renderer.setTransform(Transform::Projection, { 2.0f / float(width), 0, 0, 0, 0, -2.0f / float(height), 0, 0,
			0, 0, 1, 0, -1.0f, 1.0f, 0, 1 });
		renderer.setTransform(Transform::View, IDENTITY_MATRIX);
		renderer.setTransform(Transform::World, IDENTITY_MATRIX);

		DrawState state;
		state.mDepthTest = false;
		state.mDepthWrite = false;
		state.mCull = Cull::None;
		state.mBlend = true;
		state.mSrcBlend = Blend::SrcAlpha;
		state.mDestBlend = Blend::InvSrcAlpha;
		TextureStage& stage = state.mStages[0];
		stage.mColorOp = stage.mAlphaOp = TextureOp::Modulate;
		stage.mColorArg2 = stage.mAlphaArg2 = TextureArg::Diffuse;
		stage.mAddressU = stage.mAddressV = Address::Clamp;

		// A layer's corner: about its pivot (scaled, turned, moved), then the whole logo's breathing about its centre, to
		// the image's pixels
		const float frame = clock * FPS;
		const std::array<Pose, LAYERS> pose = poses(frame);
		const float whole = breathe(frame);
		const float centreX = VIEW_X + VIEW_WIDTH * 0.5f, centreY = VIEW_Y + VIEW_HEIGHT * 0.5f;
		for (size_t i = 0; i < mShapes.size(); ++i)
		{
			const Shape& shape = mShapes[i];
			const Pose& p = pose[i];
			if (NO_TEXTURE == shape.mTexture || !(p.mOpacity > 0.0f) || !(p.mScale > 0.0f))
				continue;
			stage.mTexture = shape.mTexture;
			const float radians = p.mAngle * 3.14159265f / 180.0f;
			const float c = std::cos(radians) * p.mScale, s = std::sin(radians) * p.mScale;
			const uint32 color = (uint32(std::clamp(p.mOpacity, 0.0f, 1.0f) * 255.0f + 0.5f) << 24) | shade(0xffffff, 16) | shade(0xffffff, 8) | shade(0xffffff, 0);
			std::array<Vertex, 4> v;
			for (int corner = 0; corner < 4; ++corner)
			{
				const int right = corner & 1, bottom = corner >> 1;
				const float x = shape.mQuad[right ? 2 : 0] - LAYER[i].mPivotX, y = shape.mQuad[bottom ? 3 : 1] - LAYER[i].mPivotY;
				const float lx = LAYER[i].mPivotX + p.mDx + c * x - s * y, ly = LAYER[i].mPivotY + p.mDy + s * x + c * y;
				const float wx = centreX + (lx - centreX) * whole, wy = centreY + (ly - centreY) * whole;
				v[corner].mPosition = { left + (wx - VIEW_X) * scale, top + (wy - VIEW_Y) * scale, 0.0f };
				v[corner].mColor = color;
				v[corner].mTexCoords0 = { float(right), float(bottom) };
			}
			renderer.draw(state, Primitive::TriangleStrip, v.data(), uint32(v.size()));
		}
		renderer.endFrame();
	}

}
