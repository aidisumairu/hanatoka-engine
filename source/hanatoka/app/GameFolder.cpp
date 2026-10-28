#include "hanatoka/app/GameFolder.h"

#include "hanatoka/zip/Zip.h"
#include "hanahanu/core/File.h"
#include "hanahanu/core/Json.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/core/Sha1.h"
#include "hanahanu/platform/Platform.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <format>
#include <fstream>
#include <map>
#include <set>
#include <system_error>


namespace hanatoka::app
{

	namespace
	{
		constexpr char EXECUTABLE_DATA_MAGIC[8] = { 'H', 'N', 'T', 'K', 'E', 'X', 'E', '1' };
		constexpr uint32 EXECUTABLE_DATA_FORMAT = 1;

		std::string lower(std::string_view text)
		{
			std::string out(text);
			std::transform(out.begin(), out.end(), out.begin(), [](char c) { return char(std::tolower(uint8(c))); });
			std::replace(out.begin(), out.end(), '\\', '/');
			return out;
		}

		bool writeFile(const std::filesystem::path& path, const void* data, size_t size)
		{
			std::error_code error;
			std::filesystem::create_directories(path.parent_path(), error);
			std::ofstream file(path, std::ios::binary | std::ios::trunc);
			file.write(static_cast<const char*>(data), std::streamsize(size));
			return bool(file);
		}

		// The setup's source: a folder's files or a zip's entries, by their paths from its top ('/' between folders)
		class Source
		{
		public:
			struct File
			{
				std::string mPath;
				uint64 mSize = 0;
				std::filesystem::path mDisk;			// a folder's
				const ZipEntry* mEntry = nullptr;		// a zip's
			};

			bool open(const std::filesystem::path& path, std::string& outError)
			{
				std::error_code error;
				if (std::filesystem::is_directory(path, error))
				{
					for (auto it = std::filesystem::recursive_directory_iterator(path, error); !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error))
					{
						if (!it->is_regular_file(error))
							continue;
						std::string relative = platform::pathToUtf8(std::filesystem::relative(it->path(), path, error));
						std::replace(relative.begin(), relative.end(), '\\', '/');
						mFiles.push_back({ std::move(relative), uint64(it->file_size(error)), it->path(), nullptr });
					}
					if (error)
						outError = std::format("{} couldn't be read ({})", platform::pathToUtf8(path), error.message());
					return !error;
				}
				if (!mZip.open(path))
				{
					outError = std::format("{}: {}", platform::pathToUtf8(path), mZip.getError());
					return false;
				}
				for (const ZipEntry& entry : mZip.getEntries())
					mFiles.push_back({ entry.mName, entry.mSize, {}, &entry });
				return true;
			}

			std::optional<std::vector<uint8>> read(const File& file, std::string& outError)
			{
				std::optional<std::vector<uint8>> data = (nullptr != file.mEntry) ? mZip.read(*file.mEntry) : file::readBinary(file.mDisk);
				if (!data)
					outError = std::format("{} couldn't be read{}", file.mPath, (nullptr != file.mEntry) ? " (" + mZip.getError() + ")" : "");
				return data;
			}

			std::vector<File> mFiles;

