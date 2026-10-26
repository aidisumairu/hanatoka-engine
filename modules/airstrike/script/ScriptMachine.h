/*
*	The AirStrike engine's script virtual machine (`SL_Execute`, `SL_RunEntity`, `SL_CreateThread`; docs/formats/rcsl.md):
*	runs compiled scripts for the entities' events.
*
*	Scripts handle raw 32-bit addresses (entities' script blocks, data slots, engine variables) and store them in float
*	cells, so the machine gives them a memory of its own: ScriptMemory, 4-byte cells at 32-bit addresses. Whatever a
*	script can reach lives there (entity blocks, thread slots, engine variables); the engine reads and writes the same
*	cells.
*
*	  ScriptMachine vm;
*	  vm.defineVariable("p_lives", livesP1, livesP2);		// before loading scripts: names resolve at load
*	  vm.defineFunction("rotatez", [](ScriptMachine& vm) { … });
*	  int script = vm.loadScript(file, "scripts\\tank.scr");
*	  ScriptThread thread = vm.createThread(script);
*	  vm.run(thread, ScriptEvent::Main, entityBlock, player);
*/

#pragma once

#include "airstrike/script/ScriptFile.h"

#include <array>
#include <bit>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>


namespace hanatoka::airstrike
{

	// What makes the original quit ("Script stall detected.", a stack overflow, …); also a bad address
	class ScriptFault : public std::runtime_error
	{
	public:
		using std::runtime_error::runtime_error;
	};

	// Cells of 4 bytes at byte addresses (multiples of 4); 0 is null. Addresses stay far below 0x3f800000 (1.0f as bits),
	// so like the original's they read as tiny floats that truncate to 0.
	class ScriptMemory
	{
	public:
		static constexpr uint32 NULL_GUARD = 0x10000;		// null plus a field offset faults, as in the original

		ScriptMemory()										{ mCells.resize(NULL_GUARD / 4); }

		uint32 allocate(uint32 cells);						// zeroed
		void release(uint32 address, uint32 cells);			// for a later allocate of the same size

		uint32& at(uint32 address);							// throws ScriptFault outside the allocated cells
		float getFloat(uint32 address);
		void setFloat(uint32 address, float value);

	private:
		std::vector<uint32> mCells;							// index = address / 4
		std::unordered_map<uint32, std::vector<uint32>> mFree;	// released addresses by size
	};

	struct ScriptThread
	{
		int mScript = -1;
		uint32 mSlots = 0;									// address of the data slots
		uint32 mSlotCells = 0;
		int32 mIp = 0;										// instruction index
		int32 mStackCount = 0;
		std::array<uint32, SCRIPT_STACK_SIZE> mStack = {};
		float mTimer = 0.0f;								// for latent calls (`timer`, `wait`)
		double mTimer60 = 0.0;								// (Hanatoka's) the timer's time at 60 fps left, 0: none
	};

	// (Hanatoka's) How long `timer seconds; wait` lasts at 60 fps: the original's countdown by 1/60 in whole frames.
	// 0 when it lasts one frame (a per-frame yield, kept per frame at any rate), is over a minute, or isn't a duration
	double scriptTimerAt60(float seconds);

	// A float cell's integer, as the original's _ftol: truncated, the low 32 bits of the 64-bit result (0 for NaN and
	// values beyond 64 bits)
	int32 scriptTruncate(float value);

	class ScriptMachine
	{
	public:
		using Function = std::function<void(ScriptMachine&)>;

	public:
		ScriptMachine();

		// Names resolve when a script is loaded, as `SL_Load` does: define them first
		void defineVariable(std::string_view name, uint32 player1, uint32 player2);
		void defineVariable(std::string_view name, uint32 address)	{ defineVariable(name, address, address); }
		void defineFunction(std::string_view name, Function function);
		bool hasFunction(std::string_view name) const		{ return mFunctionIndex.contains(std::string(name)); }

