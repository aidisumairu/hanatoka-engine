#	Hanatoka's offline tools: C++ command-line programs that read the player's game files in place.
#
#	hanatoka-airstrike: the AirStrike engine's files: archives, the game's file lookup, object definitions, sounds; the
#	game data setup's test zips (pack).

add_executable(hanatoka_airstrike_tool hanatoka_airstrike/HanatokaAirstrike.cpp)
set_target_properties(hanatoka_airstrike_tool PROPERTIES OUTPUT_NAME hanatoka-airstrike)
hanatoka_target_options(hanatoka_airstrike_tool)
hanatoka_add_icon(hanatoka_airstrike_tool)
target_link_libraries(hanatoka_airstrike_tool PRIVATE hanatoka::airstrike hanatoka::audio hanatoka::zip)
