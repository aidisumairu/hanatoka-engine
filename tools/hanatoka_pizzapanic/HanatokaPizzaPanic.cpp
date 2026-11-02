/*
*	hanatoka-pizzapanic: Pizza Panic's files, for the reverse engineering.
*
*	  hanatoka-pizzapanic files <game folder>    every data file (Maps/, Graphics/, TileSets/, Audio/, wordlist.txt) and
*	                                             the executable (path, SHA-1, size) as the game repo's version list:
*	                                             zips in any layout matched by them
*	  hanatoka-pizzapanic gfx <game folder> [out]   every .gfx image (size, bits, frames, warnings); with an output
*	                                             folder, each as a PNG (keyed pixels magenta)
*	  hanatoka-pizzapanic words <game folder>      wordlist.txt's texts by number
*	  hanatoka-pizzapanic settings <settings.bin>  the original's settings and profiles
*	  hanatoka-pizzapanic sounds <game folder>     every Ogg effect decoded; the music loaded, each tune rendered
*	  hanatoka-pizzapanic maps <game folder>     every map (layers, objects by type), checked against the tile sets
*	  hanatoka-pizzapanic map <game folder> <name> one map with every object
*	  hanatoka-pizzapanic render <game folder> <name> <out.png> [x y [ticks]]   the map as the game draws it (layers, objects run for a second or the ticks)
*	                                             at 640 × 480, the camera's top left at x, y (default: on the skater)
*/

#include "hanatoka/Hanahanu.h"
#include "pizzapanic/formats/GfxImage.h"
#include "pizzapanic/formats/MapFile.h"
#include "pizzapanic/formats/SettingsFile.h"
#include "pizzapanic/formats/Sound.h"
#include "pizzapanic/formats/WordList.h"
#include "pizzapanic/game/MapView.h"
#include "pizzapanic/game/Objects.h"
#include "hanatoka/audio/Mixer.h"
#include "hanatoka/audio/ModulePlayer.h"
#include "hanahanu/core/ImageFile.h"
#include "hanahanu/core/File.h"
#include "hanahanu/core/Sha1.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>


namespace
{
	int usage()
	{
		printf("hanatoka-pizzapanic files <game folder>\n"
			"hanatoka-pizzapanic gfx <game folder> [output folder]\n"
			"hanatoka-pizzapanic sounds <game folder>\n"
			"hanatoka-pizzapanic words <game folder>\n"
			"hanatoka-pizzapanic settings <settings.bin>\n"
			"hanatoka-pizzapanic maps <game folder>\n"
			"hanatoka-pizzapanic map <game folder> <name>\n"
			"hanatoka-pizzapanic render <game folder> <name> <out.png> [x y [ticks]]\n");
		return 1;
	}

	bool printLine(const std::filesystem::path& file, const std::string& name)
	{
		const std::optional<std::vector<uint8>> data = hanatoka::file::readBinary(file);
		if (!data)
			return false;
		printf("{ \"%s\", \"%s\", %zu },\n", name.c_str(), hanatoka::sha1Hex(data->data(), data->size()).c_str(), data->size());
		return true;
	}

