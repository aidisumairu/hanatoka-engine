#	Unit tests (no game data: archives are built by the tests).
#
#	hanatoka_tests: the test runner (tests/framework, as Hanuka's); `hanatoka_tests [name filter] [-list]`.

add_executable(hanatoka_tests
	framework/Test.cpp
	framework/Test.h
	framework/TestMain.cpp
	airstrike/ApkTests.cpp
	airstrike/DefinitionsTests.cpp
	airstrike/FileSystemTests.cpp
	airstrike/LevelMapTests.cpp
	airstrike/ModelTests.cpp
	airstrike/ObjectDefinitionsTests.cpp
	airstrike/ScriptFileTests.cpp
	airstrike/ScriptMachineTests.cpp
	airstrike/ScriptReaderTests.cpp
	airstrike/TerrainTests.cpp
	airstrike/TestArchive.cpp
	airstrike/TestArchive.h
	airstrike/TextureTests.cpp)
hanatoka_target_options(hanatoka_tests)
target_include_directories(hanatoka_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(hanatoka_tests PRIVATE hanatoka::core hanatoka::airstrike)

add_test(NAME unit_tests COMMAND hanatoka_tests)
