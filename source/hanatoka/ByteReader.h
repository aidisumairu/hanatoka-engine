/*
*	Little-endian reading from a file's bytes, for the games' binary formats (AirStrike's HMAP, MDL, TGA; Pizza Panic's
*	.gfx, maps). has() before take() / u16() / …;
*	readPadded() is the lenient read: it copies what is left and zero-fills the rest, where the original's F_Read would
*	leave its buffer as it was.
*/

#pragma once

#include "hanatoka/Hanahanu.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>


namespace hanatoka
{

	class ByteReader
	{
	public:
		ByteReader(const std::vector<uint8>& data) : mData(data) {}

		bool has(size_t count) const		{ return count <= remaining(); }
		size_t position() const				{ return mPosition; }
		size_t remaining() const			{ return mData.size() - mPosition; }

		const uint8* take(size_t count)
		{
			const uint8* bytes = mData.data() + mPosition;
			mPosition += count;
			return bytes;
		}

		uint8 u8()							{ return *take(1); }
		uint16 u16()						{ const uint8* b = take(2); return uint16(b[0] | (b[1] << 8)); }
		uint32 u32()						{ const uint8* b = take(4); return uint32(b[0]) | (uint32(b[1]) << 8) | (uint32(b[2]) << 16) | (uint32(b[3]) << 24); }
		int32 i32()							{ return int32(u32()); }
		float f32()							{ const uint32 bits = u32(); float value; std::memcpy(&value, &bits, 4); return value; }

		// Up to the first zero within `length` bytes
		std::string text(size_t length)
		{
			const char* chars = reinterpret_cast<const char*>(take(length));
			return std::string(chars, std::find(chars, chars + length, '\0'));
		}

		// Up to and past the next zero (the whole rest when there is none); false when nothing is left
		bool cString(std::string& value)
		{
			if (remaining() == 0)
				return false;
			const char* chars = reinterpret_cast<const char*>(mData.data() + mPosition);
			const size_t length = size_t(std::find(chars, chars + remaining(), '\0') - chars);
			value.assign(chars, length);
			take(std::min(length + 1, remaining()));
			return true;
		}

		// `count` bytes into `destination`, zeros past the end of the data; returns how many bytes were missing
		size_t readPadded(void* destination, size_t count)
		{
			const size_t available = std::min(count, remaining());
			if (available != 0)
				std::memcpy(destination, take(available), available);
			std::memset(static_cast<uint8*>(destination) + available, 0, count - available);
			return count - available;
		}

	private:
		const std::vector<uint8>& mData;
		size_t mPosition = 0;
	};

}
