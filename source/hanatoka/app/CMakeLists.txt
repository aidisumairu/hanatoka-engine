#	hanatoka::app: the application a game's executable runs on (start-up, the game data setup, settings, command line,
#	the main loop, the game's hooks). Hanatoka's own: no engine menus, variable frame time.

add_library(hanatoka_app STATIC
	Application.cpp
	Application.h
	CommandLine.cpp
	CommandLine.h
	Game.h
	GameFolder.cpp
	GameFolder.h
	Main.h
	Settings.cpp
	Settings.h)
add_library(hanatoka::app ALIAS hanatoka_app)
hanatoka_target_options(hanatoka_app)
target_link_libraries(hanatoka_app PUBLIC hanahanu::core hanahanu::platform hanahanu::dev hanatoka::gpu PRIVATE hanatoka::zip)
target_compile_definitions(hanatoka_app PUBLIC HANATOKA_VERSION_STRING="${PROJECT_VERSION}")
hanatoka_embed(hanatoka_app hanatokaIcon "${PROJECT_SOURCE_DIR}/assets/hanatoka.png")
