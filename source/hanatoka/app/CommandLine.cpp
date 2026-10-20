/*
*	Command line (see CommandLine.h).
*/

#include "hanatoka/app/CommandLine.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Log.h"

#include <charconv>


namespace hanatoka::app
{

	CommandLine::CommandLine(int argc, const char* const* argv)
	{
		std::vector<std::string> arguments;
		for (int i = 1; i < argc; ++i)
			arguments.emplace_back(argv[i]);
		*this = CommandLine(arguments);
	}

	CommandLine::CommandLine(const std::vector<std::string>& arguments)
	{
		for (const std::string& argument : arguments)
		{
			// "-name" or "-name=value"; a lone "-" and negative numbers are positional
			const bool isOption = (argument.size() >= 2 && argument[0] == '-' && !(argument[1] >= '0' && argument[1] <= '9'));
			if (!isOption)
			{
				mPositional.push_back(argument);
				continue;
			}

			Option option;
			const size_t equals = argument.find('=');
			if (equals == std::string::npos)
			{
				option.mName = argument.substr(1);
			}
			else
			{
				option.mName = argument.substr(1, equals - 1);
				option.mValue = argument.substr(equals + 1);
			}
			mOptions.push_back(std::move(option));
		}
	}

	bool CommandLine::has(std::string_view name) const
	{
		return (nullptr != find(name));
	}

	std::optional<std::string> CommandLine::getString(std::string_view name) const
	{
		const Option* option = find(name);
		return (nullptr != option) ? option->mValue : std::nullopt;
	}

	std::string CommandLine::getString(std::string_view name, std::string_view defaultValue) const
	{
		const std::optional<std::string> value = getString(name);
		return value.has_value() ? *value : std::string(defaultValue);
	}

	int64 CommandLine::getInt(std::string_view name, int64 defaultValue) const
	{
		const std::optional<std::string> value = getString(name);
		if (!value.has_value())
			return defaultValue;

		int64 result = 0;
		const char* begin = value->data();
		const char* end = begin + value->size();
		const auto [pointer, error] = std::from_chars(begin, end, result);
		if (error != std::errc() || pointer != end)
		{
			HANAHANU_LOG_WARNING("Option -{}: '{}' is no number, using {}", name, *value, defaultValue);
			return defaultValue;
		}
		return result;
	}

	std::vector<std::string> CommandLine::getUnusedOptions() const
	{
		std::vector<std::string> result;
		for (const Option& option : mOptions)
		{
			if (!option.mUsed)
				result.push_back(option.mName);
		}
		return result;
	}

	const CommandLine::Option* CommandLine::find(std::string_view name) const
	{
		// The last one counts when an option is given twice; all of them are marked as used
		const Option* found = nullptr;
		for (const Option& option : mOptions)
		{
			if (option.mName == name)
			{
				option.mUsed = true;
				found = &option;
			}
		}
		return found;
	}

}
