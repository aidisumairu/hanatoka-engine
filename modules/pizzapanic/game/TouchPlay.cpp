#include "pizzapanic/game/TouchPlay.h"
#include "pizzapanic/game/Objects.h"
#include "hanatoka/svg/Svg.h"

#include <algorithm>
#include <cmath>


namespace hanatoka::pizzapanic
{

	namespace
	{
		// preview_ingame.png's places (1708 × 961), in its pixels: the centre from the usable area's left (x > 0) or right
		// (x < 0) and its bottom; the art's square across (its canvas: the visible circle and its shadow), the hit radius
		// (the stick's: its travel) and how far past it a finger still lands
		constexpr float PREVIEW_HEIGHT = 961.0f;
		struct Place
		{
			float mX, mY, mImage, mRadius, mHitScale;
		};
		constexpr Place STICK { 200.0f, -201.0f, 293.0f, 72.0f, 1.6f };
		constexpr Place JUMP { -170.0f, -181.0f, 216.0f, 91.0f, 1.25f };
		constexpr float KNOB_IMAGE = 130.0f;
		// The pause under the pizzas, in the image's pixels: its circle across (its canvas 160 for the circle's 136)
		constexpr float PAUSE_CIRCLE = 34.0f;
		constexpr float PAUSE_IMAGE = PAUSE_CIRCLE * 160.0f / 136.0f;
		constexpr size_t BASE = 0, KNOB = 2, JUMP_ART = 4, PAUSE_ART = 6;		// + 1: pressed
	}

	void TouchPlay::layout(platform::TouchControls& touch, const Frame& frame)
	{
		const std::array<float, 12> layoutFor = { frame.mWidth, frame.mHeight, frame.mSafeX, frame.mSafeY, frame.mSafeWidth,
			frame.mSafeHeight, frame.mRectX, frame.mRectY, frame.mRectWidth, frame.mRectHeight, frame.mPauseX, frame.mPauseY };
		if (laidOut(touch) && layoutFor == mFor)
			return;
		mFor = layoutFor;
		mFrame = frame;
		touch.clear();
		// Inside both the safe area and the game's rectangle (only that is drawn over), in points
		const float density = std::max(frame.mDensity, 0.01f);
		const float left = std::max(frame.mSafeX, frame.mRectX / density);
		const float top = std::max(frame.mSafeY, frame.mRectY / density);
		const float right = std::min(frame.mSafeX + frame.mSafeWidth, (frame.mRectX + frame.mRectWidth) / density);
		const float bottom = std::min(frame.mSafeY + frame.mSafeHeight, (frame.mRectY + frame.mRectHeight) / density);
		// The preview's scale at the area's height, the stick's travel never under half the touch unit (48 dp)
		const float unit = platform::touchUnit(std::min(frame.mWidth, frame.mHeight), frame.mContentScale);
		const float scale = std::max((bottom - top) / PREVIEW_HEIGHT, unit * 0.5f / STICK.mRadius);
		for (const Place* place : { &STICK, &JUMP })
		{
			const float x = (place->mX > 0.0f) ? left + place->mX * scale : right + place->mX * scale;
			const float y = bottom + place->mY * scale;
			const int index = (place == &STICK) ? touch.addStick(x, y, place->mRadius * scale) : touch.addButton(x, y, place->mRadius * scale);
			touch.getControl(index).mHitScale = place->mHitScale;
			mImage[size_t(index)] = place->mImage * scale;
		}
		mKnob = KNOB_IMAGE * scale;
		// The pause under the pizzas' right end, its size the image's (the HUD's), its hit at least half the touch unit
		const float imageScale = (frame.mImageWidth > 0) ? frame.mRectWidth / float(frame.mImageWidth) / density : 1.0f;
		const float pauseX = (frame.mRectX / density) + (frame.mPauseX - PAUSE_CIRCLE * 0.5f) * imageScale;
		const float pauseY = (frame.mRectY / density) + (frame.mPauseY + 4.0f + PAUSE_CIRCLE * 0.5f) * imageScale;
		const int pause = touch.addButton(pauseX, pauseY, std::max(PAUSE_CIRCLE * 0.5f * imageScale, unit * 0.5f));
		touch.getControl(pause).mHitScale = 1.2f;
		mImage[size_t(pause)] = PAUSE_IMAGE * imageScale;
		for (int i = 0; i < touch.getCount(); ++i)
			touch.getControl(i).mEnabled = mShown;
	}