		private:
			ZipReader mZip;
		};
	}

	const GameVersion* setUpGameData(const GameDataSetup& setup, std::string& outError)
	{
		const std::string sourceName = platform::pathToUtf8(setup.mSource);
		Source source;
		if (!source.open(setup.mSource, outError))
			return nullptr;

		// The game's top: where a version's first file is, at any depth (zips often wrap the game in a folder); the
		// shallowest one
		std::string root;
		bool found = false;
		for (const GameVersion& version : *setup.mVersions)
		{
			const std::string first = version.mFiles.empty() ? "" : lower(version.mFiles.front().mPath);
			for (const Source::File& file : source.mFiles)
			{
				const std::string path = lower(file.mPath);
				if (first.empty() || path.size() < first.size() || path.compare(path.size() - first.size(), first.size(), first) != 0)
					continue;
				const size_t prefix = path.size() - first.size();
				if ((prefix == 0 || path[prefix - 1] == '/') && (!found || prefix < root.size()))
				{
					root = file.mPath.substr(0, prefix);
					found = true;
				}
			}
		}
		std::map<std::string, const Source::File*> files;		// under the top, by their lower-case path from it
		for (const Source::File& file : source.mFiles)
		{
			if (found && lower(file.mPath).starts_with(lower(root)))
				files.emplace(lower(file.mPath.substr(root.size())), &file);
		}

		// The version, by its data files' SHA-1 (a file shared by versions hashed once)
		std::map<std::string, std::string> hashes;
		auto hashOf = [&](const std::string& path) -> const std::string&
		{
			auto [hash, added] = hashes.try_emplace(lower(path));
			const auto file = files.find(hash->first);
			if (added && file != files.end())
			{
				std::string ignored;
				if (const std::optional<std::vector<uint8>> data = source.read(*file->second, ignored))
					hash->second = sha1Hex(data->data(), data->size());
			}
			return hash->second;
		};
		const GameVersion* version = nullptr;
		for (const GameVersion& candidate : *setup.mVersions)
		{
			if (!candidate.mFiles.empty() && std::all_of(candidate.mFiles.begin(), candidate.mFiles.end(),
				[&](const GameFile& file) { return hashOf(file.mPath) == file.mSha1; }))
			{
				version = &candidate;
				break;
			}
		}
		const Source::File* executable = nullptr;
		if (nullptr != version && !setup.mExecutable.mPath.empty())
		{
			const auto file = files.find(lower(setup.mExecutable.mPath));
			executable = (file != files.end()) ? file->second : nullptr;
		}

		// What is copied: each source file and its path in data/ (by the structure: everything under the game's data
		// folder, archives and loose files, each path as the source has it; and the version's listed data files, for a
		// game without a data folder: Pizza Panic's Maps/, Graphics/, ...)
		std::vector<std::pair<const Source::File*, std::string>> copies;
		const std::string missingExecutable = std::format("The game's executable, {}, isn't in {}: {} takes the game's "
			"text from it. Choose the folder the game is installed in (or a zip of all of it).", setup.mExecutable.mPath,
			sourceName, setup.mGameName);
		const bool hasLists = std::any_of(setup.mVersions->begin(), setup.mVersions->end(), [](const GameVersion& v) { return !v.mDataFiles.empty(); });
		if (nullptr != version && (setup.mExecutable.mPath.empty() || nullptr != executable))
		{
			HANAHANU_LOG_INFO("{} {} found in {}{}", setup.mGameName, version->mName, sourceName, root.empty() ? "" : " under " + root);
			std::set<std::string> listed;
			for (const GameFile& file : version->mDataFiles)
				listed.insert(lower(file.mPath));
			for (const auto& [path, file] : files)
			{
				if (path.starts_with("data/") || listed.contains(path))
					copies.emplace_back(file, file->mPath.substr(root.size()));
			}
		}
		else if (hasLists)
		{
			// Else by hash (user, 2026-10-27): the files in any layout, each matched by its SHA-1 against the versions'
			// lists and copied to its listed path; the version the one whose list is complete
			version = nullptr;
			std::set<uint64> sizes = { setup.mExecutable.mSize };
			for (const GameVersion& candidate : *setup.mVersions)
			{
				for (const GameFile& file : candidate.mDataFiles)
					sizes.insert(file.mSize);
			}
			std::map<std::string, const Source::File*> byHash;
			for (const Source::File& file : source.mFiles)
			{
				std::string ignored;
				const std::optional<std::vector<uint8>> data = sizes.contains(file.mSize) ? source.read(file, ignored) : std::nullopt;
				if (data)
					byHash.emplace(sha1Hex(data->data(), data->size()), &file);
			}
			const GameVersion* closest = nullptr;
			size_t closestFound = 0;
			for (const GameVersion& candidate : *setup.mVersions)
			{
				const size_t matched = size_t(std::count_if(candidate.mDataFiles.begin(), candidate.mDataFiles.end(),
					[&](const GameFile& file) { return byHash.contains(file.mSha1); }));
				if (matched > closestFound)
				{
					closest = &candidate;
					closestFound = matched;
				}
				if (!candidate.mDataFiles.empty() && matched == candidate.mDataFiles.size())
				{
					version = &candidate;
					break;
				}
			}
			if (nullptr == version && nullptr != closest)
			{
				std::string missing;
				size_t count = 0;
				for (const GameFile& file : closest->mDataFiles)
				{
					if (!byHash.contains(file.mSha1) && ++count <= 5)
						missing += (count > 1 ? ", " : "") + file.mPath;
				}
				outError = std::format("{} holds {} {} files but not all of them: {}{} missing.", sourceName,
					setup.mGameName, closest->mName, missing, count > 5 ? std::format(" and {} more", count - 5) : "");
				return nullptr;
			}
			if (nullptr != version)
			{
				HANAHANU_LOG_INFO("{} {} found in {} by its files' SHA-1", setup.mGameName, version->mName, sourceName);
				const auto exe = byHash.find(setup.mExecutable.mSha1);
				executable = (exe != byHash.end()) ? exe->second : nullptr;
				if (!setup.mExecutable.mPath.empty() && nullptr == executable)
				{
					outError = missingExecutable;
					return nullptr;
				}
				for (const GameFile& file : version->mDataFiles)
					copies.emplace_back(byHash[file.mSha1], file.mPath);
			}
		}
		if (nullptr == version)
		{
			outError = found ? std::format("{} holds {} files but not a supported version of them (other archives, or "
				"damaged ones).", sourceName, setup.mGameName)
				: std::format("{} doesn't hold {} (no {} found).", sourceName, setup.mGameName,
					setup.mVersions->empty() || setup.mVersions->front().mFiles.empty() ? "data" : setup.mVersions->front().mFiles.front().mPath);
			return nullptr;
		}
		if (!setup.mExecutable.mPath.empty() && nullptr == executable)
		{
			outError = missingExecutable;
			return nullptr;
		}

		// The executable first: without the known one the setup refuses (user, 2026-10-25), before anything is copied
		ExecutableData executableData;
		if (nullptr != executable)
		{
			std::optional<std::vector<uint8>> bytes = source.read(*executable, outError);
			if (!bytes)
				return nullptr;
			const std::string sha1 = sha1Hex(bytes->data(), bytes->size());
			if (sha1 != setup.mExecutable.mSha1)
			{
				outError = std::format("{} isn't the version of the executable {} knows (its SHA-1 is {}, {} expected).",
					setup.mExecutable.mPath, setup.mGameName, sha1, setup.mExecutable.mSha1);
				return nullptr;
			}
			std::optional<ExecutableData> data = setup.mReadExecutable ? setup.mReadExecutable(std::move(*bytes)) : ExecutableData();
			if (!data)
			{
				outError = std::format("{}'s text couldn't be read.", setup.mExecutable.mPath);
				return nullptr;
			}
			executableData = std::move(*data);
		}

		uint64 total = 0;
		for (const auto& [file, path] : copies)
			total += file->mSize;
		std::error_code error;
		std::filesystem::create_directories(setup.mUserData, error);
		const std::filesystem::space_info space = std::filesystem::space(setup.mUserData, error);
		if (!error && space.available < total + (1u << 20))
		{
			outError = std::format("Not enough free space for the game's data ({} MB needed in {}).", total >> 20,
				platform::pathToUtf8(setup.mUserData));
			return nullptr;
		}

		const std::filesystem::path partial = setup.mUserData / "data.partial";
		std::filesystem::remove_all(partial, error);
		auto failed = [&](std::string message) -> const GameVersion*
		{
			outError = std::move(message);
			std::error_code ignored;
			std::filesystem::remove_all(partial, ignored);
			return nullptr;
		};
		JsonValue manifest = JsonValue::makeObject();
		manifest["Game"] = setup.mGameName;
		manifest["Version"] = version->mName;
		manifest["Hanatoka"] = setup.mHanatokaVersion;
		manifest["Executable"] = setup.mExecutable.mPath.empty() ? "" : setup.mExecutable.mSha1;
		manifest["DataExeFormat"] = int(EXECUTABLE_DATA_FORMAT);
		JsonValue& list = manifest["Files"];
		list = JsonValue::makeArray();
		for (size_t i = 0; i < copies.size(); ++i)
		{
			const std::optional<std::vector<uint8>> data = source.read(*copies[i].first, outError);
			if (!data)
				return failed(outError);
			const std::string& path = copies[i].second;
			if (!writeFile(partial / platform::pathFromUtf8(path), data->data(), data->size()))
				return failed(std::format("{} couldn't be written in {}.", path, platform::pathToUtf8(partial)));
			JsonValue entry = JsonValue::makeObject();
			entry["Path"] = path;
			entry["Size"] = int64(data->size());
			entry["Sha1"] = sha1Hex(data->data(), data->size());
			list.push(std::move(entry));
			if (setup.mProgress)
				setup.mProgress(i + 1, copies.size());
		}
		if (!writeExecutableData(partial / "dataexe.bin", executableData) || !file::writeText(partial / "manifest.json", json::write(manifest)))
			return failed(std::format("The setup's files couldn't be written in {}.", platform::pathToUtf8(partial)));

		const std::filesystem::path data = setup.mUserData / "data";
		std::filesystem::remove_all(data, error);
		if (!error)
			std::filesystem::rename(partial, data, error);
		if (error)
			return failed(std::format("{} couldn't be replaced ({}).", platform::pathToUtf8(data), error.message()));
		HANAHANU_LOG_INFO("{} files ({} MB) set up in {}", copies.size(), total >> 20, platform::pathToUtf8(data));
		return version;
	}

	const GameVersion* checkGameData(const std::filesystem::path& dataFolder, const std::vector<GameVersion>& versions,
		std::string& outError)
	{
		const std::optional<std::string> text = file::readText(dataFolder / "manifest.json");
		JsonValue manifest;
		if (!text || !json::parse(*text, manifest))
		{
			outError = text ? "manifest.json doesn't parse" : "no manifest.json";
			return nullptr;
		}
		const std::string name = manifest.getString("Version", "");
		const auto version = std::find_if(versions.begin(), versions.end(), [&](const GameVersion& v) { return v.mName == name; });
		if (version == versions.end())
		{
			outError = std::format("version '{}' isn't a supported one", name);
			return nullptr;
		}
		if (manifest.getInt("DataExeFormat", 0) != EXECUTABLE_DATA_FORMAT || !readExecutableData(dataFolder / "dataexe.bin"))
		{
			outError = "dataexe.bin is missing or of another format";
			return nullptr;
		}
		const JsonValue* files = manifest.find("Files");
		if (nullptr == files || files->getArray().empty())
		{
			outError = "the manifest lists no files";
			return nullptr;
		}
		for (const JsonValue& file : files->getArray())
		{
			const std::string path = file.getString("Path", "");
			std::error_code error;
			const uintmax_t size = std::filesystem::file_size(dataFolder / platform::pathFromUtf8(path), error);
			if (path.empty() || error || int64(size) != file.getInt("Size", -1))
			{
				outError = std::format("{} is {}", path, error ? "missing" : "of another size");
				return nullptr;
			}
		}
		return &*version;
	}

	bool writeExecutableData(const std::filesystem::path& path, const ExecutableData& data)
	{
		std::vector<uint8> out(std::begin(EXECUTABLE_DATA_MAGIC), std::end(EXECUTABLE_DATA_MAGIC));
		auto put = [&](uint32 value, int bytes) { for (int i = 0; i < bytes; ++i) out.push_back(uint8(value >> (8 * i))); };
		put(EXECUTABLE_DATA_FORMAT, 4);
		put(uint32(data.size()), 4);
		for (const auto& [key, value] : data)
		{
			if (key.size() > 0xffff)
				return false;
			put(uint32(key.size()), 2);
			out.insert(out.end(), key.begin(), key.end());
			put(uint32(value.size()), 4);
			out.insert(out.end(), value.begin(), value.end());
		}
		return writeFile(path, out.data(), out.size());
	}

	std::optional<ExecutableData> readExecutableData(const std::filesystem::path& path)
	{
		const std::optional<std::vector<uint8>> bytes = file::readBinary(path);
		if (!bytes || bytes->size() < 16 || std::memcmp(bytes->data(), EXECUTABLE_DATA_MAGIC, 8) != 0)
			return std::nullopt;
		size_t at = 8;
		auto get = [&](int size) -> std::optional<uint32>
		{
			if (at + size_t(size) > bytes->size())
				return std::nullopt;
			uint32 value = 0;
			for (int i = 0; i < size; ++i)
				value |= uint32((*bytes)[at++]) << (8 * i);
			return value;
		};
		auto text = [&](std::optional<uint32> size) -> std::optional<std::string>
		{
			if (!size || at + *size > bytes->size())
				return std::nullopt;
			at += *size;
			return std::string(reinterpret_cast<const char*>(bytes->data() + at - *size), *size);
		};
		if (get(4) != EXECUTABLE_DATA_FORMAT)
			return std::nullopt;
		const std::optional<uint32> count = get(4);
		ExecutableData data;
		for (uint32 i = 0; count && i < *count; ++i)
		{
			std::optional<std::string> key = text(get(2));
			std::optional<std::string> value = key ? text(get(4)) : std::nullopt;
			if (!value)
				return std::nullopt;
			data.emplace_back(std::move(*key), std::move(*value));
		}
		if (!count || at != bytes->size())
			return std::nullopt;
		return data;
	}

}
