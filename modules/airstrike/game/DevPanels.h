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
*	  Files		every loose file and archive entry (the archives' listing, filtered by path) and a viewer for the selected
*				one, by its magic, then its extension: models (textured, turned with the mouse), TGA images, level maps
*				(the heights and the objects), compiled scripts (disassembled), sounds and music (played), text, else hex
*
*	They only read the game's state (the Files panel plays through the game's mixer and music).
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

	class FileSystem;
	class ObjectTable;
	class Sound;
	class World;
	enum class EngineVersion;

	// `world` gives the running level's world (null between levels); `objects` names the level maps' objects
	void addDevPanels(dev::DevMode& devMode, platform::Window& window, std::function<World*()> world, Sound& sound, FileSystem& files,
		const ObjectTable& objects, EngineVersion version);

}
