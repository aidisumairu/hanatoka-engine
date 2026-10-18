/*
*	The AirStrike engine's text tokenizer (`SC_GetToken`; docs/formats/text-definitions.md): the object, weapon and
*	particle definitions and the level list are read with it.
*
*	  ScriptReader reader("objects\\helics.obj", text);
*	  while (reader.next(true))             // the next token, on this or a later line
*	      if (reader.is("model"))
*	          reader.next(false), path = reader.token();    // a value: on the same line
*
*	Errors (a line or the text ending where a value must follow, a quote left open, a token over 63 characters) throw
*	ScriptException; the original printed them and quit.
*/

#pragma once

#include "hanatoka/core/Types.h"

#include <string>
#include <string_view>


namespace hanatoka::airstrike
{

	struct ScriptError
	{
		std::string mFile;
		int mLine = 0;
		std::string mMessage;
	};

	struct ScriptException
	{
		ScriptError mError;
	};


	class ScriptReader
	{
	public:
		static constexpr size_t MAX_TOKEN_LENGTH = 63;

	public:
		ScriptReader(std::string_view fileName, std::string_view text);

		// Reads the next token. With `crossLine`, line ends and comments (`//` or `;` to the end of the line) are skipped
		// and false is returned at the end of the text; without it, any of them before a token is an error.
		bool next(bool crossLine);

		// next() and the token read as a number (the C runtime's atol / atof) or kept as text
		int32 nextInteger(bool crossLine);
		float nextFloat(bool crossLine);
		std::string nextString(bool crossLine);

		const std::string& token() const				{ return mToken; }
		bool is(std::string_view text) const			{ return mToken == text; }
		int getLine() const								{ return mLine; }
		const std::string& getFileName() const			{ return mFileName; }

		[[noreturn]] void fail(std::string_view message) const;

	private:
		std::string mFileName;
		std::string_view mText;
		size_t mPosition = 0;
		int mLine = 1;
		std::string mToken;
	};

	// The C runtime's atol / atof on a token, as the original reads numbers: the leading number, 0 if there is none
	int32 parseInteger(std::string_view token);
	double parseDouble(std::string_view token);
	float parseFloat(std::string_view token);

}
