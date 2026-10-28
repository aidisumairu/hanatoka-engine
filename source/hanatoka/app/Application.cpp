#include "hanatoka/app/Application.h"

#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/ImageFile.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/platform/Platform.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <span>


namespace hanatoka::embedded
{
	std::span<const uint8_t> hanatokaIcon();			// assets/hanatoka.png
}

namespace hanatoka::app
{

	namespace
	{
		constexpr double MAX_PASS_SECONDS = 0.25;		// a stall (debugger, window drag) isn't handed to the game whole
		constexpr double STEP_SECONDS = 1.0 / 60.0;		// dev mode's single step (F10)
	}

	int run(int argc, char* argv[], Game& game)
	{
		Application application(game);
		return application.run(argc, argv);
	}

	int Application::run(int argc, char* argv[])
	{
		mCommandLine = CommandLine(argc, argv);
		mInfo = mGame.getInfo();
		if (mCommandLine.has("version"))
		{
			platform::attachParentConsole();
			std::printf("%s %s (Hanatoka Engine %s)\n", mInfo.mName.c_str(), mInfo.mVersion.c_str(), HANATOKA_VERSION_STRING);
			return 0;
		}
		if (!startup())
		{
			shutdown();
			return 1;
		}

		uint64 last = SDL_GetTicksNS();
		while (!mQuit)
		{
			mParts = {};
			const uint64 eventsStart = SDL_GetTicksNS();
			SDL_Event event;
			while (SDL_PollEvent(&event))
				handleEvent(event);
			mParts.mEventsMs = double(SDL_GetTicksNS() - eventsStart) / 1e6;
			const uint64 now = SDL_GetTicksNS();
			const double seconds = (mFrameStep > 0.0) ? mFrameStep : std::min(double(now - last) / 1e9, MAX_PASS_SECONDS);
			last = now;
			if (!mGameStarted && !prepareGame())
			{
				mWindow.drawGame();			// the empty window while the folder dialog is open
				mWindow.present();
				SDL_Delay(10);
				continue;
			}
			runPass(seconds);
			waitForFramePeriod();
			if (mDevMode)
				mDevMode->finishPass(mParts);
			if (mFrameLimit >= 0 && mFrameNumber >= uint64(mFrameLimit))
				mQuit = true;
		}

		if (mGameStarted)
			mGame.shutdown(*this);
		shutdown();
		return mFailed ? 1 : 0;
	}

