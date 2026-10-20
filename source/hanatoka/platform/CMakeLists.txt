#	hanatoka::platform (from Hanuka's, a copy that drifts): everything that talks to SDL3: start-up, paths, window and
#	presentation, input, audio output, the file and folder dialogs; the graphics backends (gpu/: opengl, vulkan) and
#	the 3D renderer the games draw with (gpu/Renderer.h; on opengl so far).

add_library(hanatoka_platform STATIC
	AudioOutput.cpp
	AudioOutput.h
	FileDialog.cpp
	FileDialog.h
	HighPerformanceGpu.h
	ImageTexture.cpp
	ImageTexture.h
	Input.cpp
	Input.h
	Platform.cpp
	Platform.h
	Window.cpp
	Window.h
	gpu/GlFunctions.cpp
	gpu/GlFunctions.h
	gpu/GpuBackend.cpp
	gpu/GpuBackend.h
	gpu/OpenGlBackend.cpp
	gpu/OpenGlBackend.h
	gpu/OpenGlRenderer.cpp
	gpu/OpenGlRenderer.h
	gpu/Renderer.h
	gpu/VulkanBackend.cpp
	gpu/VulkanBackend.h
	gpu/VulkanFunctions.cpp
	gpu/VulkanFunctions.h
	gpu/shaders/present_rules.glsl
	gpu/shaders/vulkan_present.frag
	gpu/shaders/vulkan_quad.vert)
add_library(hanatoka::platform ALIAS hanatoka_platform)
hanatoka_target_options(hanatoka_platform)
target_link_libraries(hanatoka_platform PUBLIC hanatoka::core SDL3::SDL3 PRIVATE hanatoka::imgui hanatoka::vulkan_headers)

# The shared GLSL rules (gpu/shaders/present_rules.glsl; also in the vulkan backend's SPIR-V) as C++
# strings for the opengl backends: generated into the build folder, again when a file changes
function(hanatoka_embed_glsl source header variable)
	set(input "${CMAKE_CURRENT_SOURCE_DIR}/gpu/shaders/${source}")
	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${input}")
	file(READ "${input}" HANATOKA_GLSL_TEXT)
	set(HANATOKA_GLSL_SOURCE "${source}")
	set(HANATOKA_GLSL_VARIABLE "${variable}")
	file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/hanatoka/platform/gpu/${header}"
		CONTENT "// Generated from gpu/shaders/@HANATOKA_GLSL_SOURCE@ by source/hanatoka/platform/CMakeLists.txt\n#pragma once\n\nnamespace hanatoka::platform::gpu\n{\n\tinline constexpr const char* @HANATOKA_GLSL_VARIABLE@ = R\"glsl(\n@HANATOKA_GLSL_TEXT@)glsl\";\n}\n"
		@ONLY)
endfunction()
hanatoka_embed_glsl(present_rules.glsl GlPresentRules.h PRESENT_RULES_GLSL)
target_include_directories(hanatoka_platform PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

# The vulkan backend's SPIR-V (committed in gpu/shaders/spirv/), remade from the GLSL with HANATOKA_BUILD_SHADERS=ON
hanatoka_add_spirv(TARGET hanatoka_shaders
	SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/gpu/shaders"
	OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/gpu/shaders/spirv"
	SHADERS vulkan_quad.vert vulkan_present.frag
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/gpu/shaders/present_rules.glsl")
if (TARGET hanatoka_shaders)
	add_dependencies(hanatoka_platform hanatoka_shaders)
endif()
