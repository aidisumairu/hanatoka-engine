/*
*	The sequels' and AirStrike 3D's rebuild's `data\Settings.xml` (Settings_Load / 0x41e130 in AirStrike 3D II;
*	docs/formats/settings-xml.md): what Hanatoka uses of it, the Info line the main menu shows and the intros.
*
*	  GameSettings settings = parseGameSettings(text);
*	  menus.setInfoText({ settings.mVersion }, { settings.mCopyright });
*/

#pragma once

#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	struct GameSettings
	{
		std::string mVersion;				// <Info version="v 2.51" ...>
		std::string mCopyright;				// <Info copyright="Copyright 2003-2007 DivoGames">
		std::vector<std::string> mIntros;	// <Intros>' entries in order: "BuiltIn:DivoGames", "Image:Gfx\logo.tga", "Video:..."
	};

	// Shortcut: the tags and attributes the reader needs, found in the text without comments (not a whole XML parser);
	// what's missing stays empty
	GameSettings parseGameSettings(std::string_view text);

}
