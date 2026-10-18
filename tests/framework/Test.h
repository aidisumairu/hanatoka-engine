/*
*	Hanatoka's test framework (as Hanuka's): self-registering test cases and checks.
*
*	HANATOKA_TEST(name) { HANATOKA_CHECK(a == b); HANATOKA_CHECK_EQUAL(a, b); HANATOKA_CHECK_THROWS(expression); }
*
*	A failed check ends its test case (it throws a TestFailure, caught by the runner) and the run's exit code is 1.
*/

#pragma once

#include "hanatoka/core/Types.h"

#include <concepts>
#include <format>
#include <string>
#include <vector>


namespace hanatoka::test
{

	struct TestCase
	{
		const char* mName = nullptr;
		void (*mFunction)() = nullptr;
		const char* mFile = nullptr;
		int mLine = 0;
	};

	struct TestFailure
	{
		std::string mMessage;
	};

	int registerTest(const char* name, void (*function)(), const char* file, int line);
	const std::vector<TestCase>& getTests();

	[[noreturn]] void fail(const char* file, int line, std::string message);

	template<typename T>
	std::string toString(const T& value)
	{
		if constexpr (std::same_as<T, bool>)
			return value ? "true" : "false";
		else if constexpr (std::is_enum_v<T>)
			return std::format("{}", static_cast<std::underlying_type_t<T>>(value));
		else if constexpr (requires { std::formatter<T, char>(); })
			return std::format("{}", value);
		else
			return "<value>";
	}

	template<typename A, typename B>
	void checkEqual(const A& a, const B& b, const char* expressionA, const char* expressionB, const char* file, int line)
	{
		if (!(a == b))
			fail(file, line, std::format("{} == {}: {} != {}", expressionA, expressionB, toString(a), toString(b)));
	}

}


#define HANATOKA_TEST(name) \
	static void hanatokaTest_##name(); \
	[[maybe_unused]] static const int hanatokaTestRegistration_##name = ::hanatoka::test::registerTest(#name, &hanatokaTest_##name, __FILE__, __LINE__); \
	static void hanatokaTest_##name()

#define HANATOKA_CHECK(condition) \
	do { if (!(condition)) ::hanatoka::test::fail(__FILE__, __LINE__, "check failed: " #condition); } while (false)

#define HANATOKA_CHECK_EQUAL(a, b) \
	::hanatoka::test::checkEqual((a), (b), #a, #b, __FILE__, __LINE__)

#define HANATOKA_CHECK_THROWS(expression) \
	do { \
		bool hanatokaThrown = false; \
		try { (void)(expression); } catch (...) { hanatokaThrown = true; } \
		if (!hanatokaThrown) ::hanatoka::test::fail(__FILE__, __LINE__, "expected an exception: " #expression); \
	} while (false)
