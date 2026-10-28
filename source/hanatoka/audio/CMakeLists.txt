#	hanatoka::audio: sound for the games (Mixer.h: PCM sounds decoded from WAV or Ogg Vorbis, a mixer of voices
#	resampled to the output rate; ModulePlayer.h: tracker modules through libopenmpt); no platform code, so the game
#	modules' headless parts can use it.

add_library(hanatoka_audio STATIC
	Mixer.cpp
	Mixer.h
	ModulePlayer.cpp
	ModulePlayer.h
	OggVorbis.cpp)
add_library(hanatoka::audio ALIAS hanatoka_audio)
hanatoka_target_options(hanatoka_audio)
target_include_directories(hanatoka_audio PUBLIC "${PROJECT_SOURCE_DIR}/source")
target_link_libraries(hanatoka_audio PUBLIC hanahanu::core PRIVATE hanatoka::openmpt)