	bool Application::startup()
	{
		platform::attachParentConsole();
		if (!platform::initialize())
			return false;

		// Portable mode (user, 2026-10-28): a `user` folder next to the executable, when there, is the user folder (its own
		// setup: the game data asked for into it even when the per-user folder has some); else the per-user folder
		const std::filesystem::path portableFolder = platform::getBasePath() / "user";
		std::error_code error;
		const bool portable = platform::supportsPortableMode() && std::filesystem::is_directory(portableFolder, error);
		mUserDataPath = portable ? portableFolder : platform::getUserDataPath(mInfo.mOrganization, mInfo.mFolderName);
		if (!mUserDataPath.empty())
		{
			std::filesystem::create_directories(mUserDataPath);
			log::openFile(mUserDataPath / "log.txt");
		}
		HANAHANU_LOG_INFO("{} {} on Hanatoka Engine {}, {} (SDL {})", mInfo.mName, mInfo.mVersion, HANATOKA_VERSION_STRING,
			platform::getPlatformName(), platform::getSdlVersion());
		HANAHANU_LOG_INFO("User folder: {}{}", platform::pathToUtf8(mUserDataPath), portable ? " (portable: next to the executable)" : "");
		if (!mUserDataPath.empty())
			mSettings.load(mUserDataPath / "settings.json");

		platform::WindowConfig config;
		config.mTitle = mInfo.mName;
		config.mWidth = mSettings.mWindowWidth;
		config.mHeight = mSettings.mWindowHeight;
		config.mFullscreen = mSettings.mFullscreen;
		config.mVSync = mSettings.mVSync;
		config.mBackend = mSettings.mRenderer;
#ifndef _WIN32
		config.mIconPng = embedded::hanatokaIcon();		// (Windows: SDL takes the executable's, hanatoka_add_icon)
#endif
		if (const std::optional<std::string> renderer = mCommandLine.getString("renderer"))
		{
			if (const std::optional<platform::gpu::BackendType> type = platform::gpu::findBackend(*renderer))
				config.mBackend = *type;
			else
				HANAHANU_LOG_WARNING("Unknown renderer '{}' (software, opengl-software, opengl, vulkan, d3d11, d3d12)", *renderer);
		}
		gpu::setRendererCacheFolder(mUserDataPath);
		mWindow.setExtensionFactory(gpu::createRenderer);		// the 3D renderer on every backend that has one
		if (!mWindow.create(config))
		{
			platform::showErrorMessage(mInfo.mName, "The window couldn't be created (see log.txt).");
			return false;
		}
		mWindow.setPresentation(mSettings.mPresentation);
		mInput.start();
		if (mSettings.mAudio.mEnabled && mAudio.open(mSettings.mAudio.mSampleRate, mSettings.mAudio.mLatencyMs))
			mAudio.setVolume(mSettings.mAudio.mVolume);

		if (mSettings.mDevMode || mCommandLine.has("dev"))
		{
			dev::DevContext context;
			context.mWindow = &mWindow;
			context.mInput = &mInput;
			context.mAudio = mAudio.isOpen() ? &mAudio : nullptr;
			context.mOnRendererRequested = [this](platform::gpu::BackendType type) { mWindow.setBackend(type); };
			context.mFrameRates = { 60, 120, 144, 180, 240, 0 };
			context.mGetFrameRate = [this]() { return mFrameRate; };
			context.mOnFrameRateRequested = [this](int rate) { setFrameRate(rate); mSettings.mFrameRate = rate; };	// (kept as the player's)
			mDevMode = std::make_unique<dev::DevMode>();
			if (!mDevMode->initialize(context, mUserDataPath))
				mDevMode.reset();
			else if (const std::optional<std::string> names = mCommandLine.getString("devopen"))
				mDevMode->openWindows(*names);
		}

		mFrameLimit = mCommandLine.getInt("frames", -1);
		mWindowShot = mCommandLine.getString("windowshot").value_or("");
		if (const std::optional<std::string> step = mCommandLine.getString("framestep"))
		{
			mFrameStep = std::atof(step->c_str());
			if (!(mFrameStep > 0.0 && mFrameStep <= MAX_PASS_SECONDS))
			{
				HANAHANU_LOG_WARNING("-framestep=SECONDS: '{}'? (above 0, at most {})", *step, MAX_PASS_SECONDS);
				mFrameStep = 0.0;
			}
		}
		int frameRate = mSettings.mFrameRate;
		if (const std::optional<std::string> rate = mCommandLine.getString("framerate"))
		{
			const int value = (*rate == "unlocked") ? 0 : std::atoi(rate->c_str());
			if (validFrameRate(value))
				frameRate = value;
			else
				HANAHANU_LOG_WARNING("-framerate: '{}'? (60, 120, 144, 180, 240 or unlocked)", *rate);
		}
		setFrameRate(frameRate);
		mVersions = mGame.getSupportedVersions();
		mImage.resize(mInfo.mImageWidth, mInfo.mImageHeight);
		return true;
	}

	void Application::shutdown()
	{
		if (mWindow.getSdlWindow() != nullptr && !mWindow.isFullscreen())
			mWindow.getWindowedSize(mSettings.mWindowWidth, mSettings.mWindowHeight);
		saveSettings();
		if (mDevMode)
		{
			mDevMode->shutdown();
			mDevMode.reset();
		}
		mAudio.close();
		mInput.stop();
		mWindow.destroy();
		platform::shutdown();
		log::closeFile();
	}

