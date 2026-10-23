#	hanatoka_add_game(<target>
#		SOURCES <files...>             the game module (C++); one of them defines main() (see source/hanatoka/app/Main.h)
#		[OUTPUT_NAME <name>]           executable name (default: <target>)
#		[DATA <dir>]                   game data folder, copied next to the executable as data/ after each build
#		[INCLUDE_DIRS <dirs...>]       private include folders of the game module
#		[WIN32])                       GUI executable on Windows (no console window); default: console
#
#	On Android the game is a shared library named "main" (libmain.so), which SDL's Java activity loads
#	; DATA is then packaged as the APK's assets by the Gradle project instead of copied.
#
#	Builds a game's executable from Hanatoka's libraries plus the game's own code. Game repos add Hanatoka as a subdirectory first:
#
#		add_subdirectory(hanatoka)
#		hanatoka_add_game(airstrike3d-ii SOURCES source/Main.cpp ... WIN32)

function(hanatoka_add_game target)
	cmake_parse_arguments(PARSE_ARGV 1 ARG "WIN32" "OUTPUT_NAME;DATA" "SOURCES;INCLUDE_DIRS")
	if (NOT ARG_SOURCES)
		message(FATAL_ERROR "hanatoka_add_game(${target}): SOURCES is required")
	endif()

	if (ANDROID)
		add_library(${target} SHARED ${ARG_SOURCES})
		set_target_properties(${target} PROPERTIES OUTPUT_NAME main)
	elseif (ARG_WIN32)
		add_executable(${target} WIN32 ${ARG_SOURCES})
	else()
		add_executable(${target} ${ARG_SOURCES})
	endif()
	hanatoka_target_options(${target})
	target_link_libraries(${target} PRIVATE hanatoka::app)
	hanahanu_use_agility(${target})		# (Windows: the DirectX 12 Agility SDK's exports and runtime)
	if (ARG_INCLUDE_DIRS)
		target_include_directories(${target} PRIVATE ${ARG_INCLUDE_DIRS})
	endif()
	if (ARG_OUTPUT_NAME AND NOT ANDROID)
		set_target_properties(${target} PROPERTIES OUTPUT_NAME ${ARG_OUTPUT_NAME})
	endif()
	if (MSVC)
		# The static runtime as Hanatoka's libraries (the game's own folder may not set it)
		set_target_properties(${target} PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:${target}>"
			MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
	endif()

	if (ARG_DATA AND NOT ANDROID)
		cmake_path(ABSOLUTE_PATH ARG_DATA BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE OUTPUT_VARIABLE dataDir)
		add_custom_command(TARGET ${target} POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${dataDir}" "$<TARGET_FILE_DIR:${target}>/data"
			COMMENT "Copying ${target} data")
	endif()
endfunction()
