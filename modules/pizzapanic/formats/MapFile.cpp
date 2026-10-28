/*
*	Maps (see MapFile.h); the order is the game's `Map_Load`, `Map_ReadLayer` and `Map_ReadObjects` (0x421260,
*	0x420890, 0x420fa0).
*/

#include "pizzapanic/formats/MapFile.h"
#include "hanatoka/ByteReader.h"

#include <format>


namespace hanatoka::pizzapanic
{

	bool parseMap(std::string_view fileName, const std::vector<uint8>& data, MapFile& map, std::string& error)
	{
		map = MapFile {};
		ByteReader reader(data);
		bool truncated = false;
		// Reads that stop at the end of the data; `truncated` says one did
		const auto i32 = [&]() -> int32
		{
			if (!reader.has(4))
			{
				truncated = true;
				return 0;
			}
			return reader.i32();
		};
		const auto f32 = [&]() -> float
		{
			if (!reader.has(4))
			{
				truncated = true;
				return 0.0f;
			}
			return reader.f32();
		};
		const auto text = [&]() -> std::string
		{
			std::string value;
			truncated |= !reader.cString(value);
			return value;
		};
		const auto fail = [&](std::string_view message)
		{
			error = std::format("'{}': {}", fileName, message);
			return false;
		};

		if (uint32(i32()) != 0x5444524d || uint32(i32()) != 0x4c45564c)		// "MRDT" "LEVL"
			return fail("not a map (MRDT LEVL)");
		map.mVersion = i32();
		if (map.mVersion > 0)
			map.mHeaderValue = i32();

		const int32 layerCount = i32();
		for (int32 n = 0; n < layerCount && !truncated; ++n)
		{
			MapLayer& layer = map.mLayers.emplace_back();
			layer.mName = text();
			i32();									// skipped by the game
			layer.mValueA = i32();
			layer.mValueB = i32();
			layer.mTileSet = text();
			layer.mWidth = uint32(i32());
			layer.mHeight = uint32(i32());
			for (float& value : layer.mValues)
				value = f32();
			layer.mValueC = i32();
			layer.mValueD = i32();
			const uint64 tiles = uint64(layer.mWidth) * layer.mHeight;
			if (truncated || !reader.has(tiles * 2))
				return fail(std::format("layer '{}' cut short", layer.mName));
			layer.mTiles.resize(size_t(tiles));
			for (uint16& tile : layer.mTiles)
				tile = reader.u16();
		}

		map.mObjectVersion = i32();
		const int32 objectCount = i32();
		for (int32 n = 0; n < objectCount && !truncated; ++n)
		{
			MapObject& object = map.mObjects.emplace_back();
			object.mX = f32();
			object.mY = f32();
			object.mValue = i32();
			if (map.mObjectVersion > 1)
			{
				object.mX2 = f32();
				object.mY2 = f32();
				object.mValue2 = i32();
			}
			object.mType = text();
			const int32 pointCount = i32();
			if (pointCount < 0 || !reader.has(size_t(pointCount) * 8))
				return fail(std::format("object {} ('{}') cut short", n, object.mType));
			object.mPoints.resize(size_t(pointCount));
			for (MapPoint& point : object.mPoints)
			{
				point.mX = f32();
				point.mY = f32();
			}
			object.mValue3 = i32();
			object.mLinks[0] = i32();
			object.mLinks[1] = i32();
			if (map.mObjectVersion > 0)
				object.mOptional = uint32(i32());
			for (int bit = 0; bit < 4; ++bit)
			{
				if ((object.mOptional & (1u << bit)) != 0)
					object.mInts[bit] = i32();
			}
			for (int bit = 0; bit < 4; ++bit)
			{
				if ((object.mOptional & (0x10u << bit)) != 0)
					object.mFloats[bit] = f32();
			}
		}

		map.mStartObject = i32();
		map.mStartPoint = i32();
		if (map.mVersion > 1)
			map.mPicture = text();
		if (truncated)
			return fail("cut short");
		return true;
	}

}
