/*
*	Compiled scripts (RCSL): the header and sections, counts over section sizes, unknown sections, the listing, the checks.
*/

#include "framework/Test.h"
#include "airstrike/script/ScriptDisassembler.h"
#include "airstrike/script/ScriptFile.h"

#include <cstring>


using namespace hanatoka::airstrike;

namespace
{
	class ScriptBuilder
	{
	public:
		void u8(uint8 value)				{ mBytes.push_back(value); }
		void u16(uint16 value)				{ u8(uint8(value)); u8(uint8(value >> 8)); }
		void u32(uint32 value)				{ u16(uint16(value)); u16(uint16(value >> 16)); }
		void f32(float value)				{ uint32 bits; std::memcpy(&bits, &value, 4); u32(bits); }
		void tag(const char* name)			{ for (int i = 0; i < 4; ++i) u8(uint8(name[i])); }
		void name(std::string_view text)	{ u8(uint8(text.size() + 1)); for (char c : text) u8(uint8(c)); u8(0); }

		void instruction(uint8 op, uint8 flags, uint32 a, uint32 b, uint32 c)
		{
			u8(op); u8(flags); u32(a); u32(b); u32(c);
		}

		std::vector<uint8> mBytes;
	};

	// A turret: spawn sets a speed, main turns and waits; one cached object, one string
	std::vector<uint8> makeScript()
	{
		ScriptBuilder s;
		s.tag("RCSL"); s.u32(0x10);
		s.u32(1);			// cache
		s.u32(1);			// defs
		s.u32(2);			// functions
		s.u32(2);			// data
		s.u32(4);			// slots
		s.u32(4);			// strings
		s.u32(7);			// code
		s.u32(0);			// spawn
		s.u32(2);			// main
		s.u32(0xffffffff); s.u32(0xffffffff); s.u32(0xffffffff);

		s.tag("CASH"); s.u32(1 + 1 + 6); s.u8(0); s.name("shell");
		s.tag("DEFS"); s.u32(1 + 5); s.name("self");
		s.tag("FUNC"); s.u32(1 + 8 + 1 + 6); s.name("rotatez"); s.name("sleep");
		s.tag("XTRA"); s.u32(3); s.u8(1); s.u8(2); s.u8(3);			// unknown: skipped
		s.tag("DATA"); s.u32(16);
		s.u16(2); s.u16(1); s.f32(90.0f);
		s.u16(3); s.u16(3); s.u32(1);
		s.tag("STRG"); s.u32(4); s.u8('h'); s.u8('i'); s.u8(0); s.u8(0);
		s.tag("CODE"); s.u32(7 * 14);
		s.instruction(17, 0x10, 0, 0x42c80000, 0);					// 0  s0 = 100
		s.instruction(0, 0, 0, 0, 0);								// 1  end
		s.instruction(1, 0x10, 1, 0x40000000, 0);					// 2  s0 = s1 * 2
		s.instruction(28, 0, 0xffffffff, 2, 0);						// 3  s2 = call rotatez
		s.instruction(30, 0x01, 0x3f000000, 0, 0);					// 4  timer = 0.5
		s.instruction(29, 0, 0xfffffffe, 2, 0);						// 5  s2 = wait sleep
		s.instruction(27, 0, 0xfffffffd, 0, 0);						// 6  goto 3
		return s.mBytes;
	}
}


HANATOKA_TEST(Script_Read)
{
	ScriptFile script;
	std::string error;
	std::vector<std::string> warnings;
	HANATOKA_CHECK(parseScript("t.scr", makeScript(), script, error, &warnings));
	HANATOKA_CHECK(warnings.empty());
	HANATOKA_CHECK(script.mVersion == 0x10 && script.mSlotCount == 4);
	HANATOKA_CHECK(script.mEntries[size_t(ScriptEvent::Spawn)] == 0 && script.mEntries[size_t(ScriptEvent::Main)] == 2);
	HANATOKA_CHECK_EQUAL(script.mEntries[size_t(ScriptEvent::Callback)], -1);
	HANATOKA_CHECK(script.mCache.size() == 1 && script.mCache[0].mName == "shell" && script.mCache[0].mType == 0);
	HANATOKA_CHECK(script.mDefs.size() == 1 && script.mDefs[0] == "self");
	HANATOKA_CHECK(script.mFunctions.size() == 2 && script.mFunctions[1] == "sleep");
	HANATOKA_CHECK(script.mUnknownSections.size() == 1 && script.mUnknownSections[0] == "XTRA");
	HANATOKA_CHECK(script.mData.size() == 2 && script.mData[1].mType == 3 && script.mData[1].mValue == 1);
	HANATOKA_CHECK_EQUAL(script.mStrings.size(), size_t(4));
	HANATOKA_CHECK_EQUAL(script.mCode.size(), size_t(7));
	HANATOKA_CHECK(script.mCode[3].mOpcode == 28 && script.mCode[3].mOperands[0] == -1);
}

