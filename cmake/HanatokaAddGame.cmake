#	hanatoka_add_game(<target>
#		SOURCES <files...>             the game module (C++); one of them defines main() (see source/hanatoka/app/Main.h)
#		[OUTPUT_NAME <name>]           executable name (default: <target>)
#		[DATA <dir>]                   game data folder, copied next to the executable as data/ after each build
#		[INCLUDE_DIRS <dirs...>]       private include folders of the game module
#		[ICON <file.ico>]              the executable's icon (Windows); default: the game repo's assets/icon.ico if
#		                               it has one, else Hanatoka's (assets/hanatoka.ico)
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
	cmake_parse_arguments(PARSE_ARGV 1 ARG "WIN32" "OUTPUT_NAME;DATA;ICON" "SOURCES;INCLUDE_DIRS")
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
	if (NOT ARG_ICON AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.ico")
		set(ARG_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.ico")
	endif()
	hanatoka_add_icon(${target} ${ARG_ICON})
	hanahanu_use_agility(${target})		# (Windows: the DirectX 12 Agility SDK's exports and runtime)
	if (ARG_INCLUDE_DIRS)
		target_include_directories(${target} PRIVATE ${ARG_INCLUDE_DIRS})
	endif()
	if (ARG_OUTPUT_NAME AND NOT ANDROID)
		set_target_properties(${target} PROPERTIES OUTPUT_NAME ${ARG_OUTPUT_NAME})
	elseif (ARG_OUTPUT_NAME)
		set_target_properties(${target} PROPERTIES HANATOKA_OUTPUT_NAME ${ARG_OUTPUT_NAME})		# (the APK's name)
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

#	hanatoka_add_icon(<target> [<file.ico>])
#
#	Windows: the executable's icon (a generated resource script; Explorer, and SDL takes the window's from it); default
#	Hanatoka's (assets/hanatoka.ico). Elsewhere nothing: the window's icon is set by hanatoka::app.

set(HANATOKA_ICON "${CMAKE_CURRENT_LIST_DIR}/../assets/hanatoka.ico" CACHE INTERNAL "Hanatoka's icon")

function(hanatoka_add_icon target)
	if (NOT WIN32)
		return()
	endif()
	set(icon "${HANATOKA_ICON}")
	if (ARGC GREATER 1)
		set(icon "${ARGV1}")
	endif()
	cmake_path(ABSOLUTE_PATH icon BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)
	set(rc "${CMAKE_CURRENT_BINARY_DIR}/${target}_icon.rc")
	file(CONFIGURE OUTPUT "${rc}" CONTENT "1 ICON \"${icon}\"\n")
	target_sources(${target} PRIVATE "${rc}")
endfunction()

#	hanatoka_package_game(<target>)
#
#	A game repo's player package (CPack: `cpack --config build/<preset>/CPackConfig.cmake -C Release`), once per game
#	repo: the executable, the game repo's LICENSE as LICENSE.txt and every library's license in THIRD_PARTY_NOTICES.txt.
#	Windows: a zip, with the DirectX 12 Agility SDK's runtime in D3D12\. Linux: an AppImage (CMake 4.2+, appimagetool and
#	patchelf on the PATH), the executable in bin/ with a .desktop entry and the icon (the game repo's assets/icon.png,
#	else Hanatoka's). Nothing of the game: the player's installed copy is set up at the first start. Only the "game"
#	component, so the fetched libraries' own install rules stay out.
#
#	Android: no CPack; a Gradle project in build/<preset>/android-package (android/build.gradle.in: SDL's Java activity,
#	Hanatoka's, the licenses as the APK's assets, the icon) and the target `apk` (`cmake --build <build> --target apk`),
#	which puts libmain.so in it, runs Gradle and copies the APK to package/<name>-<version>-android-<abi>.apk.

function(hanatoka_package_game target)
	get_target_property(name ${target} OUTPUT_NAME)
	if (ANDROID)
		get_target_property(name ${target} HANATOKA_OUTPUT_NAME)		# (OUTPUT_NAME is "main" there)
	endif()
	if (NOT name)
		set(name ${target})
	endif()
	string(TOLOWER "${CMAKE_SYSTEM_NAME}" system)
	if (ANDROID)
		hanatoka_package_android(${target} ${name})
		return()
	endif()
	set(bin .)
	if (system STREQUAL "linux")
		set(bin bin)
		# The C++ runtime built in, so a distribution with an older libstdc++ runs it (glibc stays the build machine's)
		target_link_options(${target} PRIVATE -static-libstdc++ -static-libgcc)
		set(icon "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.png")
		if (NOT EXISTS "${icon}")
			set(icon "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../assets/hanatoka.png")
		endif()
		file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${name}.desktop" CONTENT
			"[Desktop Entry]\nType=Application\nName=${PROJECT_DESCRIPTION}\nExec=${name}\nIcon=${name}\nCategories=Game;\nTerminal=false\n")
		install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${name}.desktop" DESTINATION share/applications COMPONENT game)
		install(FILES "${icon}" DESTINATION share/icons/hicolor/256x256/apps RENAME ${name}.png COMPONENT game)
		set(CPACK_PACKAGE_ICON "${name}.png")
		set(CPACK_GENERATOR AppImage)
	else()
		set(CPACK_GENERATOR ZIP)
	endif()

	install(TARGETS ${target} RUNTIME DESTINATION ${bin} COMPONENT game)
	if (WIN32)
		install(FILES "${HANAHANU_AGILITY_DIR}/bin/x64/D3D12Core.dll" DESTINATION D3D12 COMPONENT game)
	endif()
	install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" DESTINATION . RENAME LICENSE.txt COMPONENT game)
	hanahanu_write_notices("${CMAKE_CURRENT_BINARY_DIR}/THIRD_PARTY_NOTICES.txt")
	install(FILES "${CMAKE_CURRENT_BINARY_DIR}/THIRD_PARTY_NOTICES.txt" DESTINATION . COMPONENT game)

	set(CPACK_PACKAGE_FILE_NAME "${name}-${PROJECT_VERSION}-${system}-x64")
	set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_BINARY_DIR};${PROJECT_NAME};game;/")
	set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}/package")
	include(CPack)
