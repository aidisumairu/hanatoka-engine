#include "airstrike/game/Intro.h"

#include <algorithm>


namespace hanatoka::airstrike
{

	namespace
	{
		// A share 0 … 1 as the alpha byte over a colour's rgb (0xAABBGGRR), × 255 truncated (_ftol)
		uint32 withAlpha(float share, uint32 rgb)
		{
			return (uint32(std::clamp(int(share * 255.0f), 0, 255)) << 24) | (rgb & 0xffffffu);
		}

		void fillScreen(Layer2D& layer, uint32 color, BlendMode blend)
		{
			layer.setAnchor(Anchor::Across);			// (Hanatoka's: the whole of a wider image)
			layer.addFill(0.0f, 0.0f, SCREEN_2D_WIDTH, SCREEN_2D_HEIGHT, color, blend);
			layer.setAnchor(Anchor::Centre);
		}

		// Story3's comic pieces (from introComic(16)) and where each group stands, blended by alpha
		struct Piece { int mIndex; int mX; int mY; };
		constexpr Piece STORY3_A[] = { { 20, 0, 162 }, { 21, 256, 162 }, { 22, 0, 418 }, { 23, 256, 418 } };
		constexpr Piece STORY3_B[] = { { 24, 190, 147 }, { 25, 446, 147 } };
		constexpr Piece STORY3_C[] = { { 26, 472, 100 }, { 27, 728, 100 }, { 28, 472, 356 }, { 29, 728, 356 } };
		constexpr Piece STORY3_D[] = { { 30, 264, 384 }, { 31, 520, 384 } };
		constexpr Piece STORY4_B[] = { { 40, 39, 120 }, { 41, 295, 120 } };

		template<size_t N>
		void drawPieces(Layer2D& layer, const Piece (&pieces)[N])
		{
			for (const Piece& piece : pieces)
				layer.addPicture(introComic(piece.mIndex), piece.mX, piece.mY, BlendMode::Alpha);
		}
	}

	void Intro::start(const std::vector<std::string>& intros, bool comic)
	{
		// 0x410530: the built-in page only by the name DivoGames (0x410b80); IntroPageImage's and the videos' aren't built
		mPages.clear();
		for (const std::string& intro : intros)
		{
			if (intro == "BuiltIn:DivoGames")
				mPages.push_back(Page::DivoGames);
		}
		mPages.push_back(Page::Hanatoka);			// Hanatoka's, after the developer's page
		if (comic)
			mPages.insert(mPages.end(), { Page::Story1, Page::Story2, Page::Story3, Page::Story4 });
		mPage = 0;
		mBegun = false;
	}

	void Intro::begin()
	{
		// The page's init: its clock (the DivoGames page from −0.5: 0x40ed10) and the speed 1 (0x410984)
		mClock = (page() == Page::DivoGames) ? -0.5f : 0.0f;
		mSpeed = 1.0f;
		mSplashEnd = splash::Splash::LENGTH;
	}

	void Intro::speedUp()
	{
		if (isRunning() && page() == Page::Hanatoka)
			mSplashEnd = std::min(mSplashEnd, mClock + splash::Splash::FADE);
		else
			mSpeed *= 4.0f;
	}

	bool Intro::over() const
	{
		// 0x40ed40: past 8; 0x40f000: from 7; 0x40f3f0: from 20; 0x410140: from 11
		switch (page())
		{
		case Page::DivoGames:	return mClock > 8.0f;
		case Page::Hanatoka:	return mClock >= mSplashEnd;
		case Page::Story1:
		case Page::Story2:		return mClock >= 7.0f;
		case Page::Story3:		return mClock >= 20.0f;
		case Page::Story4:		return mClock >= 11.0f;
		}
		return true;
	}

	bool Intro::frame(float seconds, Layer2D& layer)
	{
		if (!isRunning())
			return false;
		if (mBegun)
		{
			mClock += mSpeed * seconds;
			if (over())
			{
				++mPage;
				mBegun = false;
				if (!isRunning())
					return false;
			}
		}
		bool music = false;
		if (!mBegun)
		{
			begin();
			mBegun = true;
			music = page() == Page::Story1 || page() == Page::Hanatoka;	// (Story1, 0x40f1e0: BASS stopped, then the track; the splash: its jingle)
		}
		draw(layer);
		return music;
	}

	void Intro::draw(Layer2D& layer) const
	{
		switch (page())
		{
		case Page::DivoGames:	drawDivoGames(layer);	break;
		case Page::Hanatoka:	break;					// (the game draws the splash)
		case Page::Story1:		drawSimple(layer, 0, 0xffffffu, 0xffffffu);	break;	// (0x40f1e0: in and out white)
		case Page::Story2:		drawSimple(layer, 8, 0xffffffu, 0x000000u);	break;	// (0x40f280: in white, out black)
		case Page::Story3:		drawStory3(layer);		break;
		case Page::Story4:		drawStory4(layer);		break;
		}
	}

