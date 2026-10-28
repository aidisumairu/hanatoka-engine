#	hanatoka::pizzapanic: Arcade Lab's Pizza Panic engine (one game, its own module: docs/design.md "Pizza Panic").
#	So far the file formats: the `.gfx` images, the maps, the word list, settings.bin, the sound files.

add_library(hanatoka_pizzapanic STATIC
	formats/GfxImage.cpp
	formats/GfxImage.h
	formats/MapFile.cpp
	formats/MapFile.h
	formats/SettingsFile.cpp
	formats/SettingsFile.h
	formats/Sound.h
	formats/WordList.cpp
	formats/WordList.h)
add_library(hanatoka::pizzapanic ALIAS hanatoka_pizzapanic)
hanatoka_target_options(hanatoka_pizzapanic)
target_include_directories(hanatoka_pizzapanic PUBLIC "${PROJECT_SOURCE_DIR}/modules" "${PROJECT_SOURCE_DIR}/source")
target_link_libraries(hanatoka_pizzapanic PUBLIC hanahanu::core)

#	hanatoka::pizzapanic_game: the game on hanatoka::app, what the game repo links; a separate library so the formats
#	and the tool don't need the platform layer. P0 so far: its data set up from the player's copy, a stand-in picture.
add_library(hanatoka_pizzapanic_game STATIC
	game/PizzaPanicGame.cpp
	game/PizzaPanicGame.h)
add_library(hanatoka::pizzapanic_game ALIAS hanatoka_pizzapanic_game)
hanatoka_target_options(hanatoka_pizzapanic_game)
target_link_libraries(hanatoka_pizzapanic_game PUBLIC hanatoka::pizzapanic hanatoka::app)
