/*
*	Asserts and fatal errors (see Assert.h).
*/

#include "hanatoka/core/Assert.h"
#include "hanatoka/core/Log.h"

#include <atomic>
#include <cstdlib>

#ifdef _WIN32
	#include <windows.h>
#endif


namespace hanatoka
{

	namespace
	{
		void breakIntoDebugger()
		{
		#ifdef _WIN32
			if (IsDebuggerPresent())
				__debugbreak();
		#endif
		}

		void defaultFailureHandler(const Failure& failure)
		{
			if (nullptr != failure.mExpression)
			{
				if (failure.mMessage.empty())
					HANATOKA_LOG_ERROR("Assert failed: {} ({}:{})", failure.mExpression, failure.mFile, failure.mLine);
				else
					HANATOKA_LOG_ERROR("Assert failed: {} ({}:{}): {}", failure.mExpression, failure.mFile, failure.mLine, failure.mMessage);
			}
			else
			{
				HANATOKA_LOG_ERROR("Fatal error: {} ({}:{})", failure.mMessage, failure.mFile, failure.mLine);
			}
			breakIntoDebugger();
			std::abort();
		}

		std::atomic<FailureHandler> gFailureHandler = &defaultFailureHandler;
	}


	FailureHandler setFailureHandler(FailureHandler handler)
	{
		return gFailureHandler.exchange((nullptr != handler) ? handler : &defaultFailureHandler);
	}

	namespace detail
	{
		void assertFailed(const char* expression, const char* file, int line, std::string message)
		{
			gFailureHandler.load()(Failure { expression, file, line, std::move(message) });
		}

		void fatal(const char* file, int line, std::string message)
		{
			gFailureHandler.load()(Failure { nullptr, file, line, std::move(message) });
			std::abort();		// a handler that returns from a fatal error
		}
	}

}
