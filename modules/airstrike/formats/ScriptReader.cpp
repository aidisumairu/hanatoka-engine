/*
*	The text tokenizer (see ScriptReader.h).
*/

#include "airstrike/formats/ScriptReader.h"

#include <charconv>
#include <cstdlib>
#include <limits>


namespace hanatoka::airstrike
{

	namespace
	{
		// The original compares characters as signed bytes: 0x80 and above count as whitespace outside quotes
		bool isSpace(char c)
		{
			return static_cast<signed char>(c) <= ' ';
		}

		bool isPunctuation(char c)
		{
			return c == ',' || c == ':' || c == '*' || c == '(' || c == ')' || c == '[' || c == ']';
		}
	}


	ScriptReader::ScriptReader(std::string_view fileName, std::string_view text) :
		mFileName(fileName),
		mText(text)
	{
	}

	bool ScriptReader::next(bool crossLine)
	{
		const auto at = [this](size_t position) { return (position < mText.size()) ? mText[position] : '\0'; };
		mToken.clear();

		// Whitespace, line ends and comments
		while (true)
		{
			while (isSpace(at(mPosition)))
			{
				const char c = at(mPosition);
				if (c == '\0')
				{
					if (crossLine)
						return false;
					fail("Line is incomplete");
				}
				if (c == '\n')
				{
					if (!crossLine)
						fail("Line is incomplete");
					++mLine;
				}
				++mPosition;
			}
			const char c = at(mPosition);
			if (c != ';' && !(c == '/' && at(mPosition + 1) == '/'))
				break;
			if (!crossLine)
				fail("Line is incomplete");
			while (at(mPosition) != '\n')
			{
				if (at(mPosition) == '\0')
					return false;
				++mPosition;
			}
		}

		const char c = at(mPosition);
		if (isPunctuation(c))
		{
			mToken.assign(1, c);
			++mPosition;
			return true;
		}

		if (c == '"')
		{
			++mPosition;
			while (at(mPosition) != '"')
			{
				const char inner = at(mPosition);
				if (inner == '\0' || inner == '\n')
					fail("'\"' expected");
				mToken += inner;
				++mPosition;
				if (mToken.size() > MAX_TOKEN_LENGTH)
					fail("Token too large");
			}
			++mPosition;
			return true;
		}

		while (!isSpace(at(mPosition)) && !isPunctuation(at(mPosition)))
		{
			mToken += at(mPosition);
			++mPosition;
			if (mToken.size() > MAX_TOKEN_LENGTH)
				fail("Token too large");
		}
		return true;
	}

	int32 ScriptReader::nextInteger(bool crossLine)
	{
		next(crossLine);
		return parseInteger(mToken);
	}

	float ScriptReader::nextFloat(bool crossLine)
	{
		next(crossLine);
		return parseFloat(mToken);
	}

	std::string ScriptReader::nextString(bool crossLine)
	{
		next(crossLine);
		return mToken;
	}

	void ScriptReader::fail(std::string_view message) const
	{
		throw ScriptException { ScriptError { mFileName, mLine, std::string(message) } };
	}


	int32 parseInteger(std::string_view token)
	{
		// atol: optional sign, decimal digits; saturates as the C runtime's strtol does
		size_t i = 0;
		bool negative = false;
		if (i < token.size() && (token[i] == '+' || token[i] == '-'))
			negative = (token[i++] == '-');
		int64 value = 0;
		for (; i < token.size() && token[i] >= '0' && token[i] <= '9'; ++i)
		{
			value = value * 10 + (token[i] - '0');
			if (value > int64(std::numeric_limits<int32>::max()) + 1)
				break;
		}
		if (negative)
			value = -value;
		if (value > std::numeric_limits<int32>::max())
			return std::numeric_limits<int32>::max();
		if (value < std::numeric_limits<int32>::min())
			return std::numeric_limits<int32>::min();
		return int32(value);
	}

	double parseDouble(std::string_view token)
	{
		// atof: the longest leading decimal number (sign, digits, point, exponent); from_chars does not take '+'
		size_t start = (!token.empty() && token[0] == '+') ? 1 : 0;
		double value = 0.0;
		std::from_chars(token.data() + start, token.data() + token.size(), value, std::chars_format::general);
		return value;
	}

	float parseFloat(std::string_view token)
	{
		return float(parseDouble(token));
	}

}
