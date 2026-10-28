/*
*	The word list: pairs of quoted strings, the second kept; comments and unquoted lines ignored, quotes counted
*	wherever they are.
*/

#include "framework/Test.h"
#include "pizzapanic/formats/WordList.h"

#include <string_view>


using namespace hanatoka::pizzapanic;
using namespace hanatoka::test;

namespace
{
	std::vector<uint8> bytes(std::string_view text)
	{
		return std::vector<uint8>(text.begin(), text.end());
	}
}


HANATOKA_TEST(WordList_Pairs)
{
	const std::vector<std::string> words = parseWordList(bytes(
		"-- Word List --\r\n"
		"// a comment\r\n"
		"\"version (full)\"\t\t\"v1.02\"\t\t// don't change\r\n"
		"\"coins needed\"\t\"You need %d coins.@Try again...\"\r\n"
		"Yes\r\n"
		"\"empty\"\t\"\"\r\n"
		"\"open\"\t\"never closed"));
	HANATOKA_CHECK_EQUAL(words.size(), size_t(3));
	HANATOKA_CHECK_EQUAL(words[0], "v1.02");
	HANATOKA_CHECK_EQUAL(words[1], "You need %d coins.@Try again...");
	HANATOKA_CHECK_EQUAL(words[2], "");

	// A quote in a comment shifts the pairs, as in the game
	const std::vector<std::string> shifted = parseWordList(bytes("// \"\r\n\"a\" \"b\""));
	HANATOKA_CHECK_EQUAL(shifted.size(), size_t(1));
	HANATOKA_CHECK_EQUAL(shifted[0], " ");
}
