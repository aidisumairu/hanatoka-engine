/*
*	A readable listing of a compiled script (docs/formats/rcsl.md), for the reverse engineering: the header, the
*	sections, and the code as statements (`s3 = s1 * 2.5`, `if !s4 goto L_0012`, `s0 = call rotatez`), with labels for
*	entry points, jump and call targets. And checkScript(): what the game would trip over (names it doesn't know,
*	operands and targets out of range).
*/

#pragma once

#include "airstrike/EngineVersion.h"
#include "airstrike/script/ScriptFile.h"

#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	enum class ScriptOpcode : uint8
	{
		End = 0, Mul, Div, Add, Sub, And, Or, LogicalOr, LogicalAnd, Equal, NotEqual, Greater, Less, GreaterEqual,
		LessEqual, Not, Negate, Move, Index, Push, Pop, Alloc, Nop22, Nop23, Return, JumpIfTrue, JumpIfFalse, Jump,
		Call, CallWait, SetTimer,
		Count
	};

	inline constexpr uint8 SCRIPT_FLAG_A_IMMEDIATE = 0x01;
	inline constexpr uint8 SCRIPT_FLAG_A_POINTER = 0x02;
	inline constexpr uint8 SCRIPT_FLAG_B_IMMEDIATE = 0x10;
	inline constexpr uint8 SCRIPT_FLAG_B_POINTER = 0x20;
	inline constexpr uint8 SCRIPT_FLAG_C_POINTER = 0x80;

	std::string_view scriptOpcodeName(uint8 opcode);

	// One instruction as a statement, e.g. "s3 = s1 * 2.5"
	std::string disassembleInstruction(const ScriptFile& script, size_t index);

	std::vector<std::string> disassembleScript(const ScriptFile& script);

	// Problems, one line each; empty when the script is consistent for this engine branch
	std::vector<std::string> checkScript(const ScriptFile& script, EngineVersion version);

}
