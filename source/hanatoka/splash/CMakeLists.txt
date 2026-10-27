#	hanatoka::splash: Hanatoka's splash (Splash.h), every game's: the logo's layers rasterised by resvg (hanatoka::svg) and drawn with
#	hanatoka::gpu's renderer, the jingle for the game's mixer; the logo and the jingle (assets/splash/, the user's own)
#	embedded in the executable.

add_library(hanatoka_splash STATIC
	Splash.cpp
	Splash.h)
add_library(hanatoka::splash ALIAS hanatoka_splash)
hanatoka_target_options(hanatoka_splash)
target_include_directories(hanatoka_splash PUBLIC "${PROJECT_SOURCE_DIR}/source")
target_link_libraries(hanatoka_splash PUBLIC hanatoka::gpu hanatoka::audio PRIVATE hanatoka::svg)
hanatoka_embed(hanatoka_splash splashLogo "${PROJECT_SOURCE_DIR}/assets/splash/logo.svg")
hanatoka_embed(hanatoka_splash splashJingle "${PROJECT_SOURCE_DIR}/assets/splash/jingle.wav")
