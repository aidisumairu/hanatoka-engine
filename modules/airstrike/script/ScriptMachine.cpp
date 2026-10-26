#include "airstrike/script/ScriptMachine.h"

#include "airstrike/script/ScriptDisassembler.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr uint32 MAX_CELLS = 0x01000000;		// 64 MB of cells; keeps addresses below 1.0f's bits
	}

	double scriptTimerAt60(float seconds)
	{
		if (!(seconds > 0.0f && seconds <= 60.0f))
			return 0.0;
		int frames = 0;
		for (float left = seconds; left > 0.0f; left -= 1.0f / 60.0f)		// (the float steps: 0.1 lasts 7 frames)
			++frames;
		return (frames > 1) ? frames / 60.0 : 0.0;
	}

	uint32 ScriptMemory::allocate(uint32 cells)
	{
		cells = std::max(cells, 1u);
		uint32 address = 0;
		if (auto found = mFree.find(cells); found != mFree.end() && !found->second.empty())
		{
			address = found->second.back();
			found->second.pop_back();
			std::fill_n(mCells.begin() + address / 4, cells, 0u);
			return address;
		}
		if (mCells.size() + cells > MAX_CELLS)
			throw ScriptFault("Script memory exhausted.");
		address = uint32(mCells.size()) * 4;
		mCells.resize(mCells.size() + cells, 0);
		return address;
	}

	void ScriptMemory::release(uint32 address, uint32 cells)
	{
		if (address != 0)
			mFree[std::max(cells, 1u)].push_back(address);
	}

	uint32& ScriptMemory::at(uint32 address)
	{
		if (address < NULL_GUARD || (address & 3) != 0 || address / 4 >= mCells.size())
			throw ScriptFault(std::format("Script access to a bad address (0x{:x}).", address));
		return mCells[address / 4];
	}

	float ScriptMemory::getFloat(uint32 address)
	{
		return std::bit_cast<float>(at(address));
	}

	void ScriptMemory::setFloat(uint32 address, float value)
	{
		at(address) = std::bit_cast<uint32>(value);
	}

	int32 scriptTruncate(float value)
	{
		if (!(std::fabs(value) < 9.2233720368547758e18f))	// NaN, infinities, beyond 64 bits: the "integer indefinite"
			return 0;
		return int32(uint32(uint64(int64(value))));
	}


	ScriptMachine::ScriptMachine()
	{
		mSelf = mMemory.allocate(1);
		mOther = mMemory.allocate(1);
		mCallbackMessage = mMemory.allocate(1);
		mCallbackParameter1 = mMemory.allocate(1);
		mCallbackParameter2 = mMemory.allocate(1);
		mFrameTime = mMemory.allocate(1);
		mScratch = mMemory.allocate(2);
		defineVariable("self", mSelf);
		defineVariable("other", mOther);
		defineVariable("cb_msg", mCallbackMessage);
		defineVariable("cb_parm1", mCallbackParameter1);
		defineVariable("cb_parm2", mCallbackParameter2);
		defineVariable("frametime", mFrameTime);
	}

	void ScriptMachine::defineVariable(std::string_view name, uint32 player1, uint32 player2)
	{
		mVariables[std::string(name)].mCells = { player1, player2 };
	}

	void ScriptMachine::defineFunction(std::string_view name, Function function)
	{
		auto [found, added] = mFunctionIndex.try_emplace(std::string(name), int(mFunctions.size()));
		if (added)
			mFunctions.push_back(std::move(function));
		else
			mFunctions[size_t(found->second)] = std::move(function);
	}

	int ScriptMachine::loadScript(ScriptFile file, std::string_view name)
	{
		for (size_t i = 0; i < mScripts.size(); ++i)		// SL_Load loads a name once
		{
			if (mScripts[i].mName == name)
				return int(i);
		}
		LoadedScript& script = mScripts.emplace_back();
		script.mName = std::string(name);
		for (const std::string& variable : file.mDefs)
		{
			const auto found = mVariables.find(variable);
			script.mVariables.push_back((found != mVariables.end()) ? found->second.mCells : std::array<uint32, 2>{});
			script.mVariableNames.push_back(variable);
		}
		for (const std::string& function : file.mFunctions)
		{
			const auto found = mFunctionIndex.find(function);
			script.mFunctions.push_back((found != mFunctionIndex.end()) ? found->second : -1);
			if (found == mFunctionIndex.end())
				mWarnings.push_back(std::format("SL_GetExternFunc: Built-in function '{}' not supported.", function));
		}
		script.mFile = std::move(file);
		return int(mScripts.size() - 1);
	}

	ScriptThread ScriptMachine::createThread(int handle)
	{
		const ScriptFile& file = script(handle);
		ScriptThread thread;
		thread.mScript = handle;
		thread.mSlotCells = std::max<uint32>(file.mSlotCount, uint32(SCRIPT_ARGUMENT_SLOTS));	// handlers save 16
		thread.mSlots = mMemory.allocate(thread.mSlotCells);
		for (const ScriptDataInit& data : file.mData)
		{
			if (data.mType != 2 && data.mType != 3)
				continue;
			if (data.mSlot < 0 || uint32(data.mSlot) >= thread.mSlotCells)
				throw ScriptFault(std::format("Script '{}': data for slot {} out of range.", mScripts[size_t(handle)].mName, data.mSlot));
			mMemory.at(thread.mSlots + uint32(data.mSlot) * 4) = (data.mType == 2) ? data.mValue : thread.mSlots + data.mValue * 4;
		}
		thread.mIp = file.mEntries[size_t(ScriptEvent::Main)];
		return thread;
	}

	void ScriptMachine::freeThread(ScriptThread& thread)
	{
		mMemory.release(thread.mSlots, thread.mSlotCells);
		thread = {};
	}

	int ScriptMachine::random()
	{
		mRandom = mRandom * 214013u + 2531011u;
		return int((mRandom >> 16) & 0x7fff);
	}

	std::string_view ScriptMachine::string(uint32 offset) const
	{
		const std::vector<uint8>& strings = mScripts[size_t(mThread->mScript)].mFile.mStrings;
		if (offset >= strings.size())
			return {};
		const char* start = reinterpret_cast<const char*>(strings.data()) + offset;
		return std::string_view(start, strnlen(start, strings.size() - offset));
	}

	void ScriptMachine::run(ScriptThread& thread, ScriptEvent event, uint32 self, int player)
	{
		ScriptThread* const savedThread = mThread;
		const uint32 savedArguments = mArguments;
		const uint32 savedSelf = mMemory.at(mSelf);
		const int savedPlayer = mPlayer;
		mThread = &thread;
		mArguments = thread.mSlots;
		mMemory.at(mSelf) = self;
		mPlayer = player;

		const ScriptFile& file = script(thread.mScript);
		const int32 entry = file.mEntries[size_t(event)];
		if (entry >= 0 && event == ScriptEvent::Main)
		{
			execute();
			const auto& code = script(thread.mScript).mCode;
			if (size_t(thread.mIp) < code.size()
				&& (code[size_t(thread.mIp)].mOpcode == uint8(ScriptOpcode::End) || code[size_t(thread.mIp)].mOpcode == uint8(ScriptOpcode::Return)))
				thread.mIp = entry;
		}
		else if (entry >= 0)
		{
			std::array<uint32, SCRIPT_ARGUMENT_SLOTS> saved;
			for (size_t i = 0; i < saved.size(); ++i)
				saved[i] = mMemory.at(thread.mSlots + uint32(i) * 4);
			const int32 ip = thread.mIp;
			thread.mIp = entry;
			execute();
			thread.mIp = ip;
			for (size_t i = 0; i < saved.size(); ++i)
				mMemory.at(thread.mSlots + uint32(i) * 4) = saved[i];
		}

		mThread = savedThread;
		mArguments = savedArguments;
		mMemory.at(mSelf) = savedSelf;
		mPlayer = savedPlayer;
	}

	void ScriptMachine::fail(std::string_view message)
	{
		throw ScriptFault(std::format("Script '{}': {}", mScripts[size_t(mThread->mScript)].mName, message));
	}

	uint32 ScriptMachine::operand(const LoadedScript& script, int32 value, bool raw)
	{
		if (value >= 0 || raw)
			return mArguments + uint32(value) * 4;
		const size_t index = size_t(-1 - value);
		if (index >= script.mVariables.size())
			fail("engine variable out of range.");
		const uint32 cell = script.mVariables[index][size_t(mPlayer & 1)];
		if (cell == 0)
			fail(std::format("engine variable '{}' not supported.", script.mVariableNames[index]));
		return cell;
	}

	void ScriptMachine::callFunction(const LoadedScript& script, int32 target)
	{
		const size_t index = size_t(-1 - target);
		if (index >= script.mFunctions.size())
			fail("built-in function out of range.");
		if (script.mFunctions[index] >= 0)
			mFunctions[size_t(script.mFunctions[index])](*this);
	}

	int ScriptMachine::execute()
	{
		ScriptThread& thread = *mThread;
		for (int steps = SCRIPT_STEP_LIMIT; ; )
		{
			const LoadedScript& script = mScripts[size_t(thread.mScript)];
			const std::vector<ScriptInstruction>& code = script.mFile.mCode;
			if (thread.mIp < 0 || size_t(thread.mIp) >= code.size())
				fail("instruction pointer outside the code.");
			const ScriptInstruction instruction = code[size_t(thread.mIp)];
			const uint8 flags = instruction.mFlags;
			const int32 a = instruction.mOperands[0];
			const int32 b = instruction.mOperands[1];
			const int32 c = instruction.mOperands[2];
			--steps;
			++mStepsRun;

			auto cellA = [&]
			{
				uint32 cell = mScratch;
				if (flags & SCRIPT_FLAG_A_IMMEDIATE)
					mMemory.at(cell) = uint32(a);
				else
					cell = operand(script, a, false);
				return (flags & SCRIPT_FLAG_A_POINTER) ? mMemory.at(cell) : cell;
			};
			auto cellB = [&]
			{
				uint32 cell = mScratch + 4;
				if (flags & SCRIPT_FLAG_B_IMMEDIATE)
					mMemory.at(cell) = uint32(b);
				else
					cell = operand(script, b, false);
				return (flags & SCRIPT_FLAG_B_POINTER) ? mMemory.at(cell) : cell;
			};
			auto cellC = [&]
			{
				const uint32 cell = operand(script, c, false);
				return (flags & SCRIPT_FLAG_C_POINTER) ? mMemory.at(cell) : cell;
			};
			auto valueA = [&] { return mMemory.getFloat(cellA()); };
			auto valueB = [&] { return mMemory.getFloat(cellB()); };
			auto setC = [&](float value) { mMemory.setFloat(cellC(), value); };
			auto setFlag = [&](bool value) { setC(value ? 1.0f : 0.0f); };

			switch (ScriptOpcode(instruction.mOpcode))
			{
			case ScriptOpcode::End:				return 0;
			case ScriptOpcode::Mul:				setC(valueA() * valueB()); break;
			case ScriptOpcode::Div:				setC(valueA() / valueB()); break;
			case ScriptOpcode::Add:				setC(valueA() + valueB()); break;
			case ScriptOpcode::Sub:				setC(valueA() - valueB()); break;
			case ScriptOpcode::And:				setC(float(scriptTruncate(valueA()) & scriptTruncate(valueB()))); break;
			case ScriptOpcode::Or:				setC(float(scriptTruncate(valueA()) | scriptTruncate(valueB()))); break;
			case ScriptOpcode::LogicalOr:		setFlag(scriptTruncate(valueA()) != 0 || scriptTruncate(valueB()) != 0); break;
			case ScriptOpcode::LogicalAnd:		setFlag(scriptTruncate(valueA()) != 0 && scriptTruncate(valueB()) != 0); break;
			case ScriptOpcode::Equal:			setFlag(scriptTruncate(valueA()) == scriptTruncate(valueB())); break;
			case ScriptOpcode::NotEqual:		setFlag(scriptTruncate(valueA()) != scriptTruncate(valueB())); break;
			case ScriptOpcode::Greater:			setFlag(valueA() > valueB()); break;
			case ScriptOpcode::Less:			setFlag(valueA() < valueB()); break;
			case ScriptOpcode::GreaterEqual:	setFlag(valueA() >= valueB()); break;
			case ScriptOpcode::LessEqual:		setFlag(valueA() <= valueB()); break;
			case ScriptOpcode::Not:				setFlag(scriptTruncate(valueA()) == 0); break;
			case ScriptOpcode::Negate:			mMemory.at(cellC()) = mMemory.at(cellA()) ^ 0x80000000u; break;	// fchs
			case ScriptOpcode::Move:			{ const uint32 value = mMemory.at(cellB()); mMemory.at(cellA()) = value; break; }
			case ScriptOpcode::Index:			{ const uint32 base = mMemory.at(cellA()); mMemory.at(cellC()) = base + uint32(b) * 4; break; }
			case ScriptOpcode::Push:
				thread.mStack[size_t(thread.mStackCount)] = mMemory.at(cellA());
				if (++thread.mStackCount >= int32(SCRIPT_STACK_SIZE))
					fail("Thread stack overflow.");
				break;
			case ScriptOpcode::Pop:
				if (--thread.mStackCount < 0)
					fail("Thread stack underflow.");
				mMemory.at(cellB()) = thread.mStack[size_t(thread.mStackCount)];
				break;
			case ScriptOpcode::Alloc:			// shortcut: unused in the data; never freed, as the original's malloc
				mMemory.at(cellC()) = mMemory.allocate((uint32(a) + 3) / 4);
				break;
			case ScriptOpcode::Return:			mReturn = mMemory.at(cellA()); return 1;
			case ScriptOpcode::JumpIfTrue:
			{
				const float value = valueA();
				if (value != 0.0f || std::isnan(value))
				{
					thread.mIp += b;
					goto next;
				}
				break;
			}
			case ScriptOpcode::JumpIfFalse:
				if (valueA() == 0.0f)
				{
					thread.mIp += b;
					goto next;
				}
				break;
			case ScriptOpcode::Jump:			thread.mIp += a; goto next;
			case ScriptOpcode::Call:
			{
				const int32 ip = thread.mIp;
				if (a < 0)
					callFunction(script, a);
				else
				{
					thread.mIp = a;
					execute();
				}
				thread.mIp = ip;
				mMemory.at(cellB()) = mReturn;
				break;
			}
			case ScriptOpcode::CallWait:
			{
				const int32 ip = thread.mIp;
				mDone = false;
				if (a < 0)
					callFunction(script, a);
				else
				{
					thread.mIp = a;
					mDone = execute() != 0;
					thread.mIp = ip;
				}
				if (!mDone)
				{
					if (thread.mTimer == 0.0f)
						return 0;
					thread.mTimer -= frameTime();
					// (Hanatoka's: at any frame rate the wait ends on the frame nearest its 60 fps length, as the
					// originals ran: else a 0.1 s fire delay is 116.7 ms at 60 fps but 100 ms at 240)
					if (thread.mTimer60 > 0.0)
					{
						thread.mTimer60 -= frameTime();
						if (thread.mTimer60 > frameTime() * 0.5 - 1e-6)		// (a tie waits, as the original's ≤ 0)
							return 0;
					}
					else if (!(thread.mTimer <= 0.0f))
						return 0;
				}
				++thread.mIp;
				thread.mTimer = 0.0f;
				thread.mTimer60 = 0.0;
				mMemory.at(cellB()) = mReturn;
				return 0;
			}
			case ScriptOpcode::SetTimer:
				thread.mTimer = valueA();
				thread.mTimer60 = scriptTimerAt60(thread.mTimer);
				break;
			default:							break;		// 22, 23 and unknown opcodes do nothing
			}
			++thread.mIp;
		next:
			if (steps <= 0)
				fail("Script stall detected.");
		}
	}

}
