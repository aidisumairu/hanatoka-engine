/*
*	The player's progress across games: the original's game.bin (G_LoadBin 0x4069e0, G_SaveBin 0x406c70: the levels and
*	helicopters open, the last game's level, the top scores; docs/game/menus.md, "The progress"), kept by Hanatoka in
*	`progress.json` in the user data folder (the game's folder stays untouched). The defaults are the title's (each game
*	repo gives its executable's tables).
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <filesystem>
#include <string>
#include <vector>


namespace hanatoka::airstrike
{

	struct Progress
	{
		struct Entry
		{
			std::string mId;				// a level id ("mission1") or a helicopter's object name ("player_1")
			bool mOpen = false;
		};

		struct Score
		{
			std::string mName;
			int32 mScore = 0;
			int32 mLevel = 0;
		};

		std::vector<Entry> mLevels;			// 0x49df60, in the start-game menu's order
		std::vector<Entry> mHelicopters;	// 0x49ddf8, in Choose Helicopter's order
		int32 mLastLevel = -1;				// 0x49ddf4: the last game's level index (−1 none)
		std::vector<Score> mScores;			// 0x49db78, best first

		// Read over the defaults already set (entries matched by id; unknown ones ignored); false when the file is broken
		// (it's set aside as progress.json.bad). No file: true, the defaults kept
		bool load(const std::filesystem::path& path);
		bool save(const std::filesystem::path& path) const;
		// The top scores' place for a score (0x414610: before the first it isn't below; 15 or more: none)
		size_t scorePlace(int32 score) const;
		// 0x4146c0: the score inserted at its place, the ones below it moved down, at most 15 kept
		void insertScore(const Score& score);
		static constexpr size_t TOP_SCORES = 15;
	};

}
