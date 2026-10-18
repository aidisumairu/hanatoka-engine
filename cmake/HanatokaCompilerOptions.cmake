#	Compiler settings for Hanatoka's own targets (not for third-party ones), as Hanuka's.
#
#	hanatoka_target_options(<target>): C++20, warnings, UTF-8 sources, and the HANATOKA_ASSERTS define (asserts are on in
#	Debug and RelWithDebInfo, off in Release and MinSizeRel).

function(hanatoka_target_options target)
	target_compile_features(${target} PUBLIC cxx_std_20)
	set_target_properties(${target} PROPERTIES
		CXX_STANDARD 20
		CXX_STANDARD_REQUIRED ON
		CXX_EXTENSIONS OFF)

	if (MSVC)
		target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /Zc:preprocessor /MP)
		target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
		if (HANATOKA_WARNINGS_AS_ERRORS)
			target_compile_options(${target} PRIVATE /WX)
		endif()
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
		if (HANATOKA_WARNINGS_AS_ERRORS)
			target_compile_options(${target} PRIVATE -Werror)
		endif()
	endif()

	target_compile_definitions(${target} PUBLIC $<$<CONFIG:Debug,RelWithDebInfo>:HANATOKA_ASSERTS=1>)
endfunction()
