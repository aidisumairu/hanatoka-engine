#	hanatoka::airstrike: the AirStrike engine (DivoGames), shared by AirStrike 3D, AirStrike 3D II and Gulf Thunder
#	(docs/engine.md). So far the file formats: the `.apk` archives and the game's file lookup.

add_library(hanatoka_airstrike STATIC
	formats/Apk.cpp
	formats/Apk.h
	formats/FileSystem.cpp
	formats/FileSystem.h
	formats/ObjectDefinitions.cpp
	formats/ObjectDefinitions.h
	formats/ScriptReader.cpp
	formats/ScriptReader.h)
add_library(hanatoka::airstrike ALIAS hanatoka_airstrike)
hanatoka_target_options(hanatoka_airstrike)
target_include_directories(hanatoka_airstrike PUBLIC "${PROJECT_SOURCE_DIR}/modules")
target_link_libraries(hanatoka_airstrike PUBLIC hanatoka::core)
