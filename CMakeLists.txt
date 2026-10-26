#	Hanatoka Engine
#
#	Top level: libhanahanu (the base shared with Hanuka: hanahanu::core, ::platform, ::dev; the `libhanahanu` submodule,
#	else the sibling checkout ../libhanahanu, HANAHANU_DIR), Hanatoka's own libraries (hanatoka::gpu, ::app), the engine modules (modules/:
#	hanatoka::airstrike, ...), the `hanatoka_add_game()` helper for game repos and, when Hanatoka is built on its own, the
#	offline tools, the unit tests and the empty test game.
#
#	Game repos (hanatoka-airstrike3d, ...) add Hanatoka as a git submodule (add_subdirectory) and call
#	`hanatoka_add_game()`; see cmake/HanatokaAddGame.cmake.

cmake_minimum_required(VERSION 3.28)

project(HanatokaEngine
	VERSION 0.1.0
	DESCRIPTION "Engine for native rebuilds of Windows XP-era PC games"
	LANGUAGES C CXX)

option(HANATOKA_BUILD_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
option(HANATOKA_BUILD_TOOLS "Build the offline tools (tools/: hanatoka-airstrike, ...)" ${PROJECT_IS_TOP_LEVEL})

# MSVC: the static C / C++ runtime (packages run without the Visual C++ Redistributable); for everything built in this
# folder (Hanatoka, libhanahanu, SDL3, ImGui) and, through hanatoka_add_game(), the games
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# libhanahanu: its options are HANAHANU_WARNINGS_AS_ERRORS, HANAHANU_USE_SYSTEM_SDL3, HANAHANU_BUILD_SHADERS
if (EXISTS "${CMAKE_CURRENT_LIST_DIR}/libhanahanu/CMakeLists.txt")
	set(HANAHANU_DEFAULT_DIR "${CMAKE_CURRENT_LIST_DIR}/libhanahanu")
else()
	set(HANAHANU_DEFAULT_DIR "${CMAKE_CURRENT_LIST_DIR}/../libhanahanu")
endif()
set(HANAHANU_DIR "${HANAHANU_DEFAULT_DIR}" CACHE PATH "libhanahanu checkout")
if (NOT EXISTS "${HANAHANU_DIR}/CMakeLists.txt")
	message(FATAL_ERROR "libhanahanu not found at ${HANAHANU_DIR}: `git submodule update --init`, or set HANAHANU_DIR")
endif()
add_subdirectory("${HANAHANU_DIR}" libhanahanu)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")
hanahanu_add_notice("Hanatoka Engine" "${CMAKE_CURRENT_LIST_DIR}/LICENSE")
include(HanatokaCompilerOptions)
include(HanatokaAddGame)
include(HanatokaOpenMpt)
include(HanatokaZlib)
include(HanatokaNanoSvg)
include(HanatokaEmbed)

# Executables of the top-level build in one folder (tools, test runner)
if (PROJECT_IS_TOP_LEVEL)
	set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

add_subdirectory(source/hanatoka)
add_subdirectory(modules)

if (HANATOKA_BUILD_TOOLS)
	add_subdirectory(tools)
endif()

if (HANATOKA_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()
