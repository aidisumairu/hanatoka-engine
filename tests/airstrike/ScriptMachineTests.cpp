/*
*	The script virtual machine: operands, arithmetic, truncated comparisons, jumps, the stack, script functions, latent
*	calls and the timer, the events' saved slots, engine variables per player, the faults; the maths built-ins.
*/

#include "framework/Test.h"
#include "airstrike/script/ScriptBuiltins.h"
#include "airstrike/script/ScriptDisassembler.h"
#include "airstrike/script/ScriptMachine.h"

#include <bit>
#include <cmath>


using namespace hanatoka::airstrike;

namespace
{
	using Op = ScriptOpcode;

	constexpr uint8 IA = SCRIPT_FLAG_A_IMMEDIATE;
	constexpr uint8 PA = SCRIPT_FLAG_A_POINTER;
	constexpr uint8 IB = SCRIPT_FLAG_B_IMMEDIATE;

	int32 imm(float value)								{ return std::bit_cast<int32>(value); }

	ScriptInstruction ins(Op op, uint8 flags = 0, int32 a = 0, int32 b = 0, int32 c = 0)
	{
		return { uint8(op), flags, { a, b, c } };
	}

	ScriptFile makeScript(std::vector<ScriptInstruction> code, int32 main = 0, uint32 slots = 20)
	{
		ScriptFile file;
		file.mVersion = RCSL_VERSION;
		file.mSlotCount = slots;
		file.mEntries[size_t(ScriptEvent::Main)] = main;
		file.mCode = std::move(code);
		return file;
	}

	float slot(ScriptMachine& vm, const ScriptThread& thread, int index)
	{
		return vm.memory().getFloat(thread.mSlots + uint32(index) * 4);
	}

	struct Fixture
	{
		ScriptMachine vm;
		uint32 block = vm.memory().allocate(16);		// an entity's script block

		ScriptThread start(ScriptFile file)
		{
			return vm.createThread(vm.loadScript(std::move(file), "test.scr"));
		}
		void main(ScriptThread& thread)					{ vm.run(thread, ScriptEvent::Main, block, 0); }
	};
}

HANATOKA_TEST(script_machine_arithmetic_and_restart)
{
	Fixture f;
	ScriptThread thread = f.start(makeScript({
		ins(Op::Move, IB, 0, imm(3.0f)),				// s0 = 3
		ins(Op::Move, IB, 1, imm(4.0f)),				// s1 = 4
		ins(Op::Add, 0, 0, 1, 2),						// s2 = s0 + s1
		ins(Op::Sub, IA, imm(10.0f), 2, 3),				// s3 = 10 - s2
		ins(Op::Div, 0, 2, 1, 4),						// s4 = s2 / s1
		ins(Op::Equal, IA | IB, imm(2.7f), imm(2.2f), 5),	// truncated: 2 == 2
		ins(Op::Less, IA | IB, imm(2.7f), imm(2.2f), 6),
		ins(Op::Negate, 0, 1, 0, 7),
		ins(Op::End) }));
	f.main(thread);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 2), 7.0f);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 3), 3.0f);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 4), 1.75f);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 5), 1.0f);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 6), 0.0f);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 7), -4.0f);
	HANATOKA_CHECK_EQUAL(thread.mIp, 0);				// main restarts at its entry after `end`
}

HANATOKA_TEST(script_machine_jumps_loop)
{
	Fixture f;
	ScriptThread thread = f.start(makeScript({
		ins(Op::Move, IB, 0, imm(5.0f)),				// 0  s0 = 5
		ins(Op::JumpIfFalse, 0, 0, 4),					// 1  if !s0 goto 5
		ins(Op::Sub, IB, 0, imm(1.0f), 0),				// 2  s0 = s0 - 1
		ins(Op::Add, IB, 1, imm(2.0f), 1),				// 3  s1 = s1 + 2
		ins(Op::Jump, 0, -3),							// 4  goto 1
		ins(Op::End) }));								// 5
	f.main(thread);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 0), 0.0f);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 1), 10.0f);
}

