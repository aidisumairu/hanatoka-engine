#include "pizzapanic/game/PizzaPanicGame.h"
#include "pizzapanic/game/DevPanels.h"
#include "pizzapanic/game/MapView.h"
#include "pizzapanic/formats/WordList.h"
#include "hanatoka/app/Application.h"

#include "hanahanu/core/File.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/platform/Input.h"
#include "hanahanu/platform/Platform.h"

#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <utility>


namespace hanatoka::pizzapanic
{

	namespace
	{
		constexpr size_t WORD_PLAYER = 21;			// "PLAYER": the profiles' default name
	}

	bool PizzaPanicGame::startup(app::Application& application, const std::filesystem::path& gameFolder, const app::GameVersion* version)
	{
		HANAHANU_LOG_INFO("{} {}: the game's files in {}", mTitle.mInfo.mName, (nullptr != version) ? version->mName : "?",
			platform::pathToUtf8(gameFolder));
		mGameFolder = gameFolder;
		mSheets = [this](const std::string& path) { return loadGfx(path); };
		mSounds = std::make_unique<GameSounds>(mMixer, gameFolder);
		mObjects.setSoundOut(mSounds.get());

		// Settings_Read: settings.bin in the user folder, else the defaults (the profiles named after text 21)
		const std::optional<std::vector<uint8>> words = file::readBinary(gameFolder / "wordlist.txt");
		const std::vector<std::string> wordList = words ? parseWordList(*words) : std::vector<std::string>();
		const std::string defaultName = (wordList.size() > WORD_PLAYER) ? wordList[WORD_PLAYER] : "PLAYER";
		SettingsFile settings = makeDefaultSettings(defaultName);
		const std::filesystem::path settingsPath = application.getUserDataPath() / "settings.bin";
		std::string error;
		if (const std::optional<std::vector<uint8>> data = file::readBinary(settingsPath);
			!data || !parseSettingsFile(*data, settings, error))
		{
			HANAHANU_LOG_INFO("No settings.bin ({}): the defaults", error.empty() ? "none" : error);
			settings = makeDefaultSettings(defaultName);
		}
		// FMOD's volumes: the song's this × 7 of 256, the effects' this × 12 of 255
		mMusicGain = std::min(float(settings.mMusicVolume * 7) / 256.0f, 1.0f);
		mEffectsGain = std::min(float(settings.mEffectsVolume * 12) / 255.0f, 1.0f);

		// Sys_SetDefaults: the first map; -map=<name> starts at another (Level01, Map, …)
		mPendingMap = application.getCommandLine().getString("map", "Loading");
		if (dev::DevMode* const devMode = application.getDevMode())
			addDevPanels(*devMode, application.getWindow(), gameFolder, mMixer, mMusic);
		return true;
	}

	void PizzaPanicGame::applyPendingMap()
	{
		// Map_ApplyPending: a map change is the game's state switch
		if (mPendingMap.empty())
			return;
		const std::string name = std::exchange(mPendingMap, std::string());
		const std::string path = "Maps/" + name;
		const std::optional<std::vector<uint8>> data = file::readBinary(mGameFolder / path);
		MapFile map;
		std::string error;
		if (!data || !parseMap(path, *data, map, error))
		{
			// The game would end with "File missing or corrupt"; the last map stays
			HANAHANU_LOG_ERROR("Map {}: {}", path, data ? error : "missing");
			return;
		}
		mMap = std::move(map);
		mMapName = name;
		// shortcut: a level by its name (Level*, Race*), until Fade_Update's states are read; only levels make _DrawDecors
		const bool level = name.starts_with("Level") || name.starts_with("Race");

		mObjects.begin(mMap, level, 640, 480, mSheets);
		LevelState& state = mObjects.getLevel();
		state.mRace = name.starts_with("Race");
		if (name.starts_with("Level"))
			state.mNumber = std::atoi(name.c_str() + 5);
		mHeld = 0;
		HANAHANU_LOG_INFO("Map {}: {} layers, {} objects", name, mMap.mLayers.size(), mMap.mObjects.size());
	}

