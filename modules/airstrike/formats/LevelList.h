/*
*	The AirStrike engine's level list (`maps\levels.txt`, `G_LoadLevelList` / `G_ParseLevel`;
*	docs/formats/text-definitions.md): the missions in play order, each an unnamed block of keys.
*
*	  std::vector<LevelDef> levels;
*	  ScriptError error;
*	  if (!loadLevelList(files, EngineVersion::AirStrike3DII, levels, error))
*	      report(error);
*/

#pragma once

#include "airstrike/EngineVersion.h"
#include "airstrike/formats/ScriptReader.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem;

	struct LevelDef
	{
		std::string mId;					// e.g. "mission1" (the original keeps 16 bytes before the name: see the page)
		std::string mName;					// e.g. "Mission 1: Tutorial"
		std::string mMap;					// the HMAP level file
		std::string mMusic;
		std::string mTextures;				// the terrain texture folder
		int32 mEnableHelic = -1;
		float mHeightMin = 0.0f;			// hmin
		float mHeightMax = 0.0f;			// hmax
		std::array<float, 9> mSun = {};		// 3 groups of 3: in the files, a colour, a direction and an ambient colour

		std::string mWaterTexture;			// water <texture> [<shine texture>, the sequels] <height> <value>
		std::string mWaterShine;
		float mWaterHeight = 0.0f;
		float mWaterValue = 0.0f;

		bool mNight = false;
		bool mFog = false;
		std::array<float, 3> mFogColor = {};
		float mFogNear = 0.0f;
		float mFogFar = 0.0f;

		bool mIntermission = false;
		std::array<float, 6> mIntermissionValues = {};
	};

	inline constexpr const char* LEVEL_LIST_PATH = "maps\\levels.txt";

	// The original keeps one empty record after the last level in its count, and fails at 32 levels ("Too many levels
	// in level-list file."): 31 is the most a list can hold. Throws ScriptException on a syntax error.
	std::vector<LevelDef> parseLevelList(std::string_view fileName, std::string_view text, EngineVersion version);

	bool loadLevelList(FileSystem& files, EngineVersion version, std::vector<LevelDef>& levels, ScriptError& error);

}
