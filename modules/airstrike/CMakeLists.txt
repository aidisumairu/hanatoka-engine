#	hanatoka::airstrike: the AirStrike engine (DivoGames), shared by AirStrike 3D, AirStrike 3D II and Gulf Thunder
#	(docs/engine.md). So far the file formats: the `.apk` archives, the game's file lookup, the text definitions (objects,
#	weapons, particle systems, the level list), the level maps (HMAP), models (MDL), textures (TGA);
#	the world built from them: the terrain; the compiled scripts (RCSL) and their virtual machine.

add_library(hanatoka_airstrike STATIC
	EngineVersion.h
	Vector.h
	formats/Apk.cpp
	formats/Apk.h
	formats/ByteReader.h
	formats/Executable.cpp
	formats/Executable.h
	formats/FileSystem.cpp
	formats/FileSystem.h
	formats/GameSettings.cpp
	formats/GameSettings.h
	formats/LevelList.cpp
	formats/LevelList.h
	formats/LevelMap.cpp
	formats/LevelMap.h
	formats/ModelFile.cpp
	formats/ModelFile.h
	formats/ObjectDefinitions.cpp
	formats/ObjectDefinitions.h
	formats/ParticleDefinitions.cpp
	formats/ParticleDefinitions.h
	formats/ScriptReader.cpp
	formats/ScriptReader.h
	formats/Texture.cpp
	formats/Texture.h
	formats/TgaImage.cpp
	formats/TgaImage.h
	formats/WeaponDefinitions.cpp
	formats/WeaponDefinitions.h
	game/EntityBuiltins.cpp
	game/Hud.cpp
	game/Hud.h
	game/Intro.cpp
	game/Intro.h
	game/Menus.cpp
	game/Menus.h
	game/Particles.cpp
	game/Particles.h
	game/Path.cpp
	game/Path.h
	game/Progress.cpp
	game/Progress.h
	game/SkidMarks.cpp
	game/SkidMarks.h
	game/Sound.cpp
	game/Sound.h
	game/PlayerBuiltins.cpp
	game/View.cpp
	game/View.h
	game/World.cpp
	game/World.h
	script/ScriptBuiltins.cpp
	script/ScriptBuiltins.h
	script/ScriptDisassembler.cpp
	script/ScriptDisassembler.h
	script/ScriptFile.cpp
	script/ScriptFile.h
	script/ScriptMachine.cpp
	script/ScriptMachine.h
	script/ScriptMathBuiltins.cpp
	world/Marks.cpp
	world/Marks.h
	world/ShadowMap.cpp
	world/ShadowMap.h
	world/Terrain.cpp
	world/Terrain.h)
add_library(hanatoka::airstrike ALIAS hanatoka_airstrike)
hanatoka_target_options(hanatoka_airstrike)
target_include_directories(hanatoka_airstrike PUBLIC "${PROJECT_SOURCE_DIR}/modules" "${PROJECT_SOURCE_DIR}/source")
target_link_libraries(hanatoka_airstrike PUBLIC hanahanu::core hanatoka::audio)

#	hanatoka::airstrike_game: the AirStrike games on hanatoka::app (game/AirStrikeGame.h), what the three game repos
#	link; a separate library so the formats and the tools don't need the platform layer.
add_library(hanatoka_airstrike_game STATIC
	game/AirStrikeGame.cpp
	game/AirStrikeGame.h
	game/DevPanels.cpp
	game/DevPanels.h
	game/LevelRenderer.cpp
	game/LevelRenderer.h
	game/TouchPlay.cpp
	game/TouchPlay.h)
add_library(hanatoka::airstrike_game ALIAS hanatoka_airstrike_game)
hanatoka_target_options(hanatoka_airstrike_game)
target_link_libraries(hanatoka_airstrike_game PUBLIC hanatoka::airstrike hanatoka::app hanatoka::splash hanatoka::svg)
