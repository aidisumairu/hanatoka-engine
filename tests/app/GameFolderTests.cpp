/*
*	The game data setup: zips read and written; the setup from a folder and from a zip with the game nested in it
*	(versions by their files' SHA-1, names matched whatever their case, only the data folder copied, dataexe.bin from
*	the executable); its refusals (no executable, another executable, an unknown version) leaving the earlier setup as
*	it was; the manifest's check finding a missing file; a zip in any layout set up by its files' SHA-1.
*/

#include "framework/Test.h"
#include "hanatoka/app/GameFolder.h"
#include "hanatoka/zip/Zip.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/File.h"
#include "hanahanu/core/Sha1.h"

#include <filesystem>
#include <string_view>


using namespace hanatoka;

namespace
{
	struct TempFolder
	{
		std::filesystem::path mPath = std::filesystem::temp_directory_path() / "hanatoka_setup_test";

		TempFolder()			{ std::filesystem::remove_all(mPath); std::filesystem::create_directories(mPath); }
		~TempFolder()			{ std::filesystem::remove_all(mPath); }

		std::string write(std::string_view relative, std::string_view text)
		{
			std::filesystem::create_directories((mPath / relative).parent_path());
			file::writeText(mPath / relative, text);
			return sha1Hex(text.data(), text.size());
		}
	};

	std::span<const uint8> bytes(std::string_view text)	{ return { reinterpret_cast<const uint8*>(text.data()), text.size() }; }

	std::string text(const std::optional<std::vector<uint8>>& data)	{ return data ? std::string(data->begin(), data->end()) : "(none)"; }

	// A game: its archive, a loose file in a data subfolder, the executable, something not copied
	struct Game
	{
		std::vector<app::GameVersion> mVersions;
		app::GameDataSetup mSetup;

		Game(TempFolder& folder)
		{
			const std::string pak = folder.write("Game/Data/PAK0.apk", "archive one");
			folder.write("Game/data/gfx/Logo.tga", "a loose file");
			const std::string exe = folder.write("Game/Game.exe", "the executable's bytes");
			folder.write("Game/readme.txt", "not game data");
			mVersions = { { "1.0", { { "data/pak0.apk", sha1Hex("old", 3) } } }, { "2.0", { { "data/pak0.apk", pak } } } };
			mSetup.mSource = folder.mPath / "Game";
			mSetup.mUserData = folder.mPath / "user";
			mSetup.mGameName = "Test Game";
			mSetup.mVersions = &mVersions;
			mSetup.mExecutable = { "game.exe", exe };
			mSetup.mReadExecutable = [](std::vector<uint8> data) -> std::optional<app::ExecutableData>
				{ return app::ExecutableData{ { "text/0", std::string(data.begin(), data.end()) } }; };
		}
	};
}

HANATOKA_TEST(zip_writes_and_reads_stored_and_deflated_entries)
{
	TempFolder folder;
	const std::string repeated(5000, 'a');
	ZipWriter writer;
	HANATOKA_CHECK(writer.open(folder.mPath / "test.zip"));
	HANATOKA_CHECK(writer.add("top/stored.txt", bytes("stored as it is"), false));
	HANATOKA_CHECK(writer.add("top/sub/deflated.txt", bytes(repeated), true));
	HANATOKA_CHECK(writer.add("top/empty.txt", {}, true));
	HANATOKA_CHECK(writer.close());

	ZipReader reader;
	HANATOKA_CHECK(reader.open(folder.mPath / "test.zip"));
	HANATOKA_CHECK_EQUAL(reader.getEntries().size(), size_t(3));
	HANATOKA_CHECK_EQUAL(reader.getEntries()[0].mMethod, uint16(0));
	HANATOKA_CHECK_EQUAL(reader.getEntries()[1].mName, std::string("top/sub/deflated.txt"));
	HANATOKA_CHECK_EQUAL(reader.getEntries()[1].mMethod, uint16(8));
	HANATOKA_CHECK(reader.getEntries()[1].mCompressedSize < 100u);
	HANATOKA_CHECK_EQUAL(text(reader.read(reader.getEntries()[0])), std::string("stored as it is"));
	HANATOKA_CHECK_EQUAL(text(reader.read(reader.getEntries()[1])), repeated);
	HANATOKA_CHECK_EQUAL(text(reader.read(reader.getEntries()[2])), std::string());

	folder.write("not.zip", "not a zip at all, just text");
	HANATOKA_CHECK(!reader.open(folder.mPath / "not.zip"));
}

