/*
*	(Hanatoka's) the touch controls in play (docs/design.md "Android (H7)", Hanatoka item 2): the game repo's art
*	(source/<game>_touch_ui/svg/, AirStrikeTitle::mTouchArt) at the places of its preview_ingame.png, on any touchscreen.
*	The stick moves as a gamepad's left stick, the buttons hold their bindings' rows (fire, missile, item, the three
*	switches) and pause opens the pause menu. Shown only in play (no menu, dialog or pause), faded in and out.
*
*	  touchPlay.layout(touch, windowWidth, windowHeight, safeArea, contentScale);	// each frame: remade when it changes
*	  touchPlay.update(touch, inPlay, seconds);
*	  depth[row] = std::max(depth[row], touchPlay.depths(touch)[row]);			// player 1's rows, as a gamepad's
*	  touchPlay.addQuads(layer, touch, toLayer);
*
*	Not yet: Configure Controls' Touchscreen page (the places, Size, Opacity), 2 Players' device choice (player 1's).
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

		// The controls for a window (its safe area; pixels per dp for the 48 dp floor), remade only when these change
		void layout(platform::TouchControls& touch, float width, float height, const SafeArea& safe, float contentScale);
		// Shown or not this frame: the controls enabled (released when hidden), the fade moved
		void update(platform::TouchControls& touch, bool shown, float seconds);
		bool isShown() const							{ return mFade > 0.0f; }

		std::array<float, ROWS> depths(const platform::TouchControls& touch) const;	// 0 … 1 per row
		bool pausePressed(const platform::TouchControls& touch) const;
		void addQuads(Layer2D& layer, const platform::TouchControls& touch, const ToLayer& toLayer) const;

		static constexpr float FADE = 0.25f;			// seconds, in or out
		static constexpr float OPACITY = 0.8f;

	private:
		bool laidOut(const platform::TouchControls& touch) const	{ return touch.getCount() == COUNT; }

	private:
		std::array<float, 6> mFor = {};					// the window and safe area laid out for
		std::array<float, COUNT> mImage = {};			// each control's art's size (the stick's base), window units
		float mKnob = 0.0f;
		float mFade = 0.0f;
		bool mShown = false;
	};

}
