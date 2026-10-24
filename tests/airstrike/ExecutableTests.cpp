/*
*	The executable reader on a synthetic PE: words and strings by virtual address through the section table, nothing
*	outside the sections' file data, non-PE bytes refused.
*/

#include "framework/Test.h"
#include "airstrike/formats/Executable.h"

#include <cstring>


using namespace hanatoka::airstrike;

namespace
{
	void put32(std::vector<uint8>& bytes, size_t at, uint32 value)
	{
		for (int i = 0; i < 4; ++i)
			bytes[at + size_t(i)] = uint8(value >> (8 * i));
	}

	// MZ, PE at 0x80, one section ".data" at virtual 0x1000 (image base 0x400000), 0x20 bytes of file data at 0x200
	std::vector<uint8> makePe()
	{
		std::vector<uint8> bytes(0x220, 0);
		bytes[0] = 'M';
		bytes[1] = 'Z';
		put32(bytes, 0x3c, 0x80);
		put32(bytes, 0x80, 0x00004550);
		bytes[0x86] = 1;							// one section
		bytes[0x94] = 0xe0;							// the optional header's size
		bytes[0x98] = 0x0b;							// PE32
		bytes[0x99] = 0x01;
		put32(bytes, 0x98 + 0x1c, 0x400000);
		const size_t section = 0x98 + 0xe0;
		put32(bytes, section + 0x0c, 0x1000);
		put32(bytes, section + 0x10, 0x20);
		put32(bytes, section + 0x14, 0x200);
		put32(bytes, 0x200, 0x401008);
		std::memcpy(&bytes[0x208], "Hi!", 4);
		std::memcpy(&bytes[0x21c], "abcd", 4);		// to the section's end, no terminator
		return bytes;
	}
}

HANATOKA_TEST(executable_reads_by_virtual_address)
{
	Executable exe;
	HANATOKA_CHECK(exe.load(makePe()));
	HANATOKA_CHECK_EQUAL(exe.word(0x401000).value_or(0), 0x401008u);
	HANATOKA_CHECK_EQUAL(exe.string(exe.word(0x401000).value_or(0)), std::string("Hi!"));
	HANATOKA_CHECK_EQUAL(exe.string(0x40101c), std::string("abcd"));
	HANATOKA_CHECK(!exe.word(0x40101e).has_value());			// runs past the file data
	HANATOKA_CHECK(!exe.word(0x400ffc).has_value());
	HANATOKA_CHECK_EQUAL(exe.string(0x500000), std::string());
}

HANATOKA_TEST(executable_refuses_other_files)
{
	Executable exe;
	HANATOKA_CHECK(!exe.load({}));
	std::vector<uint8> bytes = makePe();
	bytes[0x80] = 'X';
	HANATOKA_CHECK(!exe.load(bytes));
	bytes = makePe();
	put32(bytes, 0x3c, 0x7fffffff);
	HANATOKA_CHECK(!exe.load(bytes));
}
