#	Unit tests (no game data: archives are built by the tests) and the empty test game.
#
#	hanatoka_tests: the test runner (tests/framework, as Hanuka's); `hanatoka_tests [name filter] [-list]`.
#	hanatoka-test-game: an empty game on hanatoka::app (tests/testgame); the smoke test runs it for 120 frames.

add_executable(hanatoka_tests
	framework/Test.cpp
	framework/Test.h
	framework/TestMain.cpp
	app/GameFolderTests.cpp
	app/TouchTests.cpp
	audio/MixerTests.cpp
	audio/TestWav.h
	airstrike/ApkTests.cpp
	airstrike/DefinitionsTests.cpp
	airstrike/ExecutableTests.cpp
	airstrike/FileSystemTests.cpp
	airstrike/HudTests.cpp
	airstrike/IntroTests.cpp
	airstrike/MenusTests.cpp
	airstrike/LevelMapTests.cpp
	airstrike/MarksTests.cpp
	airstrike/ModelTests.cpp
	airstrike/ObjectDefinitionsTests.cpp
	airstrike/ParticlesTests.cpp
	airstrike/PathTests.cpp
	airstrike/ScriptFileTests.cpp
	airstrike/SkidMarksTests.cpp
	airstrike/SoundTests.cpp
	airstrike/ScriptMachineTests.cpp
	airstrike/ScriptReaderTests.cpp
	airstrike/TerrainTests.cpp
	airstrike/TestArchive.cpp
	airstrike/TestArchive.h
	airstrike/TextureTests.cpp
	airstrike/TouchPlayTests.cpp
	airstrike/ViewTests.cpp
	airstrike/WorldTests.cpp
	pizzapanic/GfxImageTests.cpp
	pizzapanic/MapFileTests.cpp
	pizzapanic/MapViewTests.cpp
	pizzapanic/ObjectsTests.cpp
	pizzapanic/SettingsFileTests.cpp
	pizzapanic/TimeStepTests.cpp
	pizzapanic/TouchPlayTests.cpp
	pizzapanic/WordListTests.cpp
	splash/SplashTests.cpp)
hanatoka_target_options(hanatoka_tests)
target_include_directories(hanatoka_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(hanatoka_tests PRIVATE hanahanu::core hanatoka::app hanatoka::airstrike hanatoka::airstrike_game hanatoka::pizzapanic hanatoka::pizzapanic_game hanatoka::splash hanatoka::zip)

add_test(NAME unit_tests COMMAND hanatoka_tests)

hanatoka_add_game(hanatoka_test_game SOURCES testgame/TestGame.cpp OUTPUT_NAME hanatoka-test-game)
add_test(NAME test_game_smoke COMMAND hanatoka_test_game -frames=120 -portable)
