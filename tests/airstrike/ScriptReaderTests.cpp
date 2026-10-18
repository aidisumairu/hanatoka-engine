/*
*	The text tokenizer against the original's rules: comments, line limits, punctuation, quotes, signed bytes, errors.
*/

#include "framework/Test.h"
#include "airstrike/formats/ScriptReader.h"

#include <string>
#include <vector>


using namespace hanatoka::airstrike;

namespace
{
	std::vector<std::string> allTokens(std::string_view text)
	{
		ScriptReader reader("test", text);
		std::vector<std::string> tokens;
		while (reader.next(true))
			tokens.push_back(reader.token());
		return tokens;
	}

	std::string errorOf(std::string_view text, bool crossLine)
	{
		ScriptReader reader("test", text);
		try
		{
			while (reader.next(crossLine))
			{
			}
		}
		catch (const ScriptException& exception)
		{
			return std::format("{}: {}", exception.mError.mLine, exception.mError.mMessage);
		}
		return "no error";
	}
}


HANATOKA_TEST(ScriptReader_Tokens)
{
	const std::vector<std::string> expected = { "name", "{", "model", "models\\a.mdl", "speed", "350", "f", "(", ",",
		"x", ")", "}", "" };
	HANATOKA_CHECK(allTokens("name {\r\n\tmodel \"models\\a.mdl\"  // comment\n; another\n\tspeed 350 f(,x)\n}\n\"\"") == expected);
}

HANATOKA_TEST(ScriptReader_BracesAreWords)
{
	// Only , : * ( ) [ ] are single-character tokens: "a{" is one word, quotes inside a word are kept
	const std::vector<std::string> expected = { "a{", "b\"c", "[", "d", "]" };
	HANATOKA_CHECK(allTokens("a{ b\"c [d]") == expected);
}

HANATOKA_TEST(ScriptReader_SignedBytes)
{
	// Bytes from 0x80 up end a word outside quotes, but stay inside quotes (Windows-1251 text)
	const std::vector<std::string> expected = { "ab", "cd", "\xC0\xC1" };
	HANATOKA_CHECK(allTokens("ab\xC0" "cd \"\xC0\xC1\"") == expected);
}

HANATOKA_TEST(ScriptReader_SameLine)
{
	ScriptReader reader("test", "health 100\nscore");
	HANATOKA_CHECK(reader.next(true) && reader.is("health"));
	HANATOKA_CHECK(reader.next(false) && reader.is("100"));
	HANATOKA_CHECK_THROWS(reader.next(false));				// the line ends before a value

	HANATOKA_CHECK_EQUAL(errorOf("speed // no value", false), "1: Line is incomplete");
	HANATOKA_CHECK_EQUAL(errorOf("speed", false), "1: Line is incomplete");		// the end of the text
}

HANATOKA_TEST(ScriptReader_Lines)
{
	ScriptReader reader("test", "a\n\n// c\nb");
	HANATOKA_CHECK(reader.next(true) && reader.getLine() == 1);
	HANATOKA_CHECK(reader.next(true) && reader.is("b"));
	HANATOKA_CHECK_EQUAL(reader.getLine(), 4);
	HANATOKA_CHECK(!reader.next(true));
}

HANATOKA_TEST(ScriptReader_Errors)
{
	HANATOKA_CHECK_EQUAL(errorOf("model \"open\n\"", true), "1: '\"' expected");
	HANATOKA_CHECK_EQUAL(errorOf(std::string(64, 'x'), true), "1: Token too large");
	HANATOKA_CHECK_EQUAL(errorOf("\n\"" + std::string(64, 'x') + "\"", true), "2: Token too large");
	HANATOKA_CHECK_EQUAL(errorOf(std::string(63, 'x'), true), "no error");
	HANATOKA_CHECK_EQUAL(errorOf("a // comment at the end", true), "no error");
}

HANATOKA_TEST(ScriptReader_Numbers)
{
	HANATOKA_CHECK_EQUAL(parseInteger("350"), 350);
	HANATOKA_CHECK_EQUAL(parseInteger("-12x"), -12);
	HANATOKA_CHECK_EQUAL(parseInteger("12.9"), 12);
	HANATOKA_CHECK_EQUAL(parseInteger("+7"), 7);
	HANATOKA_CHECK_EQUAL(parseInteger("abc"), 0);
	HANATOKA_CHECK_EQUAL(parseInteger("99999999999"), 2147483647);
	HANATOKA_CHECK_EQUAL(parseFloat("0.6"), 0.6f);
	HANATOKA_CHECK_EQUAL(parseFloat("-1.5e1"), -15.0f);
	HANATOKA_CHECK_EQUAL(parseFloat("+.5"), 0.5f);
	HANATOKA_CHECK_EQUAL(parseFloat("3x"), 3.0f);
	HANATOKA_CHECK_EQUAL(parseFloat("BLEND_ADD"), 0.0f);
}
