/*
*	(Hanatoka's) the touch controls in play (docs/design.md "Android (H7)", Hanatoka item 2): the game repo's art
*	(source/<game>_touch_ui/svg/, AirStrikeTitle::mTouchArt) at the places of its preview_ingame.png, on any touchscreen.
*	The stick moves as a gamepad's left stick, the buttons hold their bindings' rows (fire, missile, item, the three
*	switches) and pause opens the pause menu. Shown only in play (no menu, dialog or pause), faded in and out.
*
*	Configure Controls' Touchscreen page sets their size, opacity and places (Custom); its edit view drags them.
*
*	  touchPlay.layout(touch, windowWidth, windowHeight, safeArea, contentScale, custom);	// each frame: remade on a change
*	  touchPlay.update(touch, inPlay, seconds);
*	  depth[row] = std::max(depth[row], touchPlay.depths(touch)[row]);			// the player's rows, as a gamepad's
*	  touchPlay.addQuads(layer, touch, toLayer);
*	  if (touchPlay.grab(touch, x, y)) … custom.mOffsets[touchPlay.grabbed()] = touchPlay.dragOffset(x, y);	// edit view
*/

#pragma once

#include "airstrike/game/Hud.h"
#include "hanahanu/platform/Touch.h"

#include <array>


namespace hanatoka::airstrike
{

	class TouchPlay
	{
	public:
		enum Control : int { Stick, Fire, Missile, Item, SwitchWeapon, SwitchMissile, SwitchItem, Pause, COUNT };
		static constexpr size_t ROWS = 10;				// Menus::BINDINGS: fire, next weapon, missile, next missile,
														// item, next item, ahead, back, left, right
		// Window coordinates to the 2D layer's 800 × 600: x × mScaleX + mOffsetX, the same for y
		struct ToLayer
		{
			float mScaleX = 1.0f, mOffsetX = 0.0f, mScaleY = 1.0f, mOffsetY = 0.0f;
		};
		struct SafeArea
		{
			float mX = 0.0f, mY = 0.0f, mWidth = 0.0f, mHeight = 0.0f;
		};

		static constexpr float OPACITY = 0.8f;
		// The player's choices: the layout's scale (1 the preview's), the art's opacity, each control's centre moved from its
		// place (in the preview's pixels: the same on any screen)
		struct Custom
		{
			float mSize = 1.0f;
			float mOpacity = OPACITY;
			std::array<std::array<float, 2>, COUNT> mOffsets = {};
		};

		// The controls for a window (its safe area; pixels per dp for the 48 dp floor), remade only when these change
		void layout(platform::TouchControls& touch, float width, float height, const SafeArea& safe, float contentScale,
			const Custom& custom);
		// Shown or not this frame: the controls enabled (released when hidden; live false: shown but not pressed, the edit
		// view's), the fade moved
		void update(platform::TouchControls& touch, bool shown, float seconds, bool live = true);
		bool isShown() const							{ return mFade > 0.0f; }

		// The edit view: the control whose art is under (x, y) (window units) taken; the place for it with the finger at
		// (x, y) (its centre kept in the safe area), as Custom's offset; let go
		bool grab(const platform::TouchControls& touch, float x, float y);
		int grabbed() const								{ return mGrab; }
		std::array<float, 2> dragOffset(float x, float y) const;
		void release()									{ mGrab = -1; }

		std::array<float, ROWS> depths(const platform::TouchControls& touch) const;	// 0 … 1 per row
		bool pausePressed(const platform::TouchControls& touch) const;
		void addQuads(Layer2D& layer, const platform::TouchControls& touch, const ToLayer& toLayer) const;

		static constexpr float FADE = 0.25f;			// seconds, in or out

	private:
		bool laidOut(const platform::TouchControls& touch) const	{ return touch.getCount() == COUNT; }

	private:
		std::array<float, 6> mFor = {};					// the window and safe area laid out for
		Custom mCustom;
		std::array<float, COUNT> mImage = {};			// each control's art's size (the stick's base), window units
		std::array<std::array<float, 2>, COUNT> mPlace = {};	// each one's centre before its offset, window units
		float mScale = 1.0f;							// window units per preview pixel
		int mGrab = -1;									// the edit view's control taken, the finger's way from its centre
		float mGrabX = 0.0f, mGrabY = 0.0f;
		float mKnob = 0.0f;
		float mFade = 0.0f;
		bool mShown = false;
	};

}
