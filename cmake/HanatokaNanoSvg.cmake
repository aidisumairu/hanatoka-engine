#	nanosvg (zlib license), the SVG parser and rasteriser the splash draws its layers with (hanatoka::splash; allowed by
#	the user, 2026-10-26).
#
#	The pinned commit's source archive through FetchContent (checked by its SHA-256); header-only, so nothing is built
#	here (the implementation is compiled in Splash.cpp). Nothing of it is in the repo. Result: the target
#	hanatoka::nanosvg (include: <nanosvg.h>, <nanosvgrast.h>).

set(HANATOKA_NANOSVG_COMMIT "239e102ec2c691f2902e20ace2ed36ee4a35cfe6")
set(HANATOKA_NANOSVG_SHA256 "2bc68bdb518d7800252042e5cad50a0ab321596f0cbf49ef2a752926329063d2")

include(FetchContent)

FetchContent_Declare(nanosvg
	URL "https://github.com/memononen/nanosvg/archive/${HANATOKA_NANOSVG_COMMIT}.tar.gz"
	URL_HASH "SHA256=${HANATOKA_NANOSVG_SHA256}"
	DOWNLOAD_EXTRACT_TIMESTAMP ON
	SOURCE_SUBDIR no-cmake-project)		# only the headers
FetchContent_MakeAvailable(nanosvg)
hanahanu_add_notice("NanoSVG" "${nanosvg_SOURCE_DIR}/LICENSE.txt")

add_library(hanatoka_nanosvg INTERFACE)
add_library(hanatoka::nanosvg ALIAS hanatoka_nanosvg)
target_include_directories(hanatoka_nanosvg SYSTEM INTERFACE "${nanosvg_SOURCE_DIR}/src")
