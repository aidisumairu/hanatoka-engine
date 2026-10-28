/*
*	Pizza Panic's sound files (docs/formats/sound.md): the effects are `Audio/PP-*.ogg` (Ogg Vorbis, decoded with
*	hanatoka::audio::decodeOggVorbis), the music is one XM module with Ogg-compressed samples, `PP-RetroBlast.oxm`
*	(hanatoka::audio::ModulePlayer), whose 15 tunes are start orders (re: `Music_Play`).
*
*	  music.load(bytes, true, error);
*	  music.setOrder(MUSIC_TUNE_ORDERS[tune]);
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <array>


namespace hanatoka::pizzapanic
{

	inline constexpr const char* MUSIC_FILE = "Audio/PP-RetroBlast.oxm";
	inline constexpr std::array<int, 15> MUSIC_TUNE_ORDERS = { 0, 80, 16, 100, 48, 64, 9, 12, 36, 88, 72, 1, 3, 5, 7 };

}
