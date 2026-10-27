#	hanatoka::svg: SVG images rasterised by resvg (Svg.h).

add_library(hanatoka_svg STATIC
	Svg.cpp
	Svg.h)
add_library(hanatoka::svg ALIAS hanatoka_svg)
hanatoka_target_options(hanatoka_svg)
target_include_directories(hanatoka_svg PUBLIC "${PROJECT_SOURCE_DIR}/source")
target_link_libraries(hanatoka_svg PUBLIC hanahanu::core PRIVATE hanatoka::resvg)
