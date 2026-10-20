#	hanatoka::gpu: the 3D renderer the games draw with (Renderer.h: Direct3D 8's fixed-function pipeline as an interface),
#	made on each libhanahanu graphics backend as its extension; on opengl so far (OpenGlRenderer).

add_library(hanatoka_gpu STATIC
	OpenGlRenderer.cpp
	OpenGlRenderer.h
	Renderer.cpp
	Renderer.h)
add_library(hanatoka::gpu ALIAS hanatoka_gpu)
hanatoka_target_options(hanatoka_gpu)
target_include_directories(hanatoka_gpu PUBLIC "${PROJECT_SOURCE_DIR}/source")
target_link_libraries(hanatoka_gpu PUBLIC hanahanu::core hanahanu::platform)
