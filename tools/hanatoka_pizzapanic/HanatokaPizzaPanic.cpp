/*
*	hanatoka-pizzapanic: Pizza Panic's files, for the reverse engineering.
*
*	  hanatoka-pizzapanic files <game folder>    every data file (Maps/, Graphics/, TileSets/, Audio/, wordlist.txt) and
*	                                             the executable (path, SHA-1, size) as the game repo's version list:
*	                                             zips in any layout matched by them
*/

#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/File.h"
#include "hanahanu/core/Sha1.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>


namespace
{
	int usage()
	{
		printf("hanatoka-pizzapanic files <game folder>\n");
		return 1;
	}

	bool printLine(const std::filesystem::path& file, const std::string& name)
	{
		const std::optional<std::vector<uint8>> data = hanatoka::file::readBinary(file);
		if (!data)
			return false;
		printf("{ \"%s\", \"%s\", %zu },\n", name.c_str(), hanatoka::sha1Hex(data->data(), data->size()).c_str(), data->size());
		return true;
	}

	int listFiles(const char* gameFolder)
	{
		const std::filesystem::path folder = std::filesystem::absolute(gameFolder).lexically_normal();
		printf("// ");
		if (!printLine(folder / "PizzaPanic.exe", "PizzaPanic.exe"))
			printf("(no PizzaPanic.exe)\n");
		std::vector<std::string> names;
		std::error_code error;
		for (const char* data : { "Maps", "Graphics", "TileSets", "Audio" })
		{
			for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(folder / data, error))
			{
				if (entry.is_regular_file())
					names.push_back(std::filesystem::relative(entry.path(), folder).generic_string());
			}
		}
		names.push_back("wordlist.txt");
		std::sort(names.begin(), names.end());
		for (const std::string& name : names)
		{
			if (!printLine(folder / name, name))
			{
				printf("error: %s can't be read\n", name.c_str());
				return 1;
			}
		}
		return 0;
	}
}


int main(int argc, char* argv[])
{
	const std::string_view command = (argc > 1) ? argv[1] : "";
	if (command == "files" && argc == 3)
		return listFiles(argv[2]);
	return usage();
}
