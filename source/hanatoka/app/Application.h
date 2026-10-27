/*
*	The application a game's executable runs (Hanatoka's own; the platform layer is Hanuka's, a copy that drifts):
*	start-up (SDL, the user data folder, the log, the settings, the window, input, audio, the dev mode), the first start
*	(the game data setup, GameFolder.h: the installed game's folder or a zip of it, chosen in a dialog or dropped on the
*	window, copied into the user data folder once; later starts check that copy), then the main loop: events, one game
*	frame with the time since the last one, the image presented, the dev UI over it. No engine menus: the options are
*	the game's own (docs/design.md).
*
*	Command line:
*		-dev                  dev mode for this run (or the "DevMode" setting; in every build, off by default)
*		-devopen=<names>      dev windows to open ("Performance,Log")
*		-renderer=<name>      software, opengl-software, opengl or vulkan for this run (3D on opengl only)
*		-setup=<path>         the game data set up (again) from this game folder or zip, then the game (no dialogs)
*		-frames=<n>           quit after n frames (smoke tests)
*		-windowshot=<file>    with -frames: the window as a PNG after the last frame (checks)
*		-portable             the user data in a `user` folder next to the executable
*		-version              prints the version and quits
*	Always: F11 / Alt+Enter fullscreen.
*/

#pragma once

#include "hanatoka/app/CommandLine.h"
#include "hanatoka/app/Game.h"
#include "hanatoka/app/Settings.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Framebuffer.h"
#include "hanahanu/dev/DevMode.h"
#include "hanahanu/platform/AudioOutput.h"
#include "hanahanu/platform/FileDialog.h"
#include "hanahanu/platform/Input.h"
#include "hanahanu/platform/Touch.h"
#include "hanahanu/platform/Window.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

union SDL_Event;


namespace hanatoka::app
{

	class Application
	{
	public:
		explicit Application(Game& game) : mGame(game) {}

		int run(int argc, char* argv[]);

		platform::Window& getWindow()						{ return mWindow; }
		const CommandLine& getCommandLine() const			{ return mCommandLine; }	// the game reads its own options
		const Settings& getSettings() const					{ return mSettings; }
		Settings& getSettings()								{ return mSettings; }
		void saveSettings();
		const std::filesystem::path& getUserDataPath() const	{ return mUserDataPath; }
		dev::DevMode* getDevMode()							{ return mDevMode.get(); }
		void requestQuit()									{ mQuit = true; }
		void setFrameRate(int rate);			// the cap (0 unlocked); -framestep keeps running flat out
		int getFrameRate() const							{ return mFrameRate; }
		// Switches the renderer after this frame (kept in the settings); the game sees a renderer of a new generation
		// (platform::gpu::getGeneration) at the next, and the SDL window may be a new one
		void requestRenderer(platform::gpu::BackendType type)	{ mRendererRequest = type; }

	private:
		bool startup();
		void shutdown();
		void handleEvent(const SDL_Event& event);
		// Before the game started: the data set up before, -setup's source, else the player asked; true once the game runs
		bool prepareGame();
		void askForGame();						// a folder or a zip, then its dialog
		bool setUpFrom(const std::filesystem::path& source, bool interactive);	// the setup, then the game
		bool startGame(const GameVersion* version);
		void runPass(double seconds);
		void waitForFramePeriod();				// until the next frame's start under the frame rate cap (timed: mParts)

	private:
		Game& mGame;
		GameInfo mInfo;
		CommandLine mCommandLine;
		Settings mSettings;
		std::filesystem::path mUserDataPath;
		platform::Window mWindow;
		platform::Input mInput;
		platform::TouchControls mTouch;			// the game's on-screen controls (its layout; FrameContext::mTouch)
		platform::AudioOutput mAudio;
		platform::FileDialog mDialog;
		std::unique_ptr<dev::DevMode> mDevMode;
		std::vector<GameVersion> mVersions;
		bool mDataChecked = false;					// the set-up data or -setup tried (once)
		bool mGameStarted = false;
		bool mQuit = false;
		bool mFailed = false;						// exit code 1: -setup or the game's start-up failed
		int64 mFrameLimit = -1;
		std::string mWindowShot;						// -windowshot=FILE: the window as PNG after the last of -frames
		std::optional<platform::gpu::BackendType> mRendererRequest;	// requestRenderer's, switched between two passes
		int mFrameRate = 60;						// the cap in use (Settings::mFrameRate or -framerate); 0: unlocked
		uint64 mFramePeriodNs = 0;					// its period; 0: unlocked
		uint64 mNextFrameNs = 0;					// when the next frame may start
		double mFrameStep = 0.0;					// -framestep=SECONDS: every pass that long, no live input (reproducible checks); 0: real time
		uint64 mFrameNumber = 0;
		Framebuffer mImage;
		std::vector<int16> mAudioSamples;
		dev::PassParts mParts;						// this pass's, for the dev mode's frame times
	};

	// The whole program: Application(game).run(argc, argv)
	int run(int argc, char* argv[], Game& game);

}
