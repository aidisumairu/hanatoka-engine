/*
*	Test registration (see Test.h).
*/

#include "framework/Test.h"


namespace hanatoka::test
{

	namespace
	{
		std::vector<TestCase>& getRegistry()
		{
			static std::vector<TestCase> registry;		// function-local: registrations run during static initialization
			return registry;
		}
	}


	int registerTest(const char* name, void (*function)(), const char* file, int line)
	{
		getRegistry().push_back(TestCase { name, function, file, line });
		return static_cast<int>(getRegistry().size());
	}

	const std::vector<TestCase>& getTests()
	{
		return getRegistry();
	}

	void fail(const char* file, int line, std::string message)
	{
		throw TestFailure { std::format("{}({}): {}", file, line, message) };
	}

}