	const GfxImage* PizzaPanicGame::loadGfx(const std::string& path)
	{
		auto [it, added] = mImages.try_emplace(path);
		if (added && !path.empty())
		{
			const std::optional<std::vector<uint8>> data = file::readBinary(mGameFolder / path);
			auto image = std::make_unique<GfxImage>();
			std::string error;
			if (data && parseGfx(path, *data, *image, error))
				it->second = std::move(image);
			else
				HANAHANU_LOG_ERROR("Image {}: {}", path, data ? error : "missing");
		}
		return it->second.get();
	}

	void PizzaPanicGame::drawView(Framebuffer& image)
	{
		// Game_ViewDraw: the camera kept in the Main layer (Camera_Set), each layer scrolled to it times its factors
		image.fill(0);
		if (mMap.mLayers.empty())
			return;
		const auto [cameraX, cameraY] = clampScroll(mMap.mLayers[findMainLayer(mMap)], mObjects.getCameraX(),
			mObjects.getCameraY(), image.getWidth(), image.getHeight());
		const MapLayer* main = &mMap.mLayers[findMainLayer(mMap)];
		for (const MapLayer& mapLayer : mMap.mLayers)
		{
			// Main from the objects' working copy (the coins taken cleared)
			const MapLayer& layer = (&mapLayer == main) ? *mObjects.getMainLayer() : mapLayer;
			const GfxImage* tiles = loadGfx(layer.mTileSet);
			if (nullptr == tiles)
				continue;
			const auto [x, y] = clampScroll(layer, float(int(cameraX)) * layer.mValues[2], float(int(cameraY)) * layer.mValues[3],
				image.getWidth(), image.getHeight());
			drawLayer(image, layer, *tiles, int(x), int(y));
		}
		// The objects after the last layer (g_objectLayer)
		mObjects.draw(image, mSheets, int(cameraX), int(cameraY));
		// Game_DrawHud
		if (mObjects.isLevel())
			drawLevelHud(mObjects, image, mSheets, int(cameraX), int(cameraY));
	}

	void PizzaPanicGame::runFrame(app::FrameContext& context)
	{
		// Game_Frame: the time step in 4 ms ticks, the map switch, the views drawn
		mClockMs += context.mSeconds * 1000.0;
		mTicks = mTimeStep.advance(int64(mClockMs));
		applyPendingMap();

		// Game_ViewDraw: the buttons (shortcut: the default keys, not the settings' own; no joystick or mouse yet), then
		// the objects' ticks
		uint32 held = 0;
		if (const platform::Input* input = context.mInput)
		{
			const std::pair<uint32, std::initializer_list<int>> keys[] = {
				{ BUTTON_LEFT, { SDL_SCANCODE_LEFT } }, { BUTTON_RIGHT, { SDL_SCANCODE_RIGHT } },
				{ BUTTON_UP, { SDL_SCANCODE_UP } }, { BUTTON_DOWN, { SDL_SCANCODE_DOWN } },
				{ BUTTON_SHIFT, { SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT } },
				{ BUTTON_CONTROL, { SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL } }, { BUTTON_SPACE, { SDL_SCANCODE_SPACE } } };
			for (const auto& [button, scancodes] : keys)
				for (const int scancode : scancodes)
					if (input->isKeyDown(scancode))
						held |= button;
		}
		mObjects.setButtons(held, held & ~mHeld);
		mHeld = held;
		const bool exitReached = mObjects.getLevel().mExitReached;
		for (uint32 n = 0; n < mTicks; ++n)
			mObjects.tick();
		// shortcut: the level's end (0x8fc6fc: the end panel, the fade to the world map) only logged
		if (!exitReached && mObjects.getLevel().mExitReached)
			HANAHANU_LOG_INFO("Map {}: the exit reached, {} customers served, {} tips", mMapName,
				mObjects.getLevel().mDelivered, mObjects.getLevel().mTips);

		drawView(*context.mImage);

		if (nullptr != context.mAudio)
		{
			mAudioFrames += context.mSeconds * double(context.mAudioSampleRate);
			const size_t frames = size_t(mAudioFrames);
			mAudioFrames -= double(frames);
			mAudioBuffer.assign(frames * 2, 0.0f);
			mMixer.mixInto(mAudioBuffer.data(), frames, context.mAudioSampleRate);
			for (float& sample : mAudioBuffer)
				sample *= mEffectsGain;
			mMusic.mixInto(mAudioBuffer.data(), frames, context.mAudioSampleRate, mMusicGain);
			audio::appendPcm16(*context.mAudio, mAudioBuffer);
		}
	}

}
