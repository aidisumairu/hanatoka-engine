/*
*	Pizza Panic's text, `wordlist.txt` (docs/formats/wordlist.md): pairs of quoted strings, a reference name and the
*	text shown; the game keeps the second of each pair, in order, and finds a text by its number. Latin-1 bytes as
*	stored; `@` is a line break, `%d` / `%s` are filled in by the game.
*
*	  const std::vector<std::string> words = parseWordList(bytes);
*	  words[2];										// "PLAYER HIT"
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <string>
#include <vector>


namespace hanatoka::pizzapanic
{

	inline constexpr size_t WORD_MAX_LENGTH = 1023;			// the game's buffer (1,024 bytes, unchecked)

	std::vector<std::string> parseWordList(const std::vector<uint8>& data);

}
