#include "airstrike/game/AirStrikeGame.h"

#include "airstrike/formats/TgaImage.h"
#include "airstrike/game/DevPanels.h"
#include "hanatoka/app/Application.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/platform/Platform.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>


namespace hanatoka::airstrike
{

	bool AirStrikeGame::startup(app::Application& application, const std::filesystem::path& gameFolder, const app::GameVersion* version)
	{
		if (!mFiles.mount(gameFolder))
		{
			for (const std::string& error : mFiles.getErrors())
				HANAHANU_LOG_ERROR("{}", error);
			platform::showErrorMessage(mTitle.mInfo.mName, "The game's archives couldn't be read (see log.txt).");
			return false;
		}
		HANAHANU_LOG_INFO("{} {}: the game's files mounted from {}", mTitle.mInfo.mName, (nullptr != version) ? version->mName : "?",
			platform::pathToUtf8(gameFolder));

		if (!mTitle.mLogoImage.empty())
		{
			TgaImage image;
			std::string error;
			const std::optional<std::vector<uint8>> data = mFiles.read(mTitle.mLogoImage);
			if (!data || !parseTga(mTitle.mLogoImage, *data, image, error))
				HANAHANU_LOG_WARNING("{}: {}", mTitle.mLogoImage, data ? error : std::string("not found"));
			else
			{
				mLogo.resize(int(image.mWidth), int(image.mHeight));
				for (uint32 y = 0; y < image.mHeight; ++y)
				{
					const uint8* in = &image.mPixels[size_t(image.mHeight - 1 - y) * image.mWidth * 4];	// bottom row first
					uint32* out = mLogo.getRow(int(y));
					for (uint32 x = 0; x < image.mWidth; ++x, in += 4)
					{
						const uint32 alpha = in[3];
						out[x] = ((in[0] * alpha / 255) << 16) | ((in[1] * alpha / 255) << 8) | (in[2] * alpha / 255);
					}
				}
			}
		}
		mWindow = application.getWindow().getSdlWindow();
		if (dev::DevMode* const devMode = application.getDevMode())
			addDevPanels(*devMode, application.getWindow(), [this]() { return mWorld.get(); }, mSound);
		if (!loadLevel(application.getCommandLine().getString("level", "")))
			platform::showErrorMessage(mTitle.mInfo.mName, "The level couldn't be started (see log.txt).");
		return true;
	}

