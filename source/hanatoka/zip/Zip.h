/*
*	Zip files (PKWARE's APPNOTE): the central directory read, entries stored or deflated (zlib's raw inflate), each
*	checked by its CRC-32; written the same way. No ZIP64 (the games are well under 4 GB and 65,535 files), no
*	encryption, no multi-part archives.
*
*	  ZipReader zip;
*	  if (zip.open(path))
*	      for (const ZipEntry& entry : zip.getEntries())
*	          std::optional<std::vector<uint8>> data = zip.read(entry);
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka
{

	struct ZipEntry
	{
		std::string mName;				// as stored: '/' between folders (folders' own entries left out)
		uint16 mMethod = 0;				// 0 stored, 8 deflated
		uint32 mCrc = 0;
		uint32 mCompressedSize = 0;
		uint32 mSize = 0;
		uint32 mLocalOffset = 0;		// its local header
	};

	class ZipReader
	{
	public:
		bool open(const std::filesystem::path& path);		// false with getError()
		const std::vector<ZipEntry>& getEntries() const		{ return mEntries; }
		std::optional<std::vector<uint8>> read(const ZipEntry& entry);	// null with getError()
		const std::string& getError() const					{ return mError; }

	private:
		bool fail(std::string error)						{ mError = std::move(error); return false; }

	private:
		std::ifstream mFile;
		std::vector<ZipEntry> mEntries;
		std::string mError;
	};

	class ZipWriter
	{
	public:
		bool open(const std::filesystem::path& path);
		bool add(std::string_view name, std::span<const uint8> data, bool deflate);
		bool close();						// the central directory; false if any write failed

	private:
		std::ofstream mFile;
		std::vector<ZipEntry> mEntries;
		bool mFailed = false;
	};

}
