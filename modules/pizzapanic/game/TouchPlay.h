/*
*	(Hanatoka's) Pizza Panic's touch controls (docs/design.md "Touch controls"): the game repo's art
*	(source/pizzapanic_touch_ui/svg/, PizzaPanicTitle::mTouchArt) at the places of its preview_ingame.png: the stick bottom
*	left (the cursor keys: skating, ducking, the world map's walk), jump bottom right (shift: a jump, a marker chosen),
*	pause under the HUD's pizzas (user, 2026-11-03), on any touchscreen, in a level or on the world map while not paused.
*	Drawn into the window's overlay at the screen's resolution, over the game's rectangle.
*
*	  touchPlay.layout(touch, frame);          // each frame: remade when the window or the image changes
*	  touchPlay.update(touch, shown);
*	  held |= touchPlay.buttons(touch);        // the game's buttons; pausePressed() the pause
*	  touchPlay.draw(overlay);                 // the overlay at the game rectangle's pixels
*/

#pragma once

#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Framebuffer.h"
#include "hanahanu/platform/Touch.h"

#include <array>
#include <span>
#include <vector>


namespace hanatoka::pizzapanic
{

	class TouchPlay
	{
	public:
		enum Control : int { Stick, Jump, Pause, COUNT };
		// The art in hanatoka_embed_touch_art's order (analog_base, analog_knob, btn_jump, btn_pause; normal, pressed)
		static constexpr size_t ART_COUNT = 8;

		// The window and the image this frame: sizes in window points; the game's rectangle in pixels (pixels per point:
		// density); the HUD's pizzas' right end and bottom in the image's pixels (the pause goes under them)
		struct Frame
		{
			float mWidth = 0.0f, mHeight = 0.0f;
			float mSafeX = 0.0f, mSafeY = 0.0f, mSafeWidth = 0.0f, mSafeHeight = 0.0f;
			float mContentScale = 1.0f;
			float mDensity = 1.0f;
			float mRectX = 0.0f, mRectY = 0.0f, mRectWidth = 0.0f, mRectHeight = 0.0f;
			int mImageWidth = 0, mImageHeight = 0;
			float mPauseX = 0.0f, mPauseY = 0.0f;
		};

		void setArt(std::vector<std::span<const uint8>> art)	{ mArt = std::move(art); }
		bool hasArt() const								{ return mArt.size() >= ART_COUNT; }

		void layout(platform::TouchControls& touch, const Frame& frame);
		void update(platform::TouchControls& touch, bool shown);
		bool isShown() const							{ return mShown; }

		// The game's buttons held by the controls (BUTTON_*); the pause pressed this frame
		uint32 buttons(const platform::TouchControls& touch) const;
		bool pausePressed(const platform::TouchControls& touch) const;

		// The controls into an overlay of the game's rectangle in pixels (cleared first; transparent when not shown)
		void draw(const platform::TouchControls& touch, Framebuffer& overlay);

	private:
		struct Picture
		{
			int mSize = 0;
			std::vector<uint32> mPixels;			// 0xAARRGGBB, straight alpha
		};
		const Picture& picture(size_t art, int size);
		void blend(Framebuffer& overlay, const Picture& picture, float centreX, float centreY) const;
		bool laidOut(const platform::TouchControls& touch) const	{ return touch.getCount() == COUNT; }

	private:
		std::vector<std::span<const uint8>> mArt;
		std::array<Picture, ART_COUNT> mPictures;
		std::array<float, 12> mFor {};			// the frame laid out for
		Frame mFrame;
		std::array<float, COUNT> mImage {};		// each control's art across, in window points
		float mKnob = 0.0f;
		bool mShown = false;
	};

}
