#include "hanatoka/zip/Zip.h"

#include <zlib.h>

#include <algorithm>
#include <format>
#include <limits>


namespace hanatoka
{

	namespace
	{
		constexpr uint32 LOCAL_HEADER = 0x04034b50, CENTRAL_HEADER = 0x02014b50, END_OF_DIRECTORY = 0x06054b50;
		constexpr size_t LOCAL_SIZE = 30, CENTRAL_SIZE = 46, END_SIZE = 22;
		constexpr uint16 FLAG_ENCRYPTED = 0x0001, FLAG_UTF8 = 0x0800;
		constexpr uint32 ZIP64 = 0xffffffffu;

		uint16 get16(const uint8* p)			{ return uint16(p[0] | (p[1] << 8)); }
		uint32 get32(const uint8* p)			{ return uint32(p[0]) | (uint32(p[1]) << 8) | (uint32(p[2]) << 16) | (uint32(p[3]) << 24); }
		void put16(std::vector<uint8>& out, uint32 value)	{ out.push_back(uint8(value)); out.push_back(uint8(value >> 8)); }
		void put32(std::vector<uint8>& out, uint32 value)	{ put16(out, value & 0xffff); put16(out, value >> 16); }

		bool readAt(std::ifstream& file, uint64 offset, uint8* out, size_t size)
		{
			file.clear();
			file.seekg(std::streamoff(offset));
			file.read(reinterpret_cast<char*>(out), std::streamsize(size));
			return file.gcount() == std::streamsize(size);
		}

		// The header both directories share from its version needed on (the local one's 26 bytes after the signature)
		void putHeader(std::vector<uint8>& out, const ZipEntry& entry)
		{
			put16(out, 20);					// version needed: 2.0 (deflate)
			put16(out, FLAG_UTF8);
			put16(out, entry.mMethod);
			put32(out, 0x00210000);			// 1980-01-01 00:00 (no times kept)
			put32(out, entry.mCrc);
			put32(out, entry.mCompressedSize);
			put32(out, entry.mSize);
			put16(out, uint32(entry.mName.size()));
			put16(out, 0);					// no extra field
		}
	}

	bool ZipReader::open(const std::filesystem::path& path)
	{
		mEntries.clear();
		mFile.close();
		mFile.open(path, std::ios::binary);
		if (!mFile)
			return fail("can't be opened");
		mFile.seekg(0, std::ios::end);
		const uint64 fileSize = uint64(mFile.tellg());

		// The end of the central directory: the last signature in the final 22 bytes plus up to 65,535 of comment
		const size_t tailSize = size_t(std::min<uint64>(fileSize, END_SIZE + 0xffff));
		std::vector<uint8> tail(tailSize);
		if (tailSize < END_SIZE || !readAt(mFile, fileSize - tailSize, tail.data(), tailSize))
			return fail("not a zip file");
		size_t end = tailSize - END_SIZE + 1;
		while (end-- > 0 && get32(&tail[end]) != END_OF_DIRECTORY) {}
		if (end == size_t(-1))
			return fail("not a zip file");
		const uint8* eocd = &tail[end];
		const uint16 count = get16(eocd + 10);
		const uint32 directorySize = get32(eocd + 12), directoryOffset = get32(eocd + 16);
		if (get16(eocd + 4) != 0 || get16(eocd + 6) != 0)
			return fail("a multi-part zip");
		if (count == 0xffff || directoryOffset == ZIP64 || directorySize == ZIP64)
			return fail("a ZIP64 zip (over 4 GB or 65,535 files)");

		std::vector<uint8> directory(directorySize);
		if (uint64(directoryOffset) + directorySize > fileSize || !readAt(mFile, directoryOffset, directory.data(), directorySize))
			return fail("its central directory is cut short");
		size_t at = 0;
		for (uint16 i = 0; i < count; ++i)
		{
			if (at + CENTRAL_SIZE > directory.size() || get32(&directory[at]) != CENTRAL_HEADER)
				return fail("its central directory is damaged");
			const uint8* header = &directory[at];
			const size_t nameSize = get16(header + 28), extraSize = get16(header + 30), commentSize = get16(header + 32);
			if (at + CENTRAL_SIZE + nameSize > directory.size())
				return fail("its central directory is damaged");
			ZipEntry entry;
			// shortcut: names without the UTF-8 flag (CP437) are taken as they are; the games' are ASCII
			entry.mName.assign(reinterpret_cast<const char*>(header + CENTRAL_SIZE), nameSize);
			std::replace(entry.mName.begin(), entry.mName.end(), '\\', '/');
			entry.mMethod = get16(header + 10);
			entry.mCrc = get32(header + 16);
			entry.mCompressedSize = get32(header + 20);
			entry.mSize = get32(header + 24);
			entry.mLocalOffset = get32(header + 42);
			at += CENTRAL_SIZE + nameSize + extraSize + commentSize;
			if (get16(header + 8) & FLAG_ENCRYPTED)
				return fail(std::format("{} is encrypted", entry.mName));
			if (entry.mCompressedSize == ZIP64 || entry.mSize == ZIP64 || entry.mLocalOffset == ZIP64)
				return fail(std::format("{} is a ZIP64 entry", entry.mName));
			if (!entry.mName.empty() && entry.mName.back() != '/')
				mEntries.push_back(std::move(entry));
		}
		mError.clear();
		return true;
	}

