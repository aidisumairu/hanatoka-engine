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

	// A profile's values (docs/formats/settings-bin.md "The profile's values in the game")
	enum SettingsValue : size_t { VALUE_MONEY, VALUE_SCORE, VALUE_MAP_X, VALUE_MAP_Y, VALUE_END_SEEN, VALUE_HINT };	// VALUE_HINT: the chef's next hint (text 68 + it; −1 none yet)

	// The per-level tables, by the level's slot (0x433b98)
	enum SettingsLevelTable : size_t
	{
		LEVEL_STATE,				// −1 locked, 0 open, 1 done
		LEVEL_TIPS,					// the tips taken (the shop's)
		LEVEL_TIPS_POSSIBLE,		// 5 a customer (Level_Begin's 0, DropOffPoint's + 5)
		LEVEL_CHILI,				// 1: the chili's star
		LEVEL_BEST_COINS,
		LEVEL_COINS,				// Main's coin tiles (Level_Begin)
		LEVEL_SERVED,				// the customers served (the shop's)
		LEVEL_RACE,					// 1: a race (its stars in LEVEL_RACE_STARS)
		LEVEL_RACE_STARS,			// 1 + a threshold met each (Game_LeaveMap)
	};

	struct SettingsProfile
	{
		std::string mName;
		std::array<int32, 6> mValues { 0, 0, 0, 0, 0, -1 };		// by SettingsValue
		// Nine tables of 255 per-level values by SettingsLevelTable (the first defaults to −1, the others to 0)
		std::array<std::array<int32, SETTINGS_LEVEL_SLOTS>, SETTINGS_LEVEL_TABLES> mLevels {};
		std::array<int32, 128> mObstacles {};						// the world map's MapObjects by number: 1 removed (defaults to −1)
		std::array<int32, 100> mTable100 {};						// defaults to 0; Level_SetDone's slots (−1: done)
	};

	struct SettingsFile
	{
		uint32 mMusicVolume = 16;					// FMOD's song volume = this × 7
		uint32 mEffectsVolume = 21;					// the effects' = this × 12
		int32 mFullscreen = -1;						// non-zero: full screen
		int32 mValue = 0;							// 0x915250: the joystick flag (Game_ViewDraw)
		uint32 mTrialTime = 450000;					// the trial's time left (7.5 minutes in ms?); full version: unused
		std::array<SettingsProfile, SETTINGS_PROFILES> mProfiles;
	};

	// The game's defaults: each profile named "<default name> <n>" (text 21 of the word list), cleared
	SettingsFile makeDefaultSettings(std::string_view defaultName);
	// Profile_Clear (0x4160f0): profile `number` (0-5) cleared, named "<default name> <number + 1>"
	SettingsProfile makeDefaultProfile(std::string_view defaultName, size_t number);

	// False with `error` for a file cut short (the game would read garbage on; the caller falls back to defaults)
	bool parseSettingsFile(const std::vector<uint8>& data, SettingsFile& settings, std::string& error);

	std::vector<uint8> writeSettingsFile(const SettingsFile& settings);

}
