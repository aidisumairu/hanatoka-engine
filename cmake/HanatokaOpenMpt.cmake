#	libopenmpt (BSD-3-Clause), the tracker module player: the AirStrike sequels' music is MO3 (allowed by the user,
#	2026-10-19).
#
#	The pinned release's source package through FetchContent (checked by its SHA-256), built as a static library with
#	its bundled minimp3 and stb_vorbis (MO3's compressed samples, Pizza Panic's OXM music and Ogg sounds: its decode API
#	kept for hanatoka::audio); no zlib, mpg123 or libvorbis. Nothing of it is in the
#	repo. Result: the target hanatoka::openmpt (include: <libopenmpt/libopenmpt.hpp>).

set(HANATOKA_OPENMPT_VERSION "0.7.13")
set(HANATOKA_OPENMPT_SHA256 "3184069109d1d43c52f1258218a82e550213c37d8e3bcb79a8375be4765eb68c")

include(FetchContent)

FetchContent_Declare(libopenmpt
	URL "https://lib.openmpt.org/files/libopenmpt/src/libopenmpt-${HANATOKA_OPENMPT_VERSION}+release.makefile.tar.gz"
	URL_HASH "SHA256=${HANATOKA_OPENMPT_SHA256}"
	DOWNLOAD_EXTRACT_TIMESTAMP ON
	SOURCE_SUBDIR no-cmake-project)		# libopenmpt has no CMake project: only the sources are made available
FetchContent_MakeAvailable(libopenmpt)
hanahanu_add_notice("libopenmpt ${HANATOKA_OPENMPT_VERSION}" "${libopenmpt_SOURCE_DIR}/LICENSE")
hanahanu_add_notice("minimp3 (in libopenmpt)" "${libopenmpt_SOURCE_DIR}/include/minimp3/LICENSE")
# stb_vorbis: its license is the comment closing the source
file(READ "${libopenmpt_SOURCE_DIR}/include/stb_vorbis/stb_vorbis.c" stbVorbis)
string(FIND "${stbVorbis}" "This software is available under 2 licenses" stbVorbisLicense REVERSE)
string(SUBSTRING "${stbVorbis}" ${stbVorbisLicense} -1 stbVorbis)
file(WRITE "${CMAKE_BINARY_DIR}/generated/hanatoka/StbVorbisNotice.txt" "${stbVorbis}")
hanahanu_add_notice("stb_vorbis (in libopenmpt)" "${CMAKE_BINARY_DIR}/generated/hanatoka/StbVorbisNotice.txt")

# The Makefile's lists (COMMON_, SOUNDLIB_, LIBOPENMPT_CXX_SOURCES), without the archive support and the test build
set(openmpt_dir "${libopenmpt_SOURCE_DIR}")
file(GLOB openmpt_sources CONFIGURE_DEPENDS
	"${openmpt_dir}/src/openmpt/all/*.cpp"
	"${openmpt_dir}/src/openmpt/base/*.cpp"
	"${openmpt_dir}/src/openmpt/logging/*.cpp"
	"${openmpt_dir}/src/openmpt/random/*.cpp"
	"${openmpt_dir}/common/*.cpp"
	"${openmpt_dir}/src/openmpt/soundbase/*.cpp"
	"${openmpt_dir}/soundlib/*.cpp"
	"${openmpt_dir}/soundlib/plugins/*.cpp"
	"${openmpt_dir}/soundlib/plugins/dmo/*.cpp"
	"${openmpt_dir}/sounddsp/*.cpp"
	"${openmpt_dir}/libopenmpt/*.cpp")
list(FILTER openmpt_sources EXCLUDE REGEX "libopenmpt_test")

add_library(hanatoka_openmpt STATIC
	${openmpt_sources}
	"${openmpt_dir}/include/minimp3/minimp3.c"
	"${openmpt_dir}/include/stb_vorbis/stb_vorbis.c")
add_library(hanatoka::openmpt ALIAS hanatoka_openmpt)
target_compile_features(hanatoka_openmpt PUBLIC cxx_std_20)
target_include_directories(hanatoka_openmpt PRIVATE "${openmpt_dir}/src" "${openmpt_dir}/common" "${openmpt_dir}"
	"${openmpt_dir}/include")
target_include_directories(hanatoka_openmpt SYSTEM PUBLIC "${openmpt_dir}")
target_compile_definitions(hanatoka_openmpt PRIVATE LIBOPENMPT_BUILD MPT_WITH_MINIMP3 MPT_WITH_STBVORBIS
	STB_VORBIS_NO_STDIO UNICODE _UNICODE)
set_target_properties(hanatoka_openmpt PROPERTIES CXX_SCAN_FOR_MODULES OFF)
if(MSVC)
	target_compile_options(hanatoka_openmpt PRIVATE /W0 /bigobj /utf-8 /permissive- /Zc:preprocessor /Zc:__cplusplus)
else()
	target_compile_options(hanatoka_openmpt PRIVATE -w)
endif()