	std::optional<std::vector<uint8>> ZipReader::read(const ZipEntry& entry)
	{
		uint8 local[LOCAL_SIZE];
		if (!readAt(mFile, entry.mLocalOffset, local, LOCAL_SIZE) || get32(local) != LOCAL_HEADER)
		{
			fail(std::format("{}: its local header is damaged", entry.mName));
			return std::nullopt;
		}
		std::vector<uint8> packed(entry.mCompressedSize);
		if (!readAt(mFile, uint64(entry.mLocalOffset) + LOCAL_SIZE + get16(local + 26) + get16(local + 28), packed.data(), packed.size()))
		{
			fail(std::format("{}: cut short", entry.mName));
			return std::nullopt;
		}

		std::vector<uint8> data;
		if (entry.mMethod == 0)
			data = std::move(packed);
		else if (entry.mMethod == 8)
		{
			data.resize(entry.mSize);
			z_stream stream = {};
			if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
			{
				fail("zlib couldn't start");
				return std::nullopt;
			}
			stream.next_in = packed.data();
			stream.avail_in = uInt(packed.size());
			uint8 none = 0;		// an empty entry's: zlib refuses a null output even with no room asked for
			stream.next_out = data.empty() ? &none : data.data();
			stream.avail_out = uInt(data.size());
			const int result = inflate(&stream, Z_FINISH);
			const uLong written = stream.total_out;
			inflateEnd(&stream);
			if (result != Z_STREAM_END || written != entry.mSize)
			{
				fail(std::format("{}: its deflated data is damaged", entry.mName));
				return std::nullopt;
			}
		}
		else
		{
			fail(std::format("{}: compression method {} (only stored and deflated are read)", entry.mName, entry.mMethod));
			return std::nullopt;
		}
		if (data.size() != entry.mSize || crc32(0, data.data(), uInt(data.size())) != entry.mCrc)
		{
			fail(std::format("{}: its CRC doesn't match", entry.mName));
			return std::nullopt;
		}
		return data;
	}

	bool ZipWriter::open(const std::filesystem::path& path)
	{
		mEntries.clear();
		mFile.open(path, std::ios::binary | std::ios::trunc);
		mFailed = !mFile;
		return !mFailed;
	}

	bool ZipWriter::add(std::string_view name, std::span<const uint8> data, bool deflate)
	{
		const uint64 offset = uint64(mFile.tellp());
		if (mFailed || data.size() >= ZIP64 || offset >= ZIP64 || mEntries.size() >= 0xffff || name.size() > 0xffff)
			return !(mFailed = true);
		ZipEntry entry;
		entry.mName = name;
		entry.mCrc = crc32(0, data.data(), uInt(data.size()));
		entry.mSize = uint32(data.size());
		entry.mLocalOffset = uint32(offset);

		std::vector<uint8> packed;
		if (deflate)
		{
			z_stream stream = {};
			if (deflateInit2(&stream, Z_BEST_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK)
				return !(mFailed = true);
			packed.resize(deflateBound(&stream, uLong(data.size())));
			stream.next_in = const_cast<Bytef*>(data.data());
			stream.avail_in = uInt(data.size());
			stream.next_out = packed.data();
			stream.avail_out = uInt(packed.size());
			const int result = ::deflate(&stream, Z_FINISH);
			packed.resize(stream.total_out);
			deflateEnd(&stream);
			if (result != Z_STREAM_END)
				return !(mFailed = true);
		}
		const bool stored = !deflate || packed.size() >= data.size();		// (what deflate doesn't shrink is stored)
		entry.mMethod = stored ? 0 : 8;
		entry.mCompressedSize = uint32(stored ? data.size() : packed.size());

		std::vector<uint8> header;
		put32(header, LOCAL_HEADER);
		putHeader(header, entry);
		header.insert(header.end(), entry.mName.begin(), entry.mName.end());
		mFile.write(reinterpret_cast<const char*>(header.data()), std::streamsize(header.size()));
		const std::span<const uint8> body = stored ? data : std::span<const uint8>(packed);
		mFile.write(reinterpret_cast<const char*>(body.data()), std::streamsize(body.size()));
		mEntries.push_back(std::move(entry));
		mFailed = !mFile;
		return !mFailed;
	}

	bool ZipWriter::close()
	{
		const uint64 directoryOffset = uint64(mFile.tellp());
		std::vector<uint8> directory;
		for (const ZipEntry& entry : mEntries)
		{
			put32(directory, CENTRAL_HEADER);
			put16(directory, 20);			// made by: MS-DOS, 2.0
			putHeader(directory, entry);
			put16(directory, 0);			// no comment
			put16(directory, 0);			// disk 0
			put16(directory, 0);			// internal attributes
			put32(directory, 0);			// external attributes
			put32(directory, entry.mLocalOffset);
			directory.insert(directory.end(), entry.mName.begin(), entry.mName.end());
		}
		const uint32 directorySize = uint32(directory.size());
		put32(directory, END_OF_DIRECTORY);
		put16(directory, 0);
		put16(directory, 0);
		put16(directory, uint32(mEntries.size()));
		put16(directory, uint32(mEntries.size()));
		put32(directory, directorySize);
		put32(directory, uint32(directoryOffset));
		put16(directory, 0);				// no comment
		mFailed = mFailed || directoryOffset >= ZIP64;
		mFile.write(reinterpret_cast<const char*>(directory.data()), std::streamsize(directory.size()));
		mFile.close();
		return !mFailed && !mFile.fail();
	}

}
