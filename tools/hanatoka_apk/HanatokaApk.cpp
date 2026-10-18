/*
*	hanatoka-apk: the AirStrike `.apk` archives and the game's file lookup, for the reverse engineering.
*
*	  hanatoka-apk list <archive.apk>                       the entries of one archive
*	  hanatoka-apk mount <game folder>                      the archives in search order, the loose files that override them
*	  hanatoka-apk extract <game folder> <path> <output>    one file, resolved as the game resolves it
*
*	Extracted files are the game's data: keep them out of the repo (the ignored `extracted/` folder).
*/

#include "airstrike/formats/FileSystem.h"

#include <cstdio>
#include <fstream>
#include <set>
#include <string>
#include <string_view>


using namespace hanatoka::airstrike;

namespace
{
	int usage()
	{
		printf("hanatoka-apk list <archive.apk>\n"
			"hanatoka-apk mount <game folder>\n"
			"hanatoka-apk extract <game folder> <path> <output file>\n");
		return 2;
	}

	int list(const char* path)
	{
		ApkArchive archive;
		if (!archive.open(path))
		{
			printf("error: %s\n", archive.getError().c_str());
			return 1;
		}
		size_t encrypted = 0;
		for (const ApkEntry& entry : archive.getEntries())
		{
			printf("%10u %10u %s %s\n", entry.mOffset, entry.mSize, entry.mEncrypted ? "x" : "-", entry.mPath.c_str());
			encrypted += entry.mEncrypted ? 1 : 0;
		}
		printf("%zu entries, %zu encrypted\n", archive.getEntries().size(), encrypted);
		return 0;
	}

	int mount(const char* gameFolder)
	{
		FileSystem files;
		const bool mounted = files.mount(gameFolder);
		for (const std::string& error : files.getErrors())
			printf("error: %s\n", error.c_str());
		if (!mounted)
			return 1;

		printf("archives in search order:\n");
		for (const auto& archive : files.getArchives())
			printf("  %-12s %5zu entries\n", archive->getPath().filename().string().c_str(), archive->getEntries().size());

		// Archive entries the game reads from somewhere else: a loose file, or an archive earlier in the search order
		size_t overriddenByLoose = 0;
		size_t overriddenByArchive = 0;
		std::set<std::string> archivePaths;
		for (const auto& archive : files.getArchives())
		{
			for (const ApkEntry& entry : archive->getEntries())
			{
				const bool first = archivePaths.insert(entry.mPath).second;
				if (files.getLooseFiles().contains(entry.mPath))
					++overriddenByLoose;
				else if (!first)
					++overriddenByArchive;
			}
		}
		size_t looseOnly = 0;
		for (const auto& [path, file] : files.getLooseFiles())
			looseOnly += archivePaths.contains(path) ? 0 : 1;
		printf("loose files: %zu (%zu not in any archive)\n", files.getLooseFiles().size(), looseOnly);
		printf("archive entries overridden by a loose file: %zu\n", overriddenByLoose);
		printf("archive entries overridden by an earlier archive: %zu\n", overriddenByArchive);
		return 0;
	}

	int extract(const char* gameFolder, const char* path, const char* output)
	{
		FileSystem files;
		if (!files.mount(gameFolder))
		{
			for (const std::string& error : files.getErrors())
				printf("error: %s\n", error.c_str());
			return 1;
		}
		const FileSystem::Location location = files.locate(path);
		const std::optional<std::vector<uint8>> data = files.read(path);
		if (!data)
		{
			printf("error: '%s' not found\n", path);
			return 1;
		}
		std::ofstream file(output, std::ios::binary);
		if (!file.write(reinterpret_cast<const char*>(data->data()), std::streamsize(data->size())))
		{
			printf("error: can't write '%s'\n", output);
			return 1;
		}
		printf("%zu bytes from %s\n", data->size(), (location.mSource == FileSystem::Source::Loose)
			? "a loose file" : location.mArchive->getPath().filename().string().c_str());
		return 0;
	}
}


int main(int argc, char* argv[])
{
	const std::string_view command = (argc > 1) ? argv[1] : "";
	if (command == "list" && argc == 3)
		return list(argv[2]);
	if (command == "mount" && argc == 3)
		return mount(argv[2]);
	if (command == "extract" && argc == 5)
		return extract(argv[2], argv[3], argv[4]);
	return usage();
}
