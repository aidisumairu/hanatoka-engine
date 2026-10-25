#include "framework/Test.h"

#include "airstrike/formats/GameSettings.h"
#include "airstrike/game/Intro.h"

#include <algorithm>
#include <cmath>


using namespace hanatoka::airstrike;

HANATOKA_TEST(game_settings_reads_info_and_intros_without_comments)
{
	// As the games' files: an ImageTemp in the intros (not an intro), a commented-out Image
	const GameSettings settings = parseGameSettings(R"(<?xml version="1.0" encoding="windows-1251"?>
<Settings>
  <Info version="v 2.51" copyright="Copyright 2003-2007 DivoGames" />
  <Intros>
<!-- to add additional logo just change tag ImageTemp to Image: <Image name="x.tga"/> -->
    <ImageTemp name="Gfx\logo.tga">
    <BackColor r="255" g="0" b="255" />
    </ImageTemp>
    <BuiltIn name="DivoGames" />
  </Intros>
</Settings>)");
	HANATOKA_CHECK_EQUAL(settings.mVersion, std::string("v 2.51"));
	HANATOKA_CHECK_EQUAL(settings.mCopyright, std::string("Copyright 2003-2007 DivoGames"));
	HANATOKA_CHECK_EQUAL(settings.mIntros.size(), size_t(1));
	HANATOKA_CHECK_EQUAL(settings.mIntros[0], std::string("BuiltIn:DivoGames"));
	HANATOKA_CHECK(parseGameSettings("<Settings/>").mVersion.empty());
}

HANATOKA_TEST(intro_runs_its_pages_and_speeds_up)
{
	// The DivoGames page (from −0.5, over past 8) then the comic's four (7, 7, 20, 11 s); a key speeds a page × 4
	Intro intro;
	intro.start({ "Image:x.tga", "BuiltIn:DivoGames" }, true);
	Layer2D layer;
	HANATOKA_CHECK(!intro.frame(0.1f, layer));			// (the page's first frame: its clock unmoved)
	HANATOKA_CHECK(intro.page() == Intro::Page::DivoGames);
	HANATOKA_CHECK_EQUAL(intro.clock(), -0.5f);
	bool music = false;
	for (int i = 0; i < 86 && !music; ++i)
	{
		layer.clear();
		music = intro.frame(0.1f, layer);
	}
	HANATOKA_CHECK(music);							// Hanatoka's splash next, its start its jingle
	HANATOKA_CHECK(intro.page() == Intro::Page::Hanatoka);
	HANATOKA_CHECK(layer.quads().empty());			// (the game draws it)
	HANATOKA_CHECK_EQUAL(intro.splashEnd(), 4.5f);
	intro.frame(0.1f, layer);
	intro.speedUp();								// a press: its fade out from here
	HANATOKA_CHECK(std::abs(intro.splashEnd() - 0.6f) < 1e-5f);
	music = false;
	for (int i = 0; i < 7 && !music; ++i)
	{
		layer.clear();
		music = intro.frame(0.1f, layer);
	}
	HANATOKA_CHECK(music);							// Story1's start plays its track
	HANATOKA_CHECK(intro.page() == Intro::Page::Story1);
	// The pieces at their own size on black, eight of them, then the fade from white
	HANATOKA_CHECK(std::count_if(layer.quads().begin(), layer.quads().end(), [](const Quad2D& q) { return q.mTextureSize; }) == 8);
	intro.speedUp();
	for (int i = 0; i < 18; ++i)
		intro.frame(0.1f, layer);
	HANATOKA_CHECK(intro.page() == Intro::Page::Story2);	// 7 s at × 4: within 1.8 s
	intro.stop();
	HANATOKA_CHECK(!intro.isRunning());

	Intro none;										// no developer's page, no comic: the splash alone
	none.start({}, false);
	HANATOKA_CHECK(none.isRunning() && none.page() == Intro::Page::Hanatoka);
	none.stop();
	HANATOKA_CHECK(!none.isRunning());
}