HANATOKA_TEST(script_machine_index_and_pointers_reach_the_entity)
{
	Fixture f;
	ScriptFile file = makeScript({
		ins(Op::Index, 0, -1, 5, 1),					// s1 = index(self, 5)
		ins(Op::Move, PA | IB, 1, imm(9.0f)),			// *s1 = 9
		ins(Op::Index, 0, 1, 2, 2),						// s2 = index(s1, 2)
		ins(Op::Move, PA | IB, 2, imm(4.0f)),			// *s2 = 4
		ins(Op::End) });
	file.mDefs = { "self" };
	ScriptThread thread = f.start(std::move(file));
	f.main(thread);
	HANATOKA_CHECK_EQUAL(f.vm.memory().getFloat(f.block + 5 * 4), 9.0f);
	HANATOKA_CHECK_EQUAL(f.vm.memory().getFloat(f.block + 7 * 4), 4.0f);
	HANATOKA_CHECK_EQUAL(f.vm.memory().at(f.vm.selfCell()), 0u);	// self is put back after the run
}

HANATOKA_TEST(script_machine_engine_variables_per_player)
{
	Fixture f;
	const uint32 lives = f.vm.memory().allocate(2);
	f.vm.defineVariable("p_lives", lives, lives + 4);
	ScriptFile file = makeScript({ ins(Op::Move, IB, -1, imm(3.0f)), ins(Op::End) });
	file.mDefs = { "p_lives" };
	ScriptThread thread = f.start(std::move(file));
	f.vm.run(thread, ScriptEvent::Main, f.block, 1);
	HANATOKA_CHECK_EQUAL(f.vm.memory().getFloat(lives), 0.0f);
	HANATOKA_CHECK_EQUAL(f.vm.memory().getFloat(lives + 4), 3.0f);

	ScriptFile unknown = makeScript({ ins(Op::Move, IB, -1, imm(3.0f)), ins(Op::End) });
	unknown.mDefs = { "l_nothing" };
	ScriptThread bad = f.vm.createThread(f.vm.loadScript(std::move(unknown), "bad.scr"));
	HANATOKA_CHECK_THROWS(f.vm.run(bad, ScriptEvent::Main, f.block, 0));
}

HANATOKA_TEST(script_machine_script_functions_and_stack)
{
	Fixture f;
	ScriptThread thread = f.start(makeScript({
		ins(Op::Move, IB, 0, imm(8.0f)),				// 0  s0 = 8
		ins(Op::Push, 0, 0),							// 1  push s0
		ins(Op::Call, 0, 6, 1),							// 2  s1 = call 6
		ins(Op::Pop, 0, 0, 2),							// 3  s2 = pop
		ins(Op::End),									// 4
		ins(Op::End),									// 5
		ins(Op::Return, IA, imm(42.0f)) }));			// 6  return 42
	f.main(thread);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 1), 42.0f);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 2), 8.0f);
	HANATOKA_CHECK_EQUAL(thread.mStackCount, 0);

	ScriptThread underflow = f.vm.createThread(f.vm.loadScript(makeScript({ ins(Op::Pop, 0, 0, 0) }), "pop.scr"));
	HANATOKA_CHECK_THROWS(f.vm.run(underflow, ScriptEvent::Main, f.block, 0));
	ScriptThread stall = f.vm.createThread(f.vm.loadScript(makeScript({ ins(Op::Jump, 0, 0) }), "stall.scr"));
	HANATOKA_CHECK_THROWS(f.vm.run(stall, ScriptEvent::Main, f.block, 0));
}

HANATOKA_TEST(script_machine_latent_wait_with_timer)
{
	Fixture f;
	defineMathBuiltins(f.vm);
	f.vm.setFrameTime(0.2f);
	ScriptFile file = makeScript({
		ins(Op::SetTimer, IA, imm(0.5f)),				// 0  timer 0.5
		ins(Op::CallWait, 0, -1, 1),					// 1  wait sleep
		ins(Op::Move, IB, 0, imm(1.0f)),				// 2  s0 = 1
		ins(Op::End) });
	file.mFunctions = { "sleep" };
	ScriptThread thread = f.start(std::move(file));
	f.main(thread);										// 0.3 left
	HANATOKA_CHECK_EQUAL(thread.mIp, 1);
	f.main(thread);										// 0.1 left
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 0), 0.0f);
	f.main(thread);										// done: past the wait, the run ends there
	HANATOKA_CHECK_EQUAL(thread.mIp, 2);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 0), 0.0f);
	f.main(thread);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 0), 1.0f);
	HANATOKA_CHECK_EQUAL(thread.mIp, 0);
}

