/*
*	The AirStrike games' dev panels (the dev mode's "Game" menu; -devopen=Renderer,World,Entities):
*
*	  Renderer	the 3D renderer's last frame (draws, vertices, indices, texture uploads, pipelines made) and totals
*				(textures alive, pipelines or state objects made, how many mid-frame), with a history of draws and uploads
*	  World		the level and its clocks, the entities by state, script steps a frame, particles, skid marks, lights,
*				beams, sound slots, the level's flags, the warnings so far, and each player's record
*	  Entities	the entity list (filtered by name and state) and the selected one's fields, flags, script thread,
*				path, attachments and screen rectangle (player 1's helicopter until another is picked); held by its script
*				block, so a removed one shows as gone
*
*	They only read the game's state.
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <functional>

namespace hanahanu::dev
{
	class DevMode;
}
namespace hanahanu::platform
{
	class Window;
}


namespace hanatoka::airstrike
{

	class Sound;
	class World;

	// `world` gives the running level's world (null between levels)
	void addDevPanels(dev::DevMode& devMode, platform::Window& window, std::function<World*()> world, const Sound& sound);

}
