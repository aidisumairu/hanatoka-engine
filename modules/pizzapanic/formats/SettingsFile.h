/*
*	Pizza Panic's `settings.bin` (docs/formats/settings-bin.md): the volumes, the display mode and the six player
*	profiles with their progress, read at start-up and written whole by the game (`Settings_Read`, `Settings_Write`).
*	Values whose use isn't read yet keep neutral names (P5).
*
*	  SettingsFile settings = makeDefaultSettings(words[21]);	// "PLAYER": the profiles "PLAYER 1" … "PLAYER 6"
*	  if (!parseSettingsFile(bytes, settings, error))
*	      settings = makeDefaultSettings(words[21]);			// the game: "No Settings File; Using Default Values"
*	  std::vector<uint8> saved = writeSettingsFile(settings);
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::pizzapanic
{

	inline constexpr size_t SETTINGS_PROFILES = 6;
	inline constexpr size_t SETTINGS_PROFILE_NAME_SIZE = 32;		// the game's slot per name, unchecked
	inline constexpr size_t SETTINGS_LEVEL_SLOTS = 255;
	inline constexpr size_t SETTINGS_LEVEL_TABLES = 9;

	struct SettingsProfile
	{
		std::string mName;
		std::array<int32, 6> mValues { 0, 0, 0, 0, 0, -1 };		// score, stars, coins, …? (P5)
		// Nine tables of 255 per-level values (the first defaults to −1, the others to 0)
		std::array<std::array<int32, SETTINGS_LEVEL_SLOTS>, SETTINGS_LEVEL_TABLES> mLevels {};
		std::array<int32, 128> mTable128 {};						// defaults to −1
		std::array<int32, 100> mTable100 {};						// defaults to 0
	};

	struct SettingsFile
	{
		uint32 mMusicVolume = 16;					// FMOD's song volume = this × 7
		uint32 mEffectsVolume = 21;					// the effects' = this × 12
		int32 mFullscreen = -1;						// non-zero: full screen
		int32 mValue = 0;							// 0x915250 (the current profile? P5)
		uint32 mTrialTime = 450000;					// the trial's time left (7.5 minutes in ms?); full version: unused
		std::array<SettingsProfile, SETTINGS_PROFILES> mProfiles;
	};

	// The game's defaults: each profile named "<default name> <n>" (text 21 of the word list), cleared
	SettingsFile makeDefaultSettings(std::string_view defaultName);

	// False with `error` for a file cut short (the game would read garbage on; the caller falls back to defaults)
	bool parseSettingsFile(const std::vector<uint8>& data, SettingsFile& settings, std::string& error);

	std::vector<uint8> writeSettingsFile(const SettingsFile& settings);

}
