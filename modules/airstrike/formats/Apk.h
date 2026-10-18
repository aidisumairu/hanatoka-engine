/*
*	The AirStrike engine's `.apk` archives (docs/formats/apk.md): a 16-byte header, a 1,024-byte key, the files, and a
*	directory of 76-byte entries at the end. The directory and the files flagged as encrypted are XORed with the key,
*	cycling from the start of the directory or of the file.
*
*	  ApkArchive archive;
*	  if (!archive.open(path))
*	      report(archive.getError());
*	  if (const ApkEntry* entry = archive.find("maps\\levels.txt"))
*	      std::optional<std::vector<uint8>> bytes = archive.read(*entry);
*/

#pragma once

#include "hanatoka/core/Types.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	inline constexpr size_t APK_HEADER_SIZE = 16;
	inline constexpr size_t APK_KEY_SIZE = 1024;
	inline constexpr size_t APK_ENTRY_SIZE = 76;
	inline constexpr size_t APK_NAME_SIZE = 64;
	inline constexpr uint32 APK_MAGIC = 0x9999;

	using ApkKey = std::array<uint8, APK_KEY_SIZE>;

	struct ApkEntry
	{
		std::string mPath;			// as stored: lower case, '\' separators
		uint32 mOffset = 0;			// from the start of the archive
		uint32 mSize = 0;
		bool mEncrypted = false;	// XORed with the key; the music and sounds are stored plain (BASS reads them in place)
	};

	// XOR with the key, the key index starting at `position` (the first byte's position in the directory or the file)
	void applyApkKey(uint8* data, size_t size, const ApkKey& key, size_t position);

	// The engine's lookup form of a path: lower case, '/' turned into '\'
	std::string normalizeApkPath(std::string_view path);


	class ApkArchive
	{
	public:
		// Reads the header, the key and the directory; false with getError() on a missing, truncated or foreign file
		bool open(const std::filesystem::path& path);
		void close();

		bool isOpen() const									{ return mFile.is_open(); }
		const std::filesystem::path& getPath() const		{ return mPath; }
		const std::string& getError() const					{ return mError; }
		const std::vector<ApkEntry>& getEntries() const		{ return mEntries; }

		// The path is normalised first; the first entry in directory order that matches exactly, as the original
		const ApkEntry* find(std::string_view path) const;

		// A whole file, decrypted if flagged
		std::optional<std::vector<uint8>> read(const ApkEntry& entry);

	private:
		bool fail(std::string message);

	private:
		std::filesystem::path mPath;
		std::ifstream mFile;
		ApkKey mKey = {};
		std::vector<ApkEntry> mEntries;
		std::string mError;
	};

}
