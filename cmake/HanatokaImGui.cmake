#	Dear ImGui (MIT), the dev mode's UI (user decision 2026-10-16; docs/dev-mode.md).
#
#	The pinned release of the docking branch through FetchContent (checked by its SHA-256), built as a static library
#	with the SDL3 platform backend and the renderer backends of Hanatoka's graphics backends (SDL_Renderer, OpenGL 3 /
#	OpenGL ES 3, Vulkan). Nothing of ImGui is in the repo.
#	Result: the target hanatoka::imgui (includes: "imgui.h", "imgui_impl_sdl3.h", "imgui_impl_sdlrenderer3.h",
#	"imgui_impl_opengl3.h", "imgui_impl_vulkan.h").

set(HANATOKA_IMGUI_VERSION "1.92.9b-docking")
set(HANATOKA_IMGUI_SHA256 "90ded916bd57db2e0e171b6b098940a47c6f5042725dcdc67fb19940ca8bfdcc")

include(FetchContent)

FetchContent_Declare(imgui
	URL "https://github.com/ocornut/imgui/archive/refs/tags/v${HANATOKA_IMGUI_VERSION}.tar.gz"
	URL_HASH "SHA256=${HANATOKA_IMGUI_SHA256}"
	DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(imgui)		# ImGui has no CMake project: only the sources are made available

add_library(hanatoka_imgui STATIC
	"${imgui_SOURCE_DIR}/imgui.cpp"
	"${imgui_SOURCE_DIR}/imgui_demo.cpp"
	"${imgui_SOURCE_DIR}/imgui_draw.cpp"
	"${imgui_SOURCE_DIR}/imgui_tables.cpp"
	"${imgui_SOURCE_DIR}/imgui_widgets.cpp"
	"${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
	"${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp"
	"${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp"
	"${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp")
add_library(hanatoka::imgui ALIAS hanatoka_imgui)
target_compile_features(hanatoka_imgui PUBLIC cxx_std_20)
target_include_directories(hanatoka_imgui SYSTEM PUBLIC "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
target_compile_definitions(hanatoka_imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_link_libraries(hanatoka_imgui PUBLIC SDL3::SDL3 hanatoka::vulkan_headers)		# Vulkan: loaded at run time (VK_NO_PROTOTYPES)
if(ANDROID)
	# ImGui's OpenGL backend on OpenGL ES 3 (it links the system's GLES library)
	target_compile_definitions(hanatoka_imgui PUBLIC IMGUI_IMPL_OPENGL_ES3)
	target_link_libraries(hanatoka_imgui PUBLIC GLESv3)
endif()
