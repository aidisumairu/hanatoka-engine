/*
*	The AirStrike engine's compiled scripts (`scripts\*.scr`, magic `RCSL`, version 0x10; `SL_Load`; docs/formats/rcsl.md):
*	a header of counts and five entry points, then tagged sections (CASH, DEFS, FUNC, DATA, STRG, CODE). The language
*	itself (SL) never ships; the code is bytecode for the engine's virtual machine (`SL_Execute`), the same in both
*	engine branches.
*
*	  ScriptFile script;
*	  std::string error;
*	  if (!loadScript(files, "scripts\\tanks\\tank.scr", script, error))
*	      report(error);
*/

#pragma once

#include "hanatoka/core/Types.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem;

	inline constexpr uint32 RCSL_MAGIC = 0x4c534352;		// "RCSL"
	inline constexpr uint32 RCSL_VERSION = 0x10;
	inline constexpr size_t RCSL_HEADER_SIZE = 0x38;
	inline constexpr size_t SCRIPT_INSTRUCTION_SIZE = 14;
	inline constexpr size_t SCRIPT_STACK_SIZE = 0x200;		// thread stack entries
	inline constexpr int SCRIPT_STEP_LIMIT = 10000;			// instructions per run before "Script stall detected."
	inline constexpr size_t SCRIPT_ARGUMENT_SLOTS = 16;		// saved around an event handler

	// The entry points the engine calls (a code index, -1 for none)
	enum class ScriptEvent
	{
		Spawn,										// the entity is activated
		Main,										// every frame; restarts when it ends or returns
		Damage,										// after the entity lost health
		Touch,										// collision; `other` is the other entity
		Callback,									// another script's callback(); cb_msg, cb_parm1, cb_parm2
		Count
	};

	// An instruction: opcode, flags, three operands (see docs/formats/rcsl.md for the addressing)
	struct ScriptInstruction
	{
		uint8 mOpcode = 0;
		uint8 mFlags = 0;
		std::array<int32, 3> mOperands = {};		// a, b, c: raw (a slot index, an engine variable as -1 - index, an
													// immediate float's bits, a code offset or index)
	};

	enum class ScriptCacheType : uint8
	{
		Object = 0,									// an object definition name (resolved to its number)
		Model = 1,
		Texture = 2,
		Sound = 3
	};

	// A resource the engine looks up when the script is loaded (CASH)
	struct ScriptCacheEntry
	{
		uint8 mType = 0;							// ScriptCacheType; other values are ignored
		std::string mName;
	};

	// A data slot's initial value (DATA)
	struct ScriptDataInit
	{
		int16 mType = 0;							// 2: the value's bits; 3: the address of slot `mValue`; others ignored
		int16 mSlot = 0;
		uint32 mValue = 0;
	};

	struct ScriptFile
	{
		uint32 mVersion = 0;
		uint32 mSlotCount = 0;						// the thread's data area, 4-byte slots
		std::array<int32, size_t(ScriptEvent::Count)> mEntries = { -1, -1, -1, -1, -1 };
		std::vector<ScriptCacheEntry> mCache;
		std::vector<std::string> mDefs;				// engine variables, by name (operand -1 - i)
		std::vector<std::string> mFunctions;		// built-in functions, by name (call target -1 - i)
		std::vector<ScriptDataInit> mData;
		std::vector<uint8> mStrings;				// STRG, as stored
		std::vector<ScriptInstruction> mCode;
		std::vector<std::string> mUnknownSections;	// tags the loader skips
	};

	// False with `error` for a file the game rejects ("File header corrupted.") or that ends inside a section;
	// `warnings` for counts that disagree with their section's size
	bool parseScript(std::string_view fileName, const std::vector<uint8>& data, ScriptFile& script, std::string& error,
		std::vector<std::string>* warnings = nullptr);

	bool loadScript(FileSystem& files, std::string_view path, ScriptFile& script, std::string& error,
		std::vector<std::string>* warnings = nullptr);

}
