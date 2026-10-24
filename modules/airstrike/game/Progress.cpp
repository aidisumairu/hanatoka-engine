#include "airstrike/game/Progress.h"

#include "hanahanu/core/File.h"
#include "hanahanu/core/Json.h"
#include "hanahanu/core/Log.h"

#include <optional>


namespace hanatoka::airstrike
{

	namespace
	{
		void readOpen(const JsonValue& root, std::string_view key, std::vector<Progress::Entry>& entries)
		{
			const JsonValue* open = root.find(key);
			if (nullptr == open)
				return;
			for (Progress::Entry& entry : entries)
				entry.mOpen = open->getBool(entry.mId, entry.mOpen);
		}

		JsonValue writeOpen(const std::vector<Progress::Entry>& entries)
		{
			JsonValue open = JsonValue::makeObject();
			for (const Progress::Entry& entry : entries)
				open[entry.mId] = entry.mOpen;
			return open;
		}
	}

	bool Progress::load(const std::filesystem::path& path)
	{
		const std::optional<std::string> text = file::readText(path);
		if (!text.has_value())
			return true;
		JsonValue root;
		std::string error;
		if (!json::parse(*text, root, &error) || !root.isObject())
		{
			std::filesystem::path badPath = path;
			badPath += ".bad";
			HANAHANU_LOG_WARNING("Progress file is broken ({}); using the defaults, the file is kept as {}",
				error.empty() ? "not an object" : error, badPath.filename().string());
			std::error_code renameError;
			std::filesystem::rename(path, badPath, renameError);
			return false;
		}
		readOpen(root, "Levels", mLevels);
		readOpen(root, "Helicopters", mHelicopters);
		mLastLevel = int32(root.getInt("LastLevel", mLastLevel));
		if (const JsonValue* scores = root.find("Scores"); nullptr != scores && scores->isArray())
		{
			mScores.clear();
			for (const JsonValue& score : scores->getArray())
				mScores.push_back({ score.getString("Name", ""), int32(score.getInt("Score", 0)), int32(score.getInt("Level", 0)) });
		}
		return true;
	}

	bool Progress::save(const std::filesystem::path& path) const
	{
		JsonValue root = JsonValue::makeObject();
		root["Levels"] = writeOpen(mLevels);
		root["Helicopters"] = writeOpen(mHelicopters);
		root["LastLevel"] = int64(mLastLevel);
		JsonValue& scores = root["Scores"];
		scores = JsonValue::makeArray();
		for (const Score& score : mScores)
		{
			JsonValue entry = JsonValue::makeObject();
			entry["Name"] = score.mName;
			entry["Score"] = int64(score.mScore);
			entry["Level"] = int64(score.mLevel);
			scores.push(entry);
		}
		if (!file::writeText(path, json::write(root)))
		{
			HANAHANU_LOG_WARNING("Can't write the progress file");
			return false;
		}
		return true;
	}

	size_t Progress::scorePlace(int32 score) const
	{
		size_t place = 0;
		while (place < mScores.size() && score < mScores[place].mScore)
			++place;
		return place;
	}

	void Progress::insertScore(const Score& score)
	{
		const size_t place = scorePlace(score.mScore);
		if (place >= TOP_SCORES)
			return;
		mScores.insert(mScores.begin() + std::ptrdiff_t(place), score);
		if (mScores.size() > TOP_SCORES)
			mScores.resize(TOP_SCORES);
	}

}
