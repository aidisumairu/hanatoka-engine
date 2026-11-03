/*
*	Hanatoka's splash, every game's (the user's branding; docs/design.md, "Hanatoka's splash"): the logo's animation from the user's
*	Remotion project (hanatoka-splash: src/animation.ts, src/logo.ts) drawn natively, with its jingle. The logo is rigid
*	layers (the "0", the "1", four flower pieces, one per letter of HANATOKA and ENGINE), each a texture rasterised from
*	its SVG path (assets/splash/logo.svg, resvg: hanatoka::svg) at the image's size, drawn as a quad with an opacity and a scale / turn /
*	offset about its pivot, on the purple #9E7BBF. The timeline is Remotion's at 30 fps, evaluated at fractional frames
*	(smooth at any frame rate): its springs and clamped interpolations as the project's.
*
*	Its frame, by a clock from 0: the animation (3.2 s, then its last frame held) with the jingle (4.6 s with its ring-out)
*	from 0, a fade in from black over the first 0.5 s and out to black over the last 0.5 s before `end` (LENGTH, or a
*	press's clock + FADE: skipped to its fade out). The module places it among its intros and plays the jingle.
*
*	  Splash splash;
*	  mixerVoice = mixer.play(splash.jingle(), 1, false);
*	  splash.draw(renderer, width, height, clock, end);	// a whole frame; mixer.setGain(voice, Splash::fadeOut(clock, end))
*	  splash.release(renderer);
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>


namespace hanatoka::audio { struct PcmSound; }
namespace hanatoka::gpu { class Renderer; }

namespace hanatoka::splash
{

	class Splash
	{
	public:
		static constexpr float LENGTH = 4.5f;			// seconds, unskipped
		static constexpr float FADE = 0.5f;
		static constexpr float FPS = 30.0f;				// the timeline's
		static constexpr size_t LAYERS = 20;

		// A layer's state at a frame: about its pivot, scaled, turned (degrees, clockwise on the screen), then moved
		struct Pose
		{
			float mOpacity = 0.0f;
			float mScale = 1.0f;
			float mAngle = 0.0f;
			float mDx = 0.0f;
			float mDy = 0.0f;
		};

		Splash();										// the embedded logo parsed, the jingle decoded
		~Splash();

		const std::shared_ptr<const audio::PcmSound>& jingle() const	{ return mJingle; }	// null if it couldn't decode
		bool hasLogo() const							{ return !mShapes.empty(); }

		// The whole frame into the game's image (beginFrame … endFrame); the layers' textures made at the logo's size.
		// `over`: the module's own drawing over it before endFrame (in pixels from the top-left), its own transition
		// in place of the fades from and to black
		void draw(gpu::Renderer& renderer, int width, int height, float clock, float end, const std::function<void()>& over = {});
		void release(gpu::Renderer& renderer);			// the textures freed (if still this renderer's)

		static float fadeIn(float clock);				// 0 … 1
		static float fadeOut(float clock, float end);
		// The timeline (animation.ts' getFrameState): each layer's pose in drawing order (Splash.cpp's LAYER table) and
		// the whole logo's breathing scale
		static std::array<Pose, LAYERS> poses(float frame);
		static float breathe(float frame);
		// Remotion's spring from 0 to 1 (its damped oscillator, from rest), at a frame of FPS
		static float spring(float frame, float damping, float stiffness, float mass = 1.0f);

	private:
		struct Shape
		{
			std::array<float, 4> mBounds = {};			// logo units: x0, y0, x1, y1
			uint32 mTexture = 0;						// gpu::TextureId
			std::array<float, 4> mQuad = {};			// the texture's rectangle in logo units (bounds and padding)
			std::string mSvg;							// the logo's <svg> with this layer's path alone
		};

		void makeTextures(gpu::Renderer& renderer, float scale);

	private:
		std::vector<Shape> mShapes;						// in the LAYER table's order; empty: the logo couldn't parse
		std::shared_ptr<const audio::PcmSound> mJingle;
		const gpu::Renderer* mRenderer = nullptr;		// the textures' renderer, its generation and their scale
		uint32 mGeneration = 0;
		float mScale = 0.0f;
	};

}
