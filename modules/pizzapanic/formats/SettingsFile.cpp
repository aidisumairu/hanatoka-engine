/*
*	settings.bin (see SettingsFile.h); the order is the game's `Settings_Read` / `Settings_Write` (0x416240,
*	0x4164b0), the defaults its `Profile_Clear` (0x4160f0). Little-endian dwords, the names zero-terminated.
*/

#include "pizzapanic/formats/SettingsFile.h"
#include "hanatoka/ByteReader.h"

#include <format>


namespace hanatoka::pizzapanic
{

	SettingsProfile makeDefaultProfile(std::string_view defaultName, size_t number)
	{
		SettingsProfile profile;
		profile.mName = std::format("{} {}", defaultName, number + 1);
		profile.mLevels[0].fill(-1);
		profile.mObstacles.fill(-1);
		return profile;
	}

	SettingsFile makeDefaultSettings(std::string_view defaultName)
	{
		SettingsFile settings;
		for (size_t n = 0; n < SETTINGS_PROFILES; ++n)
			settings.mProfiles[n] = makeDefaultProfile(defaultName, n);
		return settings;
	}

	bool parseSettingsFile(const std::vector<uint8>& data, SettingsFile& settings, std::string& error)
	{
		ByteReader reader(data);
		SettingsFile read;
		const auto cutShort = [&]()
		{
			error = std::format("settings.bin: cut short at byte {}", reader.position());
			return false;
		};

		if (!reader.has(5 * 4))
			return cutShort();
		read.mMusicVolume = reader.u32();
		read.mEffectsVolume = reader.u32();
		read.mFullscreen = reader.i32();
		read.mValue = reader.i32();
		read.mTrialTime = reader.u32();
		for (SettingsProfile& profile : read.mProfiles)
		{
			if (!reader.cString(profile.mName))
				return cutShort();
			if (profile.mName.size() >= SETTINGS_PROFILE_NAME_SIZE)
				profile.mName.resize(SETTINGS_PROFILE_NAME_SIZE - 1);	// the game would overrun the next name's slot
			if (!reader.has((profile.mValues.size() + SETTINGS_LEVEL_TABLES * SETTINGS_LEVEL_SLOTS + 128 + 100) * 4))
				return cutShort();
			for (int32& value : profile.mValues)
				value = reader.i32();
			// Level by level, the nine tables' values interleaved
			for (size_t level = 0; level < SETTINGS_LEVEL_SLOTS; ++level)
			{
				for (auto& table : profile.mLevels)
					table[level] = reader.i32();
			}
			for (int32& value : profile.mObstacles)
				value = reader.i32();
			for (int32& value : profile.mTable100)
				value = reader.i32();
		}
		settings = std::move(read);
		return true;
	}

	std::vector<uint8> writeSettingsFile(const SettingsFile& settings)
	{
		std::vector<uint8> bytes;
		const auto put = [&](int32 value)
		{
			for (int i = 0; i < 4; ++i)
				bytes.push_back(uint8(uint32(value) >> (i * 8)));
		};
		put(int32(settings.mMusicVolume));
		put(int32(settings.mEffectsVolume));
		put(settings.mFullscreen);
		put(settings.mValue);
		put(int32(settings.mTrialTime));
		for (const SettingsProfile& profile : settings.mProfiles)
		{
			bytes.insert(bytes.end(), profile.mName.begin(), profile.mName.end());
			bytes.push_back(0);
			for (int32 value : profile.mValues)
				put(value);
			for (size_t level = 0; level < SETTINGS_LEVEL_SLOTS; ++level)
			{
				for (const auto& table : profile.mLevels)
					put(table[level]);
			}
			for (int32 value : profile.mObstacles)
				put(value);
			for (int32 value : profile.mTable100)
				put(value);
		}
		return bytes;
	}

}
