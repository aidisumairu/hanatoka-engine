#	Hanatoka's own core on libhanahanu (the base shared with Hanuka: core, platform, the dev mode's shell): gpu (the 3D
#	renderer) and app (the application a game runs on). Include paths are relative to source/:
#	#include "hanatoka/app/Game.h"; libhanahanu's: #include "hanahanu/core/Log.h"

add_subdirectory(gpu)
add_subdirectory(app)
