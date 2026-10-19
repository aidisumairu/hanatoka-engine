#	The vulkan backend's dependencies (docs/rendering.md "Dependencies"): the Vulkan SDK only (user decision 2026-10-18,
#	replacing the fetched Khronos Vulkan-Headers and the glslang source build):
#
#	- The Vulkan headers through find_package(Vulkan) (the SDK named by VULKAN_SDK; on Windows without it, the newest
#	  C:/VulkanSDK/<version>; Linux: the distribution's Vulkan development package or the SDK; Android: the NDK's).
#	  Header-only for us: the API is loaded at run time (SDL_Vulkan_GetVkGetInstanceProcAddr, VK_NO_PROTOTYPES), no
#	  loader library is linked. Result: the target hanatoka::vulkan_headers.
#	- glslang, only with HANATOKA_BUILD_SHADERS=ON: the SDK's glslangValidator; the target hanatoka_shaders remakes the
#	  committed SPIR-V headers (source/hanatoka/platform/gpu/shaders/spirv/) from our GLSL. Normal builds use the
#	  committed SPIR-V.

if (WIN32 AND NOT DEFINED ENV{VULKAN_SDK})
	file(GLOB HANATOKA_VULKAN_SDKS LIST_DIRECTORIES true "C:/VulkanSDK/*")
	list(FILTER HANATOKA_VULKAN_SDKS INCLUDE REGEX "/[0-9.]+$")
	if (HANATOKA_VULKAN_SDKS)
		list(SORT HANATOKA_VULKAN_SDKS COMPARE NATURAL ORDER DESCENDING)
		list(GET HANATOKA_VULKAN_SDKS 0 HANATOKA_VULKAN_SDK)
		set(ENV{VULKAN_SDK} "${HANATOKA_VULKAN_SDK}")
		message(STATUS "Vulkan SDK: VULKAN_SDK not set, using ${HANATOKA_VULKAN_SDK}")
	endif()
endif()

find_package(Vulkan COMPONENTS glslangValidator)
if (NOT TARGET Vulkan::Headers)
	message(FATAL_ERROR "The Vulkan SDK is needed (https://vulkan.lunarg.com/sdk/home; VULKAN_SDK names it): its headers "
		"for the vulkan backend")
endif()
message(STATUS "Vulkan headers: ${Vulkan_INCLUDE_DIRS} (${Vulkan_VERSION})")

add_library(hanatoka_vulkan_headers INTERFACE)
add_library(hanatoka::vulkan_headers ALIAS hanatoka_vulkan_headers)
target_link_libraries(hanatoka_vulkan_headers INTERFACE Vulkan::Headers)
target_compile_definitions(hanatoka_vulkan_headers INTERFACE VK_NO_PROTOTYPES)

option(HANATOKA_BUILD_SHADERS "Remake the vulkan backend's committed SPIR-V (the Vulkan SDK's glslangValidator)" OFF)
if (HANATOKA_BUILD_SHADERS AND NOT Vulkan_GLSLANG_VALIDATOR_EXECUTABLE)
	message(FATAL_ERROR "HANATOKA_BUILD_SHADERS: the Vulkan SDK's glslangValidator wasn't found")
elseif (HANATOKA_BUILD_SHADERS)
	message(STATUS "SPIR-V: ${Vulkan_GLSLANG_VALIDATOR_EXECUTABLE}")
endif()

# hanatoka_add_spirv(TARGET <target> SOURCE_DIR <dir> OUTPUT_DIR <dir> SHADERS <file>... DEPENDS <file>...): each GLSL shader
# into <OUTPUT_DIR>/<file>.h (a uint32 array named SPIRV_<FILE>, e.g. vulkan_frame.frag -> SPIRV_VULKAN_FRAME_FRAG), with
# HANATOKA_BUILD_SHADERS only; the outputs are committed
function(hanatoka_add_spirv)
	cmake_parse_arguments(ARG "" "TARGET;SOURCE_DIR;OUTPUT_DIR" "SHADERS;DEPENDS" ${ARGN})
	if (NOT HANATOKA_BUILD_SHADERS)
		return()
	endif()
	set(outputs)
	foreach(shader IN LISTS ARG_SHADERS)
		string(TOUPPER "SPIRV_${shader}" variable)
		string(REPLACE "." "_" variable "${variable}")
		set(output "${ARG_OUTPUT_DIR}/${shader}.h")
		add_custom_command(OUTPUT "${output}"
			COMMAND "${Vulkan_GLSLANG_VALIDATOR_EXECUTABLE}" -V --target-env vulkan1.1 --vn "${variable}" -o "${output}" "${ARG_SOURCE_DIR}/${shader}"
			DEPENDS "${ARG_SOURCE_DIR}/${shader}" ${ARG_DEPENDS}
			COMMENT "SPIR-V: ${shader}"
			VERBATIM)
		list(APPEND outputs "${output}")
	endforeach()
	add_custom_target(${ARG_TARGET} ALL DEPENDS ${outputs})
endfunction()