HANATOKA_TEST(Script_Listing)
{
	ScriptFile script;
	std::string error;
	HANATOKA_CHECK(parseScript("t.scr", makeScript(), script, error));
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 0), "s0 = 100");
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 2), "s0 = s1 * 2");
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 3), "s2 = call rotatez");
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 4), "timer = 0.5");
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 5), "s2 = wait sleep");
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 6), "goto L_0003");

	const std::vector<std::string> lines = disassembleScript(script);
	const auto has = [&](std::string_view text) { return std::find(lines.begin(), lines.end(), text) != lines.end(); };
	HANATOKA_CHECK(has("entry main      L_0002"));
	HANATOKA_CHECK(has("main:"));
	HANATOKA_CHECK(has("L_0003:"));
	HANATOKA_CHECK(has("data  s1 = 90 (0x42b40000)"));
	HANATOKA_CHECK(has("data  s3 = address of s1"));
	HANATOKA_CHECK(has("strg  0     \"hi\""));
	HANATOKA_CHECK(has("  0006  jmp   goto L_0003"));

	// Engine variables and pointers
	script.mCode[0] = { 17, 0x22, { -1, 1, 0 } };
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 0), "*self = *s1");
	script.mCode[0] = { 18, 0, { 2, 3, 1 } };
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 0), "s1 = index(s2, 3)");
	script.mCode[0] = { 26, 0x02, { 0, 4, 0 } };
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 0), "if !*s0 goto L_0004");

	// Raw integers in immediates (denormal float bits): string offsets show their string
	script.mStrings = { 'h', 'i', 0, 'y', 'o', 0 };
	script.mCode[0] = { 17, 0x10, { 0, 3, 0 } };
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 0), "s0 = #3 \"yo\"");
	script.mCode[0] = { 17, 0x10, { 0, 1, 0 } };
	HANATOKA_CHECK_EQUAL(disassembleInstruction(script, 0), "s0 = #1");
}

HANATOKA_TEST(Script_Checks)
{
	ScriptFile script;
	std::string error;
	HANATOKA_CHECK(parseScript("t.scr", makeScript(), script, error));
	HANATOKA_CHECK(checkScript(script, EngineVersion::AirStrike3D).empty());

	script.mFunctions.push_back("GameOver");					// the sequels only
	script.mDefs.push_back("nosuch");
	script.mCode[2].mOperands[0] = 9;							// slot 9 of 4
	script.mCode[6].mOperands[0] = -10;							// jump before the start
	const std::vector<std::string> problems = checkScript(script, EngineVersion::AirStrike3D);
	HANATOKA_CHECK_EQUAL(problems.size(), size_t(4));
	HANATOKA_CHECK_EQUAL(problems[0], "Built-in function 'GameOver' not supported.");
	HANATOKA_CHECK_EQUAL(problems[1], "unknown engine variable 'nosuch'");
	HANATOKA_CHECK_EQUAL(problems[2], "0002: slot 9 of 4");
	HANATOKA_CHECK_EQUAL(problems[3], "0006: jump to -4 of 7");
	HANATOKA_CHECK_EQUAL(checkScript(script, EngineVersion::AirStrike3DII).size(), size_t(3));
}

HANATOKA_TEST(Script_Errors)
{
	ScriptFile script;
	std::string error;
	std::vector<uint8> bad = makeScript();
	bad[0] = 'X';
	HANATOKA_CHECK(!parseScript("t", bad, script, error));
	HANATOKA_CHECK_EQUAL(error, "'t': File header corrupted.");

	bad = makeScript();
	bad.resize(bad.size() - 5);									// inside CODE
	HANATOKA_CHECK(!parseScript("t", bad, script, error));
	HANATOKA_CHECK_EQUAL(error, "'t': truncated in section CODE");

	// A section size that disagrees with its count: read by the count, as the game does, with a warning
	bad = makeScript();
	const size_t dataSize = 0x38 + 8 + 8 + 8 + 6 + 8 + 16 + 8 + 3 + 4;	// the DATA size field
	bad[dataSize] = 20;
	std::vector<std::string> warnings;
	HANATOKA_CHECK(parseScript("t", bad, script, error, &warnings));
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(1));
	HANATOKA_CHECK_EQUAL(warnings[0], "'t': section DATA declares 20 bytes, its count reads 16");
}
