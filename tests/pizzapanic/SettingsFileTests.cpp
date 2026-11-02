/*
*	settings.bin: the defaults, the layout (size, field order, the level tables interleaved) and a round trip, a file
*	cut short.
*/

#include "framework/Test.h"
#include "pizzapanic/formats/SettingsFile.h"


using namespace hanatoka::pizzapanic;
using namespace hanatoka::test;

HANATOKA_TEST(SettingsFile_Defaults)
{
	const SettingsFile settings = makeDefaultSettings("PLAYER");
	HANATOKA_CHECK(settings.mMusicVolume == 16 && settings.mEffectsVolume == 21 && settings.mFullscreen == -1);
	HANATOKA_CHECK(settings.mTrialTime == 450000);
	HANATOKA_CHECK_EQUAL(settings.mProfiles[0].mName, "PLAYER 1");
	HANATOKA_CHECK_EQUAL(settings.mProfiles[5].mName, "PLAYER 6");
	HANATOKA_CHECK(settings.mProfiles[0].mValues[5] == -1 && settings.mProfiles[0].mValues[0] == 0);
	HANATOKA_CHECK(settings.mProfiles[2].mLevels[0][254] == -1 && settings.mProfiles[2].mLevels[1][0] == 0);
	HANATOKA_CHECK(settings.mProfiles[3].mObstacles[127] == -1 && settings.mProfiles[3].mTable100[99] == 0);
}

HANATOKA_TEST(SettingsFile_Layout)
{
	SettingsFile settings = makeDefaultSettings("P");
	settings.mMusicVolume = 3;
	settings.mProfiles[0].mName = "ANNA";
	settings.mProfiles[0].mLevels[1][0] = 0x11;		// the second table's first level: the file's second level dword
	settings.mProfiles[0].mLevels[0][1] = 0x22;		// the first table's second level: the tenth
	settings.mProfiles[5].mTable100[99] = 7;

	const std::vector<uint8> bytes = writeSettingsFile(settings);
	const size_t profileSize = (6 + 9 * 255 + 128 + 100) * 4;
	HANATOKA_CHECK_EQUAL(bytes.size(), 5 * 4 + 5 + 5 * 4 + 6 * profileSize);		// "ANNA", five "P n"
	HANATOKA_CHECK(bytes[0] == 3 && bytes[20] == 'A' && bytes[24] == 0);
	const size_t levels = 25 + 6 * 4;
	HANATOKA_CHECK(bytes[levels + 4] == 0x11 && bytes[levels + 9 * 4] == 0x22);
	HANATOKA_CHECK(bytes[bytes.size() - 4] == 7);

	SettingsFile read;
	std::string error;
	HANATOKA_CHECK(parseSettingsFile(bytes, read, error));
	HANATOKA_CHECK(read.mMusicVolume == 3 && read.mProfiles[0].mName == "ANNA" && read.mProfiles[4].mName == "P 5");
	HANATOKA_CHECK(read.mProfiles[0].mLevels[1][0] == 0x11 && read.mProfiles[0].mLevels[0][1] == 0x22);
	HANATOKA_CHECK(read.mProfiles[5].mTable100[99] == 7 && read.mProfiles[5].mObstacles[0] == -1);
	HANATOKA_CHECK(writeSettingsFile(read) == bytes);

	// Cut short: false, the settings untouched
	SettingsFile kept = makeDefaultSettings("K");
	HANATOKA_CHECK(!parseSettingsFile(std::vector<uint8>(bytes.begin(), bytes.end() - 1), kept, error));
	HANATOKA_CHECK_EQUAL(kept.mProfiles[0].mName, "K 1");
}
