#include "airstrike/game/TouchPlay.h"

#include <algorithm>
#include <cmath>


namespace hanatoka::airstrike
{

	namespace
	{
		// The places of preview_ingame.png (1282 × 721, the same in the three games), in its pixels: the centre from the
		// safe area's left (x > 0) or right (x < 0) edge and its top (y > 0) or bottom (y < 0); the art's size, the hit
		// radius (the stick's: its travel) and how far past it a finger still lands
		constexpr float PREVIEW_HEIGHT = 721.0f;
		constexpr float CENTRED = 0.0f;
		struct Place
		{
			float mX, mY, mImage, mRadius, mHitScale;
		};
		constexpr std::array<Place, TouchPlay::COUNT> PLACES = { {
			{ 165.0f, -161.0f, 256.0f, 70.0f, 1.6f },		// Stick (the base's art; the knob 134)
			{ -105.0f, -111.0f, 148.0f, 58.0f, 1.25f },		// Fire
			{ -236.0f, -79.0f, 115.0f, 45.0f, 1.25f },		// Missile
			{ -355.0f, -69.0f, 115.0f, 45.0f, 1.25f },		// Item
			{ -105.0f, -235.0f, 115.0f, 45.0f, 1.25f },		// Switch Weapon
			{ -236.0f, -199.0f, 115.0f, 45.0f, 1.25f },		// Switch Missile
			{ -356.0f, -165.0f, 115.0f, 45.0f, 1.25f },		// Switch Item
			{ CENTRED, 40.0f, 83.0f, 30.0f, 1.4f } } };		// Pause
		constexpr float KNOB_IMAGE = 134.0f;
		constexpr float SMALLEST_RADIUS = 45.0f;

		constexpr std::array<TouchArt, TouchPlay::COUNT> ART = { TouchArt::StickBase, TouchArt::Fire, TouchArt::Missile,
			TouchArt::Item, TouchArt::SwitchWeapon, TouchArt::SwitchMissile, TouchArt::SwitchItem, TouchArt::Pause };
	}

	void TouchPlay::layout(platform::TouchControls& touch, float width, float height, const SafeArea& safe, float contentScale,
		const Custom& custom)
	{
		const std::array<float, 6> layoutFor = { width, height, safe.mX, safe.mY, safe.mWidth, safe.mHeight };
		const bool same = laidOut(touch) && layoutFor == mFor && custom.mSize == mCustom.mSize && custom.mOffsets == mCustom.mOffsets;
		mCustom = custom;
		if (same)
			return;
		mFor = layoutFor;
		touch.clear();
		// The preview's scale at the safe area's height times the player's size (the whole layout from the safe area's
		// edges), the smallest button never under half the touch unit (48 dp)
		const float scale = std::max(safe.mHeight / PREVIEW_HEIGHT * custom.mSize,
			platform::touchUnit(std::min(width, height), contentScale) * 0.5f / SMALLEST_RADIUS);
		mScale = scale;
		for (int i = 0; i < COUNT; ++i)
		{
			const Place& place = PLACES[size_t(i)];
			const float placeX = (place.mX == CENTRED) ? safe.mX + safe.mWidth * 0.5f
				: (place.mX > 0.0f) ? safe.mX + place.mX * scale : safe.mX + safe.mWidth + place.mX * scale;
			const float placeY = (place.mY > 0.0f) ? safe.mY + place.mY * scale : safe.mY + safe.mHeight + place.mY * scale;
			mPlace[size_t(i)] = { placeX, placeY };
			// (moved, kept in the safe area: a smaller screen than the one it was placed on)
			const float x = std::clamp(placeX + custom.mOffsets[size_t(i)][0] * scale, safe.mX, safe.mX + safe.mWidth);
			const float y = std::clamp(placeY + custom.mOffsets[size_t(i)][1] * scale, safe.mY, safe.mY + safe.mHeight);
			const int index = (i == Stick) ? touch.addStick(x, y, place.mRadius * scale) : touch.addButton(x, y, place.mRadius * scale);
			platform::TouchControl& control = touch.getControl(index);
			control.mHitScale = place.mHitScale;
			control.mEnabled = mShown;
			mImage[size_t(i)] = place.mImage * scale;
		}
		mKnob = KNOB_IMAGE * scale;
	}

