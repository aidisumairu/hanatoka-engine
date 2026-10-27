/*
*	The interface a game implements; the Application calls it.
*
*	Start-up (with the game's data set up from the player's copy, its version identified), one call per frame with the time since the last
*	one (PC games step by the frame time; the AirStrike games cap it at 100 ms themselves), shutdown. The game draws its
*	image and appends its sound each frame; its options and enhancements are its own menus (docs/design.md), kept in
*	the settings' "Game" and "Enhancements" sections.
*/

#pragma once

#include "hanatoka/app/GameFolder.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Framebuffer.h"
#include "hanahanu/platform/Input.h"
#include "hanahanu/platform/Touch.h"
#include "hanatoka/gpu/Renderer.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>


namespace hanatoka::app
{

	class Application;

	struct GameInfo
	{
		std::string mName;				// shown to players, e.g. "AirStrike 3D II"
		std::string mOrganization;		// user data folder: <platform folder>/<organization>/<folder name>
		std::string mFolderName;		// short, file-system safe, e.g. "airstrike3d-ii"
		std::string mVersion;
		int mImageWidth = 1024;			// the image the game draws at first (it can resize it)
		int mImageHeight = 768;
	};

	struct FrameContext
	{
		uint64 mFrameNumber = 0;					// frames run since start, from 0
		double mSeconds = 0.0;						// since the last frame (dev mode's speed applied)
		const platform::Input* mInput = nullptr;	// null while the dev UI has the keyboard
		// The on-screen touch controls, in window coordinates: the game adds its layout and enables what it shows (fingers
		// routed by the application; the fingers on no control its free events; the mouse SDL makes from a finger left out)
		platform::TouchControls* mTouch = nullptr;
		Framebuffer* mImage = nullptr;				// the game draws its image (kept between frames)
		// Or draws it in 3D (hanatoka/gpu/Renderer.h): null where the backend has no renderer. Its textures are gone
		// when the generation changes (the backend switched: platform::gpu::getGeneration)
		gpu::Renderer* mRenderer = nullptr;
		std::vector<int16>* mAudio = nullptr;		// the game appends interleaved stereo samples
		int mAudioSampleRate = 48000;				// ... at this rate (also when audio output is off)
		// Set by the game, for the dev mode's frame times: its drawing and its audio mixing within runFrame, in ms (the
		// rest of runFrame counts as its update)
		double mRenderMs = 0.0;
		double mAudioMs = 0.0;
	};

	class Game
	{
	public:
		virtual ~Game() = default;

		virtual GameInfo getInfo() const = 0;

		// The versions the game runs, identified by their files' SHA-1; empty: the game needs no game data
		virtual std::vector<GameVersion> getSupportedVersions() const	{ return {}; }

		// The executable the setup takes the game's own data from (its path in the game folder and SHA-1; empty path:
		// none), and that data as dataexe.bin's entries (null: it couldn't be read)
		virtual GameFile getExecutable() const							{ return {}; }
		virtual std::optional<ExecutableData> readExecutableData(std::vector<uint8> executable) const	{ (void)executable; return ExecutableData(); }

		// After the platform start-up and the game data's setup or check (GameFolder.h): gameFolder is the copy in the
		// user folder (<user data>/data: the game's data folder and dataexe.bin; version null without supported
		// versions); false ends the program with exit code 1 (the game logs why). Dev panels are registered here
		// (Application::getDevMode(), null without dev mode)
		virtual bool startup(Application& application, const std::filesystem::path& gameFolder, const GameVersion* version) = 0;
		virtual void shutdown(Application& application)					{ (void)application; }

		virtual void runFrame(FrameContext& context) = 0;
	};

}
