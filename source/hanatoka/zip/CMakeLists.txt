#	hanatoka::zip: zip files read (the first setup's source: the player's game zipped) and written (the tool's `pack`, the
#	tests), on zlib; no platform code, so the tools can use it.

add_library(hanatoka_zip STATIC
	Zip.cpp
	Zip.h)
add_library(hanatoka::zip ALIAS hanatoka_zip)
hanatoka_target_options(hanatoka_zip)
target_include_directories(hanatoka_zip PUBLIC "${PROJECT_SOURCE_DIR}/source")
target_link_libraries(hanatoka_zip PUBLIC hanahanu::core PRIVATE hanatoka::zlib)
