/*
*	The intros before the main menu (AirStrike 3D II's 0x410530 / 0x410850; docs/game/intro.md): Settings.xml's
*	built-in DivoGames page, then (AirStrike 3D II) the four comic pages, IntroPageStory1 … 4. Each page has its own
*	clock, from its start, run at a speed of 1, × 4 by each key or click; a page over, the next; the last over, the
*	menus. Drawn as 2D records on the menus' layer.
*
*	  Intro intro;
*	  intro.start(settings.mIntros, true);
*	  while (intro.isRunning()) { intro.frame(seconds, layer); ... }	// any key: intro.speedUp()
*/

#pragma once

#include "airstrike/game/Hud.h"
#include "hanatoka/splash/Splash.h"

#include <string>
#include <vector>


namespace hanatoka::airstrike
{

	class Intro
	{
	public:
		enum class Page { DivoGames, Hanatoka, Story1, Story2, Story3, Story4 };

		// The pages: each BuiltIn:DivoGames entry its page (Image and Video entries not built: none of the games' files
		// has one), Hanatoka's splash, then the comic's four
		void start(const std::vector<std::string>& intros, bool comic);
		bool isRunning() const							{ return mPage < mPages.size(); }
		void speedUp();									// 0x4110f0 / 0x416041
		void stop()										{ mPage = mPages.size(); }
		// The frame (0x410850): the clock on, the next page when it's over, then the page's records. True on the frame
		// a page starts that plays its own music (Story1: music\track02.mo3, musicPath)
		bool frame(float seconds, Layer2D& layer);
		static constexpr const char* STORY_MUSIC = "music\\track02.mo3";

		Page page() const								{ return mPages[mPage]; }
		float clock() const								{ return mClock; }
		float splashEnd() const							{ return mSplashEnd; }	// the splash's end on its clock

	private:
		void begin();
		bool over() const;
		void draw(Layer2D& layer) const;
		void drawDivoGames(Layer2D& layer) const;		// 0x40ed60
		void drawSimple(Layer2D& layer, int first, uint32 fadeIn, uint32 fadeOut) const;	// 0x40f020
		void drawStory3(Layer2D& layer) const;			// 0x40f410
		void drawStory4(Layer2D& layer) const;			// 0x410160

	private:
		std::vector<Page> mPages;
		size_t mPage = 0;
		bool mBegun = false;							// the page's start done (its first frame drawn at clock 0 or −0.5)
		float mClock = 0.0f;
		float mSpeed = 1.0f;
		float mSplashEnd = splash::Splash::LENGTH;
	};

}
