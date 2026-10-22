#	hanatoka::gpu: the 3D renderer the games draw with (Renderer.h: Direct3D 8's fixed-function pipeline as an interface),
#	made on each libhanahanu graphics backend as its extension: on opengl (OpenGlRenderer) and vulkan (VulkanRenderer).

add_library(hanatoka_gpu STATIC
	OpenGlRenderer.cpp
	OpenGlRenderer.h
	Renderer.cpp
	Renderer.h
	VulkanRenderer.cpp
	VulkanRenderer.h)
add_library(hanatoka::gpu ALIAS hanatoka_gpu)
hanatoka_target_options(hanatoka_gpu)
target_include_directories(hanatoka_gpu PUBLIC "${PROJECT_SOURCE_DIR}/source")
target_link_libraries(hanatoka_gpu PUBLIC hanahanu::core hanahanu::platform PRIVATE hanahanu::vulkan_headers)

# The Vulkan renderer's SPIR-V (committed in shaders/spirv/), remade from the GLSL with HANAHANU_BUILD_SHADERS=ON
hanahanu_add_spirv(TARGET hanatoka_shaders
	SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
	OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shaders/spirv"
	SHADERS vulkan_renderer.vert vulkan_renderer.frag
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/renderer_draw.glsl")
if (TARGET hanatoka_shaders)
	add_dependencies(hanatoka_gpu hanatoka_shaders)
endif()
