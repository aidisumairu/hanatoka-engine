#include "hanatoka/app/GameFolder.h"

#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/File.h"
#include "hanahanu/core/Sha1.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <system_error>


namespace hanatoka::app
{

	namespace
	{
		bool equalNoCase(std::string_view a, std::string_view b)
		{
			return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(),
				[](char x, char y) { return std::tolower(uint8(x)) == std::tolower(uint8(y)); });
		}
	}

	std::filesystem::path findGameFile(const std::filesystem::path& folder, std::string_view relativePath)
	{
		std::filesystem::path current = folder;
		size_t start = 0;
		while (start < relativePath.size())
		{
			const size_t end = std::min(relativePath.find_first_of("/\\", start), relativePath.size());
			const std::string_view name = relativePath.substr(start, end - start);
			start = end + 1;
			if (name.empty())
				continue;
			std::error_code error;
			std::filesystem::path found;
			for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(current, error))
			{
				if (equalNoCase(entry.path().filename().string(), name))
				{
					found = entry.path();
					break;
				}
			}
			if (found.empty())
				return {};
			current = found;
		}
		return current;
	}

	const GameVersion* identifyGameVersion(const std::filesystem::path& folder, const std::vector<GameVersion>& versions)
	{
		std::map<std::string, std::string> hashes;		// a file shared by versions is read once
		auto hashOf = [&](const std::string& path) -> const std::string&
		{
			auto [found, added] = hashes.try_emplace(path);
			if (added)
			{
				const std::filesystem::path file = findGameFile(folder, path);
				if (!file.empty())
				{
					if (const std::optional<std::vector<uint8>> data = file::readBinary(file))
						found->second = sha1Hex(data->data(), data->size());
				}
			}
			return found->second;
		};
		for (const GameVersion& version : versions)
		{
			const bool matches = !version.mFiles.empty() && std::all_of(version.mFiles.begin(), version.mFiles.end(),
				[&](const GameFile& file) { return hashOf(file.mPath) == file.mSha1; });
			if (matches)
				return &version;
		}
		return nullptr;
	}

}
