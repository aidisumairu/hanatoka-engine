/*
*	hanatoka-airstrike: the AirStrike engine's files, for the reverse engineering.
*
*	  hanatoka-airstrike list <archive.apk>                       the entries of one archive
*	  hanatoka-airstrike mount <game folder>                      the archives in search order, the loose files over them
*	  hanatoka-airstrike extract <game folder> <path> <output>    one file, resolved as the game resolves it
*	  hanatoka-airstrike objects <game folder> [name]             the object definitions as the game loads them
*	  hanatoka-airstrike defs <game folder>                       levels, weapons, particle systems (and objects)
*	  hanatoka-airstrike maps <game folder>                       every level's map (HMAP) as the game loads it
*	  hanatoka-airstrike models <game folder> [path]              every model (MDL) and its texture, or one model
*	  hanatoka-airstrike textures <game folder>                   every TGA image
*	  hanatoka-airstrike sounds <game folder>                     every WAV sound decoded and every music module
*	                                                              rendered for 10 seconds (the archives-first lookup)
*	  hanatoka-airstrike terrain <game folder> [level id [output]]  every level's terrain as the game builds it; with
*	                                                              an output folder, that level's generated textures
*	                                                              and sunlight as TGA files
*	  hanatoka-airstrike script <game folder> <path>              a compiled script (RCSL) as a listing
*	  hanatoka-airstrike scripts <game folder>                    every script, checked; the ones objects and maps name
*	  hanatoka-airstrike vm <game folder>                         every script's events run on stub engine built-ins:
*	                                                              what the virtual machine trips over
*	  hanatoka-airstrike run <game folder> <level id> [frames] [p_action] [fps]
*	                                                              a level played headless (60 frames per second, player
*	                                                              1 holding the p_action bits given, e.g. 0x11 ahead and
*	                                                              firing; fps another rate): the entities each second,
*	                                                              the stubs called
*	  hanatoka-airstrike pack <game folder> <output.zip>          what the game data setup needs (the data folder, the
*	                                                              executable it accepts) zipped under one top folder,
*	                                                              deflated: the setup's test zips
*	  hanatoka-airstrike files <game folder>                      every file under the data folder and the executables
*	                                                              (path, SHA-1, size) as a game repo's version list:
*	                                                              zips in any layout matched by them
*
*	Extracted files and packed zips are the game's data: keep them out of the repo (the ignored `extracted/` and `games/`
*	folders).
*/