	void TouchPlay::update(platform::TouchControls& touch, bool shown, float seconds, bool live)
	{
		mShown = shown && live;
		for (int i = 0; i < touch.getCount(); ++i)
			touch.getControl(i).mEnabled = mShown;
		mFade = std::clamp(mFade + (shown ? seconds : -seconds) / FADE, 0.0f, 1.0f);
		if (live)
			mGrab = -1;
	}

	bool TouchPlay::grab(const platform::TouchControls& touch, float x, float y)
	{
		// The nearest centre with (x, y) inside its art's circle
		mGrab = -1;
		float nearest = 0.0f;
		for (int i = 0; laidOut(touch) && i < COUNT; ++i)
		{
			const platform::TouchControl& control = touch.getControl(i);
			const float dx = x - control.mX, dy = y - control.mY;
			const float distance = std::sqrt(dx * dx + dy * dy);
			if (distance <= mImage[size_t(i)] * 0.5f && (mGrab < 0 || distance < nearest))
			{
				mGrab = i;
				nearest = distance;
				mGrabX = dx;
				mGrabY = dy;
			}
		}
		return mGrab >= 0;
	}

	std::array<float, 2> TouchPlay::dragOffset(float x, float y) const
	{
		if (mGrab < 0)
			return {};
		const float centreX = std::clamp(x - mGrabX, mFor[2], mFor[2] + mFor[4]);
		const float centreY = std::clamp(y - mGrabY, mFor[3], mFor[3] + mFor[5]);
		return { (centreX - mPlace[size_t(mGrab)][0]) / mScale, (centreY - mPlace[size_t(mGrab)][1]) / mScale };
	}

	std::array<float, TouchPlay::ROWS> TouchPlay::depths(const platform::TouchControls& touch) const
	{
		std::array<float, ROWS> depth = {};
		if (!laidOut(touch))
			return depth;
		const auto held = [&](Control control) { return touch.getControl(control).mHeld ? 1.0f : 0.0f; };
		depth[0] = held(Fire);
		depth[1] = held(SwitchWeapon);
		depth[2] = held(Missile);
		depth[3] = held(SwitchMissile);
		depth[4] = held(Item);
		depth[5] = held(SwitchItem);
		// The stick's (y down; its dead zone already applied)
		const platform::TouchControl& stick = touch.getControl(Stick);
		depth[6] = std::max(-stick.mStickY, 0.0f);
		depth[7] = std::max(stick.mStickY, 0.0f);
		depth[8] = std::max(-stick.mStickX, 0.0f);
		depth[9] = std::max(stick.mStickX, 0.0f);
		return depth;
	}

	bool TouchPlay::pausePressed(const platform::TouchControls& touch) const
	{
		return laidOut(touch) && touch.getControl(Pause).mPressed;
	}

	void TouchPlay::addQuads(Layer2D& layer, const platform::TouchControls& touch, const ToLayer& toLayer) const
	{
		if (mFade <= 0.0f || !laidOut(touch))
			return;
		layer.setColor(1.0f, 1.0f, 1.0f, mFade * mCustom.mOpacity);
		const auto add = [&](HudTexture texture, float x, float y, float size)
		{
			// (the art's pixels top row first: the whole rectangle upright)
			layer.addQuad(texture, (x - size * 0.5f) * toLayer.mScaleX + toLayer.mOffsetX, (y - size * 0.5f) * toLayer.mScaleY + toLayer.mOffsetY,
				size * toLayer.mScaleX, size * toLayer.mScaleY, { 0.0f, 0.0f, 1.0f, 1.0f }, BlendMode::Alpha);
		};
		for (int i = 0; i < COUNT; ++i)
		{
			const platform::TouchControl& control = touch.getControl(i);
			add(touchArt(ART[size_t(i)], control.mHeld), control.mX, control.mY, mImage[size_t(i)]);
			if (i == Stick)
				add(touchArt(TouchArt::StickKnob, control.mHeld), control.mX + control.mHandleX, control.mY + control.mHandleY, mKnob);
		}
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
	}

}
