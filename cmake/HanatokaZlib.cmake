#	zlib (zlib license), deflate and inflate for the zip reader and writer (hanatoka::zip; allowed by the user, 2026-10-19,
#	chosen over miniz for the zips on 2026-10-25).
#
#	The pinned release's source package through FetchContent (checked by its SHA-256), its compression and decompression
#	sources built as a static library (not the gz* file functions); zlib's own CMake project isn't run. Nothing of it is in
#	the repo. Result: the target hanatoka::zlib (include: <zlib.h>).

set(HANATOKA_ZLIB_VERSION "1.3.1")
set(HANATOKA_ZLIB_SHA256 "9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23")

include(FetchContent)

FetchContent_Declare(zlib
	URL "https://github.com/madler/zlib/releases/download/v${HANATOKA_ZLIB_VERSION}/zlib-${HANATOKA_ZLIB_VERSION}.tar.gz"
	URL_HASH "SHA256=${HANATOKA_ZLIB_SHA256}"
	DOWNLOAD_EXTRACT_TIMESTAMP ON
	SOURCE_SUBDIR no-cmake-project)		# only the sources (zlib's CMakeLists would rename its zconf.h)
FetchContent_MakeAvailable(zlib)
hanahanu_add_notice("zlib ${HANATOKA_ZLIB_VERSION}" "${zlib_SOURCE_DIR}/LICENSE")

set(zlib_dir "${zlib_SOURCE_DIR}")
add_library(hanatoka_zlib STATIC
	"${zlib_dir}/adler32.c"
	"${zlib_dir}/compress.c"
	"${zlib_dir}/crc32.c"
	"${zlib_dir}/deflate.c"
	"${zlib_dir}/infback.c"
	"${zlib_dir}/inffast.c"
	"${zlib_dir}/inflate.c"
	"${zlib_dir}/inftrees.c"
	"${zlib_dir}/trees.c"
	"${zlib_dir}/uncompr.c"
	"${zlib_dir}/zutil.c")
add_library(hanatoka::zlib ALIAS hanatoka_zlib)
target_include_directories(hanatoka_zlib SYSTEM PUBLIC "${zlib_dir}")
if(MSVC)
	target_compile_options(hanatoka_zlib PRIVATE /W0)
	target_compile_definitions(hanatoka_zlib PRIVATE _CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_DEPRECATE)
else()
	target_compile_options(hanatoka_zlib PRIVATE -w)
endif()