endfunction()

#	hanatoka_package_android(<target> <name>): hanatoka_package_game's Android part (see there)

set(HANATOKA_ANDROID_DIR "${CMAKE_CURRENT_LIST_DIR}/../android" CACHE INTERNAL "Hanatoka's Android files")

function(hanatoka_package_android target name)
	FetchContent_GetProperties(SDL3 SOURCE_DIR sdlDir)
	if (NOT EXISTS "${sdlDir}/android-project/app/src/main/java")
		message(FATAL_ERROR "hanatoka_package_game(${target}): SDL's Java sources aren't at ${sdlDir} (the fetched SDL3 only)")
	endif()
	set(dir "${CMAKE_BINARY_DIR}/android-package")
	cmake_path(ABSOLUTE_PATH HANATOKA_ANDROID_DIR NORMALIZE OUTPUT_VARIABLE HANATOKA_ANDROID)
	set(SDL_JAVA "${sdlDir}/android-project/app/src/main/java")
	string(REPLACE "-" "" APP_ID "org.hanatoka.${name}")
	set(LABEL "${PROJECT_DESCRIPTION}")
	set(VERSION "${PROJECT_VERSION}")
	math(EXPR VERSION_CODE "${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")
	string(REGEX REPLACE "^android-" "" MIN_SDK "${ANDROID_PLATFORM}")
	cmake_path(GET CMAKE_ANDROID_NDK FILENAME NDK_VERSION)		# (<sdk>/ndk/<full version>)
	configure_file("${HANATOKA_ANDROID}/build.gradle.in" "${dir}/build.gradle" @ONLY)
	file(CONFIGURE OUTPUT "${dir}/settings.gradle" CONTENT "rootProject.name = '${name}'\n")
	file(CONFIGURE OUTPUT "${dir}/gradle.properties" CONTENT "org.gradle.jvmargs=-Xmx2048m\n")
	cmake_path(GET CMAKE_ANDROID_NDK PARENT_PATH sdk)		# (<sdk>/ndk/<version>)
	cmake_path(GET sdk PARENT_PATH sdk)
	file(CONFIGURE OUTPUT "${dir}/local.properties" CONTENT "sdk.dir=${sdk}\n")
	file(COPY "${sdlDir}/android-project/gradlew" "${sdlDir}/android-project/gradlew.bat" "${sdlDir}/android-project/gradle"
		DESTINATION "${dir}")

	set(icon "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.png")
	if (NOT EXISTS "${icon}")
		set(icon "${HANATOKA_ANDROID}/../assets/hanatoka.png")
	endif()
	configure_file("${icon}" "${dir}/res/mipmap/ic_launcher.png" COPYONLY)
	configure_file("${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${dir}/assets/LICENSE.txt" COPYONLY)
	hanahanu_write_notices("${dir}/assets/THIRD_PARTY_NOTICES.txt")

	if (CMAKE_HOST_WIN32)
		set(gradle "${dir}/gradlew.bat")
	else()
		set(gradle "${dir}/gradlew")
	endif()
	set(apk "${CMAKE_BINARY_DIR}/package/${name}-${PROJECT_VERSION}-android-${ANDROID_ABI}.apk")
	# (the last APK removed first: Gradle's incremental packaging rewrites it in place, leaving the old entries' space)
	add_custom_target(apk
		COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:${target}>" "${dir}/jniLibs/${ANDROID_ABI}/libmain.so"
		COMMAND ${CMAKE_COMMAND} -E rm -f "${dir}/build/outputs/apk/release/${name}-release.apk"
		COMMAND "${gradle}" --no-daemon assembleRelease
		COMMAND ${CMAKE_COMMAND} -E copy "${dir}/build/outputs/apk/release/${name}-release.apk" "${apk}"
		WORKING_DIRECTORY "${dir}"
		DEPENDS ${target}
		USES_TERMINAL
		COMMENT "Packaging ${apk}")
endfunction()
