/*
*	Settings (see Settings.h).
*/

#include "hanatoka/app/Settings.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/File.h"
#include "hanahanu/core/Log.h"

#include <algorithm>


namespace hanatoka::app
{

	namespace
	{
		template<typename Enum, size_t N>
		Enum enumFromString(const std::string& text, const std::array<const char*, N>& names, Enum fallback)
		{
			for (size_t i = 0; i < N; ++i)
			{
				if (text == names[i])
					return static_cast<Enum>(i);
			}
			if (!text.empty())
				HANAHANU_LOG_WARNING("Settings: unknown value '{}'", text);
			return fallback;
		}

		template<typename Enum, size_t N>
		const char* enumToString(Enum value, const std::array<const char*, N>& names)
		{
			const size_t index = static_cast<size_t>(value);
			return (index < N) ? names[index] : names[0];
		}

		const std::array<const char*, 3> SCALING_NAMES = { "fit", "integer", "stretch" };
		const std::array<const char*, 3> ASPECT_NAMES = { "square", "tv", "ntsc" };
		const std::array<const char*, 3> FILTER_NAMES = { "pixelart", "nearest", "linear" };
		const std::array<const char*, 4> SHADER_NAMES = { "none", "scanlines", "crt", "scale2x" };
	}


	void Settings::fromJson(const JsonValue& root)
	{
		mLoadedRoot = root;
		mDevMode = root.getBool("DevMode", mDevMode);

		const JsonValue window = root.find("Window") ? *root.find("Window") : JsonValue();
		mWindowWidth = static_cast<int>(std::clamp<int64>(window.getInt("Width", mWindowWidth), 320, 16384));
		mWindowHeight = static_cast<int>(std::clamp<int64>(window.getInt("Height", mWindowHeight), 224, 16384));
		mFullscreen = window.getBool("Fullscreen", mFullscreen);
		mVSync = window.getBool("VSync", mVSync);
		mFrameRate = validFrameRate(int(window.getInt("FrameRate", mFrameRate))) ? int(window.getInt("FrameRate", mFrameRate)) : mFrameRate;
		mPresentation.mScaling = enumFromString(window.getString("Scaling", ""), SCALING_NAMES, mPresentation.mScaling);
		mPresentation.mAspect = enumFromString(window.getString("Aspect", ""), ASPECT_NAMES, mPresentation.mAspect);
		mPresentation.mFilter = enumFromString(window.getString("Filter", ""), FILTER_NAMES, mPresentation.mFilter);
		mPresentation.mShader = enumFromString(window.getString("Shader", ""), SHADER_NAMES, mPresentation.mShader);
		mRenderer = platform::gpu::findBackend(window.getString("Renderer", "")).value_or(mRenderer);

		const JsonValue audio = root.find("Audio") ? *root.find("Audio") : JsonValue();
		mAudio.mEnabled = audio.getBool("Enabled", mAudio.mEnabled);
		mAudio.mSampleRate = static_cast<int>(std::clamp<int64>(audio.getInt("SampleRate", mAudio.mSampleRate), 8000, 192000));
		mAudio.mLatencyMs = static_cast<int>(std::clamp<int64>(audio.getInt("LatencyMs", mAudio.mLatencyMs), 16, 500));
		mAudio.mVolume = static_cast<float>(std::clamp(audio.getNumber("Volume", mAudio.mVolume), 0.0, 1.0));


		if (const JsonValue* game = root.find("Game"); nullptr != game && game->isObject())
			mGame = *game;
		if (const JsonValue* enhancements = root.find("Enhancements"); nullptr != enhancements && enhancements->isObject())
			mEnhancements = *enhancements;
	}

	JsonValue Settings::toJson() const
	{
		JsonValue root = mLoadedRoot.isObject() ? mLoadedRoot : JsonValue::makeObject();
		root["DevMode"] = mDevMode;
		root.remove("GameFolder");			// (before the game data setup, 2026-10-25: the game played in place)

		JsonValue& window = root["Window"];
		window["Width"] = mWindowWidth;
		window["Height"] = mWindowHeight;
		window["Fullscreen"] = mFullscreen;
		window["VSync"] = mVSync;
		window["FrameRate"] = mFrameRate;
		window["Scaling"] = enumToString(mPresentation.mScaling, SCALING_NAMES);
		window["Aspect"] = enumToString(mPresentation.mAspect, ASPECT_NAMES);
		window["Filter"] = enumToString(mPresentation.mFilter, FILTER_NAMES);
		window["Shader"] = enumToString(mPresentation.mShader, SHADER_NAMES);
		window["Renderer"] = platform::gpu::getBackendName(mRenderer);

		JsonValue& audio = root["Audio"];
		audio["Enabled"] = mAudio.mEnabled;
		audio["SampleRate"] = mAudio.mSampleRate;
		audio["LatencyMs"] = mAudio.mLatencyMs;
		audio["Volume"] = static_cast<double>(mAudio.mVolume);

		root["Game"] = mGame;
		root["Enhancements"] = mEnhancements;
		return root;
	}

	bool Settings::load(const std::filesystem::path& path)
	{
		const std::optional<std::string> text = file::readText(path);
		if (!text.has_value())
			return true;		// first start: defaults

		JsonValue root;
		std::string error;
		if (!json::parse(*text, root, &error) || !root.isObject())
		{
			std::filesystem::path badPath = path;
			badPath += ".bad";
			HANAHANU_LOG_WARNING("Settings file is broken ({}); using defaults, the file is kept as {}", error.empty() ? "not an object" : error, badPath.filename().string());
			std::error_code renameError;
			std::filesystem::rename(path, badPath, renameError);
			return false;
		}
		fromJson(root);
		return true;
	}

	bool Settings::save(const std::filesystem::path& path) const
	{
		if (!file::writeText(path, json::write(toJson())))
		{
			HANAHANU_LOG_WARNING("Can't write the settings file");
			return false;
		}
		return true;
	}

}
