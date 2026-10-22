/*
*	The game's file lookup (see FileSystem.h).
*/

#include "airstrike/formats/FileSystem.h"

#include <algorithm>
#include <format>
#include <fstream>


namespace hanatoka::airstrike
{

	bool FileSystem::mount(const std::filesystem::path& gameFolder)
	{
		unmount();

		std::error_code error;
		for (const std::filesystem::directory_entry& child : std::filesystem::directory_iterator(gameFolder, error))
		{
			if (child.is_directory(error) && normalizeApkPath(child.path().filename().string()) == "data")
			{
				mDataFolder = child.path();
				break;
			}
		}
		if (mDataFolder.empty())
		{
			mErrors.push_back(std::format("no data folder in '{}'", gameFolder.string()));
			return false;
		}

		// Archives: `data\*.apk`, searched in descending file name order (the original sorts its pak table so)
		std::vector<std::filesystem::path> archivePaths;
		for (const std::filesystem::directory_entry& child : std::filesystem::directory_iterator(mDataFolder, error))
		{
			if (child.is_regular_file(error) && normalizeApkPath(child.path().extension().string()) == ".apk")
				archivePaths.push_back(child.path());
		}
		std::sort(archivePaths.begin(), archivePaths.end(),
			[](const std::filesystem::path& a, const std::filesystem::path& b) { return a.filename().string() > b.filename().string(); });
		for (const std::filesystem::path& path : archivePaths)
		{
			auto archive = std::make_unique<ApkArchive>();
			if (archive->open(path))
				mArchives.push_back(std::move(archive));
			else
				mErrors.push_back(std::format("{}: {}", path.filename().string(), archive->getError()));
		}

		// Loose files under `data`, by their normalised path relative to it
		for (const std::filesystem::directory_entry& child : std::filesystem::recursive_directory_iterator(mDataFolder, error))
		{
			if (child.is_regular_file(error))
			{
				const std::string relative = normalizeApkPath(child.path().lexically_relative(mDataFolder).generic_string());
				mLooseFiles.emplace(relative, child.path());
			}
		}
		return true;
	}

	void FileSystem::unmount()
	{
		mDataFolder.clear();
		mArchives.clear();
		mErrors.clear();
		mLooseFiles.clear();
	}

	FileSystem::Location FileSystem::locate(std::string_view path, Lookup lookup) const
	{
		const std::string wanted = normalizeApkPath(path);
		Location location;
		const auto findLoose = [&]
		{
			if (const auto loose = mLooseFiles.find(wanted); loose != mLooseFiles.end())
			{
				location.mSource = Source::Loose;
				location.mLoosePath = loose->second;
				return true;
			}
			return false;
		};

		if (lookup == Lookup::LooseFirst && findLoose())
			return location;
		for (const std::unique_ptr<ApkArchive>& archive : mArchives)
		{
			if (const ApkEntry* entry = archive->find(wanted))
			{
				location.mSource = Source::Archive;
				location.mArchive = archive.get();
				location.mEntry = entry;
				return location;
			}
		}
		if (lookup == Lookup::ArchivesFirst)
			findLoose();
		return location;
	}

	std::vector<std::string> FileSystem::list(std::string_view folder, std::string_view extension) const
	{
		const std::string prefix = normalizeApkPath(folder);
		std::vector<std::string> paths;
		for (const std::unique_ptr<ApkArchive>& archive : mArchives)
		{
			for (const ApkEntry& entry : archive->getEntries())
			{
				if (entry.mPath.starts_with(prefix))
					paths.push_back(entry.mPath);
			}
		}
		if (!paths.empty())
			return paths;

		// Loose files: the index is sorted by normalised path, which is the name order within a folder
		const std::string folderPrefix = prefix + "\\";
		const std::string suffix = "." + normalizeApkPath(extension);
		for (const auto& [path, file] : mLooseFiles)
		{
			if (path.starts_with(folderPrefix) && path.find('\\', folderPrefix.size()) == std::string::npos &&
				path.ends_with(suffix))
				paths.push_back(path);
		}
		return paths;
	}

	std::optional<std::vector<uint8>> FileSystem::read(std::string_view path, Lookup lookup)
	{
		const Location location = locate(path, lookup);
		switch (location.mSource)
		{
			case Source::Loose:
			{
				std::ifstream file(location.mLoosePath, std::ios::binary);
				if (!file)
					return std::nullopt;
				return std::vector<uint8>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
			}
			case Source::Archive:
				return location.mArchive->read(*location.mEntry);
			case Source::None:
				break;
		}
		return std::nullopt;
	}

}
