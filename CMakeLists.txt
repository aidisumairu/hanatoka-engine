#	Hanatoka Engine
#
#	Top level: the core libraries (hanatoka::core, ...), the engine modules (modules/: hanatoka::airstrike, ...) and, when
#	Hanatoka is built on its own, the offline tools and the unit tests. Game repos (hanatoka-airstrike3d, ...) build on it
#	(how they include it: docs/design.md, open questions).

cmake_minimum_required(VERSION 3.28)

project(HanatokaEngine
	VERSION 0.1.0
	DESCRIPTION "Engine for native rebuilds of Windows XP-era PC games"
	LANGUAGES C CXX)

option(HANATOKA_BUILD_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
option(HANATOKA_BUILD_TOOLS "Build the offline tools (tools/: hanatoka-airstrike, ...)" ${PROJECT_IS_TOP_LEVEL})
option(HANATOKA_WARNINGS_AS_ERRORS "Treat compiler warnings in Hanatoka's own targets as errors" OFF)

# MSVC: the static C / C++ runtime (packages run without the Visual C++ Redistributable)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")
include(HanatokaCompilerOptions)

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