	void AirStrikeGame::runFrame(app::FrameContext& context)
	{
		if (nullptr == mWorld || nullptr == context.mRenderer)
		{
			drawLogo(*context.mImage);
			return;
		}
		if (nullptr != context.mInput)
		{
			readKeys(*context.mInput);
			// The original puts the cursor back to the window's centre each frame: here SDL's relative mode, the
			// motion since the last frame as the offset (y up)
			mWorld->setCursorOffset(context.mInput->getMouseDeltaX(), -context.mInput->getMouseDeltaY());
		}
		// The cursor captured while the game has the input and a player to steer (the dev UI keeps it otherwise)
		const bool captured = nullptr != context.mInput && !mWorld->level()->mIntermission && !mWorld->gameOver() && !mWorld->levelEnded();
		if (captured != mCursorCaptured && nullptr != mWindow)
		{
			SDL_SetWindowRelativeMouseMode(mWindow, captured);
			mCursorCaptured = captured;
		}
		// The original's frame loop caps the step at 100 ms
		mWorld->runFrame(float(std::min(context.mSeconds, 0.1)));
		const int width = context.mImage->getWidth();
		const int height = context.mImage->getHeight();
		mWorld->setScreenSize(width, height);
		mHud.update(*mWorld);
		const auto drawStart = std::chrono::steady_clock::now();
		mRenderer->draw(*context.mRenderer, *mWorld, mHud.quads(), width, height);
		const auto audioStart = std::chrono::steady_clock::now();
		context.mRenderMs = std::chrono::duration<double, std::milli>(audioStart - drawStart).count();

		// The sound's frame (0x422790, after G_Frame), then this frame's share of samples
		mSound.update();
		if (nullptr != context.mAudio)
		{
			mAudioFrames += context.mSeconds * double(context.mAudioSampleRate);
			const size_t frames = size_t(mAudioFrames);
			mAudioFrames -= double(frames);
			mSound.render(*context.mAudio, frames, context.mAudioSampleRate);
		}
		context.mAudioMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - audioStart).count();
	}

	bool AirStrikeGame::loadLevel(const std::string& id)
	{
		ScriptError scriptError;
		if (!loadLevelList(mFiles, mTitle.mEngine, mLevels, scriptError) || !loadObjects(mFiles, mObjects, scriptError)
			|| !loadWeapons(mFiles, mObjects, mWeapons, scriptError) || !loadParticles(mFiles, mParticles, scriptError))
		{
			HANAHANU_LOG_ERROR("{}({}): {}", scriptError.mFile, scriptError.mLine, scriptError.mMessage);
			return false;
		}
		const auto level = id.empty() ? mLevels.begin()
			: std::find_if(mLevels.begin(), mLevels.end(), [&](const LevelDef& l) { return l.mId == id; });
		if (level == mLevels.end())
		{
			HANAHANU_LOG_ERROR("No level '{}' in the level list", id);
			return false;
		}
		std::string error;
		if (!loadLevelMap(mFiles, level->mMap, mObjects, mMap, error))
		{
			HANAHANU_LOG_ERROR("{}: {}", level->mMap, error);
			return false;
		}
		mTerrain = buildTerrain(mMap, *level, mTitle.mEngine);
		mWorld = std::make_unique<World>(mFiles, mObjects, mTitle.mEngine);
		mWorld->setWeapons(mWeapons);
		mWorld->setParticles(mParticles);
		mWorld->setSound(&mSound);
		mSound.setVolumes(0.5f, 0.5f);			// the settings' defaults (SfxVolume, MusicVolume) until the options are read
		// A new game at this level, with the title's starting upgrades for it (the row clamped as 0x4138f0 does)
		const int startLevel = int(level - mLevels.begin());
		const std::array<int32, PlayerRecord::UPGRADE_KINDS> upgrades = mTitle.mStartingUpgrades.empty()
			? std::array<int32, PlayerRecord::UPGRADE_KINDS> { 1 }
			: mTitle.mStartingUpgrades[size_t(std::min<int>(startLevel, int(mTitle.mStartingUpgrades.size()) - 1))];
		mWorld->newGame(startLevel, upgrades);
		// The first helicopter (AirStrike 3D 0x456661, the sequels 0x49ddf9)
		mWorld->startLevel(*level, mMap, mTerrain, { (mTitle.mEngine == EngineVersion::AirStrike3D) ? "p_apache" : "player_1" });
		mRenderer = std::make_unique<LevelRenderer>(mFiles, mTitle.mEngine);
		mRenderer->setLevel(*level, mMap, mTerrain);
		HANAHANU_LOG_INFO("Level '{}' ({}) started", level->mId, level->mName);
		return true;
	}

	void AirStrikeGame::readKeys(const platform::Input& input)
	{
		// The settings' ten actions with the original's default keys (its config.ini: arrows, Ctrl, Z, Shift, X, Space,
		// C) and the mouse buttons (codes 200 …: left, right, middle as guessed). Shortcut: no key settings yet, no joystick, no mouse movement
		struct Binding
		{
			uint32 mBit;
			std::array<int, 2> mKeys;
			int mMouseButton;					// -1: none
		};
		static constexpr std::array<Binding, 10> BINDINGS = { {
			{ PlayerAction::FIRE, { SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL }, 0 },
			{ PlayerAction::NEXT_WEAPON, { SDL_SCANCODE_Z, -1 }, -1 },
			{ PlayerAction::MISSILE, { SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT }, 2 },
			{ PlayerAction::NEXT_MISSILE, { SDL_SCANCODE_X, -1 }, -1 },
			{ PlayerAction::POWER_UP, { SDL_SCANCODE_SPACE, -1 }, 1 },
			{ PlayerAction::NEXT_POWER_UP, { SDL_SCANCODE_C, -1 }, -1 },
			{ PlayerAction::AHEAD, { SDL_SCANCODE_UP, -1 }, -1 },
			{ PlayerAction::BACK, { SDL_SCANCODE_DOWN, -1 }, -1 },
			{ PlayerAction::LEFT, { SDL_SCANCODE_LEFT, -1 }, -1 },
			{ PlayerAction::RIGHT, { SDL_SCANCODE_RIGHT, -1 }, -1 } } };
		for (size_t i = 0; i < BINDINGS.size(); ++i)
		{
			const Binding& binding = BINDINGS[i];
			const bool held = std::any_of(binding.mKeys.begin(), binding.mKeys.end(), [&](int key) { return key >= 0 && input.isKeyDown(key); })
				|| (binding.mMouseButton >= 0 && input.isMouseDown(binding.mMouseButton));
			// Down every frame while held (as Windows' key repeat sends it again), up once
			if (held || mKeysHeld[i])
				mWorld->keyAction(0, binding.mBit, held);
			mKeysHeld[i] = held;
		}
	}

	void AirStrikeGame::drawLogo(Framebuffer& image)
	{
		if (mDrawn)
			return;
		image.fill(0);
		// The 4:3 area in the middle, the logo centred in it, scaled down only if it doesn't fit
		const int areaHeight = image.getHeight();
		const int areaWidth = std::min(image.getWidth(), areaHeight * 4 / 3);
		if (mLogo.getWidth() > 0)
		{
			const int left = (image.getWidth() - areaWidth) / 2;
			const float scale = std::min({ 1.0f, float(areaWidth) / mLogo.getWidth(), float(areaHeight) / mLogo.getHeight() });
			const int width = int(mLogo.getWidth() * scale);
			const int height = int(mLogo.getHeight() * scale);
			const int x0 = left + (areaWidth - width) / 2;
			const int y0 = (areaHeight - height) / 2;
			for (int y = 0; y < height; ++y)
			{
				const uint32* in = mLogo.getRow(std::min(int(y / scale), mLogo.getHeight() - 1));
				uint32* out = image.getRow(y0 + y) + x0;
				for (int x = 0; x < width; ++x)
					out[x] = in[std::min(int(x / scale), mLogo.getWidth() - 1)];
			}
		}
		mDrawn = true;
	}

}
