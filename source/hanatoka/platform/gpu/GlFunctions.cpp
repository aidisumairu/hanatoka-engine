/*
*	The OpenGL functions (see GlFunctions.h).
*/

#include "hanatoka/platform/gpu/GlFunctions.h"

#include <SDL3/SDL.h>


namespace hanatoka::platform::gpu
{

	bool GlFunctions::load(std::string* outError)
	{
		bool ok = true;
		#define HANATOKA_GL_LOAD(name, result, parameters) \
			name = reinterpret_cast<result (HANATOKA_GL_API*) parameters>(SDL_GL_GetProcAddress("gl" #name)); \
			if (nullptr == name && ok) \
			{ \
				ok = false; \
				if (nullptr != outError) \
					*outError = "missing gl" #name; \
			}
		HANATOKA_GL_FUNCTIONS(HANATOKA_GL_LOAD)
		#undef HANATOKA_GL_LOAD
		#define HANATOKA_GL_LOAD_OPTIONAL(name, result, parameters) \
			name = reinterpret_cast<result (HANATOKA_GL_API*) parameters>(SDL_GL_GetProcAddress("gl" #name));
		HANATOKA_GL_OPTIONAL_FUNCTIONS(HANATOKA_GL_LOAD_OPTIONAL)
		#undef HANATOKA_GL_LOAD_OPTIONAL
		return ok;
	}

}
