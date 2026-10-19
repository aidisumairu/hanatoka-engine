/*
*	The player's game folder (docs/design.md "First start"): the supported versions are identified by the SHA-1 of their
*	data files, not by the executable (the player's may be patched, and Hanatoka doesn't run it).
*
*	  const GameVersion* version = identifyGameVersion(folder, game.getSupportedVersions());
*/

#pragma once

#include <filesystem>
#include <string>
#include <vector>


namespace hanatoka::app
{

	struct GameFile
	{
		std::string mPath;			// relative to the game folder, '/' between folders (matched case-insensitively)
		std::string mSha1;			// 40 lowercase hex digits
	};

	struct GameVersion
	{
		std::string mName;			// e.g. "2.51"
		std::vector<GameFile> mFiles;
	};

	// The first version whose files are all there with these hashes; null if none matches
	const GameVersion* identifyGameVersion(const std::filesystem::path& folder, const std::vector<GameVersion>& versions);

	// A file of the folder by its relative path, the case of each name as found on disk (Linux, Android); empty if missing
	std::filesystem::path findGameFile(const std::filesystem::path& folder, std::string_view relativePath);

}
