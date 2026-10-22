/*
*	The game's file lookup: the archive search order, loose files over archives, case-insensitive loose paths.
*/

#include "framework/Test.h"
#include "airstrike/TestArchive.h"
#include "airstrike/formats/FileSystem.h"

#include <string>


using namespace hanatoka::airstrike;
using namespace hanatoka::test;

namespace
{
	std::string readText(FileSystem& files, std::string_view path)
	{
		const std::optional<std::vector<uint8>> bytes = files.read(path);
		return bytes ? std::string(bytes->begin(), bytes->end()) : std::string("<missing>");
	}

	void writeApk(const std::filesystem::path& path, const std::vector<TestFile>& files, uint8 seed)
	{
		const std::vector<uint8> bytes = buildApk(files, makeTestKey(seed));
		writeFile(path, bytes.data(), bytes.size());
	}
}


HANATOKA_TEST(FileSystem_SearchOrderAndLooseFiles)
{
	TempFolder game;
	const std::filesystem::path data = game.getPath() / "Data";		// any letter case
	writeApk(data / "pak0.apk", { { "objects.txt", "pak0 objects", true }, { "maps\\levels.txt", "pak0 levels", true } }, 1);
	writeApk(data / "pak1.apk", { { "objects.txt", "pak1 objects", true } }, 2);
	writeApk(data / "PAK4.APK", { { "sounds\\menu1.wav", "pak4 sound", false } }, 3);
	writeFile(data / "Maps" / "Levels.TXT", "loose levels");
	writeFile(data / "gfx" / "logo.tga", "loose logo");

	FileSystem files;
	HANATOKA_CHECK(files.mount(game.getPath()));
	HANATOKA_CHECK(files.getErrors().empty());

	// Descending file name order, byte by byte as the original: pak1, pak0, then "PAK4.APK" ('P' < 'p')
	HANATOKA_CHECK_EQUAL(files.getArchives().size(), size_t(3));
	HANATOKA_CHECK_EQUAL(files.getArchives()[0]->getPath().filename().string(), "pak1.apk");
	HANATOKA_CHECK_EQUAL(files.getArchives()[1]->getPath().filename().string(), "pak0.apk");
	HANATOKA_CHECK_EQUAL(files.getArchives()[2]->getPath().filename().string(), "PAK4.APK");

	HANATOKA_CHECK_EQUAL(readText(files, "objects.txt"), "pak1 objects");			// the earlier archive wins
	HANATOKA_CHECK_EQUAL(readText(files, "maps/levels.txt"), "loose levels");		// a loose file beats every archive
	HANATOKA_CHECK_EQUAL(readText(files, "GFX\\LOGO.TGA"), "loose logo");			// loose paths ignore letter case
	HANATOKA_CHECK_EQUAL(readText(files, "sounds\\menu1.wav"), "pak4 sound");
	HANATOKA_CHECK_EQUAL(readText(files, "missing.txt"), "<missing>");

	HANATOKA_CHECK(files.locate("objects.txt").mSource == FileSystem::Source::Archive);
	HANATOKA_CHECK(files.locate("maps\\levels.txt").mSource == FileSystem::Source::Loose);
	HANATOKA_CHECK(files.locate("missing.txt").mSource == FileSystem::Source::None);

	// The sequels' sound lookup: an archive's copy first, the loose file when none has it
	constexpr FileSystem::Lookup ARCHIVES_FIRST = FileSystem::Lookup::ArchivesFirst;
	HANATOKA_CHECK(files.locate("maps\\levels.txt", ARCHIVES_FIRST).mSource == FileSystem::Source::Archive);
	HANATOKA_CHECK(files.locate("gfx\\logo.tga", ARCHIVES_FIRST).mSource == FileSystem::Source::Loose);
	HANATOKA_CHECK(files.locate("missing.txt", ARCHIVES_FIRST).mSource == FileSystem::Source::None);
}

HANATOKA_TEST(FileSystem_BrokenArchiveSkipped)
{
	TempFolder game;
	const std::filesystem::path data = game.getPath() / "data";
	writeApk(data / "pak0.apk", { { "objects.txt", "objects", true } }, 1);
	writeFile(data / "pak1.apk", "not an archive");

	FileSystem files;
	HANATOKA_CHECK(files.mount(game.getPath()));
	HANATOKA_CHECK_EQUAL(files.getArchives().size(), size_t(1));
	HANATOKA_CHECK_EQUAL(files.getErrors().size(), size_t(1));
	HANATOKA_CHECK_EQUAL(readText(files, "objects.txt"), "objects");
}

HANATOKA_TEST(FileSystem_NoDataFolder)
{
	TempFolder game;
	FileSystem files;
	HANATOKA_CHECK(!files.mount(game.getPath()));
	HANATOKA_CHECK(!files.getErrors().empty());
}
