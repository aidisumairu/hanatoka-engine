#	Hanatoka's offline tools: C++ command-line programs that read the player's game files in place.
#
#	hanatoka-apk: the AirStrike `.apk` archives and the game's file lookup (list, mount, extract).

add_executable(hanatoka_apk hanatoka_apk/HanatokaApk.cpp)
set_target_properties(hanatoka_apk PROPERTIES OUTPUT_NAME hanatoka-apk)
hanatoka_target_options(hanatoka_apk)
target_link_libraries(hanatoka_apk PRIVATE hanatoka::airstrike)
