#	hanatoka::core: types. No dependencies besides the C++ standard library.

add_library(hanatoka_core INTERFACE
	Types.h)
add_library(hanatoka::core ALIAS hanatoka_core)
target_include_directories(hanatoka_core INTERFACE "${PROJECT_SOURCE_DIR}/source")
target_compile_features(hanatoka_core INTERFACE cxx_std_20)
