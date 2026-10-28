/*
*	Pizza Panic's dev panels (the dev mode's "Game" menu; -devopen=Files):
*
*	  Files		every data file (Maps/, Graphics/, TileSets/, Audio/, wordlist.txt, filtered by path) and a viewer for the
*				selected one: `.gfx` images (keyed pixels over a checkerboard, the frame table), maps (the layers drawn
*				from their tile sets, in file order, and the objects), effects and the music's tunes (played), the word
*				list (the texts by number)
*
*	The panel plays through the game's mixer and music player.
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <filesystem>

namespace hanahanu::dev
{
	class DevMode;
}
namespace hanahanu::platform
{
	class Window;
}
namespace hanatoka::audio
{
	class Mixer;
	class ModulePlayer;
}


namespace hanatoka::pizzapanic
{

	// `gameFolder`: the data set up in the user folder
	void addDevPanels(dev::DevMode& devMode, platform::Window& window, const std::filesystem::path& gameFolder,
		audio::Mixer& mixer, audio::ModulePlayer& music);

}