HANATOKA_TEST(game_data_setup_copies_the_data_folder)
{
	TempFolder folder;
	Game game(folder);
	std::string error;
	const app::GameVersion* version = app::setUpGameData(game.mSetup, error);
	HANATOKA_CHECK(nullptr != version);
	HANATOKA_CHECK_EQUAL(version ? version->mName : error, std::string("2.0"));

	const std::filesystem::path data = folder.mPath / "user" / "data";
	HANATOKA_CHECK_EQUAL(text(file::readBinary(data / "Data" / "PAK0.apk")), std::string("archive one"));
	HANATOKA_CHECK_EQUAL(text(file::readBinary(data / "data" / "gfx" / "Logo.tga")), std::string("a loose file"));
	HANATOKA_CHECK(!std::filesystem::exists(data / "Game.exe"));
	HANATOKA_CHECK(!std::filesystem::exists(data / "readme.txt"));
	HANATOKA_CHECK(!std::filesystem::exists(folder.mPath / "user" / "data.partial"));
	const std::optional<app::ExecutableData> exe = app::readExecutableData(data / "dataexe.bin");
	HANATOKA_CHECK(exe && exe->size() == 1 && (*exe)[0].second == "the executable's bytes");

	version = app::checkGameData(data, game.mVersions, error);
	HANATOKA_CHECK_EQUAL(version ? version->mName : error, std::string("2.0"));
	std::filesystem::remove(data / "data" / "gfx" / "Logo.tga");
	HANATOKA_CHECK(nullptr == app::checkGameData(data, game.mVersions, error));
	HANATOKA_CHECK(nullptr == app::checkGameData(folder.mPath / "nothing", game.mVersions, error));
}

HANATOKA_TEST(game_data_setup_copies_the_listed_files_without_a_data_folder)
{
	TempFolder folder;
	const std::string level = folder.write("Game/Maps/Level01", "a level");
	const std::string words = folder.write("Game/wordlist.txt", "the text");
	folder.write("Game/Game.exe", "the executable's bytes");
	folder.write("Game/ReadMe.html", "not game data");
	const std::vector<app::GameVersion> versions = { { "1.02", { { "Maps/Level01", level } },
		{ { "Maps/Level01", level, 7 }, { "wordlist.txt", words, 8 } } } };
	app::GameDataSetup setup;
	setup.mSource = folder.mPath / "Game";
	setup.mUserData = folder.mPath / "user";
	setup.mGameName = "Test Game";
	setup.mVersions = &versions;
	std::string error;
	const app::GameVersion* version = app::setUpGameData(setup, error);
	HANATOKA_CHECK_EQUAL(version ? version->mName : error, std::string("1.02"));
	const std::filesystem::path data = folder.mPath / "user" / "data";
	HANATOKA_CHECK_EQUAL(text(file::readBinary(data / "Maps" / "Level01")), std::string("a level"));
	HANATOKA_CHECK_EQUAL(text(file::readBinary(data / "wordlist.txt")), std::string("the text"));
	HANATOKA_CHECK(!std::filesystem::exists(data / "Game.exe"));
	HANATOKA_CHECK(!std::filesystem::exists(data / "ReadMe.html"));
	HANATOKA_CHECK(nullptr != app::checkGameData(data, versions, error));
}

HANATOKA_TEST(game_data_setup_reads_a_zip_with_the_game_nested)
{
	TempFolder folder;
	Game game(folder);
	ZipWriter writer;
	HANATOKA_CHECK(writer.open(folder.mPath / "game.zip"));
	for (const auto& entry : std::filesystem::recursive_directory_iterator(folder.mPath / "Game"))
	{
		if (entry.is_regular_file())
			writer.add("Downloads/My Game/" + std::filesystem::relative(entry.path(), folder.mPath / "Game").generic_string(),
				*file::readBinary(entry.path()), true);
	}
	HANATOKA_CHECK(writer.close());

	game.mSetup.mSource = folder.mPath / "game.zip";
	std::string error;
	const app::GameVersion* version = app::setUpGameData(game.mSetup, error);
	HANATOKA_CHECK_EQUAL(version ? version->mName : error, std::string("2.0"));
	const std::filesystem::path data = folder.mPath / "user" / "data";
	HANATOKA_CHECK_EQUAL(text(file::readBinary(data / "Data" / "PAK0.apk")), std::string("archive one"));
	HANATOKA_CHECK(nullptr != app::checkGameData(data, game.mVersions, error));
}

