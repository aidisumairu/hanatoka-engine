/*
*	hanatoka-airstrike: the AirStrike engine's files, for the reverse engineering.
*
*	  hanatoka-airstrike list <archive.apk>                       the entries of one archive
*	  hanatoka-airstrike mount <game folder>                      the archives in search order, the loose files over them
*	  hanatoka-airstrike extract <game folder> <path> <output>    one file, resolved as the game resolves it
*	  hanatoka-airstrike objects <game folder> [name]             the object definitions as the game loads them
*	  hanatoka-airstrike defs <game folder>                       levels, weapons, particle systems (and objects)
*	  hanatoka-airstrike maps <game folder>                       every level's map (HMAP) as the game loads it
*
*	Extracted files are the game's data: keep them out of the repo (the ignored `extracted/` folder).
*/

#include "airstrike/formats/FileSystem.h"
#include "airstrike/formats/LevelList.h"
#include "airstrike/formats/LevelMap.h"
#include "airstrike/formats/ObjectDefinitions.h"
#include "airstrike/formats/ParticleDefinitions.h"
#include "airstrike/formats/WeaponDefinitions.h"

#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <string_view>


using namespace hanatoka::airstrike;

namespace
{
	int usage()
	{
		printf("hanatoka-airstrike list <archive.apk>\n"
			"hanatoka-airstrike mount <game folder>\n"
			"hanatoka-airstrike extract <game folder> <path> <output file>\n"
			"hanatoka-airstrike objects <game folder> [name]\n"
			"hanatoka-airstrike defs <game folder>\n"
			"hanatoka-airstrike maps <game folder>\n");
		return 2;
	}

	bool mountOrReport(FileSystem& files, const char* gameFolder)
	{
		const bool mounted = files.mount(gameFolder);
		for (const std::string& error : files.getErrors())
			printf("error: %s\n", error.c_str());
		return mounted;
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
		if (!mountOrReport(files, gameFolder))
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
		if (!mountOrReport(files, gameFolder))
			return 1;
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

	void printObject(int index, const ObjectDef& def)
	{
		printf("#%d %s\n  type %d  model '%s'  skin '%s'  script '%s'\n", index, def.mName.c_str(), int(def.mType),
			def.mModel.c_str(), def.mSkin.c_str(), def.mScript.c_str());
		printf("  side %d  health %d  damage %d  speed %g  score %d  flags %#x  touch %#x  render %#x\n", int(def.mSide),
			def.mHealth, def.mDamage, def.mSpeed, def.mScore, def.mFlags, def.mTouch, def.mRenderFlags);
		printf("  blend %d  envmode %d  shadow %d  sort %d  scale %g  bbox %g %g %g\n", int(def.mBlend), int(def.mEnvMode),
			int(def.mShadow), int(def.mSort), def.mScale, def.mBoundingBoxScale[0], def.mBoundingBoxScale[1],
			def.mBoundingBoxScale[2]);
		for (const Attachment& attachment : def.mAttachments)
		{
			printf("  attach %s at %s%s%s%s%s\n", attachment.mObject.c_str(), attachment.mTag.c_str(),
				attachment.mAbsolute ? " abs" : "", attachment.mNightOnly ? " night" : "",
				attachment.mId.empty() ? "" : " id ", attachment.mId.c_str());
		}
	}

	int objects(const char* gameFolder, const char* name)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		ObjectTable table;
		ScriptError error;
		std::vector<std::string> warnings;
		const bool loaded = loadObjects(files, table, error, &warnings);
		for (const std::string& warning : warnings)
			printf("warning: %s\n", warning.c_str());
		if (!loaded)
		{
			printf("error: '%s' line %d: %s\n", error.mFile.c_str(), error.mLine, error.mMessage.c_str());
			return 1;
		}

		if (name != nullptr)
		{
			const int index = table.find(name);
			if (index == 0)
			{
				printf("unknown object '%s'\n", name);
				return 1;
			}
			printObject(index, table.get(index));
			return 0;
		}

		std::map<std::string, int> counts;
		for (size_t i = 1; i <= table.size(); ++i)
			++counts[table.get(int(i)).mName];
		size_t duplicates = 0;
		for (const auto& [objectName, count] : counts)
			duplicates += (count > 1) ? 1 : 0;
		printf("%zu objects parsed (%zu names defined more than once; the first definition counts)\n", table.size(),
			duplicates);
		return 0;
	}

