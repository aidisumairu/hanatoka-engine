/*
*	Level maps (see LevelMap.h); the reading order is G_LoadMap's (0x4113c0 in AirStrike 3D II).
*/

#include "airstrike/formats/LevelMap.h"
#include "airstrike/formats/FileSystem.h"

#include <algorithm>
#include <cstring>
#include <format>


namespace hanatoka::airstrike
{

	namespace
	{
		class Reader
		{
		public:
			Reader(const std::vector<uint8>& data) : mData(data) {}

			bool has(size_t count) const		{ return mPosition + count <= mData.size(); }
			size_t position() const				{ return mPosition; }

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

		private:
			const std::vector<uint8>& mData;
			size_t mPosition = 0;
		};

		// Up to the first zero within `length` bytes
		std::string readText(Reader& reader, size_t length)
		{
			const char* text = reinterpret_cast<const char*>(reader.take(length));
			return std::string(text, std::find(text, text + length, '\0'));
		}

		// A length byte (counting the terminating zero), then the name
		bool readName(Reader& reader, std::string& name)
		{
			if (!reader.has(1))
				return false;
			const uint8 length = reader.u8();
			if (!reader.has(length))
				return false;
			name = readText(reader, length);
			return true;
		}

		int findObject(const ObjectTable& objects, const std::string& name, std::vector<std::string>* warnings)
		{
			const int index = objects.find(name);
			if (index == 0 && warnings != nullptr)
				warnings->push_back(std::format("ERROR: Unknown object '{}'.", name));
			return index;
		}

		// The game's float steps: each result stored as a float
		float scale(float value)				{ return float(double(value) * double(MAP_CELL_SIZE)); }
		float offset(float value)				{ return float(double(value) + double(MAP_CELL_SIZE / 2.0f)); }
	}


	bool parseLevelMap(std::string_view fileName, const std::vector<uint8>& data, const ObjectTable& objects, LevelMap& map,
		std::string& error, std::vector<std::string>* warnings)
	{
		map = LevelMap {};
		Reader reader(data);
		const auto fail = [&](std::string_view message)
		{
			error = std::format("'{}': {}", fileName, message);
			return false;
		};

		if (!reader.has(28))
			return fail("read failure");
		const uint32 magic = reader.u32();
		const uint32 version = reader.u32();
		map.mWidth = reader.u32();
		map.mLength = reader.u32();
		const uint32 objectCount = reader.u32();
		const uint32 typeCount = reader.u32();
		const uint32 itemCount = reader.u32();
		if (magic != HMAP_MAGIC)
			return fail("File header corrupted.");
		if (version != HMAP_VERSION)
			return fail("Illegal file version.");
		if (objectCount > MAX_MAP_OBJECTS)
			return fail("Too many map objects.");
		// The original's tables on the stack hold 1,024 types and 256 items (not checked there: more would overrun them)
		if (typeCount > MAX_MAP_TYPES || itemCount > MAX_MAP_ITEMS)
			return fail(std::format("{} object types and {} items: more than the game's tables hold", typeCount, itemCount));

		// Object types and items: names resolved to object numbers; the item named item_star is counted
		std::vector<int> types(typeCount);
		std::vector<int> items(itemCount);
		int starItem = -1;
		map.mTypeNames.resize(typeCount);
		map.mItemNames.resize(itemCount);
		for (uint32 i = 0; i < typeCount; ++i)
		{
			if (!readName(reader, map.mTypeNames[i]))
				return fail("truncated in the object types");
			types[i] = findObject(objects, map.mTypeNames[i], warnings);
		}
		for (uint32 i = 0; i < itemCount; ++i)
		{
			if (!readName(reader, map.mItemNames[i]))
				return fail("truncated in the items");
			items[i] = findObject(objects, map.mItemNames[i], warnings);
			if (map.mItemNames[i] == "item_star")
				starItem = int(i);
		}

		// Terrain: 4 bytes per cell, a height and 3 colour bytes
		const size_t cells = size_t(map.mWidth) * map.mLength;
		if (!reader.has(cells * 4))
			return fail("truncated in the terrain");
		map.mHeights.resize(cells);
		map.mColors.resize(cells * 3);
		const uint8* terrain = reader.take(cells * 4);
		for (size_t i = 0; i < cells; ++i)
		{
			map.mHeights[i] = terrain[i * 4];
			std::memcpy(&map.mColors[i * 3], &terrain[i * 4 + 1], 3);
		}

		// Placed objects
		map.mObjects.resize(objectCount);
		for (uint32 i = 0; i < objectCount; ++i)
		{
			MapObject& object = map.mObjects[i];
			if (!reader.has(11))
				return fail("truncated in the objects");
			const uint16 typeIndex = reader.u16();
			object.mX = reader.u16();
			object.mY = reader.u16();
			object.mDirection = reader.u8();
			const uint8 item = reader.u8();
			const uint16 pointCount = reader.u16();
			const uint8 scriptLength = reader.u8();
			if (!reader.has(size_t(scriptLength) + 2))
				return fail("truncated in the objects");
			if (scriptLength != 0)
				object.mScript = readText(reader, scriptLength);
			const uint16 flag = reader.u16();

			if (typeIndex >= typeCount)
				return fail(std::format("object {} has type {} of {}", i, typeIndex, typeCount));
			object.mType = uint16(types[typeIndex]);
			if (item != 0)
			{
				if (item > itemCount)
					return fail(std::format("object {} has item {} of {}", i, item, itemCount));
				object.mItem = items[item - 1];
				if (starItem >= 0 && starItem == item - 1)
					++map.mStarCount;
			}

			if (pointCount != 0)
			{
				if (!reader.has(size_t(pointCount) * 32))
					return fail("truncated in a path");
				object.mHasPath = true;
				object.mPathFlag = (flag != 0);
				object.mPath.resize(pointCount);
				for (MapPathPoint& point : object.mPath)
				{
					const int32 x = reader.i32();
					const int32 y = reader.i32();
					point.mKind = reader.i32();
					for (float& value : point.mValues)
						value = reader.f32();
					point.mLast = reader.f32();

					point.mX = int32(double(x) * MAP_CELL_SIZE) + int32(MAP_CELL_SIZE / 2.0f);
					point.mY = int32(double(y) * MAP_CELL_SIZE) + int32(MAP_CELL_SIZE / 2.0f);
					for (float& value : point.mValues)
						value = offset(scale(value));
				}
			}
		}

		// The game's bubble sort by the cell along the level: equal ones keep their file order
		std::stable_sort(map.mObjects.begin(), map.mObjects.end(),
			[](const MapObject& a, const MapObject& b) { return a.mY < b.mY; });
		return true;
	}

	bool loadLevelMap(FileSystem& files, std::string_view path, const ObjectTable& objects, LevelMap& map, std::string& error,
		std::vector<std::string>* warnings)
	{
		const std::optional<std::vector<uint8>> data = files.read(path);
		if (!data)
		{
			error = std::format("Map file '{}' not found.", path);
			return false;
		}
		return parseLevelMap(path, *data, objects, map, error, warnings);
	}

}
