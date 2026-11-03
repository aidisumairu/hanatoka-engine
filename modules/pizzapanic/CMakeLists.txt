#	hanatoka::pizzapanic: Arcade Lab's Pizza Panic engine (one game, its own module: docs/design.md "Pizza Panic"; the
#	target is hanatoka_pizzapanic_core, as the game repo's executable is hanatoka_pizzapanic).
#	The file formats (the `.gfx` images, the maps, the word list, settings.bin, the sound files) and the game's own rules
#	that need no platform (the time step, drawing a map's layers, the objects), so the tests reach them.

add_library(hanatoka_pizzapanic_core STATIC
	formats/GfxImage.cpp
	formats/GfxImage.h
	formats/MapFile.cpp
	formats/MapFile.h
	formats/SettingsFile.cpp
	formats/SettingsFile.h
	formats/Sound.h
	formats/WordList.cpp
	formats/WordList.h
	game/Behaviours.h
	game/LevelObjects.cpp
	game/Menus.cpp
	game/MapView.cpp
	game/MapView.h
	game/ObjectBehaviours.cpp
	game/Objects.cpp
	game/Objects.h
	game/ObjectTypes.cpp
	game/ObjectTypes.h
	game/Shop.cpp
	game/TimeStep.cpp
	game/TimeStep.h
	game/WorldMap.cpp)
add_library(hanatoka::pizzapanic ALIAS hanatoka_pizzapanic_core)
hanatoka_target_options(hanatoka_pizzapanic_core)
target_include_directories(hanatoka_pizzapanic_core PUBLIC "${PROJECT_SOURCE_DIR}/modules" "${PROJECT_SOURCE_DIR}/source")
target_link_libraries(hanatoka_pizzapanic_core PUBLIC hanahanu::core hanatoka::audio)

#	hanatoka::pizzapanic_game: the game on hanatoka::app, what the game repo links; a separate library so the formats
#	and the tool don't need the platform layer. So far: its data set up from the player's copy, the frame loop and
#	the map switch, the dev mode's panels, the touch controls.
add_library(hanatoka_pizzapanic_game STATIC
	game/DevPanels.cpp
	game/DevPanels.h
	game/GameSounds.cpp
	game/GameSounds.h
	game/PizzaPanicGame.cpp
	game/PizzaPanicGame.h
	game/TouchPlay.cpp
	game/TouchPlay.h)
add_library(hanatoka::pizzapanic_game ALIAS hanatoka_pizzapanic_game)
hanatoka_target_options(hanatoka_pizzapanic_game)
target_link_libraries(hanatoka_pizzapanic_game PUBLIC hanatoka::pizzapanic hanatoka::app hanatoka::splash hanatoka::svg)
