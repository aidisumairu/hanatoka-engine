#include "hanatoka/app/Application.h"

#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/ImageFile.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/platform/Platform.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>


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

		const bool portable = mCommandLine.has("portable") && platform::supportsPortableMode();
		mUserDataPath = portable ? platform::getBasePath() / "user" : platform::getUserDataPath(mInfo.mOrganization, mInfo.mFolderName);
		if (!mUserDataPath.empty())
		{
			std::filesystem::create_directories(mUserDataPath);
			log::openFile(mUserDataPath / "log.txt");
		}
		HANAHANU_LOG_INFO("{} {} on Hanatoka Engine {}, {} (SDL {})", mInfo.mName, mInfo.mVersion, HANATOKA_VERSION_STRING,
			platform::getPlatformName(), platform::getSdlVersion());
		if (!mUserDataPath.empty())
			mSettings.load(mUserDataPath / "settings.json");

		platform::WindowConfig config;
		config.mTitle = mInfo.mName;
		config.mWidth = mSettings.mWindowWidth;
		config.mHeight = mSettings.mWindowHeight;
		config.mFullscreen = mSettings.mFullscreen;
		config.mVSync = mSettings.mVSync;
		config.mBackend = mSettings.mRenderer;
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
		mSettings.mRenderer = mNextRenderer.value_or(mWindow.getBackendType());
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
		if (event.type == SDL_EVENT_DROP_FILE && !mGameStarted && nullptr != event.drop.data)
			tryGameFolder(platform::pathFromUtf8(event.drop.data), true);
		mInput.handleEvent(event);
	}

	bool Application::prepareGame()
	{
		if (mVersions.empty())
			return tryGameFolder({}, false);
		if (const std::optional<std::string> folder = mCommandLine.getString("gamefolder"))
		{
			if (tryGameFolder(platform::pathFromUtf8(*folder), false))
				return true;
			mQuit = mFailed = true;	// a test run's folder that isn't the game: no dialog
			return false;
		}
		if (!mSettings.mGameFolder.empty() && tryGameFolder(platform::pathFromUtf8(mSettings.mGameFolder), false))
			return true;
		mSettings.mGameFolder.clear();
		if (std::optional<std::filesystem::path> chosen = mFolderDialog.takeResult())
		{
			if (tryGameFolder(*chosen, true))
				return true;
			platform::showErrorMessage(mInfo.mName, "This folder doesn't hold a supported version of " + mInfo.mName
				+ ". Choose the folder the game is installed in.");
		}
		if (!mFolderDialog.isOpen() && !mQuit)
		{
			SDL_SetWindowTitle(mWindow.getSdlWindow(), ("Choose the " + mInfo.mName + " folder").c_str());
			mFolderDialog.openFolder(mWindow);
		}
		return false;
	}

	bool Application::tryGameFolder(const std::filesystem::path& folder, bool remember)
	{
		if (mGameStarted)
			return true;
		const GameVersion* version = nullptr;
		if (!mVersions.empty())
		{
			version = identifyGameVersion(folder, mVersions);
			if (nullptr == version)
			{
				HANAHANU_LOG_WARNING("Not a supported version of {}: {}", mInfo.mName, platform::pathToUtf8(folder));
				return false;
			}
			HANAHANU_LOG_INFO("{} {} in {}", mInfo.mName, version->mName, platform::pathToUtf8(folder));
			if (remember)
			{
				mSettings.mGameFolder = platform::pathToUtf8(folder);
				saveSettings();
			}
		}
		SDL_SetWindowTitle(mWindow.getSdlWindow(), mInfo.mName.c_str());
		if (!mGame.startup(*this, folder, version))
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
	}

}
