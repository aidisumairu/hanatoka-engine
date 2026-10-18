/*
*	Script listing and checks (see ScriptDisassembler.h); the operand rules are SL_Execute's (0x41eb10 in AirStrike 3D II,
*	0x419be0 in AirStrike 3D, the same code).
*/

#include "airstrike/script/ScriptDisassembler.h"
#include "airstrike/script/ScriptBuiltins.h"

#include <bit>
#include <format>
#include <set>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr std::string_view NAMES[] =
		{
			"end", "mul", "div", "add", "sub", "and", "or", "lor", "land", "eq", "ne", "gt", "lt", "ge", "le", "not",
			"neg", "mov", "index", "push", "pop", "alloc", "nop", "nop", "ret", "jnz", "jz", "jmp", "call", "wait", "timer"
		};
		constexpr std::string_view BINARY[] = { "", "*", "/", "+", "-", "&", "|", "||", "&&", "==", "!=", ">", "<", ">=", "<=" };

		const std::string_view EVENTS[] = { "spawn", "main", "damage", "touch", "callback" };

		ScriptOpcode opcode(const ScriptInstruction& instruction)
		{
			return ScriptOpcode(instruction.mOpcode);
		}

		// Which of a, b, c an opcode reads or writes as a value (resolved through the slots and engine variables)
		struct Usage
		{
			bool a = false, b = false, c = false;
		};

		Usage usage(ScriptOpcode op)
		{
			switch (op)
			{
				case ScriptOpcode::End: case ScriptOpcode::Nop22: case ScriptOpcode::Nop23: case ScriptOpcode::Jump:
					return {};
				case ScriptOpcode::Not: case ScriptOpcode::Negate:
					return { true, false, true };
				case ScriptOpcode::Move:
					return { true, true, false };
				case ScriptOpcode::Index:
					return { true, false, true };
				case ScriptOpcode::Push: case ScriptOpcode::Return: case ScriptOpcode::SetTimer:
				case ScriptOpcode::JumpIfTrue: case ScriptOpcode::JumpIfFalse:
					return { true, false, false };
				case ScriptOpcode::Pop: case ScriptOpcode::Call: case ScriptOpcode::CallWait:
					return { false, true, false };
				case ScriptOpcode::Alloc:
					return { false, false, true };
				default:
					return (op < ScriptOpcode::Not) ? Usage { true, true, true } : Usage {};
			}
		}

		std::string number(float value)
		{
			return std::format("{}", value);
		}

		// An immediate whose bits are a denormal float is an integer the compiler stored raw (string offsets, counts):
		// `#18`, with the string when one starts there
		std::string immediateValue(const ScriptFile& script, int32 raw)
		{
			if (raw == 0 || (uint32(raw) & 0x7f800000) != 0)
				return number(std::bit_cast<float>(raw));
			std::string text = std::format("#{}", raw);
			const size_t offset = size_t(uint32(raw));
			if (raw > 0 && offset < script.mStrings.size() && script.mStrings[offset - 1] == 0)
			{
				size_t end = offset;
				while (end < script.mStrings.size() && script.mStrings[end] != 0)
					++end;
				text += std::format(" \"{}\"", std::string(script.mStrings.begin() + ptrdiff_t(offset),
					script.mStrings.begin() + ptrdiff_t(end)));
			}
			return text;
		}

		// A value operand: an immediate, a slot (sN) or an engine variable; `*` when it holds an address to follow
		std::string operand(const ScriptFile& script, int32 raw, bool immediate, bool pointer)
		{
			std::string text;
			if (immediate)
				text = immediateValue(script, raw);
			else if (raw >= 0)
				text = std::format("s{}", raw);
			else if (size_t(-int64(raw) - 1) < script.mDefs.size())
				text = script.mDefs[size_t(-int64(raw) - 1)];
			else
				text = std::format("def#{}", -int64(raw) - 1);
			return pointer ? "*" + text : text;
		}

		std::string label(size_t index)
		{
			return std::format("L_{:04}", index);
		}

		std::string callTarget(const ScriptFile& script, int32 raw)
		{
			if (raw >= 0)
				return std::format("sub_{:04}", raw);
			const size_t function = size_t(-int64(raw) - 1);
			return (function < script.mFunctions.size()) ? script.mFunctions[function] : std::format("func#{}", function);
		}

		int64 jumpTarget(size_t index, int32 offset)
		{
			return int64(index) + offset;
		}
	}


	std::string_view scriptOpcodeName(uint8 op)
	{
		return (op < std::size(NAMES)) ? NAMES[op] : "?";
	}

	std::string disassembleInstruction(const ScriptFile& script, size_t index)
	{
		const ScriptInstruction& in = script.mCode[index];
		const auto [ra, rb, rc] = in.mOperands;
		const std::string a = operand(script, ra, (in.mFlags & SCRIPT_FLAG_A_IMMEDIATE) != 0, (in.mFlags & SCRIPT_FLAG_A_POINTER) != 0);
		const std::string b = operand(script, rb, (in.mFlags & SCRIPT_FLAG_B_IMMEDIATE) != 0, (in.mFlags & SCRIPT_FLAG_B_POINTER) != 0);
		const std::string c = operand(script, rc, false, (in.mFlags & SCRIPT_FLAG_C_POINTER) != 0);
		const ScriptOpcode op = opcode(in);
		switch (op)
		{
			case ScriptOpcode::End:				return "end";
			case ScriptOpcode::Not:				return std::format("{} = !{}", c, a);
			case ScriptOpcode::Negate:			return std::format("{} = -{}", c, a);
			case ScriptOpcode::Move:			return std::format("{} = {}", a, b);
			case ScriptOpcode::Index:			return std::format("{} = index({}, {})", c, a, rb);
			case ScriptOpcode::Push:			return std::format("push {}", a);
			case ScriptOpcode::Pop:				return std::format("{} = pop", b);
			case ScriptOpcode::Alloc:			return std::format("{} = alloc({})", c, ra);
			case ScriptOpcode::Nop22:
			case ScriptOpcode::Nop23:			return "nop";
			case ScriptOpcode::Return:			return std::format("return {}", a);
			case ScriptOpcode::JumpIfTrue:		return std::format("if {} goto {}", a, label(size_t(jumpTarget(index, rb))));
			case ScriptOpcode::JumpIfFalse:		return std::format("if !{} goto {}", a, label(size_t(jumpTarget(index, rb))));
			case ScriptOpcode::Jump:			return std::format("goto {}", label(size_t(jumpTarget(index, ra))));
			case ScriptOpcode::Call:			return std::format("{} = call {}", b, callTarget(script, ra));
			case ScriptOpcode::CallWait:		return std::format("{} = wait {}", b, callTarget(script, ra));
			case ScriptOpcode::SetTimer:		return std::format("timer = {}", a);
			default:
				if (op < ScriptOpcode::Not)
					return std::format("{} = {} {} {}", c, a, BINARY[size_t(op)], b);
				return std::format("opcode {} ({:02x} {} {} {})", in.mOpcode, in.mFlags, ra, rb, rc);
		}
	}

	std::vector<std::string> disassembleScript(const ScriptFile& script)
	{
		std::vector<std::string> lines;
		lines.push_back(std::format("version {:#x}, {} slots, {} instructions", script.mVersion, script.mSlotCount,
			script.mCode.size()));
		for (size_t i = 0; i < size_t(ScriptEvent::Count); ++i)
		{
			if (script.mEntries[i] >= 0)
				lines.push_back(std::format("entry {:<9} {}", EVENTS[i], label(size_t(script.mEntries[i]))));
		}
		static constexpr std::string_view CACHE_TYPES[] = { "object", "model", "texture", "sound" };
		for (size_t i = 0; i < script.mCache.size(); ++i)
		{
			const ScriptCacheEntry& entry = script.mCache[i];
			lines.push_back(std::format("cache {:<3} {:<8} {}", i,
				(entry.mType < 4) ? CACHE_TYPES[entry.mType] : std::format("type {}", entry.mType), entry.mName));
		}
		for (size_t i = 0; i < script.mDefs.size(); ++i)
			lines.push_back(std::format("defs  {:<3} {}", i, script.mDefs[i]));
		for (size_t i = 0; i < script.mFunctions.size(); ++i)
			lines.push_back(std::format("func  {:<3} {}", i, script.mFunctions[i]));
		for (const ScriptDataInit& init : script.mData)
		{
			if (init.mType == 2)
				lines.push_back(std::format("data  s{} = {} ({:#010x})", init.mSlot, number(std::bit_cast<float>(init.mValue)), init.mValue));
			else if (init.mType == 3)
				lines.push_back(std::format("data  s{} = address of s{}", init.mSlot, init.mValue));
			else
				lines.push_back(std::format("data  s{}: type {} {:#x} (ignored)", init.mSlot, init.mType, init.mValue));
		}
		for (size_t start = 0; start < script.mStrings.size(); )
		{
			size_t end = start;
			while (end < script.mStrings.size() && script.mStrings[end] != 0)
				++end;
			lines.push_back(std::format("strg  {:<5} \"{}\"", start,
				std::string(script.mStrings.begin() + ptrdiff_t(start), script.mStrings.begin() + ptrdiff_t(end))));
			start = end + 1;
		}

		// Labels: entries, jump targets, script function starts
		std::set<size_t> jumps;
		std::set<size_t> subs;
		for (size_t i = 0; i < script.mCode.size(); ++i)
		{
			const ScriptInstruction& in = script.mCode[i];
			const ScriptOpcode op = opcode(in);
			if (op == ScriptOpcode::JumpIfTrue || op == ScriptOpcode::JumpIfFalse)
				jumps.insert(size_t(jumpTarget(i, in.mOperands[1])));
			else if (op == ScriptOpcode::Jump)
				jumps.insert(size_t(jumpTarget(i, in.mOperands[0])));
			else if ((op == ScriptOpcode::Call || op == ScriptOpcode::CallWait) && in.mOperands[0] >= 0)
				subs.insert(size_t(in.mOperands[0]));
		}
		for (size_t i = 0; i < script.mCode.size(); ++i)
		{
			for (size_t e = 0; e < size_t(ScriptEvent::Count); ++e)
			{
				if (script.mEntries[e] >= 0 && size_t(script.mEntries[e]) == i)
					lines.push_back(std::format("{}:", EVENTS[e]));
			}
			if (subs.contains(i))
				lines.push_back(std::format("sub_{:04}:", i));
			if (jumps.contains(i))
				lines.push_back(std::format("{}:", label(i)));
			const ScriptInstruction& in = script.mCode[i];
			lines.push_back(std::format("  {:04}  {:<5} {}", i, scriptOpcodeName(in.mOpcode), disassembleInstruction(script, i)));
		}
		return lines;
	}

	std::vector<std::string> checkScript(const ScriptFile& script, EngineVersion version)
	{
		std::vector<std::string> problems;
		for (const std::string& name : script.mFunctions)
		{
			if (!isScriptFunction(name, version))
				problems.push_back(std::format("Built-in function '{}' not supported.", name));
		}
		for (const std::string& name : script.mDefs)
		{
			if (!isScriptVariable(name, version))
				problems.push_back(std::format("unknown engine variable '{}'", name));
		}
		for (size_t e = 0; e < size_t(ScriptEvent::Count); ++e)
		{
			if (script.mEntries[e] >= 0 && size_t(script.mEntries[e]) >= script.mCode.size())
				problems.push_back(std::format("entry {} at {} of {} instructions", EVENTS[e], script.mEntries[e], script.mCode.size()));
		}
		for (const ScriptDataInit& init : script.mData)
		{
			if ((init.mType == 2 || init.mType == 3) && (init.mSlot < 0 || uint32(init.mSlot) >= script.mSlotCount))
				problems.push_back(std::format("data for slot {} of {}", init.mSlot, script.mSlotCount));
			if (init.mType == 3 && init.mValue >= script.mSlotCount)
				problems.push_back(std::format("data: the address of slot {} of {}", init.mValue, script.mSlotCount));
		}

		const auto checkValue = [&](size_t index, int32 raw, bool immediate)
		{
			if (immediate)
				return;
			if (raw >= 0 && uint32(raw) >= script.mSlotCount)
				problems.push_back(std::format("{:04}: slot {} of {}", index, raw, script.mSlotCount));
			if (raw < 0 && size_t(-int64(raw) - 1) >= script.mDefs.size())
				problems.push_back(std::format("{:04}: engine variable {} of {}", index, -int64(raw) - 1, script.mDefs.size()));
		};
		const auto checkJump = [&](size_t index, int64 target)
		{
			if (target < 0 || size_t(target) >= script.mCode.size())
				problems.push_back(std::format("{:04}: jump to {} of {}", index, target, script.mCode.size()));
		};
		for (size_t i = 0; i < script.mCode.size(); ++i)
		{
			const ScriptInstruction& in = script.mCode[i];
			const ScriptOpcode op = opcode(in);
			if (op >= ScriptOpcode::Count)
			{
				problems.push_back(std::format("{:04}: opcode {} (the game skips it)", i, in.mOpcode));
				continue;
			}
			const Usage use = usage(op);
			if (use.a)
				checkValue(i, in.mOperands[0], (in.mFlags & SCRIPT_FLAG_A_IMMEDIATE) != 0);
			if (use.b)
				checkValue(i, in.mOperands[1], (in.mFlags & SCRIPT_FLAG_B_IMMEDIATE) != 0);
			if (use.c)
				checkValue(i, in.mOperands[2], false);
			if (op == ScriptOpcode::JumpIfTrue || op == ScriptOpcode::JumpIfFalse)
				checkJump(i, jumpTarget(i, in.mOperands[1]));
			else if (op == ScriptOpcode::Jump)
				checkJump(i, jumpTarget(i, in.mOperands[0]));
			else if (op == ScriptOpcode::Call || op == ScriptOpcode::CallWait)
			{
				const int32 target = in.mOperands[0];
				if (target >= 0 && size_t(target) >= script.mCode.size())
					problems.push_back(std::format("{:04}: call to {} of {}", i, target, script.mCode.size()));
				if (target < 0 && size_t(-int64(target) - 1) >= script.mFunctions.size())
					problems.push_back(std::format("{:04}: built-in {} of {}", i, -int64(target) - 1, script.mFunctions.size()));
			}
		}
		return problems;
	}

}