	int printError(const ScriptError& error)
	{
		printf("error: '%s' line %d: %s\n", error.mFile.c_str(), error.mLine, error.mMessage.c_str());
		return 1;
	}

	// AirStrike 3D's executable is AirStrike3D.exe or game.exe; the sequels' names contain "II"
	EngineVersion guessVersion(const std::filesystem::path& gameFolder)
	{
		std::error_code error;
		for (const std::filesystem::directory_entry& child : std::filesystem::directory_iterator(gameFolder, error))
		{
			const std::string name = normalizeApkPath(child.path().filename().string());
			if (name.ends_with(".exe") && name.find(" ii") != std::string::npos)
				return EngineVersion::AirStrike3DII;
		}
		return EngineVersion::AirStrike3D;
	}

	int defs(const char* gameFolder)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		const EngineVersion version = guessVersion(gameFolder);
		printf("engine: %s\n", (version == EngineVersion::AirStrike3D) ? "AirStrike 3D" : "AirStrike 3D II");

		ScriptError error;
		std::vector<std::string> warnings;
		std::vector<LevelDef> levels;
		if (!loadLevelList(files, version, levels, error))
			return printError(error);
		printf("%zu levels:\n", levels.size());
		for (const LevelDef& level : levels)
			printf("  %-12s %-36s %s%s%s\n", level.mId.c_str(), level.mName.c_str(), level.mMap.c_str(),
				level.mNight ? "  night" : "", level.mIntermission ? "  intermission" : "");

		ObjectTable objects;
		if (!loadObjects(files, objects, error, &warnings))
			return printError(error);
		WeaponTable weapons;
		if (!loadWeapons(files, objects, weapons, error, &warnings))
			return printError(error);
		ParticleTable particles;
		if (!loadParticles(files, particles, error))
			return printError(error);
		for (const std::string& warning : warnings)
			printf("warning: %s\n", warning.c_str());
		printf("%zu objects, %zu weapons, %zu particle systems\n", objects.size(), weapons.size(), particles.size());
		return 0;
	}

	int maps(const char* gameFolder)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		ScriptError error;
		std::vector<LevelDef> levels;
		if (!loadLevelList(files, guessVersion(gameFolder), levels, error))
			return printError(error);
		ObjectTable objects;
		std::vector<std::string> objectWarnings;
		if (!loadObjects(files, objects, error, &objectWarnings))
			return printError(error);

		int failures = 0;
		for (const LevelDef& level : levels)
		{
			LevelMap map;
			std::string mapError;
			std::vector<std::string> warnings;
			if (!loadLevelMap(files, level.mMap, objects, map, mapError, &warnings))
			{
				printf("  %-12s %s\n", level.mId.c_str(), mapError.c_str());
				++failures;
				continue;
			}
			size_t paths = 0;
			size_t scripts = 0;
			for (const MapObject& object : map.mObjects)
			{
				paths += object.mHasPath ? 1 : 0;
				scripts += object.mScript.empty() ? 0 : 1;
			}
			printf("  %-12s %-24s %2ux%-3u %5zu objects (%3zu types), %3zu paths, %2zu scripts, %2d stars%s\n",
				level.mId.c_str(), level.mMap.c_str(), map.mWidth, map.mLength, map.mObjects.size(), map.mTypeNames.size(),
				paths, scripts, map.mStarCount, warnings.empty() ? "" : "  (unknown objects!)");
			for (const std::string& warning : warnings)
				printf("      %s\n", warning.c_str());
		}
		return (failures == 0) ? 0 : 1;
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
	if (command == "objects" && (argc == 3 || argc == 4))
		return objects(argv[2], (argc == 4) ? argv[3] : nullptr);
	if (command == "defs" && argc == 3)
		return defs(argv[2]);
	if (command == "maps" && argc == 3)
		return maps(argv[2]);
	return usage();
}
