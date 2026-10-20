/*
*	The game folder's identification: versions by their files' SHA-1, file names matched whatever their case.
*/

#include "framework/Test.h"
#include "hanatoka/app/GameFolder.h"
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
		std::filesystem::path mPath = std::filesystem::temp_directory_path() / "hanatoka_gamefolder_test";

		TempFolder()			{ std::filesystem::remove_all(mPath); std::filesystem::create_directories(mPath / "Data"); }
		~TempFolder()			{ std::filesystem::remove_all(mPath); }

		std::string write(std::string_view relative, std::string_view text)
		{
			file::writeText(mPath / relative, text);
			return sha1Hex(text.data(), text.size());
		}
	};
}

HANATOKA_TEST(game_folder_identifies_version_by_hashes)
{
	TempFolder folder;
	const std::string pak = folder.write("Data/PAK0.apk", "archive one");
	const std::string other = folder.write("Data/pak1.apk", "archive two");

	const std::vector<app::GameVersion> versions = {
		{ "1.0", { { "data/pak0.apk", sha1Hex("old", 3) } } },
		{ "2.0", { { "data/pak0.apk", pak }, { "data/pak1.apk", other } } },
	};
	const app::GameVersion* version = app::identifyGameVersion(folder.mPath, versions);
	HANATOKA_CHECK(nullptr != version);
	HANATOKA_CHECK_EQUAL(version->mName, std::string("2.0"));
	HANATOKA_CHECK(!app::findGameFile(folder.mPath, "DATA\\pak0.APK").empty());

	const std::vector<app::GameVersion> missing = { { "3.0", { { "data/pak2.apk", pak } } } };
	HANATOKA_CHECK(nullptr == app::identifyGameVersion(folder.mPath, missing));
	HANATOKA_CHECK(nullptr == app::identifyGameVersion(folder.mPath / "nothing", versions));
}
