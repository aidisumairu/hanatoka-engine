/*
*	Settings: `settings.json` in the user data folder.
*
*	Engine settings (window, display, audio, dev mode) plus a "Game" section the game module reads and
*	writes itself (its controls, options). The options screens are the game's own (docs/design.md). Missing keys keep their defaults, unknown keys are kept
*	when the file is written back, a file that doesn't parse is set aside as settings.json.bad.
*
*	{
*		"DevMode": false,
*		"Window": { "Width": 1280, "Height": 960, "Fullscreen": false, "VSync": true,
*		            "Scaling": "fit", "Aspect": "square", "Filter": "pixelart", "Shader": "none",
*		            "Renderer": "opengl" },
*		"Audio": { "Enabled": true, "SampleRate": 48000, "LatencyMs": 64, "Volume": 1.0 },
*		"Enhancements": { "Widescreen": false, ... },		// in the game's own options screens
*		"Game": { ... }
*	}
*/

#pragma once

#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Json.h"
#include "hanahanu/platform/Window.h"

#include <array>
#include <filesystem>


namespace hanatoka::app
{

	struct Settings
	{
		struct Audio
		{
			bool mEnabled = true;
			int mSampleRate = 48000;
			int mLatencyMs = 64;
			float mVolume = 1.0f;
		};

		bool mDevMode = false;
		int mWindowWidth = 1280;
		int mWindowHeight = 960;
		// Fullscreen at the first start on Windows, Linux and Android (user, 2026-10-26; Android always is)
#if defined(_WIN32) || defined(__linux__)
		bool mFullscreen = true;
#else
		bool mFullscreen = false;
#endif
		bool mVSync = true;
		// Frames a second at most (user, 2026-10-23: 60 by default, as the originals ran on their displays; 120, 144,
		// 180, 240 or 0 = unlocked as an option)
		int mFrameRate = 60;
		platform::Presentation mPresentation;
		// The backend at the first start (user, 2026-10-23: Direct3D 12 on Windows, falling back to Direct3D 11 then
		// OpenGL; 2026-10-26: Vulkan on Linux, falling back to OpenGL; OpenGL ES on Android); the player's choice is
		// kept in settings.json
#if defined(_WIN32)
		platform::gpu::BackendType mRenderer = platform::gpu::BackendType::Direct3D12;
#elif defined(__linux__) && !defined(__ANDROID__)
		platform::gpu::BackendType mRenderer = platform::gpu::BackendType::Vulkan;
#else
		platform::gpu::BackendType mRenderer = platform::gpu::BackendType::OpenGl;
#endif
		Audio mAudio;
		JsonValue mGame = JsonValue::makeObject();		// the game's own section
		JsonValue mEnhancements = JsonValue::makeObject();	// every enhancement's value, engine and game (off: missing / false)

		void fromJson(const JsonValue& root);
		JsonValue toJson() const;

		// load(): false only on a broken file (defaults are used, the file is set aside); a missing file is fine
		bool load(const std::filesystem::path& path);
		bool save(const std::filesystem::path& path) const;

	private:
		JsonValue mLoadedRoot;		// written back with our keys updated: unknown keys survive
	};

	// The frame rates Settings::mFrameRate can be: 60, 120, 144, 180, 240, 0 (unlocked)
	inline bool validFrameRate(int rate)
	{
		return rate == 0 || rate == 60 || rate == 120 || rate == 144 || rate == 180 || rate == 240;
	}

}