		// A script's handle; unknown built-ins are listed in warnings() and calls to them do nothing
		int loadScript(ScriptFile file, std::string_view name);
		const ScriptFile& script(int handle) const			{ return mScripts.at(size_t(handle)).mFile; }
		const std::string& scriptName(int handle) const		{ return mScripts.at(size_t(handle)).mName; }
		uint64 stepsRun() const								{ return mStepsRun; }		// instructions executed so far (the dev mode)
		const std::vector<std::string>& warnings() const	{ return mWarnings; }

		ScriptThread createThread(int script);				// slots zeroed, then DATA; at the main entry
		void freeThread(ScriptThread& thread);

		// SL_RunEntity: runs the thread for an event with `self` = the entity's script block and its player (0 or 1).
		// Main resumes where it yielded and restarts at its entry once it ended; the other events run their handler from
		// its entry with s0 … s15 and the instruction pointer saved around it.
		void run(ScriptThread& thread, ScriptEvent event, uint32 self, int player);

		ScriptMemory& memory()								{ return mMemory; }
		void setFrameTime(float seconds)					{ mMemory.setFloat(mFrameTime, seconds); }
		float frameTime()									{ return mMemory.getFloat(mFrameTime); }
		void seedRandom(uint32 seed)						{ mRandom = seed; }
		int random();										// the C runtime's rand(): 0 … 32767

		// The cells of the globals scripts see as engine variables
		uint32 selfCell() const								{ return mSelf; }
		uint32 otherCell() const							{ return mOther; }
		uint32 callbackMessageCell() const					{ return mCallbackMessage; }
		uint32 callbackParameter1Cell() const				{ return mCallbackParameter1; }
		uint32 callbackParameter2Cell() const				{ return mCallbackParameter2; }

		// For the built-ins: arguments are the running thread's slots s0, s1, …
		uint32 self()										{ return mMemory.at(mSelf); }
		int player() const									{ return mPlayer; }
		uint32 argument(int index)							{ return mMemory.at(mArguments + uint32(index) * 4); }
		float argumentFloat(int index)						{ return mMemory.getFloat(mArguments + uint32(index) * 4); }
		uint32 argumentAddress(int index)					{ return mArguments + uint32(index) * 4; }
		std::string_view string(uint32 offset) const;		// the running script's string pool
		void setReturn(float value)							{ mReturn = std::bit_cast<uint32>(value); }
		void setReturnBits(uint32 value)					{ mReturn = value; }
		void setDone(bool done)								{ mDone = done; }

	private:
		struct LoadedScript
		{
			ScriptFile mFile;
			std::string mName;
			std::vector<std::array<uint32, 2>> mVariables;	// per DEFS entry, the cell for player 1 and 2; 0 = unknown
			std::vector<std::string> mVariableNames;
			std::vector<int> mFunctions;					// per FUNC entry, an index into mFunctions; -1 = unknown
		};

		struct Variable
		{
			std::array<uint32, 2> mCells = {};
		};

		int execute();										// SL_Execute: 0 at `end` or a yield, 1 at `ret`
		uint32 operand(const LoadedScript& script, int32 value, bool raw);
		void callFunction(const LoadedScript& script, int32 target);
		[[noreturn]] void fail(std::string_view message);

	private:
		ScriptMemory mMemory;
		std::unordered_map<std::string, Variable> mVariables;
		std::unordered_map<std::string, int> mFunctionIndex;
		std::vector<Function> mFunctions;
		std::vector<LoadedScript> mScripts;
		uint64 mStepsRun = 0;
		std::vector<std::string> mWarnings;

		uint32 mSelf = 0;									// the globals' cells
		uint32 mOther = 0;
		uint32 mCallbackMessage = 0;
		uint32 mCallbackParameter1 = 0;
		uint32 mCallbackParameter2 = 0;
		uint32 mFrameTime = 0;
		uint32 mScratch = 0;								// two cells: copies of immediate a and b

		ScriptThread* mThread = nullptr;					// the running thread
		uint32 mArguments = 0;								// its slots
		int mPlayer = 0;
		uint32 mReturn = 0;
		bool mDone = false;
		uint32 mRandom = 1;
	};

}