	void Application::saveSettings()
	{
		if (mUserDataPath.empty())
			return;
		mSettings.mFullscreen = mWindow.isFullscreen();
		mSettings.mVSync = mWindow.getVSync();
		mSettings.mRenderer = mRendererRequest.value_or(mWindow.getBackendType());
		mSettings.mPresentation = mWindow.getPresentation();
		mSettings.save(mUserDataPath / "settings.json");
	}

	void Application::handleEvent(const SDL_Event& event)
	{
		if (event.type == SDL_EVENT_QUIT)
		{
			mQuit = true;
			return;
		}
		mWindow.handleEvent(event);
		if (mDevMode && mDevMode->processEvent(event))
			return;
		if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat
			&& (event.key.scancode == SDL_SCANCODE_F11 || (event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT))))
		{
			mWindow.toggleFullscreen();
			return;
		}
		if (event.type == SDL_EVENT_DROP_FILE && !mGameStarted && !mVersions.empty() && nullptr != event.drop.data)
			setUpFrom(platform::pathFromUtf8(event.drop.data), true);
		// The touch controls take their fingers, the rest are their free events (the game's menus); the mouse SDL makes
		// from fingers stays out of the game's input (the dev UI above still reads it; a release passes, so no button
		// stays down)
		int width = 0, height = 0;
		SDL_GetWindowSize(mWindow.getSdlWindow(), &width, &height);
		mTouch.handleEvent(event, float(width), float(height));
		const bool touchMouse = (event.type == SDL_EVENT_MOUSE_MOTION && event.motion.which == SDL_TOUCH_MOUSEID)
			|| (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.which == SDL_TOUCH_MOUSEID);
		if (touchMouse)
			return;
		mInput.handleEvent(event);
	}

	bool Application::prepareGame()
	{
		if (mVersions.empty())
			return startGame(nullptr);
		if (!mDataChecked)
		{
			mDataChecked = true;
			if (const std::optional<std::string> source = mCommandLine.getString("setup"))
			{
				if (!setUpFrom(platform::pathFromUtf8(*source), false))
					mQuit = mFailed = true;		// a test run's source that isn't the game: no dialog
				return mGameStarted;
			}
			std::string problem;
			if (const GameVersion* version = checkGameData(mUserDataPath / "data", mVersions, problem))
				return startGame(version);
			HANAHANU_LOG_INFO("The game data isn't set up ({}): asking for the game", problem);
		}
		if (std::optional<std::filesystem::path> chosen = mDialog.takeResult())
			setUpFrom(*chosen, true);
		if (!mGameStarted && !mQuit && !mDialog.isOpen())
			askForGame();
		return mGameStarted;
	}

	void Application::askForGame()
	{
		// (SDL's dialogs pick a folder or a file, not either; Android's has no folder dialog: a zip of the game only)
#if defined(__ANDROID__)
		const SDL_MessageBoxButtonData buttons[] = {
			{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 2, "Zip file..." },
			{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit" } };
		const std::string message = "Hanatoka plays " + mInfo.mName + " from a copy of the game's data in its own folder, made "
			"once from your installed game.\n\nCopy a zip file of the game's installation folder to this device, then choose it.";
#else
		const SDL_MessageBoxButtonData buttons[] = {
			{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Game folder..." },
			{ 0, 2, "Zip file..." },
			{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit" } };
		const std::string message = "Hanatoka plays " + mInfo.mName + " from a copy of the game's data in its own folder, made "
			"once from your installed game.\n\nChoose the folder the game is installed in, or a zip file of it.";
#endif
		const SDL_MessageBoxData box = { SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT, mWindow.getSdlWindow(),
			mInfo.mName.c_str(), message.c_str(), int(std::size(buttons)), buttons, nullptr };
		int choice = 0;
		if (!SDL_ShowMessageBox(&box, &choice) || choice <= 0)
		{
			mQuit = true;
			return;
		}
		SDL_SetWindowTitle(mWindow.getSdlWindow(), ("Choose the " + mInfo.mName + ((choice == 1) ? " folder" : " zip file")).c_str());
		if (choice == 1)
			mDialog.openFolder(mWindow);
		else
			mDialog.open(mWindow, { { mInfo.mName + " (zip)", "zip" } });
	}

	bool Application::setUpFrom(const std::filesystem::path& source, bool interactive)
	{
		if (mGameStarted)
			return true;
#if defined(__ANDROID__)
		// Android's file dialog gives a content:// URI, which only SDL's streams open: the zip copied into the user folder first
		if (const std::string uri = platform::pathToUtf8(source); uri.starts_with("content://"))
		{
			const std::filesystem::path copy = mUserDataPath / "picked.zip";
			bool done = SDL_CopyFile(uri.c_str(), platform::pathToUtf8(copy).c_str());
			if (!done)
			{
				HANAHANU_LOG_WARNING("The chosen file couldn't be read: {}", SDL_GetError());
				if (interactive)
					platform::showErrorMessage(mInfo.mName, "The chosen file couldn't be read.");
			}
			else
				done = setUpFrom(copy, interactive);
			std::error_code ignored;
			std::filesystem::remove(copy, ignored);
			return done;
		}
#endif
		GameDataSetup setup;
		setup.mSource = source;
		setup.mUserData = mUserDataPath;
		setup.mGameName = mInfo.mName;
		setup.mHanatokaVersion = HANATOKA_VERSION_STRING;
		setup.mVersions = &mVersions;
		setup.mExecutable = mGame.getExecutable();
		setup.mReadExecutable = [this](std::vector<uint8> bytes) { return mGame.readExecutableData(std::move(bytes)); };
		setup.mProgress = [this](size_t done, size_t total)
		{
			SDL_SetWindowTitle(mWindow.getSdlWindow(), std::format("{}: setting up the game's data, {} / {} files", mInfo.mName,
				done, total).c_str());
			SDL_PumpEvents();			// (the window stays responsive; its events wait for the loop)
		};
		SDL_SetWindowTitle(mWindow.getSdlWindow(), (mInfo.mName + ": reading the game").c_str());
		std::string error;
		const GameVersion* version = app::setUpGameData(setup, error);
		SDL_SetWindowTitle(mWindow.getSdlWindow(), mInfo.mName.c_str());
		if (nullptr == version)
		{
			HANAHANU_LOG_WARNING("The game data couldn't be set up from {}: {}", platform::pathToUtf8(source), error);
			if (interactive)
				platform::showErrorMessage(mInfo.mName, error);
			return false;
		}
		return startGame(version);
	}

	bool Application::startGame(const GameVersion* version)
	{
		SDL_SetWindowTitle(mWindow.getSdlWindow(), mInfo.mName.c_str());
		const std::filesystem::path data = (nullptr != version) ? mUserDataPath / "data" : std::filesystem::path();
		if (!mGame.startup(*this, data, version))
		{
			mQuit = mFailed = true;
			return false;
		}
		mGameStarted = true;
		for (const std::string& option : mCommandLine.getUnusedOptions())		// (after the game read its own)
			HANAHANU_LOG_WARNING("Unknown option -{}", option);
		return true;
	}

	void Application::setFrameRate(int rate)
	{
		mFrameRate = rate;
		mFramePeriodNs = (rate > 0 && mFrameStep <= 0.0) ? 1'000'000'000ull / uint64(rate) : 0;		// (-framestep runs flat out)
		mWindow.setFrameRate((rate > 0) ? rate : 240);		// Android's display at the cap (unlocked: the fastest offered)
	}

	void Application::waitForFramePeriod()
	{
		if (mFramePeriodNs == 0)
			return;
		// Frame starts on a grid of the period; a late frame (or V-Sync below the cap) starts a new grid instead of rushing
		const uint64 now = SDL_GetTicksNS();
		mNextFrameNs = (mNextFrameNs + mFramePeriodNs > now) ? mNextFrameNs + mFramePeriodNs : now;
		if (mNextFrameNs > now)
		{
			SDL_DelayPrecise(mNextFrameNs - now);
			mParts.mCapMs = double(SDL_GetTicksNS() - now) / 1e6;
		}
	}

	void Application::runPass(double seconds)
	{
		double gameSeconds = seconds;
		int framesRun = 1;
		if (mDevMode)
		{
			dev::TimeControl& time = mDevMode->getTimeControl();
			gameSeconds = seconds * time.getSpeed();
			if (time.mPaused)
			{
				framesRun = (time.mStepFrames > 0) ? 1 : 0;
				time.mStepFrames = std::max(time.mStepFrames - 1, 0);
				gameSeconds = STEP_SECONDS;
			}
		}

		const uint64 start = SDL_GetTicksNS();
		if (framesRun > 0)
		{
			FrameContext context;
			context.mFrameNumber = mFrameNumber;
			context.mSeconds = gameSeconds;
			// (-framestep runs are checks: the player's live input left out so two runs match)
			context.mInput = (mFrameStep > 0.0 || (mDevMode && mDevMode->wantsKeyboard())) ? nullptr : &mInput;
			context.mTouch = (nullptr != context.mInput) ? &mTouch : nullptr;
			context.mImage = &mImage;
			context.mRenderer = gpu::getRenderer(mWindow.getBackend());
			mAudioSamples.clear();
			context.mAudio = &mAudioSamples;
			context.mAudioSampleRate = mAudio.isOpen() ? mAudio.getSampleRate() : mSettings.mAudio.mSampleRate;
			mGame.runFrame(context);
			++mFrameNumber;
			const uint64 audioStart = SDL_GetTicksNS();
			if (mAudio.isOpen() && !mAudioSamples.empty())
				mAudio.write(mAudioSamples.data(), mAudioSamples.size() / 2);
			mParts.mUpdateMs = double(audioStart - start) / 1e6 - context.mRenderMs - context.mAudioMs;
			mParts.mRenderMs = context.mRenderMs;
			mParts.mAudioMs = context.mAudioMs + double(SDL_GetTicksNS() - audioStart) / 1e6;
		}
		mInput.endFrame();
		mTouch.endFrame();
		const double gameMs = double(SDL_GetTicksNS() - start) / 1e6;
		const uint64 audioStart = SDL_GetTicksNS();
		if (mAudio.isOpen())
			mAudio.update();
		mParts.mAudioMs += double(SDL_GetTicksNS() - audioStart) / 1e6;

		const uint64 drawStart = SDL_GetTicksNS();
		mWindow.upload(mImage);
		mWindow.drawGame();
		mParts.mRenderMs += double(SDL_GetTicksNS() - drawStart) / 1e6;
		if (mDevMode)
		{
			const uint64 devStart = SDL_GetTicksNS();
			mDevMode->recordPass(seconds, framesRun, gameMs / 1000.0, mFrameNumber);
			mDevMode->draw();
			mParts.mDevUiMs = double(SDL_GetTicksNS() - devStart) / 1e6;
		}
		if (!mWindowShot.empty() && mFrameLimit >= 0 && mFrameNumber >= uint64(mFrameLimit))
		{
			Framebuffer shot;
			if (!mWindow.readOutput(shot) || !image::writePng(platform::pathFromUtf8(mWindowShot), shot))
				HANAHANU_LOG_WARNING("Can't save the window to {}", mWindowShot);
		}
		const uint64 presentStart = SDL_GetTicksNS();
		mWindow.present();
		mParts.mPresentMs = double(SDL_GetTicksNS() - presentStart) / 1e6;
		if (mRendererRequest)
		{
			const platform::gpu::BackendType type = *mRendererRequest;
			mRendererRequest.reset();
			if (type != mWindow.getBackendType() && !mWindow.setBackend(type))
				HANAHANU_LOG_WARNING("The renderer couldn't be switched (see above)");
		}
	}

}
