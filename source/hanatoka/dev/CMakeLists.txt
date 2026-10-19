#	hanatoka::dev: the developer mode (from Hanuka's), Dear ImGui windows over the game. In every build, off by default.

add_library(hanatoka_dev STATIC
	DevMode.cpp
	DevMode.h)
add_library(hanatoka::dev ALIAS hanatoka_dev)
hanatoka_target_options(hanatoka_dev)
target_link_libraries(hanatoka_dev PUBLIC hanatoka::core hanatoka::platform hanatoka::imgui)		# public: game modules draw their own dev panels