	void TouchPlay::update(platform::TouchControls& touch, bool shown)
	{
		mShown = shown;
		for (int i = 0; i < touch.getCount(); ++i)
			touch.getControl(i).mEnabled = shown;
	}

	uint32 TouchPlay::buttons(const platform::TouchControls& touch) const
	{
		if (!laidOut(touch) || !mShown)
			return 0;
		const platform::TouchControl& stick = touch.getControl(Stick);
		uint32 held = 0;
		if (stick.mHeld)
			held |= ((stick.mStickX < -0.4f) ? BUTTON_LEFT : 0) | ((stick.mStickX > 0.4f) ? BUTTON_RIGHT : 0)
				| ((stick.mStickY < -0.6f) ? BUTTON_UP : 0) | ((stick.mStickY > 0.6f) ? BUTTON_DOWN : 0);
		if (touch.getControl(Jump).mHeld)
			held |= BUTTON_SHIFT;
		return held;
	}

	bool TouchPlay::pausePressed(const platform::TouchControls& touch) const
	{
		return laidOut(touch) && mShown && touch.getControl(Pause).mPressed;
	}

	const TouchPlay::Picture& TouchPlay::picture(size_t art, int size)
	{
		Picture& picture = mPictures[art];
		if (picture.mSize != size)
		{
			picture.mSize = size;
			picture.mPixels = (art < mArt.size() && size > 0) ? rasterizeSvg(mArt[art], size, size) : std::vector<uint32>();
		}
		return picture;
	}

	void TouchPlay::blend(Framebuffer& overlay, const Picture& picture, float centreX, float centreY) const
	{
		if (picture.mPixels.size() != size_t(picture.mSize) * size_t(picture.mSize))
			return;
		const int x0 = int(std::lround(centreX - float(picture.mSize) * 0.5f));
		const int y0 = int(std::lround(centreY - float(picture.mSize) * 0.5f));
		for (int y = std::max(0, -y0); y < picture.mSize && y0 + y < overlay.getHeight(); ++y)
		{
			uint32* out = overlay.getRow(y0 + y);
			for (int x = std::max(0, -x0); x < picture.mSize && x0 + x < overlay.getWidth(); ++x)
			{
				const uint32 source = picture.mPixels[size_t(y) * size_t(picture.mSize) + size_t(x)];
				const float a = float(source >> 24) / 255.0f;
				if (a <= 0.0f)
					continue;
				// Straight alpha over straight alpha (the knob over the base)
				uint32& pixel = out[x0 + x];
				const float b = float(pixel >> 24) / 255.0f * (1.0f - a);
				const float total = a + b;
				const auto channel = [&](int shift)
				{
					const float value = (float((source >> shift) & 255) * a + float((pixel >> shift) & 255) * b) / total;
					return uint32(std::clamp(value + 0.5f, 0.0f, 255.0f)) << shift;
				};
				pixel = uint32(std::clamp(total * 255.0f + 0.5f, 0.0f, 255.0f)) << 24 | channel(16) | channel(8) | channel(0);
			}
		}
	}

	void TouchPlay::draw(const platform::TouchControls& touch, Framebuffer& overlay)
	{
		overlay.fill(0);
		if (!mShown || !laidOut(touch) || !hasArt())
			return;
		// Window points to the overlay's pixels
		const float density = std::max(mFrame.mDensity, 0.01f);
		const auto toX = [&](float x) { return x * density - mFrame.mRectX; };
		const auto toY = [&](float y) { return y * density - mFrame.mRectY; };
		const auto pixels = [&](float points) { return int(std::lround(points * density)); };
		const platform::TouchControl& stick = touch.getControl(Stick);
		blend(overlay, picture(BASE + (stick.mHeld ? 1 : 0), pixels(mImage[Stick])), toX(stick.mX), toY(stick.mY));
		blend(overlay, picture(KNOB + (stick.mHeld ? 1 : 0), pixels(mKnob)), toX(stick.mX + stick.mHandleX), toY(stick.mY + stick.mHandleY));
		const platform::TouchControl& jump = touch.getControl(Jump);
		blend(overlay, picture(JUMP_ART + (jump.mHeld ? 1 : 0), pixels(mImage[Jump])), toX(jump.mX), toY(jump.mY));
		const platform::TouchControl& pause = touch.getControl(Pause);
		blend(overlay, picture(PAUSE_ART + (pause.mHeld ? 1 : 0), pixels(mImage[Pause])), toX(pause.mX), toY(pause.mY));
	}

}
