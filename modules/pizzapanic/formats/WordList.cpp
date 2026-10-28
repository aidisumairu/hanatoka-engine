/*
*	The word list (see WordList.h); the rules are the game's `Words_Load` (0x41bcd0): every `"` opens or closes a
*	string, wherever it is (comments included), and every second string closed is kept; a string still open at the end
*	is dropped.
*/

#include "pizzapanic/formats/WordList.h"


namespace hanatoka::pizzapanic
{

	std::vector<std::string> parseWordList(const std::vector<uint8>& data)
	{
		std::vector<std::string> words;
		std::string current;
		bool inString = false;
		bool keep = false;
		for (const uint8 byte : data)
		{
			if (byte == '"')
			{
				if (inString && keep)
					words.push_back(current);
				keep ^= inString;
				inString = !inString;
				current.clear();
			}
			else if (inString && current.size() < WORD_MAX_LENGTH)
			{
				// shortcut: the game overruns its buffer past 1,023 characters; the data's longest is far shorter
				current.push_back(char(byte));
			}
		}
		return words;
	}

}
