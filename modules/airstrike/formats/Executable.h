/*
*	A Win32 executable's initialised data by virtual address (the PE sections), for the text a game keeps only in its
*	code (AirStrike 3D II's radio talk and information pages: read from the player's copy, user decision 2026-10-24).
*
*	  Executable exe;
*	  if (exe.load(bytes)) { uint32 pointer = exe.word(0x49d530).value_or(0); std::string text = exe.string(pointer); }
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <optional>
#include <string>
#include <vector>


namespace hanatoka::airstrike
{

	class Executable
	{
	public:
		// The MZ / PE headers and the section table; false if they aren't a 32-bit PE's
		bool load(std::vector<uint8> bytes);

		// A dword at a virtual address; none outside the sections' file data
		std::optional<uint32> word(uint32 address) const;
		// The zero-terminated string at a virtual address (Latin-1 bytes as they are); empty outside the sections
		std::string string(uint32 address) const;

	private:
		// The file offset of a virtual address with at least `size` bytes of the section's file data from it; none if not
		std::optional<size_t> offsetOf(uint32 address, size_t size) const;

		struct Section
		{
			uint32 mAddress = 0;		// its virtual address (the image base added)
			uint32 mFileSize = 0;		// SizeOfRawData
			uint32 mFileOffset = 0;		// PointerToRawData
		};
		std::vector<uint8> mBytes;
		std::vector<Section> mSections;
	};

}
