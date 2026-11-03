/*
*	Pizza Panic's dev panels (the dev mode's "Game" menu; -devopen=Files):
*
*	  Files		every data file (Maps/, Graphics/, TileSets/, Audio/, wordlist.txt, filtered by path) and a viewer for the
*				selected one: `.gfx` images (keyed pixels over a checkerboard, the frame table), maps (the layers drawn
*				from their tile sets, in file order, and the objects), effects and the music's tunes (played), the word
*				list (the texts by number)
*
*	  Play		(Hanatoka's, for comparing with the original) any map started (as -map=), the cheats switched (also those the
*				game's P key keeps out), the map's state (ticks, camera, the player, score, coins, tips, customers) and its
*				objects (type, place, frame, shown, lists)
*
*	The Files panel plays through the game's mixer and music player.
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <filesystem>
#include <functional>
#include <string>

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

	class ObjectWorld;

	// `gameFolder`: the data set up in the user folder
	void addDevPanels(dev::DevMode& devMode, platform::Window& window, const std::filesystem::path& gameFolder,
		audio::Mixer& mixer, audio::ModulePlayer& music);
	// `startMap`: the game switches to that map next frame
	void addPlayPanel(dev::DevMode& devMode, ObjectWorld& world, const std::filesystem::path& gameFolder,
		std::function<void(const std::string&)> startMap);

}
