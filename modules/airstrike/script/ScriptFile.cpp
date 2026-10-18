/*
*	Compiled scripts (see ScriptFile.h); the reading is SL_Load's (0x421f60 in AirStrike 3D II): the header, then sections
*	until the end of the file. A known section is read by the header's count, not by its size field (which only skips the
*	tags the loader doesn't know).
*/

#include "airstrike/script/ScriptFile.h"
#include "airstrike/formats/ByteReader.h"
#include "airstrike/formats/FileSystem.h"

#include <format>
#include <optional>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr uint32 tag(const char (&name)[5])
		{
			return uint32(uint8(name[0])) | (uint32(uint8(name[1])) << 8) | (uint32(uint8(name[2])) << 16)
				| (uint32(uint8(name[3])) << 24);
		}

		// A length byte (counting the terminating zero), then the name
		bool readName(ByteReader& reader, std::string& name)
		{
			if (!reader.has(1))
				return false;
			const uint8 length = reader.u8();
			if (!reader.has(length))
				return false;
			name = reader.text(length);
			return true;
		}
	}


	bool parseScript(std::string_view fileName, const std::vector<uint8>& data, ScriptFile& script, std::string& error,
		std::vector<std::string>* warnings)
	{
		script = ScriptFile {};
		ByteReader reader(data);
		const auto fail = [&](std::string_view message)
		{
			error = std::format("'{}': {}", fileName, message);
			return false;
		};

		if (!reader.has(RCSL_HEADER_SIZE) || reader.u32() != RCSL_MAGIC)
			return fail("File header corrupted.");
		script.mVersion = reader.u32();
		const int32 cacheCount = reader.i32();
		const int32 defsCount = reader.i32();
		const int32 functionCount = reader.i32();
		const int32 dataCount = reader.i32();
		script.mSlotCount = reader.u32();
		const int32 stringsSize = reader.i32();
		const int32 codeCount = reader.i32();
		// In the file: spawn, main, damage, touch, callback
		for (int32& entry : script.mEntries)
			entry = reader.i32();
		for (int32 count : { cacheCount, defsCount, functionCount, dataCount, stringsSize, codeCount })
		{
			if (count < 0 || size_t(count) > data.size())
				return fail(std::format("a count of {}: more than the file holds", count));
		}
		if (script.mSlotCount > 0x100000)
			return fail(std::format("{} data slots: implausible", script.mSlotCount));

		while (reader.has(8))
		{
			const uint32 sectionTag = reader.u32();
			const uint32 size = reader.u32();
			const size_t start = reader.position();
			const auto truncated = [&]() { return fail(std::format("truncated in section {}", std::string(
				reinterpret_cast<const char*>(&sectionTag), 4))); };

			if (sectionTag == tag("CASH"))
			{
				script.mCache.resize(size_t(cacheCount));
				for (ScriptCacheEntry& entry : script.mCache)
				{
					if (!reader.has(1))
						return truncated();
					entry.mType = reader.u8();
					if (!readName(reader, entry.mName))
						return truncated();
				}
			}
			else if (sectionTag == tag("DEFS") || sectionTag == tag("FUNC"))
			{
				std::vector<std::string>& names = (sectionTag == tag("DEFS")) ? script.mDefs : script.mFunctions;
				names.resize(size_t((sectionTag == tag("DEFS")) ? defsCount : functionCount));
				for (std::string& name : names)
				{
					if (!readName(reader, name))
						return truncated();
				}
			}
			else if (sectionTag == tag("DATA"))
			{
				if (!reader.has(size_t(dataCount) * 8))
					return truncated();
				script.mData.resize(size_t(dataCount));
				for (ScriptDataInit& init : script.mData)
				{
					init.mType = int16(reader.u16());
					init.mSlot = int16(reader.u16());
					init.mValue = reader.u32();
				}
			}
			else if (sectionTag == tag("STRG"))
			{
				if (!reader.has(size_t(stringsSize)))
					return truncated();
				const uint8* bytes = reader.take(size_t(stringsSize));
				script.mStrings.assign(bytes, bytes + stringsSize);
			}
			else if (sectionTag == tag("CODE"))
			{
				if (!reader.has(size_t(codeCount) * SCRIPT_INSTRUCTION_SIZE))
					return truncated();
				script.mCode.resize(size_t(codeCount));
				for (ScriptInstruction& instruction : script.mCode)
				{
					instruction.mOpcode = reader.u8();
					instruction.mFlags = reader.u8();
					for (int32& operand : instruction.mOperands)
						operand = reader.i32();
				}
			}
			else
			{
				script.mUnknownSections.push_back(std::string(reinterpret_cast<const char*>(&sectionTag), 4));
				if (!reader.has(size))
					return truncated();
				reader.take(size);
				continue;
			}

			if (reader.position() - start != size && warnings != nullptr)
			{
				warnings->push_back(std::format("'{}': section {} declares {} bytes, its count reads {}", fileName,
					std::string(reinterpret_cast<const char*>(&sectionTag), 4), size, reader.position() - start));
			}
		}
		if (reader.remaining() != 0 && warnings != nullptr)
			warnings->push_back(std::format("'{}': {} bytes after the last section", fileName, reader.remaining()));
		return true;
	}

	bool loadScript(FileSystem& files, std::string_view path, ScriptFile& script, std::string& error,
		std::vector<std::string>* warnings)
	{
		const std::optional<std::vector<uint8>> data = files.read(path);
		if (!data)
		{
			script = ScriptFile {};
			error = std::format("Script file '{}' not found.", path);
			return false;
		}
		return parseScript(path, *data, script, error, warnings);
	}

}
