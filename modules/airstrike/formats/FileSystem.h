/*
*	The AirStrike engine's file lookup (`F_Init`, `F_FOpen`; docs/formats/apk.md "Lookup"): the archives in the game's
*	`data` folder, searched in descending file name order (pak4 before pak0), and loose files under `data`, which take
*	precedence over every archive (except for the sequels' sounds and music: Lookup::ArchivesFirst). Loose paths match
*	case-insensitively, as on the originals' Windows file system.
*
*	  FileSystem files;
*	  files.mount(gameFolder);
*	  std::optional<std::vector<uint8>> text = files.read("maps\\levels.txt");
*/

#pragma once

#include "airstrike/formats/Apk.h"

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem
	{
	public:
		enum class Source
		{
			None,
			Loose,
			Archive
		};

		enum class Lookup
		{
			LooseFirst,					// F_FOpen
			ArchivesFirst				// the sequels' sounds and music (0x406440): the loose file only when no archive has it
		};

		struct Location
		{
			Source mSource = Source::None;
			std::filesystem::path mLoosePath;		// Source::Loose
			ApkArchive* mArchive = nullptr;			// Source::Archive
			const ApkEntry* mEntry = nullptr;		// Source::Archive
		};

	public:
		// Finds the `data` folder (any letter case), opens its `.apk` archives and indexes the loose files. False without a
		// `data` folder; archives that fail to open are skipped and listed in getErrors(), as the original skips them.
		bool mount(const std::filesystem::path& gameFolder);
		void unmount();

		const std::filesystem::path& getDataFolder() const						{ return mDataFolder; }
		const std::vector<std::unique_ptr<ApkArchive>>& getArchives() const		{ return mArchives; }	// in search order
		const std::vector<std::string>& getErrors() const						{ return mErrors; }
		const std::map<std::string, std::filesystem::path>& getLooseFiles() const	{ return mLooseFiles; }	// by normalised path

		// Where the game would read a file from: the loose file, the first archive in search order (in the lookup's order)
		Location locate(std::string_view path, Lookup lookup = Lookup::LooseFirst) const;

		std::optional<std::vector<uint8>> read(std::string_view path, Lookup lookup = Lookup::LooseFirst);

		// The game's folder walk (`F_FindFirst` / `F_FindNext`): every archive entry whose path starts with `folder`,
		// archives in search order, entries in directory order, an entry in several archives once per archive (there is
		// no extension check); only when no archive has any, the loose files `data\<folder>\*.<extension>` (not in
		// subfolders), in name order. The paths are for read(), which then prefers a loose copy as always.
		std::vector<std::string> list(std::string_view folder, std::string_view extension) const;

	private:
		std::filesystem::path mDataFolder;
		std::vector<std::unique_ptr<ApkArchive>> mArchives;
		std::vector<std::string> mErrors;
		std::map<std::string, std::filesystem::path> mLooseFiles;
	};

}
