/*
*	Test archives and folders (see TestArchive.h).
*/

#include "airstrike/TestArchive.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <format>
#include <fstream>
#include <stdexcept>


namespace hanatoka::test
{

	namespace
	{
		void putUint32(std::vector<uint8>& out, size_t offset, uint32 value)
		{
			for (int i = 0; i < 4; ++i)
				out[offset + i] = uint8(value >> (8 * i));
		}
	}


	airstrike::ApkKey makeTestKey(uint8 seed)
	{
		airstrike::ApkKey key;
		for (size_t i = 0; i < key.size(); ++i)
			key[i] = uint8(seed + i * 7 + (i >> 8) * 13);
		return key;
	}

	std::vector<uint8> buildApk(const std::vector<TestFile>& files, const airstrike::ApkKey& key)
	{
		using namespace airstrike;

		// Header and key, then the files back to back, then the directory
		std::vector<uint8> out(APK_HEADER_SIZE + APK_KEY_SIZE);
		const float version = 1.0f;
		uint32 versionBits;
		std::memcpy(&versionBits, &version, sizeof(versionBits));
		putUint32(out, 0, versionBits);
		putUint32(out, 4, APK_MAGIC);
		putUint32(out, 12, uint32(files.size()));
		std::memcpy(out.data() + APK_HEADER_SIZE, key.data(), APK_KEY_SIZE);

		std::vector<uint8> directory(files.size() * APK_ENTRY_SIZE);
		for (size_t i = 0; i < files.size(); ++i)
		{
			const TestFile& file = files[i];
			const size_t offset = out.size();
			out.insert(out.end(), file.mData.begin(), file.mData.end());
			if (file.mEncrypted)
				applyApkKey(out.data() + offset, file.mData.size(), key, 0);

			const size_t record = i * APK_ENTRY_SIZE;
			std::memcpy(directory.data() + record, file.mPath.data(), std::min(file.mPath.size(), APK_NAME_SIZE));
			putUint32(directory, record + APK_NAME_SIZE, uint32(offset));
			putUint32(directory, record + APK_NAME_SIZE + 4, uint32(file.mData.size()));
			putUint32(directory, record + APK_NAME_SIZE + 8, file.mEncrypted ? 1 : 0);
		}
		applyApkKey(directory.data(), directory.size(), key, 0);

		putUint32(out, 8, uint32(out.size()));
		out.insert(out.end(), directory.begin(), directory.end());
		return out;
	}

	void writeFile(const std::filesystem::path& path, const void* data, size_t size)
	{
		std::filesystem::create_directories(path.parent_path());
		std::ofstream file(path, std::ios::binary);
		if (!file.write(static_cast<const char*>(data), std::streamsize(size)))
			throw std::runtime_error(std::format("can't write '{}'", path.string()));
	}

	void writeFile(const std::filesystem::path& path, std::string_view text)
	{
		writeFile(path, text.data(), text.size());
	}


	TempFolder::TempFolder()
	{
		static std::atomic<int> counter = 0;
		const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
		mPath = std::filesystem::temp_directory_path() / std::format("hanatoka_test_{}_{}", ticks, counter++);
		std::filesystem::create_directories(mPath);
	}

	TempFolder::~TempFolder()
	{
		std::error_code error;
		std::filesystem::remove_all(mPath, error);
	}

}