	void Intro::drawDivoGames(Layer2D& layer) const
	{
		// White; from 0 the logo's symbol (u 0.7 … 1) widening from the centre over 2 s, 104 wide at its end; from 2 the
		// lettering's two parts fading in by alpha over 2 s; from 7 white over it all, opaque at 8
		const float c = mClock;
		fillScreen(layer, 0xffffffffu, BlendMode::None);
		if (!(c > 0.0f))
			return;
		const float f = (c < 2.0f) ? c * 0.5f : 1.0f;
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		layer.addQuad(HudTexture::DivoGamesLogo, 400.0f - f * 52.0f, 166.0f, f * 104.0f, 268.0f, { 0.7f, 0.0f, 1.0f, 1.0f }, BlendMode::None);
		if (c < 2.0f)
			return;
		layer.setColor((c < 4.0f) ? withAlpha((c - 2.0f) * 0.5f, 0xffffffu) : 0xffffffffu, true);
		layer.addQuad(HudTexture::DivoGamesLogo, 322.0f, 180.0f, 164.0f, 52.0f, { 0.01f, 0.8f, 0.64f, 1.0f }, BlendMode::Alpha);
		layer.addQuad(HudTexture::DivoGamesLogo, 318.0f, 232.0f, 164.0f, 204.0f, { 0.01f, 0.0f, 0.64f, 0.8f }, BlendMode::Alpha);
		if (c > 7.0f)
			fillScreen(layer, withAlpha(c - 7.0f, 0xffffffu), BlendMode::Alpha);
	}

	void Intro::drawSimple(Layer2D& layer, int first, uint32 fadeIn, uint32 fadeOut) const
	{
		// Black; eight pieces at their own size, four columns 256 apart at y 150 and 406; fading in from `fadeIn` over 2 s,
		// out to `fadeOut` from 5 s to 7
		const float c = mClock;
		fillScreen(layer, 0xff000000u, BlendMode::None);
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		for (int i = 0; i < 8; ++i)
			layer.addPicture(introComic(first + i), (i % 4) * 256, 150 + (i / 4) * 256, BlendMode::None);
		if (c < 2.0f)
			fillScreen(layer, withAlpha((2.0f - c) * 0.5f, fadeIn), BlendMode::Alpha);
		else if (c >= 5.0f)
			fillScreen(layer, withAlpha((c - 5.0f) * 0.5f, fadeOut), BlendMode::Alpha);
	}

	void Intro::drawStory3(Layer2D& layer) const
	{
		// Black; the top row's four pieces sliding up from y 200 to 0 over the first 2 s as the black fades; then the
		// groups fading in over a second each, at 3, 5, 10 and 12 s, the earlier ones kept; black again from 18 s to 20
		const float c = mClock;
		fillScreen(layer, 0xff000000u, BlendMode::None);
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		const int top = (c < 2.0f) ? int((1.0f - c * 0.5f) * 200.0f) : 0;
		for (int i = 0; i < 4; ++i)
			layer.addPicture(introComic(16 + i), i * 256, top, BlendMode::None);
		if (c < 2.0f)
		{
			fillScreen(layer, withAlpha((2.0f - c) * 0.5f, 0), BlendMode::Alpha);
			return;
		}
		const auto group = [&](float from, const auto& pieces)
		{
			if (c < from)
				return false;
			if (c < from + 1.0f)
				layer.setColor(withAlpha(c - from, 0xffffffu), true);
			drawPieces(layer, pieces);
			return true;
		};
		if (group(3.0f, STORY3_A) && group(5.0f, STORY3_B) && group(10.0f, STORY3_C) && group(12.0f, STORY3_D) && c >= 18.0f)
			fillScreen(layer, withAlpha(1.0f - (20.0f - c) * 0.5f, 0), BlendMode::Alpha);
	}

	void Intro::drawStory4(Layer2D& layer) const
	{
		// Black; eight pieces at y 90 and 346, fading in from black over 2 s; two more fading in at 3 s; black again from
		// 9 s to 11
		const float c = mClock;
		fillScreen(layer, 0xff000000u, BlendMode::None);
		layer.setColor(1.0f, 1.0f, 1.0f, 1.0f);
		for (int i = 0; i < 8; ++i)
			layer.addPicture(introComic(32 + i), (i % 4) * 256, 90 + (i / 4) * 256, BlendMode::None);
		if (c < 2.0f)
		{
			fillScreen(layer, withAlpha((2.0f - c) * 0.5f, 0), BlendMode::Alpha);
			return;
		}
		if (c < 3.0f)
			return;
		if (c < 4.0f)
			layer.setColor(withAlpha(c - 3.0f, 0xffffffu), true);
		drawPieces(layer, STORY4_B);
		if (c >= 9.0f)
			fillScreen(layer, withAlpha(1.0f - (11.0f - c) * 0.5f, 0), BlendMode::Alpha);
	}

}
