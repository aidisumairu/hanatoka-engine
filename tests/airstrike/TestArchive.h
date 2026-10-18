/*
*	Test helpers: `.apk` archives built from given files (the format as docs/formats/apk.md describes it), and a
*	throwaway folder. No game data.
*/

#pragma once

#include "airstrike/formats/Apk.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::test
{

	struct TestFile
	{
		std::string mPath;			// stored as given
		std::string mData;
		bool mEncrypted = true;
	};

	// A key with every byte different from its neighbours, so a wrong key index shows
	airstrike::ApkKey makeTestKey(uint8 seed);

	std::vector<uint8> buildApk(const std::vector<TestFile>& files, const airstrike::ApkKey& key);

	void writeFile(const std::filesystem::path& path, const void* data, size_t size);
	void writeFile(const std::filesystem::path& path, std::string_view text);


	// A new empty folder in the temp folder, removed with its contents on destruction
	class TempFolder
	{
	public:
		TempFolder();
		~TempFolder();
		TempFolder(const TempFolder&) = delete;
		TempFolder& operator=(const TempFolder&) = delete;

		const std::filesystem::path& getPath() const		{ return mPath; }

	private:
		std::filesystem::path mPath;
	};

}
