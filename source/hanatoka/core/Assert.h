/*
*	Asserts and fatal errors.
*
*	HANATOKA_ASSERT(condition [, format, args...])	checks a condition that is a bug if false; compiled in when HANATOKA_ASSERTS is
*												set (Debug and RelWithDebInfo builds), otherwise not evaluated
*	HANATOKA_FATAL(format, args...)					an error the program can't continue from, in every build; doesn't return
*
*	A failure goes to the failure handler. The default one logs it, breaks into an attached debugger and aborts; tests
*	install a handler that throws.
*/

#pragma once

#include "hanatoka/core/Types.h"

#include <format>
#include <string>


namespace hanatoka
{

	struct Failure
	{
		const char* mExpression = nullptr;		// null for HANATOKA_FATAL
		const char* mFile = nullptr;
		int mLine = 0;
		std::string mMessage;
	};

	// Returns the previous handler; null restores the default one
	using FailureHandler = void (*)(const Failure& failure);
	FailureHandler setFailureHandler(FailureHandler handler);

	namespace detail
	{
		void assertFailed(const char* expression, const char* file, int line, std::string message);
		[[noreturn]] void fatal(const char* file, int line, std::string message);

		inline std::string formatMessage()  { return {}; }

		template<typename... Args>
		std::string formatMessage(std::format_string<Args...> format, Args&&... args)
		{
			return std::format(format, std::forward<Args>(args)...);
		}
	}

}


#if HANATOKA_ASSERTS
	#define HANATOKA_ASSERT(condition, ...) \
		do { if (!(condition)) [[unlikely]] ::hanatoka::detail::assertFailed(#condition, __FILE__, __LINE__, ::hanatoka::detail::formatMessage(__VA_ARGS__)); } while (false)
#else
	#define HANATOKA_ASSERT(condition, ...)	do { } while (false)
#endif

#define HANATOKA_FATAL(...)	::hanatoka::detail::fatal(__FILE__, __LINE__, ::hanatoka::detail::formatMessage(__VA_ARGS__))
