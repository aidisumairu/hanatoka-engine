#	hanatoka::pizzapanic_game: Arcade Lab's Pizza Panic engine (one game, its own module: docs/design.md "Pizza Panic").
#	P0 so far: the game on hanatoka::app, its data set up from the player's copy, a stand-in picture.

add_library(hanatoka_pizzapanic_game STATIC
	game/PizzaPanicGame.cpp
	game/PizzaPanicGame.h)
add_library(hanatoka::pizzapanic_game ALIAS hanatoka_pizzapanic_game)
hanatoka_target_options(hanatoka_pizzapanic_game)
target_include_directories(hanatoka_pizzapanic_game PUBLIC "${PROJECT_SOURCE_DIR}/modules" "${PROJECT_SOURCE_DIR}/source")
target_link_libraries(hanatoka_pizzapanic_game PUBLIC hanatoka::app)
