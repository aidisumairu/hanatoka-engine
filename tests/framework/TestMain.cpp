/*
*	Test runner: runs every registered test (or those whose name contains the filter), reports failures.
*
*	hanatoka_tests [filter] [-list]
*/

#include "framework/Test.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <string_view>


int main(int argc, char* argv[])
{
	std::string_view filter;
	bool listOnly = false;
	for (int i = 1; i < argc; ++i)
	{
		const std::string_view argument = argv[i];
		if (argument == "-list")
			listOnly = true;
		else
			filter = argument;
	}

	std::vector<hanatoka::test::TestCase> tests = hanatoka::test::getTests();
	std::sort(tests.begin(), tests.end(), [](const auto& a, const auto& b) { return std::string_view(a.mName) < std::string_view(b.mName); });

	int run = 0;
	int failed = 0;
	for (const hanatoka::test::TestCase& test : tests)
	{
		if (!filter.empty() && std::string_view(test.mName).find(filter) == std::string_view::npos)
			continue;
		if (listOnly)
		{
			printf("%s\n", test.mName);
			continue;
		}

		++run;
		try
		{
			test.mFunction();
		}
		catch (const hanatoka::test::TestFailure& failure)
		{
			++failed;
			printf("FAILED %s\n  %s\n", test.mName, failure.mMessage.c_str());
		}
		catch (const std::exception& exception)
		{
			++failed;
			printf("FAILED %s\n  exception: %s\n", test.mName, exception.what());
		}
	}

	if (!listOnly)
		printf("%d tests, %d failed\n", run, failed);
	return (failed == 0) ? 0 : 1;
}
