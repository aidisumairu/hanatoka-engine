#include "airstrike/formats/Executable.h"


namespace hanatoka::airstrike
{

	bool Executable::load(std::vector<uint8> bytes)
	{
		// The DOS header's e_lfanew (+0x3c) leads to "PE\0\0", the COFF header (machine, section count at +6, optional
		// header size at +0x14), the optional header (magic 0x10b for PE32, the image base at +0x1c), then 40-byte
		// section headers (virtual address +0x0c, raw size +0x10, raw offset +0x14)
		mBytes = std::move(bytes);
		mSections.clear();
		const auto u16 = [this](size_t at) { return uint32(mBytes[at]) | uint32(mBytes[at + 1]) << 8; };
		const auto u32 = [this](size_t at) { return uint32(mBytes[at]) | uint32(mBytes[at + 1]) << 8 | uint32(mBytes[at + 2]) << 16 | uint32(mBytes[at + 3]) << 24; };
		if (mBytes.size() < 0x40 || mBytes[0] != 'M' || mBytes[1] != 'Z')
			return false;
		const size_t pe = u32(0x3c);
		if (pe > mBytes.size() || mBytes.size() - pe < 24 + 0x60 || u32(pe) != 0x00004550)
			return false;
		const uint32 sections = u16(pe + 6);
		const size_t optional = pe + 24;
		if (u16(optional) != 0x10b)
			return false;
		const uint32 imageBase = u32(optional + 0x1c);
		const size_t table = optional + u16(pe + 0x14);
		if (table > mBytes.size() || (mBytes.size() - table) / 40 < sections)
			return false;
		for (uint32 i = 0; i < sections; ++i)
		{
			const size_t header = table + size_t(i) * 40;
			mSections.push_back({ imageBase + u32(header + 0x0c), u32(header + 0x10), u32(header + 0x14) });
		}
		return true;
	}

	std::optional<size_t> Executable::offsetOf(uint32 address, size_t size) const
	{
		for (const Section& section : mSections)
		{
			if (address < section.mAddress || address - section.mAddress >= section.mFileSize)
				continue;
			const size_t offset = size_t(section.mFileOffset) + (address - section.mAddress);
			if (section.mFileSize - (address - section.mAddress) < size || offset > mBytes.size() || mBytes.size() - offset < size)
				return std::nullopt;
			return offset;
		}
		return std::nullopt;
	}

	std::optional<uint32> Executable::word(uint32 address) const
	{
		const std::optional<size_t> offset = offsetOf(address, 4);
		if (!offset)
			return std::nullopt;
		const uint8* p = &mBytes[*offset];
		return uint32(p[0]) | uint32(p[1]) << 8 | uint32(p[2]) << 16 | uint32(p[3]) << 24;
	}

	std::string Executable::string(uint32 address) const
	{
		std::string text;
		for (std::optional<size_t> offset = offsetOf(address, 1); offset && mBytes[*offset] != 0; offset = offsetOf(++address, 1))
			text.push_back(char(mBytes[*offset]));
		return text;
	}

}