HANATOKA_TEST(script_machine_wait_lasts_its_60_fps_length)
{
	// timer 0.1 lasts 7 frames at 60 fps (the float steps), so 28 at 240; a one-frame timer stays one frame
	HANATOKA_CHECK_EQUAL(scriptTimerAt60(0.1f), 7 / 60.0);
	HANATOKA_CHECK_EQUAL(scriptTimerAt60(0.01f), 0.0);
	HANATOKA_CHECK_EQUAL(scriptTimerAt60(0.0f), 0.0);
	const auto framesWaited = [](float timer, float frameTime)
	{
		Fixture f;
		defineMathBuiltins(f.vm);
		f.vm.setFrameTime(frameTime);
		ScriptFile file = makeScript({
			ins(Op::SetTimer, IA, imm(timer)),			// 0  timer
			ins(Op::CallWait, 0, -1, 1),				// 1  wait sleep
			ins(Op::End) });
		file.mFunctions = { "sleep" };
		ScriptThread thread = f.start(std::move(file));
		int frames = 0;
		do
		{
			f.main(thread);
			++frames;
		} while (thread.mIp == 1 && frames < 1000);
		return frames;
	};
	HANATOKA_CHECK_EQUAL(framesWaited(0.1f, 1.0f / 60.0f), 7);
	HANATOKA_CHECK_EQUAL(framesWaited(0.1f, 1.0f / 240.0f), 28);
	HANATOKA_CHECK_EQUAL(framesWaited(0.1f, 1.0f / 144.0f), 17);		// 118.1 ms, the frame nearest 116.7
	HANATOKA_CHECK_EQUAL(framesWaited(0.01f, 1.0f / 240.0f), 3);		// the original's countdown
}

HANATOKA_TEST(script_machine_handlers_save_slots_and_place)
{
	Fixture f;
	ScriptFile file = makeScript({
		ins(Op::SetTimer, IA, imm(1.0f)),				// 0  main: timer 1
		ins(Op::CallWait, 0, -1, 1),					// 1  wait sleep (yields)
		ins(Op::End),									// 2
		ins(Op::Move, IB, 0, imm(5.0f)),				// 3  spawn: s0 = 5
		ins(Op::Move, IB, 16, imm(6.0f)),				// 4  s16 = 6
		ins(Op::End) });
	file.mFunctions = { "sleep" };
	file.mEntries[size_t(ScriptEvent::Spawn)] = 3;
	ScriptThread thread = f.start(std::move(file));
	HANATOKA_CHECK_EQUAL(f.vm.warnings().size(), size_t(1));	// sleep isn't defined: "not supported"
	f.vm.setFrameTime(0.1f);
	f.main(thread);
	HANATOKA_CHECK_EQUAL(thread.mIp, 1);
	f.vm.run(thread, ScriptEvent::Spawn, f.block, 0);
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 0), 0.0f);		// s0 … s15 put back
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 16), 6.0f);
	HANATOKA_CHECK_EQUAL(thread.mIp, 1);					// main resumes where it yielded
	f.vm.run(thread, ScriptEvent::Touch, f.block, 0);		// no handler: nothing
	HANATOKA_CHECK_EQUAL(thread.mIp, 1);
}

HANATOKA_TEST(script_machine_data_initialisers)
{
	Fixture f;
	ScriptFile file = makeScript({ ins(Op::End) });
	file.mData = { { 2, 1, std::bit_cast<uint32>(2.5f) }, { 3, 2, 5 } };
	ScriptThread thread = f.start(std::move(file));
	HANATOKA_CHECK_EQUAL(slot(f.vm, thread, 1), 2.5f);
	HANATOKA_CHECK_EQUAL(f.vm.memory().at(thread.mSlots + 8), thread.mSlots + 5 * 4);
}

