/*
*	The level list (see LevelList.h). Every value must be on its key's line; unknown keys are skipped silently.
*	AirStrike 3D's parser (0x406340 in its January build) is the same but for `water`'s one texture.
*/

#include "airstrike/formats/LevelList.h"
#include "airstrike/formats/FileSystem.h"


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr bool NEXT_LINE = true;
		constexpr bool SAME_LINE = false;
		constexpr size_t MAX_RECORDS = 32;		// the levels and the empty record after them
	}


	std::vector<LevelDef> parseLevelList(std::string_view fileName, std::string_view text, EngineVersion version)
	{
		ScriptReader reader(fileName, text);
		std::vector<LevelDef> levels;

		while (true)
		{
			// The original takes a record before it knows whether a level follows (the empty one after the last)
			if (levels.size() >= MAX_RECORDS)
				reader.fail("Too many levels in level-list file.");
			if (!reader.next(NEXT_LINE))
				return levels;
			if (!reader.is("{"))
				reader.fail("'{' expected");

			LevelDef& level = levels.emplace_back();
			while (true)
			{
				if (!reader.next(NEXT_LINE))
					reader.fail("Unexpected end of file");
				if (reader.is("}"))
					break;

				if (reader.is("id"))
					level.mId = reader.nextString(SAME_LINE);
				else if (reader.is("name"))
					level.mName = reader.nextString(SAME_LINE);
				else if (reader.is("enableHelic"))
					level.mEnableHelic = reader.nextInteger(SAME_LINE);
				else if (reader.is("map"))
					level.mMap = reader.nextString(SAME_LINE);
				else if (reader.is("music"))
					level.mMusic = reader.nextString(SAME_LINE);
				else if (reader.is("textures"))
					level.mTextures = reader.nextString(SAME_LINE);
				else if (reader.is("hmin"))
					level.mHeightMin = reader.nextFloat(SAME_LINE);
				else if (reader.is("hmax"))
					level.mHeightMax = reader.nextFloat(SAME_LINE);
				else if (reader.is("sun"))
				{
					for (float& value : level.mSun)
						value = reader.nextFloat(SAME_LINE);
				}
				else if (reader.is("intermission"))
				{
					level.mIntermission = true;
					for (float& value : level.mIntermissionValues)
						value = reader.nextFloat(SAME_LINE);
				}
				else if (reader.is("water"))
				{
					level.mWaterTexture = reader.nextString(SAME_LINE);
					if (version != EngineVersion::AirStrike3D)
						level.mWaterShine = reader.nextString(SAME_LINE);
					level.mWaterHeight = reader.nextFloat(SAME_LINE);
					level.mWaterValue = reader.nextFloat(SAME_LINE);
				}
				else if (reader.is("fog"))
				{
					level.mFog = true;
					for (float& value : level.mFogColor)
						value = reader.nextFloat(SAME_LINE);
					level.mFogNear = reader.nextFloat(SAME_LINE);
					level.mFogFar = reader.nextFloat(SAME_LINE);
				}
				else if (reader.is("night"))
					level.mNight = true;
			}
		}
	}

	bool loadLevelList(FileSystem& files, EngineVersion version, std::vector<LevelDef>& levels, ScriptError& error)
	{
		levels.clear();
		const std::optional<std::vector<uint8>> data = files.read(LEVEL_LIST_PATH);
		if (!data)
		{
			error = ScriptError { "", 0, "G_LoadLevelList: Couldn't open '\\maps\\levels.txt'" };
			return false;
		}
		try
		{
			levels = parseLevelList(LEVEL_LIST_PATH, std::string_view(reinterpret_cast<const char*>(data->data()), data->size()),
				version);
		}
		catch (const ScriptException& exception)
		{
			error = exception.mError;
			return false;
		}
		return true;
	}

}
