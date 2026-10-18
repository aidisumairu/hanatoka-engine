/*
*	`.apk` archive reading (see Apk.h).
*/

#include "airstrike/formats/Apk.h"

#include <algorithm>
#include <cstring>
#include <format>


namespace hanatoka::airstrike
{

	namespace
	{
		uint32 readUint32(const uint8* data)
		{
			return uint32(data[0]) | (uint32(data[1]) << 8) | (uint32(data[2]) << 16) | (uint32(data[3]) << 24);
		}

		float readFloat(const uint8* data)
		{
			const uint32 bits = readUint32(data);
			float value;
			std::memcpy(&value, &bits, sizeof(value));
			return value;
		}
	}


	void applyApkKey(uint8* data, size_t size, const ApkKey& key, size_t position)
	{
		for (size_t i = 0; i < size; ++i)
			data[i] ^= key[(position + i) % APK_KEY_SIZE];
	}

	std::string normalizeApkPath(std::string_view path)
	{
		std::string result(path);
		for (char& c : result)
		{
			if (c >= 'A' && c <= 'Z')
				c = char(c - 'A' + 'a');
			else if (c == '/')
				c = '\\';
		}
		return result;
	}


	bool ApkArchive::open(const std::filesystem::path& path)
	{
		close();
		mPath = path;

		std::error_code error;
		const uint64 fileSize = std::filesystem::file_size(path, error);
		if (error)
			return fail(std::format("can't read the size of '{}'", path.string()));

		mFile.open(path, std::ios::binary);
		if (!mFile)
			return fail(std::format("can't open '{}'", path.string()));

		// Header: version (float 1.0), magic, directory offset, file count; then the key
		uint8 header[APK_HEADER_SIZE + APK_KEY_SIZE];
		if (fileSize < sizeof(header) || !mFile.read(reinterpret_cast<char*>(header), sizeof(header)))
			return fail("the file is shorter than the header and key");
		const float version = readFloat(header);
		const uint32 magic = readUint32(header + 4);
		const uint32 directoryOffset = readUint32(header + 8);
		const uint32 count = readUint32(header + 12);
		if (version != 1.0f || magic != APK_MAGIC)
			return fail(std::format("not an AirStrike archive (version {}, magic {:#x})", version, magic));
		const uint64 directorySize = uint64(count) * APK_ENTRY_SIZE;
		if (directoryOffset < sizeof(header) || directoryOffset + directorySize > fileSize)
			return fail(std::format("the directory ({} entries at {:#x}) lies outside the file", count, directoryOffset));
		std::memcpy(mKey.data(), header + APK_HEADER_SIZE, APK_KEY_SIZE);

		// Directory: XORed as one block from key index 0
		std::vector<uint8> directory(static_cast<size_t>(directorySize));
		mFile.seekg(directoryOffset);
		if (!mFile.read(reinterpret_cast<char*>(directory.data()), std::streamsize(directory.size())))
			return fail("can't read the directory");
		applyApkKey(directory.data(), directory.size(), mKey, 0);

		mEntries.reserve(count);
		for (uint32 i = 0; i < count; ++i)
		{
			const uint8* record = directory.data() + size_t(i) * APK_ENTRY_SIZE;
			ApkEntry entry;
			const uint8* nameEnd = std::find(record, record + APK_NAME_SIZE, uint8(0));
			entry.mPath.assign(reinterpret_cast<const char*>(record), size_t(nameEnd - record));
			entry.mOffset = readUint32(record + APK_NAME_SIZE);
			entry.mSize = readUint32(record + APK_NAME_SIZE + 4);
			entry.mEncrypted = readUint32(record + APK_NAME_SIZE + 8) != 0;
			if (uint64(entry.mOffset) + entry.mSize > fileSize)
				return fail(std::format("entry '{}' lies outside the file", entry.mPath));
			mEntries.push_back(std::move(entry));
		}
		return true;
	}

	void ApkArchive::close()
	{
		if (mFile.is_open())
			mFile.close();
		mFile.clear();
		mEntries.clear();
		mKey = {};
		mError.clear();
	}

	const ApkEntry* ApkArchive::find(std::string_view path) const
	{
		const std::string wanted = normalizeApkPath(path);
		for (const ApkEntry& entry : mEntries)
		{
			if (entry.mPath == wanted)
				return &entry;
		}
		return nullptr;
	}

	std::optional<std::vector<uint8>> ApkArchive::read(const ApkEntry& entry)
	{
		if (!mFile.is_open())
			return std::nullopt;

		std::vector<uint8> data(entry.mSize);
		mFile.clear();
		mFile.seekg(entry.mOffset);
		if (!mFile.read(reinterpret_cast<char*>(data.data()), std::streamsize(data.size())))
			return std::nullopt;
		if (entry.mEncrypted)
			applyApkKey(data.data(), data.size(), mKey, 0);
		return data;
	}

	bool ApkArchive::fail(std::string message)
	{
		close();
		mError = std::move(message);
		return false;
	}

}