#include "airstrike/formats/FileSystem.h"
#include "airstrike/game/World.h"
#include "airstrike/formats/LevelList.h"
#include "airstrike/formats/LevelMap.h"
#include "airstrike/formats/ModelFile.h"
#include "airstrike/formats/ObjectDefinitions.h"
#include "airstrike/formats/ParticleDefinitions.h"
#include "airstrike/formats/Texture.h"
#include "airstrike/formats/WeaponDefinitions.h"
#include "airstrike/script/ScriptBuiltins.h"
#include "airstrike/script/ScriptDisassembler.h"
#include "airstrike/script/ScriptMachine.h"
#include "airstrike/world/Terrain.h"
#include "hanatoka/audio/Mixer.h"
#include "hanatoka/audio/ModulePlayer.h"
#include "hanatoka/zip/Zip.h"
#include "hanahanu/core/File.h"
#include "hanahanu/core/Sha1.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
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
			"hanatoka-airstrike maps <game folder>\n"
			"hanatoka-airstrike models <game folder> [path]\n"
			"hanatoka-airstrike textures <game folder>\n"
			"hanatoka-airstrike sounds <game folder>\n"
			"hanatoka-airstrike terrain <game folder> [level id [output folder]]\n"
			"hanatoka-airstrike script <game folder> <path>\n"
			"hanatoka-airstrike scripts <game folder>\n"
			"hanatoka-airstrike vm <game folder>\n"
			"hanatoka-airstrike run <game folder> <level id> [frames] [p_action] [fps]\n"
			"hanatoka-airstrike pack <game folder> <output.zip>\n"
			"hanatoka-airstrike files <game folder>\n");
		return 2;
	}

	int pack(const char* gameFolder, const char* output)
	{
		const std::filesystem::path folder = std::filesystem::absolute(gameFolder).lexically_normal();
		const std::string top = (folder.has_filename() ? folder : folder.parent_path()).filename().string();
		auto lower = [](std::string text) { std::transform(text.begin(), text.end(), text.begin(), [](char c) { return char(std::tolower(uint8(c))); }); return text; };
		// Only the executables the setup accepts (the game repos' title.mExecutable): not AirStrike 3D's January build
		// (AirStrike3D.orig.exe, refused) nor launchers
		constexpr std::string_view EXECUTABLES[] = { "airstrike3d.exe", "airstrike3d ii.exe", "airstrike3d ii - gulf.exe" };
		std::vector<std::filesystem::path> files;
		std::error_code error;
		for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder, error))
		{
			const std::string name = lower(entry.path().filename().string());
			if (entry.is_regular_file() && std::find(std::begin(EXECUTABLES), std::end(EXECUTABLES), name) != std::end(EXECUTABLES))
				files.push_back(entry.path());
			else if (entry.is_directory() && name == "data")
			{
				for (const std::filesystem::directory_entry& data : std::filesystem::recursive_directory_iterator(entry.path()))
				{
					if (data.is_regular_file())
						files.push_back(data.path());
				}
			}
		}
		if (error || files.empty())
		{
			printf("error: nothing to pack in %s\n", gameFolder);
			return 1;
		}
		hanatoka::ZipWriter zip;
		if (!zip.open(output))
		{
			printf("error: %s can't be written\n", output);
			return 1;
		}
		uint64 bytes = 0;
		for (const std::filesystem::path& file : files)
		{
			const std::optional<std::vector<uint8>> data = hanatoka::file::readBinary(file);
			const std::string name = top + "/" + std::filesystem::relative(file, folder).generic_string();
			if (!data || !zip.add(name, *data, true))
			{
				printf("error: %s couldn't be packed\n", name.c_str());
				return 1;
			}
			bytes += data->size();
		}
		if (!zip.close())
		{
			printf("error: %s couldn't be finished\n", output);
			return 1;
		}
		printf("%zu files (%llu MB) packed into %s\n", files.size(), (unsigned long long)(bytes >> 20), output);
		return 0;
	}

	// Printed as C++ initializers for a version's mDataFiles (the game repos' source/files-<version>.inc), the top
	// folder's executables as a comment for title.mExecutable
	int listFiles(const char* gameFolder)
	{
		const std::filesystem::path folder = std::filesystem::absolute(gameFolder).lexically_normal();
		auto lower = [](std::string text) { std::transform(text.begin(), text.end(), text.begin(), [](char c) { return char(std::tolower(uint8(c))); }); return text; };
		auto line = [](const std::filesystem::path& file, const std::string& name) -> bool
		{
			const std::optional<std::vector<uint8>> data = hanatoka::file::readBinary(file);
			if (!data)
				return false;
			printf("{ \"%s\", \"%s\", %zu },\n", name.c_str(), hanatoka::sha1Hex(data->data(), data->size()).c_str(), data->size());
			return true;
		};
		std::error_code error;
		std::vector<std::string> names;
		for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder, error))
		{
			if (entry.is_regular_file() && lower(entry.path().extension().string()) == ".exe")
			{
				printf("// ");
				line(entry.path(), entry.path().filename().string());
			}
		}
		const std::filesystem::path data = folder / "data";
		for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(data, error))
		{
			if (entry.is_regular_file())
				names.push_back(std::filesystem::relative(entry.path(), folder).generic_string());
		}
		std::sort(names.begin(), names.end());
		for (const std::string& name : names)
		{
			if (!line(folder / name, name))
			{
				printf("error: %s can't be read\n", name.c_str());
				return 1;
			}
		}
		if (error || names.empty())
		{
			printf("error: no data folder in %s\n", gameFolder);
			return 1;
		}
		return 0;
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

	EngineVersion guessVersion(const std::filesystem::path& gameFolder);

	int objects(const char* gameFolder, const char* name)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		ObjectTable table;
		table.setVersion(guessVersion(gameFolder));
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
		// (A set-up data folder: no executable, its manifest's "Game" names the sequels "AirStrike 3D II…")
		std::ifstream manifest(gameFolder / "manifest.json");
		const std::string text((std::istreambuf_iterator<char>(manifest)), std::istreambuf_iterator<char>());
		if (text.find("\"AirStrike 3D II") != std::string::npos)
			return EngineVersion::AirStrike3DII;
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
		objects.setVersion(version);
		if (!loadObjects(files, objects, error, &warnings))
			return printError(error);
		WeaponTable weapons;
		if (!loadWeapons(files, objects, weapons, error, &warnings))
			return printError(error);
		ParticleTable particles;
		particles.setVersion(version);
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

	// Every file with the extension, in the archives or loose (normalised paths, once each)
	std::vector<std::string> allFiles(const FileSystem& files, std::string_view extension)
	{
		std::set<std::string> paths;
		for (const auto& archive : files.getArchives())
		{
			for (const ApkEntry& entry : archive->getEntries())
				paths.insert(normalizeApkPath(entry.mPath));
		}
		for (const auto& [path, file] : files.getLooseFiles())
			paths.insert(path);
		std::vector<std::string> result;
		for (const std::string& path : paths)
		{
			if (path.ends_with(extension))
				result.push_back(path);
		}
		return result;
	}

	void printModel(const std::string& path, const Model& model)
	{
		printf("%s: version %u, %s normals, texture '%s', radius %g\n", path.c_str(), model.mVersion,
			model.mSmoothNormals ? "smooth" : "flat", model.mTexture.c_str(), model.mRadius);
		printf("  box %g %g %g .. %g %g %g\n", model.mMins[0], model.mMins[1], model.mMins[2], model.mMaxs[0], model.mMaxs[1],
			model.mMaxs[2]);
		printf("  %zu vertices, %zu texture coordinates, %zu faces, %zu normals, %zu tags\n", model.mVertices.size(),
			model.mTexCoords.size(), model.mFaces.size(), model.mNormals.size(), model.mTags.size());
		for (const ModelTag& tag : model.mTags)
			printf("  tag %-24s at %g %g %g\n", tag.mName.c_str(), tag.mOrigin[0], tag.mOrigin[1], tag.mOrigin[2]);
	}

	int models(const char* gameFolder, const char* onePath)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		const EngineVersion version = guessVersion(gameFolder);
		printf("engine: %s\n", (version == EngineVersion::AirStrike3D) ? "AirStrike 3D" : "AirStrike 3D II");

		const std::vector<std::string> paths = (onePath != nullptr) ? std::vector<std::string> { onePath } : allFiles(files, ".mdl");
		size_t loaded = 0;
		size_t smooth = 0;
		size_t withTags = 0;
		size_t untextured = 0;
		size_t textured = 0;
		std::map<std::string, std::string> missingTextures;		// name → a model using it
		for (const std::string& path : paths)
		{
			Model model;
			std::string error;
			std::vector<std::string> warnings;
			const bool ok = loadModel(files, path, model, error, &warnings);
			for (const std::string& warning : warnings)
				printf("warning: %s\n", warning.c_str());
			if (!ok)
			{
				printf("error: %s\n", error.c_str());
				continue;
			}
			++loaded;
			smooth += model.mSmoothNormals ? 1 : 0;
			withTags += model.mTags.empty() ? 0 : 1;
			if (onePath != nullptr)
				printModel(path, model);

			if (model.mTexture.empty())
			{
				++untextured;
				continue;
			}
			TgaImage image;
			std::string texturePath;
			std::vector<std::string> textureWarnings;
			if (loadTexture(files, model.mTexture, version, image, texturePath, error, &textureWarnings))
			{
				++textured;
				if (onePath != nullptr)
					printf("  texture %s: %u x %u\n", texturePath.c_str(), image.mWidth, image.mHeight);
			}
			else
				missingTextures.emplace(model.mTexture, path + ": " + error);
			for (const std::string& warning : textureWarnings)
				printf("warning: %s\n", warning.c_str());
		}

		printf("%zu of %zu models loaded (%zu smooth, %zu with tags); textures: %zu loaded, %zu without a name, %zu names "
			"not loaded:\n", loaded, paths.size(), smooth, withTags, textured, untextured, missingTextures.size());
		for (const auto& [name, where] : missingTextures)
			printf("  '%s' (%s)\n", name.c_str(), where.c_str());
		if (onePath != nullptr)
			return (loaded == paths.size()) ? 0 : 1;

		// What the objects use: a model with the definition's skin; without a skin, the model's own texture
		ObjectTable objects;
		ScriptError scriptError;
		if (!loadObjects(files, objects, scriptError))
			return printError(scriptError);
		size_t withModel = 0;
		size_t withSkin = 0;
		size_t skinFound = 0;
		size_t modelTextureFound = 0;
		std::set<std::string> missingSkins;
		std::set<std::string> skinlessModels;
		for (size_t i = 1; i <= objects.size(); ++i)
		{
			const ObjectDef& def = objects.get(int(i));
			if (def.mModel.empty())
				continue;
			++withModel;
			if (!def.mSkin.empty())
			{
				++withSkin;
				if (findTexture(files, def.mSkin, version))
					++skinFound;
				else if (findTexture(files, def.mSkin, EngineVersion::AirStrike3D))
					missingSkins.insert(def.mSkin + " (only in an archive: the sequels' D3DX loader can't see it)");
				else
					missingSkins.insert(def.mSkin);
				continue;
			}
			Model model;
			std::string error;
			if (loadModel(files, def.mModel, model, error) && findTexture(files, model.mTexture, version))
				++modelTextureFound;
			else
				skinlessModels.insert(def.mModel + " ('" + model.mTexture + "')");
		}
		printf("objects with a model: %zu; with a skin: %zu (%zu found); without: %zu (%zu with a model texture found)\n",
			withModel, withSkin, skinFound, withModel - withSkin, modelTextureFound);
		for (const std::string& skin : missingSkins)
			printf("  skin not found: '%s'\n", skin.c_str());
		for (const std::string& model : skinlessModels)
			printf("  no skin, no model texture: %s\n", model.c_str());
		return (loaded == paths.size()) ? 0 : 1;
	}

	int textures(const char* gameFolder)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		const std::vector<std::string> paths = allFiles(files, ".tga");
		std::map<std::string, size_t> kinds;
		size_t loaded = 0;
		uint32 largest = 0;
		size_t notPowerOfTwo = 0;
		for (const std::string& path : paths)
		{
			const std::optional<std::vector<uint8>> data = files.read(path);
			TgaImage image;
			std::string error;
			std::vector<std::string> warnings;
			const bool ok = data && parseTga(path, *data, image, error, &warnings);
			for (const std::string& warning : warnings)
				printf("warning: %s\n", warning.c_str());
			if (!ok)
			{
				printf("error: %s\n", data ? error.c_str() : (path + " can't be read").c_str());
				continue;
			}
			++loaded;
			++kinds[std::format("type {}, {} bits, alpha bits {}", image.mType, image.mBits, image.mAlphaBits)];
			largest = std::max({ largest, image.mWidth, image.mHeight });
			const auto powerOfTwo = [](uint32 n) { return n != 0 && (n & (n - 1)) == 0; };
			notPowerOfTwo += (powerOfTwo(image.mWidth) && powerOfTwo(image.mHeight)) ? 0 : 1;
		}
		printf("%zu of %zu TGA images loaded; largest side %u; %zu not power-of-two sized\n", loaded, paths.size(), largest,
			notPowerOfTwo);
		for (const auto& [kind, count] : kinds)
			printf("  %-36s %5zu\n", kind.c_str(), count);
		return (loaded == paths.size()) ? 0 : 1;
	}

	int sounds(const char* gameFolder)
	{
		using namespace hanatoka::audio;
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		std::map<std::string, size_t> kinds;
		size_t loaded = 0, total = 0;
		for (const std::string& path : allFiles(files, ".wav"))
		{
			++total;
			const std::optional<std::vector<uint8>> data = files.read(path, FileSystem::Lookup::ArchivesFirst);
			PcmSound sound;
			std::string error;
			if (!data || !decodeWav(*data, sound, error))
			{
				printf("error: %s: %s\n", path.c_str(), data ? error.c_str() : "can't be read");
				continue;
			}
			++loaded;
			const int bits = (data->size() > 34) ? ((*data)[34] | ((*data)[35] << 8)) : 0;
			++kinds[std::format("{} channel(s), {} Hz, {} bits", sound.mChannels, sound.mRate, bits)];
		}
		printf("%zu of %zu WAV sounds decoded\n", loaded, total);
		for (const auto& [kind, count] : kinds)
			printf("  %-36s %5zu\n", kind.c_str(), count);

		// Every module: 10 seconds at 48 kHz, the peak level (silence would mean a sample format libopenmpt lacks)
		bool allPlayed = (loaded == total);
		for (const char* extension : { ".mo3", ".xm", ".it", ".s3m", ".mod" })
		{
			for (const std::string& path : allFiles(files, extension))
			{
				const std::optional<std::vector<uint8>> data = files.read(path, FileSystem::Lookup::ArchivesFirst);
				ModulePlayer player;
				std::string error;
				if (!data || !player.load(*data, false, error))
				{
					printf("error: %s: %s\n", path.c_str(), data ? error.c_str() : "can't be read");
					allPlayed = false;
					continue;
				}
				std::vector<float> stereo(48000 * 10 * 2, 0.0f);
				player.mixInto(stereo.data(), 48000 * 10, 48000, 1.0f);
				float peak = 0.0f;
				for (float sample : stereo)
					peak = std::max(peak, std::abs(sample));
				printf("%-28s %8zu bytes, peak %.3f in 10 s\n", path.c_str(), data->size(), double(peak));
				allPlayed = allPlayed && peak > 0.0f;
			}
		}
		return allPlayed ? 0 : 1;
	}

	int script(const char* gameFolder, const char* path)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		ScriptFile file;
		std::string error;
		std::vector<std::string> warnings;
		const bool ok = loadScript(files, path, file, error, &warnings);
		for (const std::string& warning : warnings)
			printf("warning: %s\n", warning.c_str());
		if (!ok)
		{
			printf("error: %s\n", error.c_str());
			return 1;
		}
		for (const std::string& line : disassembleScript(file))
			printf("%s\n", line.c_str());
		for (const std::string& problem : checkScript(file, guessVersion(gameFolder)))
			printf("problem: %s\n", problem.c_str());
		return 0;
	}

	int scripts(const char* gameFolder)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		const EngineVersion version = guessVersion(gameFolder);

		// Every RCSL file, whatever its extension
		std::vector<std::string> paths = allFiles(files, ".scr");
		for (const std::string& path : allFiles(files, ".sc"))
			paths.push_back(path);
		size_t loaded = 0;
		size_t instructions = 0;
		std::map<std::string, size_t> problems;
		std::map<std::string, size_t> functionUse;
		for (const std::string& path : paths)
		{
			ScriptFile file;
			std::string error;
			std::vector<std::string> warnings;
			const bool ok = loadScript(files, path, file, error, &warnings);
			for (const std::string& warning : warnings)
				printf("warning: %s\n", warning.c_str());
			if (!ok)
			{
				printf("error: %s\n", error.c_str());
				continue;
			}
			++loaded;
			instructions += file.mCode.size();
			for (const std::string& name : file.mFunctions)
				++functionUse[name];
			for (const std::string& problem : checkScript(file, version))
			{
				if (++problems[problem] <= 3)
					printf("problem: %s: %s\n", path.c_str(), problem.c_str());
			}
		}
		printf("%zu of %zu scripts loaded, %zu instructions; %zu built-ins used; %zu kinds of problem\n", loaded, paths.size(),
			instructions, functionUse.size(), problems.size());

		// The scripts the game would load: objects' `script`, map objects' scripts
		ScriptError scriptError;
		ObjectTable objects;
		if (!loadObjects(files, objects, scriptError))
			return printError(scriptError);
		std::vector<LevelDef> levels;
		if (!loadLevelList(files, version, levels, scriptError))
			return printError(scriptError);
		std::set<std::string> referenced;
		for (size_t i = 1; i <= objects.size(); ++i)
		{
			if (!objects.get(int(i)).mScript.empty())
				referenced.insert(normalizeApkPath(objects.get(int(i)).mScript));
		}
		for (const LevelDef& level : levels)
		{
			LevelMap map;
			std::string error;
			if (!loadLevelMap(files, level.mMap, objects, map, error))
				continue;
			for (const MapObject& object : map.mObjects)
			{
				if (!object.mScript.empty())
					referenced.insert(normalizeApkPath(object.mScript));
			}
		}
		size_t missing = 0;
		for (const std::string& path : referenced)
		{
			if (files.locate(path).mSource == FileSystem::Source::None)
			{
				if (++missing <= 10)
					printf("  referenced but missing: %s\n", path.c_str());
			}
		}
		printf("%zu scripts referenced by objects and maps, %zu missing\n", referenced.size(), missing);
		return (loaded == paths.size() && problems.empty()) ? 0 : 1;
	}

	// An uncompressed 24-bit TGA from RGB rows, bottom row first
	bool writeTga(const std::filesystem::path& path, uint32 width, uint32 height, const std::vector<uint8>& rgb)
	{
		std::vector<uint8> bytes = { 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, uint8(width), uint8(width >> 8), uint8(height),
			uint8(height >> 8), 24, 0 };
		for (size_t i = 0; i + 2 < rgb.size(); i += 3)
			bytes.insert(bytes.end(), { rgb[i + 2], rgb[i + 1], rgb[i] });
		std::ofstream file(path, std::ios::binary);
		return bool(file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size())));
	}

	// A texture the terrain reads through R_LoadTGA (archives included), for both branches
	std::optional<TgaImage> loadTgaFile(FileSystem& files, const std::string& path)
	{
		const std::optional<std::vector<uint8>> data = files.read(stripExtension(path) + ".tga");
		TgaImage image;
		std::string error;
		if (!data || !parseTga(path, *data, image, error))
			return std::nullopt;
		return image;
	}

	int terrain(const char* gameFolder, const char* levelId, const char* outputFolder)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		const EngineVersion version = guessVersion(gameFolder);
		ScriptError scriptError;
		std::vector<LevelDef> levels;
		if (!loadLevelList(files, version, levels, scriptError))
			return printError(scriptError);
		ObjectTable objects;
		if (!loadObjects(files, objects, scriptError))
			return printError(scriptError);

		int failures = 0;
		bool found = false;
		std::map<int, std::optional<std::pair<uint32, uint32>>> sheets;		// tile set → sheet size, if found
		for (const LevelDef& level : levels)
		{
			if (levelId != nullptr && level.mId != levelId)
				continue;
			found = true;
			LevelMap map;
			std::string error;
			if (!loadLevelMap(files, level.mMap, objects, map, error))
			{
				printf("  %-12s %s\n", level.mId.c_str(), error.c_str());
				++failures;
				continue;
			}
			const Terrain terrain = buildTerrain(map, level, version);

			// The four blend textures, read whole through the file system
			std::array<std::optional<TgaImage>, TERRAIN_TEXTURE_LAYERS> layers;
			std::array<const TgaImage*, TERRAIN_TEXTURE_LAYERS> layerPointers = {};
			int layersFound = 0;
			for (uint32 i = 0; i < TERRAIN_TEXTURE_LAYERS; ++i)
			{
				layers[i] = loadTgaFile(files, terrainTexturePath(level, i + 1));
				layerPointers[i] = layers[i] ? &*layers[i] : nullptr;
				layersFound += layers[i] ? 1 : 0;
			}
			const bool detail = findTexture(files, terrainDetailPath(level), version).has_value();
			bool water = true;
			if (terrain.mWater)
			{
				water = (version == EngineVersion::AirStrike3D) ? loadTgaFile(files, level.mWaterTexture).has_value()
					: findTexture(files, level.mWaterTexture, version).has_value();
				if (version != EngineVersion::AirStrike3D && !level.mWaterShine.empty())
					water = water && findTexture(files, level.mWaterShine, version).has_value();
			}

			// Tiles: their sheets as each branch registers them
			size_t tiles = 0;
			size_t missingSheet = 0;
			size_t pastSheet = 0;
			for (const MapTile& tile : map.mTiles)
			{
				if (tile.mSet == 0)
					continue;
				++tiles;
				const int set = int8(tile.mSet);
				if (!sheets.contains(set))
				{
					std::optional<std::pair<uint32, uint32>> size;
					std::string path;
					TgaImage sheet;
					if (loadTexture(files, tileSheetPath(tile.mSet), version, sheet, path, error))
						size = std::pair(sheet.mWidth, sheet.mHeight);
					sheets[set] = size;
				}
				const auto& size = sheets[set];
				if (!size || !computeTileTexCoords(tile, size->first, size->second, version))
				{
					++missingSheet;
					continue;
				}
				const int pieces = int(size->first / TERRAIN_TILE_SIZE) * int(size->second / TERRAIN_TILE_SIZE);
				pastSheet += (int8(tile.mIndex) < 0 || int8(tile.mIndex) >= pieces) ? 1 : 0;
			}

			float zMin = 1e30f;
			float zMax = -1e30f;
			for (const Vector3& p : terrain.mPositions)
			{
				zMin = std::min(zMin, p[2]);
				zMax = std::max(zMax, p[2]);
			}
			uint32 lightMin = 255;
			uint32 lightMax = 0;
			for (const auto& c : terrain.mColors)
			{
				lightMin = std::min<uint32>(lightMin, std::min({ c[0], c[1], c[2] }));
				lightMax = std::max<uint32>(lightMax, std::max({ c[0], c[1], c[2] }));
			}
			const bool complete = (layersFound == 4) && detail && water && missingSheet == 0;
			failures += complete ? 0 : 1;
			printf("  %-12s %3ux%-3u z %6.1f..%-6.1f light %3u..%-3u %u textures (%d/4 layers%s), %4zu tiles%s%s%s\n",
				level.mId.c_str(), terrain.mColumns, terrain.mRows, zMin, zMax, lightMin, lightMax, terrainTextureCount(map),
				layersFound, detail ? ", detail" : ", NO DETAIL", tiles,
				(missingSheet != 0) ? std::format(" ({} without a sheet!)", missingSheet).c_str() : "",
				(pastSheet != 0) ? std::format(" ({} past their sheet)", pastSheet).c_str() : "",
				terrain.mWater ? (water ? ", water" : ", WATER TEXTURE MISSING") : "");

			if (outputFolder != nullptr)
			{
				const std::filesystem::path folder = outputFolder;
				std::filesystem::create_directories(folder);
				for (uint32 chunk = 0; chunk < terrainTextureCount(map); ++chunk)
				{
					const std::filesystem::path path = folder / std::format("{}_mapTexture{}.tga", level.mId, chunk);
					if (!writeTga(path, TERRAIN_TEXTURE_SIZE, TERRAIN_TEXTURE_SIZE, buildTerrainTexture(map, chunk, layerPointers)))
						printf("error: can't write '%s'\n", path.string().c_str());
				}
				std::vector<uint8> light;
				for (const auto& c : terrain.mColors)
					light.insert(light.end(), c.begin(), c.end());
				const std::filesystem::path path = folder / std::format("{}_sunlight.tga", level.mId);
				if (!writeTga(path, terrain.mColumns, terrain.mRows, light))
					printf("error: can't write '%s'\n", path.string().c_str());
				printf("  written to %s\n", folder.string().c_str());
			}
		}
		if (!found)
		{
			printf("unknown level '%s'\n", levelId);
			return 1;
		}
		return (failures == 0) ? 0 : 1;
	}

	// Every script's events (main three frames) on stub engine built-ins (done at once, returning 0) and stand-in
	// entities: what the virtual machine itself trips over
	int vm(const char* gameFolder)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		std::vector<std::string> paths = allFiles(files, ".scr");
		for (const std::string& path : allFiles(files, ".sc"))
			paths.push_back(path);
		static constexpr std::string_view MACHINE_VARIABLES[] = { "self", "other", "cb_msg", "cb_parm1", "cb_parm2", "frametime" };
		static constexpr std::string_view ENTITY_VARIABLES[] = { "player", "player1", "player2", "camera" };
		std::map<std::string, size_t> faults;
		size_t ran = 0;
		size_t clean = 0;
		for (const std::string& path : paths)
		{
			ScriptFile file;
			std::string error;
			if (!loadScript(files, path, file, error))
				continue;
			ScriptMachine machine;							// one per script: a fault leaves nothing behind
			ScriptMemory& memory = machine.memory();
			const uint32 self = memory.allocate(128);
			const uint32 other = memory.allocate(128);
			memory.at(self) = self;
			memory.at(other) = other;
			for (const ScriptName& name : scriptFunctions())
				machine.defineFunction(name.mName, [](ScriptMachine& m) { m.setReturn(0.0f); m.setDone(true); });
			defineMathBuiltins(machine);
			for (const ScriptName& name : scriptVariables())
			{
				if (std::ranges::find(MACHINE_VARIABLES, name.mName) != std::end(MACHINE_VARIABLES))
					continue;
				const uint32 cells = memory.allocate(2);
				if (std::ranges::find(ENTITY_VARIABLES, name.mName) != std::end(ENTITY_VARIABLES))
					memory.at(cells) = memory.at(cells + 4) = other;
				machine.defineVariable(name.mName, cells, cells + 4);
			}
			machine.setFrameTime(1.0f / 60.0f);
			++ran;
			try
			{
				ScriptThread thread = machine.createThread(machine.loadScript(std::move(file), path));
				machine.run(thread, ScriptEvent::Spawn, self, 0);
				for (int frame = 0; frame < 3; ++frame)
					machine.run(thread, ScriptEvent::Main, self, 0);
				machine.run(thread, ScriptEvent::Damage, self, 0);
				memory.at(machine.otherCell()) = other;
				machine.run(thread, ScriptEvent::Touch, self, 0);
				machine.run(thread, ScriptEvent::Callback, self, 0);
				++clean;
			}
			catch (const ScriptFault& fault)
			{
				std::string kind = fault.what();
				if (const size_t colon = kind.find("': "); colon != std::string::npos)
					kind = kind.substr(colon + 3);
				if (++faults[kind] <= 3)
					printf("fault: %s: %s\n", path.c_str(), kind.c_str());
			}
		}
		printf("%zu scripts run, %zu without a fault; %zu kinds of fault\n", ran, clean, faults.size());
		for (const auto& [kind, count] : faults)
			printf("  %5zu  %s\n", count, kind.c_str());
		return 0;
	}
	int run(const char* gameFolder, const char* levelId, int frames, uint32 action, int fps)
	{
		FileSystem files;
		if (!mountOrReport(files, gameFolder))
			return 1;
		const EngineVersion version = guessVersion(gameFolder);
		ScriptError scriptError;
		std::vector<LevelDef> levels;
		if (!loadLevelList(files, version, levels, scriptError))
			return printError(scriptError);
		ObjectTable objects;
		if (!loadObjects(files, objects, scriptError))
			return printError(scriptError);
		WeaponTable weapons;
		if (!loadWeapons(files, objects, weapons, scriptError))
			return printError(scriptError);
		const auto level = std::find_if(levels.begin(), levels.end(), [&](const LevelDef& l) { return l.mId == levelId; });
		if (level == levels.end())
		{
			printf("unknown level '%s'\n", levelId);
			return 1;
		}
		LevelMap map;
		std::string error;
		if (!loadLevelMap(files, level->mMap, objects, map, error))
		{
			printf("error: %s\n", error.c_str());
			return 1;
		}
		Terrain terrain = buildTerrain(map, *level, version);
		World world(files, objects, version);
		world.setWeapons(weapons);
		world.setMousePlayer(-1);			// (the keys given steer; AirStrike 3D's mouse control would override them)
		int failed = 0;
		auto report = [&](int frame)
		{
			int states[3] = {};
			int planar = 0, projected = 0, marks = 0;		// shadows drawn: planar, projected with a mark; marks
			for (const Entity* e : world.entities())
			{
				++states[int(e->mState)];
				const int kind = (nullptr != e->mShadow) ? e->mShadow->mShape.mKind : 0;
				planar += (kind == 7) ? 1 : 0;
				projected += (kind == 1 && !e->mShadowMark.empty()) ? 1 : 0;
				marks += e->mMark.empty() ? 0 : 1;
			}
			const Entity* helicopter = world.playerEntity(0);
			ScriptMemory& memory = world.machine().memory();
			const uint32 record = world.playerRecord(0);
			printf("frame %5d  map %7.1f  entities %4zu (active %d, waiting %d, leaving %d; shadows %d planar, %d projected; marks %d)"
				"  player x %g y %g health %g lives %g score %g action %g%s\n",
				frame, world.mapPosition(), world.entities().size(), states[0], states[1], states[2], planar, projected, marks,
				(nullptr != helicopter) ? world.get(*helicopter, Field::POSITION) : 0.0f,
				(nullptr != helicopter) ? world.get(*helicopter, Field::POSITION + 1) : 0.0f,
				(nullptr != helicopter) ? world.get(*helicopter, Field::HEALTH) : 0.0f, memory.getFloat(record + PlayerRecord::LIVES),
				memory.getFloat(record + PlayerRecord::SCORES), memory.getFloat(record + PlayerRecord::ACTION),
				(memory.at(record + PlayerRecord::ACTIONS_DISABLED) != 0) ? " (disabled)" : "");
		};
		try
		{
			// A new game: AirStrike 3D II's first starting upgrades (0x48b3a8: the first weapon at level 1); shortcut: the
			// other games' tables aren't read yet, and a later start level has its own row
			world.newGame(int(level - levels.begin()), { 1, 0, 0, 0, 0, 0, 0, 0, 0 });
			world.startLevel(*level, map, terrain, { (version == EngineVersion::AirStrike3D) ? "p_apache" : "player_1" });	// the first helicopter (0x456661, 0x49ddf9)
			report(0);
			for (int frame = 1; frame <= frames; ++frame)
			{
				// The keys held: their bits set again each frame (as the key handler, 0x415f70, with the key's repeat)
				for (uint32 bit = 1; bit != 0 && bit <= action; bit <<= 1)
				{
					if (action & bit)
						world.keyAction(0, bit, true);
				}
				world.runFrame(1.0f / float(fps));
				const bool stopped = world.levelEnded() || world.gameOver();
				if (frame % fps == 0 || frame == frames || stopped)
					report(frame);
				if (stopped)
				{
					printf("%s\n", world.levelEnded() ? "level ended" : "game over");
					break;
				}
			}
		}
		catch (const ScriptFault& fault)
		{
			printf("fault: %s\n", fault.what());
			failed = 1;
		}
		for (const std::string& warning : world.warnings())
			printf("warning: %s\n", warning.c_str());
		for (const std::string& warning : world.machine().warnings())
			printf("warning: %s\n", warning.c_str());
		return failed;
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
	if (command == "models" && (argc == 3 || argc == 4))
		return models(argv[2], (argc == 4) ? argv[3] : nullptr);
	if (command == "textures" && argc == 3)
		return textures(argv[2]);
	if (command == "sounds" && argc == 3)
		return sounds(argv[2]);
	if (command == "script" && argc == 4)
		return script(argv[2], argv[3]);
	if (command == "scripts" && argc == 3)
		return scripts(argv[2]);
	if (command == "vm" && argc == 3)
		return vm(argv[2]);
	if (command == "run" && argc >= 4 && argc <= 7)
		return run(argv[2], argv[3], (argc >= 5) ? std::atoi(argv[4]) : 600, (argc >= 6) ? uint32(std::strtoul(argv[5], nullptr, 0)) : 0,
			(argc == 7) ? std::max(1, std::atoi(argv[6])) : 60);
	if (command == "files" && argc == 3)
		return listFiles(argv[2]);
	if (command == "pack" && argc == 4)
		return pack(argv[2], argv[3]);
	if (command == "terrain" && argc >= 3 && argc <= 5)
		return terrain(argv[2], (argc >= 4) ? argv[3] : nullptr, (argc == 5) ? argv[4] : nullptr);
	return usage();
}
