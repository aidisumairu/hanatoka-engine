/*
*	libhanahanu, the base Hanatoka shares with Hanuka (the `libhanahanu` submodule: core, platform, the dev mode's shell),
*	read in Hanatoka's code as its own: `Framebuffer`, `platform::Input`, `dev::DevMode` inside namespace hanatoka. The
*	integer types are global.
*/

#pragma once

#include "hanahanu/core/Types.h"

namespace hanahanu {}

namespace hanatoka
{
	using namespace hanahanu;
}
