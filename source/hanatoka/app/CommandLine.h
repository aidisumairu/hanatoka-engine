/*
*	Command line: options as `-name` or `-name=value` (e.g. `-dev -frames=120`), plus positional arguments.
*
*	Every option a part of the program reads is marked as used; getUnusedOptions() lists the rest after start-up, so a
*	mistyped option is reported instead of silently ignored.
*/

#pragma once

#include "hanatoka/core/Types.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::app
{

	class CommandLine
	{
	public:
		CommandLine() = default;
		CommandLine(int argc, const char* const* argv);		// argv[0] (the executable) is skipped
		explicit CommandLine(const std::vector<std::string>& arguments);

		bool has(std::string_view name) const;
		std::optional<std::string> getString(std::string_view name) const;
		std::string getString(std::string_view name, std::string_view defaultValue) const;
		int64 getInt(std::string_view name, int64 defaultValue) const;		// a value that is no number: logged, default used

		const std::vector<std::string>& getPositional() const  { return mPositional; }
		std::vector<std::string> getUnusedOptions() const;

	private:
		struct Option
		{
			std::string mName;
			std::optional<std::string> mValue;
			mutable bool mUsed = false;
		};

		const Option* find(std::string_view name) const;

	private:
		std::vector<Option> mOptions;
		std::vector<std::string> mPositional;
	};

}
