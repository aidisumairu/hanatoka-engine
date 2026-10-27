/*
*	The game data setup (docs/data-setup.md): the player's game folder, or a zip of it, is read once; the data files the
*	engine reads are copied into Hanatoka's user folder as `data/`, with what the game takes from its executable as
*	`data/dataexe.bin` and the copy described in `data/manifest.json`. Later starts check the manifest and play from there.
*
*	The supported versions are identified by the SHA-1 of their data files; the executable must be there and be the one
*	the game knows (user, 2026-10-25: otherwise the setup refuses), Hanatoka never runs it.
*
*	  std::string error;
*	  const GameVersion* version = checkGameData(userData / "data", versions, error);
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>


namespace hanatoka::app
{

	struct GameFile
	{
		std::string mPath;			// relative to the game folder, '/' between folders (matched case-insensitively)
		std::string mSha1;			// 40 lowercase hex digits
		uint64 mSize = 0;			// in bytes (the file lists and the executable: a zip in any layout matched by it)
	};

	struct GameVersion
	{
		std::string mName;			// e.g. "2.51"
		std::vector<GameFile> mFiles;			// what identifies it (the first one also where the game's top is)
		std::vector<GameFile> mDataFiles;		// every file under its data folder (hanatoka-airstrike files): a source
												// without the game's folders set up by these files' SHA-1
	};

	// dataexe.bin's entries: a key ("pages/2/title") and the bytes the executable has there, in order
	using ExecutableData = std::vector<std::pair<std::string, std::string>>;

	struct GameDataSetup
	{
		std::filesystem::path mSource;				// the game folder, or a zip of it (the game at any depth inside, or
													// its files in any layout: matched by the versions' mDataFiles)
		std::filesystem::path mUserData;			// the data goes to <user data>/data
		std::string mGameName;
		std::string mHanatokaVersion;
		const std::vector<GameVersion>* mVersions = nullptr;
		GameFile mExecutable;						// empty path: the game takes nothing from it
		std::function<std::optional<ExecutableData>(std::vector<uint8>)> mReadExecutable;
		std::function<void(size_t done, size_t total)> mProgress;		// after each file copied (may be empty)
	};

	// The whole setup (written to data.partial/, renamed to data/ at the end): the version set up, or null with outError
	// (a message for the player; nothing of an earlier setup is touched then)
	const GameVersion* setUpGameData(const GameDataSetup& setup, std::string& outError);

	// The data folder a setup wrote, checked by its manifest (every file there with its size): its version, or null with
	// outError (no setup yet, or a broken one)
	const GameVersion* checkGameData(const std::filesystem::path& dataFolder, const std::vector<GameVersion>& versions,
		std::string& outError);

	// dataexe.bin: "HNTKEXE1", the format (u32), the entry count (u32), each a key (u16 size + UTF-8) and a value (u32 size
	// + bytes), little-endian
	bool writeExecutableData(const std::filesystem::path& path, const ExecutableData& data);
	std::optional<ExecutableData> readExecutableData(const std::filesystem::path& path);

}
