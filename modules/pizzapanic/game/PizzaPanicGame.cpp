#include "pizzapanic/game/PizzaPanicGame.h"
#include "pizzapanic/game/DevPanels.h"
#include "pizzapanic/game/MapView.h"
#include "pizzapanic/formats/WordList.h"
#include "hanatoka/app/Application.h"

#include "hanahanu/core/File.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/platform/Platform.h"

#include <algorithm>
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
		HANAHANU_LOG_INFO("Map {}: {} layers, {} objects", name, mMap.mLayers.size(), mMap.mObjects.size());
	}

	const GfxImage* PizzaPanicGame::tileSet(const std::string& path)
	{
		auto [it, added] = mTileSets.try_emplace(path);
		if (added && !path.empty())
		{
			const std::optional<std::vector<uint8>> data = file::readBinary(mGameFolder / path);
			auto image = std::make_unique<GfxImage>();
			std::string error;
			if (data && parseGfx(path, *data, *image, error))
				it->second = std::move(image);
			else
				HANAHANU_LOG_ERROR("Tile set {}: {}", path, data ? error : "missing");
		}
		return it->second.get();
	}

	void PizzaPanicGame::runFrame(app::FrameContext& context)
	{
		// Game_Frame: the time step in 4 ms ticks, the map switch, the views drawn
		mClockMs += context.mSeconds * 1000.0;
		mTicks = mTimeStep.advance(int64(mClockMs));
		applyPendingMap();

		// shortcut: the map's layers at their saved scroll, until the views and the camera are read (P4)
		Framebuffer& image = *context.mImage;
		image.fill(0);
		for (const MapLayer& layer : mMap.mLayers)
		{
			if (const GfxImage* tiles = tileSet(layer.mTileSet))
				drawLayer(image, layer, *tiles, -int(layer.mValues[0]), -int(layer.mValues[1]));
		}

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
