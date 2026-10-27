#	Hanatoka's own core on libhanahanu (the base shared with Hanuka: core, platform, the dev mode's shell): audio (sounds
#	and their mixer), zip (zip files read and written), gpu (the 3D renderer), splash (Hanatoka's splash, drawn with it) and app (the application a game runs on).
#	Include paths are relative to source/: #include "hanatoka/app/Game.h"; libhanahanu's: #include "hanahanu/core/Log.h"

add_subdirectory(audio)
add_subdirectory(zip)
add_subdirectory(gpu)
add_subdirectory(svg)
add_subdirectory(splash)
add_subdirectory(app)