	int listFiles(const char* gameFolder)
	{
		const std::filesystem::path folder = std::filesystem::absolute(gameFolder).lexically_normal();
		printf("// ");
		if (!printLine(folder / "PizzaPanic.exe", "PizzaPanic.exe"))
			printf("(no PizzaPanic.exe)\n");
		std::vector<std::string> names;
		std::error_code error;
		for (const char* data : { "Maps", "Graphics", "TileSets", "Audio" })
		{
			for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(folder / data, error))
			{
				if (entry.is_regular_file())
					names.push_back(std::filesystem::relative(entry.path(), folder).generic_string());
			}
		}
		names.push_back("wordlist.txt");
		std::sort(names.begin(), names.end());
		for (const std::string& name : names)
		{
			if (!printLine(folder / name, name))
			{
				printf("error: %s can't be read\n", name.c_str());
				return 1;
			}
		}
		return 0;
	}

	// Every data file of a folder (Graphics/, Maps/, …) by its path relative to the game folder, sorted
	std::vector<std::string> listFolder(const std::filesystem::path& folder, const char* name, std::string_view extension)
	{
		std::vector<std::string> names;
		std::error_code error;
		for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder / name, error))
		{
			if (entry.is_regular_file() && (extension.empty() || entry.path().extension() == extension))
				names.push_back(std::filesystem::relative(entry.path(), folder).generic_string());
		}
		std::sort(names.begin(), names.end());
		return names;
	}

	int listGfx(const char* gameFolder, const char* outputFolder)
	{
		using namespace hanatoka::pizzapanic;
		const std::filesystem::path folder = std::filesystem::absolute(gameFolder);
		std::vector<std::string> names = listFolder(folder, "Graphics", ".gfx");
		const std::vector<std::string> tileSets = listFolder(folder, "TileSets", ".gfx");
		names.insert(names.end(), tileSets.begin(), tileSets.end());
		size_t loaded = 0;
		for (const std::string& name : names)
		{
			const std::optional<std::vector<uint8>> data = hanatoka::file::readBinary(folder / name);
			GfxImage image;
			std::string error;
			std::vector<std::string> warnings;
			if (!data || !parseGfx(name, *data, image, error, &warnings))
			{
				printf("  %-26s ERROR %s\n", name.c_str(), data ? error.c_str() : "can't be read");
				continue;
			}
			++loaded;
			size_t keyed = 0;
			for (size_t i = 3; i < image.mPixels.size(); i += 4)
				keyed += (image.mPixels[i] == 0) ? 1 : 0;
			printf("  %-26s %3ux%-3u %2u bits, %4zu frames, %u palettes, flags %u, info %d, key 0x%06x, %zu%% keyed\n",
				name.c_str(), image.mWidth, image.mHeight, image.mBits, image.mFrames.size(), image.mPaletteCount,
				image.mFlags, image.mInfoValue, image.mColorKey, keyed * 100 / std::max<size_t>(1, image.mPixels.size() / 4));
			for (const std::string& warning : warnings)
				printf("    warning: %s\n", warning.c_str());

			if (outputFolder != nullptr)
			{
				hanahanu::Framebuffer picture(int(image.mWidth), int(image.mHeight));
				uint32* out = picture.getPixels();
				for (size_t i = 0; i < image.mPixels.size() / 4; ++i)
				{
					const uint8* in = &image.mPixels[i * 4];
					out[i] = (in[3] == 0) ? 0xff00ff : ((uint32(in[0]) << 16) | (uint32(in[1]) << 8) | in[2]);
				}
				std::filesystem::path output = std::filesystem::path(outputFolder) / name;
				output.replace_extension(".png");
				std::filesystem::create_directories(output.parent_path());
				if (!hanahanu::image::writePng(output, picture))
					printf("    error: %s can't be written\n", output.string().c_str());
			}
		}
		printf("%zu of %zu images loaded\n", loaded, names.size());
		return (loaded == names.size()) ? 0 : 1;
	}

	// Every effect decoded, the music loaded and each tune rendered for 2 seconds from its order
	int listSounds(const char* gameFolder)
	{
		using namespace hanatoka;
		const std::filesystem::path folder = std::filesystem::absolute(gameFolder);
		size_t decoded = 0;
		const std::vector<std::string> names = listFolder(folder, "Audio", ".ogg");
		for (const std::string& name : names)
		{
			const std::optional<std::vector<uint8>> data = file::readBinary(folder / name);
			audio::PcmSound sound;
			std::string error;
			if (!data || !audio::decodeOggVorbis(*data, sound, error))
			{
				printf("  %-34s ERROR %s\n", name.c_str(), data ? error.c_str() : "can't be read");
				continue;
			}
			++decoded;
			printf("  %-34s %5d Hz, %u channel(s), %6.2f s\n", name.c_str(), sound.mRate, sound.mChannels,
				double(sound.frames()) / std::max(1, sound.mRate));
		}
		printf("%zu of %zu sounds decoded\n", decoded, names.size());

		const std::optional<std::vector<uint8>> data = file::readBinary(folder / pizzapanic::MUSIC_FILE);
		audio::ModulePlayer music;
		std::string error;
		if (!data || !music.load(*data, true, error))
		{
			printf("music: ERROR %s\n", data ? error.c_str() : "can't be read");
			return 1;
		}
		printf("music: %d orders\n", music.getOrderCount());
		for (size_t tune = 0; tune < pizzapanic::MUSIC_TUNE_ORDERS.size(); ++tune)
		{
			music.setOrder(pizzapanic::MUSIC_TUNE_ORDERS[tune]);
			std::vector<float> stereo(44100 * 2 * 2, 0.0f);
			music.mixInto(stereo.data(), stereo.size() / 2, 44100, 1.0f);
			float peak = 0.0f;
			for (float sample : stereo)
				peak = std::max(peak, std::abs(sample));
			// Tune 0 (order 0) renders silent: the game's "no music"?
			printf("  tune %2zu (order %3d): peak %.2f%s\n", tune, pizzapanic::MUSIC_TUNE_ORDERS[tune], peak,
				(peak == 0.0f) ? " (silent)" : "");
		}
		return (decoded == names.size()) ? 0 : 1;
	}

	// A settings.bin's settings and profiles (the per-level tables: the levels with a value off its default)
	int dumpSettings(const char* path)
	{
		using namespace hanatoka::pizzapanic;
		const std::optional<std::vector<uint8>> data = hanatoka::file::readBinary(path);
		SettingsFile settings;
		std::string error;
		if (!data || !parseSettingsFile(*data, settings, error))
		{
			printf("error: %s\n", data ? error.c_str() : "can't be read");
			return 1;
		}
		printf("music %u, effects %u, full screen %d, value %d, trial time %u (%zu bytes)\n", settings.mMusicVolume,
			settings.mEffectsVolume, settings.mFullscreen, settings.mValue, settings.mTrialTime, data->size());
		for (const SettingsProfile& profile : settings.mProfiles)
		{
			printf("  '%s': %d %d %d %d %d %d\n", profile.mName.c_str(), profile.mValues[0], profile.mValues[1],
				profile.mValues[2], profile.mValues[3], profile.mValues[4], profile.mValues[5]);
			for (size_t level = 0; level < SETTINGS_LEVEL_SLOTS; ++level)
			{
				bool changed = (profile.mLevels[0][level] != -1);
				for (size_t table = 1; table < SETTINGS_LEVEL_TABLES; ++table)
					changed |= (profile.mLevels[table][level] != 0);
				if (!changed)
					continue;
				printf("    level %3zu:", level);
				for (const auto& table : profile.mLevels)
					printf(" %d", table[level]);
				printf("\n");
			}
		}
		return 0;
	}

	// The texts by number
	int listWords(const char* gameFolder)
	{
		const std::optional<std::vector<uint8>> data = hanatoka::file::readBinary(std::filesystem::path(gameFolder) / "wordlist.txt");
		if (!data)
		{
			printf("error: wordlist.txt can't be read\n");
			return 1;
		}
		const std::vector<std::string> words = hanatoka::pizzapanic::parseWordList(*data);
		for (size_t n = 0; n < words.size(); ++n)
			printf("%3zu  %s\n", n, words[n].c_str());
		printf("%zu texts\n", words.size());
		return 0;
	}

	// Every map (layers, objects by type; tiles past their tile set's frames flagged), or one in full
	int listMaps(const char* gameFolder, const char* oneMap)
	{
		using namespace hanatoka::pizzapanic;
		const std::filesystem::path folder = std::filesystem::absolute(gameFolder);
		const std::vector<std::string> names = (oneMap != nullptr) ? std::vector<std::string> { std::string("Maps/") + oneMap }
			: listFolder(folder, "Maps", "");
		std::map<std::string, size_t> tileSetFrames;		// by path, 0: doesn't load
		std::map<std::string, size_t> types;
		size_t loaded = 0;
		for (const std::string& name : names)
		{
			const std::optional<std::vector<uint8>> data = hanatoka::file::readBinary(folder / name);
			MapFile map;
			std::string error;
			if (!data || !parseMap(name, *data, map, error))
			{
				printf("  %-14s ERROR %s\n", name.c_str(), data ? error.c_str() : "can't be read");
				continue;
			}
			++loaded;
			printf("  %-14s v%d (%d), %zu layers, objects v%d: %zu, start %d / %d%s%s\n", name.c_str(), map.mVersion,
				map.mHeaderValue, map.mLayers.size(), map.mObjectVersion, map.mObjects.size(), map.mStartObject,
				map.mStartPoint, map.mPicture.empty() ? "" : ", picture ", map.mPicture.c_str());
			for (const MapLayer& layer : map.mLayers)
			{
				if (!tileSetFrames.contains(layer.mTileSet))
				{
					const std::optional<std::vector<uint8>> tiles = hanatoka::file::readBinary(folder / layer.mTileSet);
					GfxImage image;
					tileSetFrames[layer.mTileSet] = (tiles && parseGfx(layer.mTileSet, *tiles, image, error)) ? image.mFrames.size() : 0;
				}
				const size_t frames = tileSetFrames[layer.mTileSet];
				const uint16 highest = layer.mTiles.empty() ? 0 : *std::max_element(layer.mTiles.begin(), layer.mTiles.end());
				printf("    layer %-6s %3ux%-3u %-24s %g %g %g %g (%d %d %d %d), tiles up to %u%s\n", layer.mName.c_str(),
					layer.mWidth, layer.mHeight, layer.mTileSet.c_str(), layer.mValues[0], layer.mValues[1], layer.mValues[2],
					layer.mValues[3], layer.mValueA, layer.mValueB, layer.mWrapX, layer.mWrapY, highest,
					layer.mTileSet.empty() ? " (no tile set)" : (frames == 0) ? " (TILE SET DOESN'T LOAD)"
						: (highest >= frames) ? " (PAST THE TILE SET!)" : "");
			}
			for (const MapObject& object : map.mObjects)
			{
				++types[object.mType];
				if (oneMap == nullptr)
					continue;
				printf("    %-18s %7.1f %6.1f  %d  %g %g %d  %zu points  %d  links %d %d", object.mType.c_str(), object.mX,
					object.mY, object.mValue, object.mX2, object.mY2, object.mValue2, object.mPoints.size(), object.mValue3,
					object.mLinks[0], object.mLinks[1]);
				for (int bit = 0; bit < 4; ++bit)
				{
					if ((object.mOptional & (1u << bit)) != 0)
						printf("  i%d=%d", bit, object.mInts[bit]);
				}
				for (int bit = 0; bit < 4; ++bit)
				{
					if ((object.mOptional & (0x10u << bit)) != 0)
						printf("  f%d=%g", bit, object.mFloats[bit]);
				}
				printf("\n");
			}
		}
		printf("%zu of %zu maps loaded; %zu object types:", loaded, names.size(), types.size());
		for (const auto& [type, count] : types)
			printf(" %s %zu", type.c_str(), count);
		printf("\n");
		for (const auto& [type, count] : types)
		{
			if (findObjectType(type) == nullptr)
				printf("  type %s not registered by the game (%zu objects)\n", type.c_str(), count);
		}
		return (loaded == names.size()) ? 0 : 1;
	}

	// A map drawn as the game's view: the layers by the camera, then the objects with their first frames
	int renderMap(const char* gameFolder, const char* name, const char* output, const char* cameraX, const char* cameraY, int ticks)
	{
		using namespace hanatoka::pizzapanic;
		const std::filesystem::path folder = std::filesystem::absolute(gameFolder);
		const std::string path = std::string("Maps/") + name;
		const std::optional<std::vector<uint8>> data = hanatoka::file::readBinary(folder / path);
		MapFile map;
		std::string error;
		if (!data || !parseMap(path, *data, map, error))
		{
			printf("error: %s: %s\n", path.c_str(), data ? error.c_str() : "can't be read");
			return 1;
		}
		std::map<std::string, GfxImage> images;
		auto load = [&](const std::string& file) -> const GfxImage*
		{
			auto [it, added] = images.try_emplace(file);
			if (added)
			{
				const std::optional<std::vector<uint8>> bytes = hanatoka::file::readBinary(folder / file);
				if (file.empty() || !bytes || !parseGfx(file, *bytes, it->second, error))
					it->second = GfxImage();
			}
			return it->second.mPixels.empty() ? nullptr : &it->second;
		};

		float x = 0.0f;
		float y = 0.0f;
		if (cameraX != nullptr)
		{
			x = float(atof(cameraX));
			y = float(atof(cameraY));
		}
		else
		{
			for (const MapObject& object : map.mObjects)
			{
				if (object.mType == "Skater")
				{
					x = object.mX - 320.0f;
					y = object.mY - 240.0f;
					break;
				}
			}
		}
		hanahanu::Framebuffer image(640, 480);
		image.fill(0);
		if (!map.mLayers.empty())
		{
			const auto [cx, cy] = clampScroll(map.mLayers[findMainLayer(map)], x, y, 640, 480);
			x = cx;
			y = cy;
		}
		for (const MapLayer& layer : map.mLayers)
		{
			if (const GfxImage* tiles = load(layer.mTileSet))
			{
				const auto [lx, ly] = clampScroll(layer, float(int(x)) * layer.mValues[2], float(int(y)) * layer.mValues[3], 640, 480);
				drawLayer(image, layer, *tiles, int(lx), int(ly));
			}
		}
		const bool level = gameStateFor(name) == GameState::Level;
		// The objects made and run for a second (250 ticks), then drawn
		const ObjectWorld::SheetLoader sheets = load;
		ObjectWorld world;
		const std::optional<std::vector<uint8>> wordData = hanatoka::file::readBinary(std::filesystem::path(gameFolder) / "wordlist.txt");
		const std::vector<std::string> words = wordData ? hanatoka::pizzapanic::parseWordList(*wordData) : std::vector<std::string>();
		world.setWords(&words);
		if (std::string_view(name).starts_with("Level"))
			world.getLevel().mNumber = std::atoi(name + 5);
		world.getSettings() = makeDefaultSettings("PLAYER");
		world.setProfile(0);
		world.setGameState(gameStateFor(name));
		world.begin(map, level, 640, 480, sheets);
		world.setCamera(x, y, true);
		for (int n = 0; n < ticks; ++n)
			world.tick();
		world.draw(image, sheets, int(x), int(y));
		if (level)
			drawLevelHud(world, image, sheets, int(x), int(y));
		else if (world.getGameState() == GameState::Map)
			drawMapHud(world, image, sheets);
		else if (world.getGameState() == GameState::Shop)
			drawShopCover(world, image);
		else
			drawMenu(world, image, sheets);
		const size_t drawn = world.getObjects().size();
		if (!hanahanu::image::writePng(output, image))
		{
			printf("error: %s can't be written\n", output);
			return 1;
		}
		printf("%s at %g, %g: %zu layers, %zu objects after a second\n", path.c_str(), x, y, map.mLayers.size(), drawn);
		return 0;
	}
}


int main(int argc, char* argv[])
{
	const std::string_view command = (argc > 1) ? argv[1] : "";
	if (command == "files" && argc == 3)
		return listFiles(argv[2]);
	if (command == "gfx" && (argc == 3 || argc == 4))
		return listGfx(argv[2], (argc == 4) ? argv[3] : nullptr);
	if (command == "sounds" && argc == 3)
		return listSounds(argv[2]);
	if (command == "settings" && argc == 3)
		return dumpSettings(argv[2]);
	if (command == "words" && argc == 3)
		return listWords(argv[2]);
	if (command == "maps" && argc == 3)
		return listMaps(argv[2], nullptr);
	if (command == "map" && argc == 4)
		return listMaps(argv[2], argv[3]);
	if (command == "render" && (argc == 5 || argc == 7 || argc == 8))
		return renderMap(argv[2], argv[3], argv[4], (argc >= 7) ? argv[5] : nullptr, (argc >= 7) ? argv[6] : nullptr,
			(argc == 8) ? std::atoi(argv[7]) : 250);
	return usage();
}
