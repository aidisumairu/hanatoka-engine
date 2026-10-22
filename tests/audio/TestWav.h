/*
*	Test helper: a RIFF WAVE file in memory (PCM, the data bytes as given).
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <vector>


namespace hanatoka::test
{

	inline std::vector<uint8> makeWav(uint32 rate, uint16 bits, uint16 channels, const std::vector<uint8>& data)
	{
		std::vector<uint8> out;
		const auto put32 = [&](uint32 v) { for (int i = 0; i < 4; ++i) out.push_back(uint8(v >> (i * 8))); };
		const auto put16 = [&](uint16 v) { out.push_back(uint8(v)); out.push_back(uint8(v >> 8)); };
		const auto tag = [&](const char* text) { out.insert(out.end(), text, text + 4); };
		tag("RIFF");
		put32(uint32(36 + data.size()));
		tag("WAVE");
		tag("fmt ");
		put32(16);
		put16(1);
		put16(channels);
		put32(rate);
		put32(rate * channels * bits / 8);
		put16(uint16(channels * bits / 8));
		put16(bits);
		tag("data");
		put32(uint32(data.size()));
		out.insert(out.end(), data.begin(), data.end());
		return out;
	}

}