HANATOKA_TEST(game_data_setup_refuses_without_the_known_executable)
{
	TempFolder folder;
	Game game(folder);
	std::string error;
	HANATOKA_CHECK(nullptr != app::setUpGameData(game.mSetup, error));
	const std::filesystem::path manifest = folder.mPath / "user" / "data" / "manifest.json";
	const std::optional<std::string> before = file::readText(manifest);

	folder.write("Game/Game.exe", "a patched executable");
	HANATOKA_CHECK(nullptr == app::setUpGameData(game.mSetup, error));
	HANATOKA_CHECK(error.find("isn't the version") != std::string::npos);
	std::filesystem::remove(folder.mPath / "Game" / "Game.exe");
	HANATOKA_CHECK(nullptr == app::setUpGameData(game.mSetup, error));
	HANATOKA_CHECK(error.find("game.exe") != std::string::npos);
	folder.write("Game/Data/PAK0.apk", "another archive");
	HANATOKA_CHECK(nullptr == app::setUpGameData(game.mSetup, error));
	HANATOKA_CHECK(error.find("not a supported version") != std::string::npos);
	game.mSetup.mSource = folder.mPath / "nothing";
	HANATOKA_CHECK(nullptr == app::setUpGameData(game.mSetup, error));

	HANATOKA_CHECK(file::readText(manifest) == before);		// the earlier setup as it was
}

HANATOKA_TEST(game_data_setup_matches_files_in_any_layout_by_sha1)
{
	TempFolder folder;
	Game game(folder);
	const std::string pak = sha1Hex("archive one", 11), logo = sha1Hex("a loose file", 12);
	game.mVersions[1].mDataFiles = { { "data/pak0.apk", pak, 11 }, { "data/gfx/logo.tga", logo, 12 },
		{ "data/gfx/copy.tga", logo, 12 } };
	game.mSetup.mExecutable.mSize = 22;
	ZipWriter writer;
	HANATOKA_CHECK(writer.open(folder.mPath / "flat.zip"));
	HANATOKA_CHECK(writer.add("one.bin", bytes("archive one"), true));
	HANATOKA_CHECK(writer.add("misc/two", bytes("a loose file"), false));
	HANATOKA_CHECK(writer.add("run me.exe", bytes("the executable's bytes"), true));
	HANATOKA_CHECK(writer.add("extra.txt", bytes("not on the list"), true));
	HANATOKA_CHECK(writer.close());

	game.mSetup.mSource = folder.mPath / "flat.zip";
	std::string error;
	const app::GameVersion* version = app::setUpGameData(game.mSetup, error);
	HANATOKA_CHECK_EQUAL(version ? version->mName : error, std::string("2.0"));
	const std::filesystem::path data = folder.mPath / "user" / "data";
	HANATOKA_CHECK_EQUAL(text(file::readBinary(data / "data" / "pak0.apk")), std::string("archive one"));
	HANATOKA_CHECK_EQUAL(text(file::readBinary(data / "data" / "gfx" / "logo.tga")), std::string("a loose file"));
	HANATOKA_CHECK_EQUAL(text(file::readBinary(data / "data" / "gfx" / "copy.tga")), std::string("a loose file"));
	HANATOKA_CHECK(!std::filesystem::exists(data / "extra.txt"));
	const std::optional<app::ExecutableData> exe = app::readExecutableData(data / "dataexe.bin");
	HANATOKA_CHECK(exe && exe->size() == 1 && (*exe)[0].second == "the executable's bytes");
	HANATOKA_CHECK(nullptr != app::checkGameData(data, game.mVersions, error));

	// A file of the list missing: refused, naming it
	game.mVersions[1].mDataFiles.push_back({ "data/gfx/gone.tga", sha1Hex("gone", 4), 4 });
	HANATOKA_CHECK(nullptr == app::setUpGameData(game.mSetup, error));
	HANATOKA_CHECK(error.find("data/gfx/gone.tga") != std::string::npos);
}
