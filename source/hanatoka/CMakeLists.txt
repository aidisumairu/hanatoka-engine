#	The game-agnostic core (docs/design.md "Architecture"): core, platform, dev, app (core / platform / dev from Hanuka,
#	a copy that drifts; app Hanatoka's own). Include paths are relative to source/: #include "hanatoka/core/Log.h"

add_subdirectory(core)
add_subdirectory(platform)
add_subdirectory(dev)
add_subdirectory(app)
