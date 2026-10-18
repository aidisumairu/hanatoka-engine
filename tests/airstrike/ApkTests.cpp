/*
*	`.apk` archives: the key, path normalisation, reading encrypted and plain files, rejecting broken files.
*/

#include "framework/Test.h"
#include "airstrike/TestArchive.h"
#include "airstrike/formats/Apk.h"

#include <algorithm>
#include <format>
#include <string>


using namespace hanatoka::airstrike;
using namespace hanatoka::test;

namespace
{
	std::string toText(const std::vector<uint8>& bytes)
	{
		return std::string(bytes.begin(), bytes.end());
	}
}


HANATOKA_TEST(Apk_KeyCyclesFromPosition)
{
	const ApkKey key = makeTestKey(3);
	std::vector<uint8> data(3000, 0);
	applyApkKey(data.data(), data.size(), key, 1000);
	HANATOKA_CHECK_EQUAL(data[0], key[1000]);
	HANATOKA_CHECK_EQUAL(data[23], key[1023]);
	HANATOKA_CHECK_EQUAL(data[24], key[0]);			// wraps at 1,024
	HANATOKA_CHECK_EQUAL(data[2071], key[1023]);		// (1000 + 2071) % 1024

	applyApkKey(data.data(), data.size(), key, 1000);	// XOR twice: the original bytes
	HANATOKA_CHECK(std::all_of(data.begin(), data.end(), [](uint8 byte) { return byte == 0; }));
}

HANATOKA_TEST(Apk_NormalisePath)
{
	HANATOKA_CHECK_EQUAL(normalizeApkPath("Maps/Levels.TXT"), "maps\\levels.txt");
	HANATOKA_CHECK_EQUAL(normalizeApkPath("gfx\\ui\\font.tga"), "gfx\\ui\\font.tga");
	HANATOKA_CHECK_EQUAL(normalizeApkPath(""), "");
}

HANATOKA_TEST(Apk_ReadEncryptedAndPlain)
{
	TempFolder folder;
	// Long enough that the key wraps within a file and the directory spans more than one key length
	std::string level(2500, 'x');
	for (size_t i = 0; i < level.size(); ++i)
		level[i] = char('a' + i % 26);
	std::vector<TestFile> files = {
		{ "maps\\levels.txt", level, true },
		{ "music\\track01.mo3", "MO3 plain bytes", false },
	};
	for (int i = 0; i < 20; ++i)
		files.push_back({ std::format("models\\model{:02}.mdl", i), std::format("MDL!{}", i), true });
	const std::vector<uint8> bytes = buildApk(files, makeTestKey(11));
	writeFile(folder.getPath() / "pak0.apk", bytes.data(), bytes.size());

	ApkArchive archive;
	HANATOKA_CHECK(archive.open(folder.getPath() / "pak0.apk"));
	HANATOKA_CHECK_EQUAL(archive.getEntries().size(), files.size());
	HANATOKA_CHECK_EQUAL(archive.getEntries()[0].mOffset, uint32(APK_HEADER_SIZE + APK_KEY_SIZE));
	HANATOKA_CHECK(archive.getEntries()[0].mEncrypted);
	HANATOKA_CHECK(!archive.getEntries()[1].mEncrypted);

	const ApkEntry* entry = archive.find("Maps/Levels.txt");
	HANATOKA_CHECK(entry != nullptr);
	HANATOKA_CHECK_EQUAL(toText(*archive.read(*entry)), level);
	HANATOKA_CHECK_EQUAL(toText(*archive.read(*archive.find("music\\track01.mo3"))), "MO3 plain bytes");
	HANATOKA_CHECK_EQUAL(toText(*archive.read(*archive.find("models\\model19.mdl"))), "MDL!19");
	HANATOKA_CHECK(archive.find("maps\\missing.txt") == nullptr);
}

HANATOKA_TEST(Apk_FullLengthName)
{
	// A path filling all 64 name bytes has no terminating zero
	TempFolder folder;
	const std::string longPath = std::string(60, 'a') + ".txt";
	const std::vector<uint8> bytes = buildApk({ { longPath, "long", true } }, makeTestKey(5));
	writeFile(folder.getPath() / "pak0.apk", bytes.data(), bytes.size());

	ApkArchive archive;
	HANATOKA_CHECK(archive.open(folder.getPath() / "pak0.apk"));
	HANATOKA_CHECK_EQUAL(archive.getEntries()[0].mPath, longPath);
	HANATOKA_CHECK_EQUAL(toText(*archive.read(archive.getEntries()[0])), "long");
}

HANATOKA_TEST(Apk_RejectBrokenFiles)
{
	TempFolder folder;
	const std::vector<uint8> good = buildApk({ { "a.txt", "abc", true } }, makeTestKey(1));
	ApkArchive archive;

	HANATOKA_CHECK(!archive.open(folder.getPath() / "missing.apk"));
	HANATOKA_CHECK(!archive.getError().empty());

	writeFile(folder.getPath() / "short.apk", good.data(), 100);
	HANATOKA_CHECK(!archive.open(folder.getPath() / "short.apk"));

	std::vector<uint8> badMagic = good;
	badMagic[4] = 0x12;
	writeFile(folder.getPath() / "magic.apk", badMagic.data(), badMagic.size());
	HANATOKA_CHECK(!archive.open(folder.getPath() / "magic.apk"));

	std::vector<uint8> truncated = good;
	truncated.resize(truncated.size() - 10);			// the directory runs past the end
	writeFile(folder.getPath() / "truncated.apk", truncated.data(), truncated.size());
	HANATOKA_CHECK(!archive.open(folder.getPath() / "truncated.apk"));
	HANATOKA_CHECK(!archive.isOpen());
	HANATOKA_CHECK(archive.getEntries().empty());
}