HANATOKA_TEST(script_truncate_as_ftol)
{
	HANATOKA_CHECK_EQUAL(scriptTruncate(2.9f), 2);
	HANATOKA_CHECK_EQUAL(scriptTruncate(-2.9f), -2);
	HANATOKA_CHECK_EQUAL(scriptTruncate(3.0e9f), int32(uint32(3000000000u)));
	HANATOKA_CHECK_EQUAL(scriptTruncate(std::nanf("")), 0);
	HANATOKA_CHECK_EQUAL(scriptTruncate(std::bit_cast<float>(0x004c2278u)), 0);	// an address reads as 0
}

HANATOKA_TEST(script_math_builtins)
{
	ScriptMachine vm;
	defineMathBuiltins(vm);
	ScriptFile file = makeScript({ ins(Op::End) });
	ScriptThread thread = vm.createThread(vm.loadScript(std::move(file), "m.scr"));
	const uint32 v = vm.memory().allocate(3);
	const uint32 out = vm.memory().allocate(3);
	auto call = [&](const char* name, std::vector<uint32> arguments)
	{
		ScriptFile caller = makeScript({ ins(Op::Call, 0, -1, 19), ins(Op::End) });
		caller.mFunctions = { name };
		ScriptThread t = vm.createThread(vm.loadScript(std::move(caller), std::string(name) + ".scr"));
		for (size_t i = 0; i < arguments.size(); ++i)
			vm.memory().at(t.mSlots + uint32(i) * 4) = arguments[i];
		vm.run(t, ScriptEvent::Main, 0, 0);
		return slot(vm, t, 19);
	};
	auto f = [](float value) { return std::bit_cast<uint32>(value); };

	HANATOKA_CHECK_EQUAL(call("min", { f(3.0f), f(2.0f) }), 2.0f);
	HANATOKA_CHECK_EQUAL(call("max", { f(3.0f), f(2.0f) }), 3.0f);
	HANATOKA_CHECK_EQUAL(call("lerp", { f(0.25f), f(2.0f), f(6.0f) }), 3.0f);
	HANATOKA_CHECK_EQUAL(call("floor2", { f(7.5f), f(2.0f) }), 6.0f);
	HANATOKA_CHECK_EQUAL(call("SetFlag", { f(4.0f), f(1.0f) }), 5.0f);
	HANATOKA_CHECK_EQUAL(call("ClearFlag", { f(5.0f), f(1.0f) }), 4.0f);
	HANATOKA_CHECK(std::fabs(call("sin", { f(90.0f) }) - 1.0f) < 1e-6f);
	HANATOKA_CHECK(std::fabs(call("atan2", { f(1.0f), f(1.0f) }) - 45.0f) < 1e-4f);

	vm.memory().setFloat(v, 3.0f); vm.memory().setFloat(v + 4, 4.0f); vm.memory().setFloat(v + 8, 0.0f);
	HANATOKA_CHECK_EQUAL(call("vec_length", { v }), 5.0f);
	call("vec_setlen", { v, f(10.0f) });
	HANATOKA_CHECK_EQUAL(vm.memory().getFloat(v), 6.0f);
	HANATOKA_CHECK_EQUAL(vm.memory().getFloat(v + 4), 8.0f);
	HANATOKA_CHECK_EQUAL(call("vec_toyaw", { v }) + 90.0f > 53.0f, true);
	vm.memory().setFloat(v, 0.0f);
	HANATOKA_CHECK_EQUAL(call("vec_toyaw", { v }), -90.0f);			// x = 0: -90 even for y > 0
	call("vec_toangles", { v, out });
	HANATOKA_CHECK(std::fabs(vm.memory().getFloat(out + 8)) < 1e-4f);	// straight along +y: yaw 90 - 90

	vm.seedRandom(1);										// the C runtime's rand() after srand(1)
	HANATOKA_CHECK_EQUAL(vm.random(), 41);
	HANATOKA_CHECK_EQUAL(vm.random(), 18467);
	HANATOKA_CHECK_EQUAL(vm.random(), 6334);
	(void)thread;
}
