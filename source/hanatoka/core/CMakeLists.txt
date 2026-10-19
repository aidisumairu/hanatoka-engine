#	hanatoka::core (from Hanuka's, a copy that drifts): types, logging, asserts, JSON, files, SHA-1, images, the
#	framebuffer, state archives. No dependencies besides the C++ standard library.

add_library(hanatoka_core STATIC
	Assert.cpp
	Assert.h
	File.cpp
	File.h
	Framebuffer.h
	ImageFile.cpp
	ImageFile.h
	Json.cpp
	Json.h
	Log.cpp
	Log.h
	Sha1.cpp
	Sha1.h
	StateArchive.cpp
	StateArchive.h
	Types.h)
add_library(hanatoka::core ALIAS hanatoka_core)
hanatoka_target_options(hanatoka_core)
target_include_directories(hanatoka_core PUBLIC "${PROJECT_SOURCE_DIR}/source")
