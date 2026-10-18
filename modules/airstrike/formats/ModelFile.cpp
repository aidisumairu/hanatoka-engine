/*
*	Models (see ModelFile.h); the reading order is R_LoadModel's (0x4116f0 in AirStrike 3D, 0x418270 in AirStrike 3D II).
*/

#include "airstrike/formats/ModelFile.h"
#include "airstrike/formats/ByteReader.h"
#include "airstrike/formats/FileSystem.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <optional>


namespace hanatoka::airstrike
{

	namespace
	{
		// The game's VectorNormalize: unchanged when the length is 0
		void normalize(ModelVector& v)
		{
			const float length = float(std::sqrt(double(v[0]) * v[0] + double(v[1]) * v[1] + double(v[2]) * v[2]));
			if (length == 0.0f)
				return;
			const float scale = float(1.0 / length);
			for (float& component : v)
				component = float(double(scale) * component);
		}

		float readFloat(const uint8* bytes)
		{
			float value;
			std::memcpy(&value, bytes, 4);
			return value;
		}

		uint16 readU16(const uint8* bytes)
		{
			return uint16(bytes[0] | (bytes[1] << 8));
		}
	}


	bool parseModel(std::string_view fileName, const std::vector<uint8>& data, Model& model, std::string& error,
		std::vector<std::string>* warnings)
	{
		model = Model {};
		ByteReader reader(data);
		const auto fail = [&](std::string_view message)
		{
			error = std::format("'{}': {}", fileName, message);
			return false;
		};

		// Header (0x78 bytes); the game reads it in one go, a short file leaves it garbage: corrupted
		if (!reader.has(MDL_HEADER_SIZE) || reader.u32() != MDL_MAGIC)
			return fail("File header corrupted.");
		model.mVersion = reader.u32();
		if (model.mVersion != 2 && model.mVersion != 3)
			return fail("Illegal model version.");
		model.mSmoothNormals = (reader.u32() != 0);
		model.mTexture = reader.text(64);
		const uint32 vertexCount = reader.u32();
		const uint32 texCoordCount = reader.u32();
		const uint32 faceCount = reader.u32();
		const uint32 normalCount = reader.u32();
		const uint32 tagCount = reader.u32();
		for (float& value : model.mMins)
			value = reader.f32();
		for (float& value : model.mMaxs)
			value = reader.f32();

		// Each section is read whole; one larger than the file can't be a truncation (the game would fail to allocate)
		const size_t tagSize = (model.mVersion == 3) ? MDL_TAG_SIZE_V3 : MDL_TAG_SIZE_V2;
		const std::array<std::pair<uint32, size_t>, 5> sections = { { { vertexCount, 12 }, { texCoordCount, 8 },
			{ faceCount, 12 }, { normalCount, 12 }, { tagCount, tagSize } } };
		for (const auto& [count, size] : sections)
		{
			if (uint64(count) * size > data.size())
				return fail(std::format("{} records of {} bytes: more than the file holds", count, size));
		}

		size_t missing = 0;
		std::vector<uint8> bytes;
		const auto readSection = [&](uint32 count, size_t size)
		{
			bytes.resize(size_t(count) * size);
			missing += reader.readPadded(bytes.data(), bytes.size());
			return bytes.data();
		};

		const uint8* p = readSection(vertexCount, 12);
		model.mVertices.resize(vertexCount);
		for (ModelVector& vertex : model.mVertices)
		{
			for (float& value : vertex)
				value = readFloat(p), p += 4;
		}

		p = readSection(texCoordCount, 8);
		model.mTexCoords.resize(texCoordCount);
		for (auto& texCoord : model.mTexCoords)
		{
			texCoord[0] = readFloat(p);
			texCoord[1] = readFloat(p + 4);
			p += 8;
		}

		p = readSection(faceCount, 12);
		model.mFaces.resize(faceCount);
		for (size_t i = 0; i < faceCount; ++i)
		{
			ModelFace& face = model.mFaces[i];
			for (size_t k = 0; k < 3; ++k)
			{
				face.mVertices[k] = readU16(p + k * 2);
				face.mTexCoords[k] = readU16(p + 6 + k * 2);
			}
			p += 12;
			if (warnings == nullptr)
				continue;
			for (size_t k = 0; k < 3; ++k)
			{
				if (face.mVertices[k] >= vertexCount)
					warnings->push_back(std::format("'{}': face {} uses vertex {} of {}", fileName, i, face.mVertices[k], vertexCount));
				if (face.mTexCoords[k] >= texCoordCount)
					warnings->push_back(std::format("'{}': face {} uses texture coordinate {} of {}", fileName, i,
						face.mTexCoords[k], texCoordCount));
			}
		}

		p = readSection(normalCount, 12);
		model.mNormals.resize(normalCount);
		for (ModelVector& normal : model.mNormals)
		{
			for (float& value : normal)
				value = readFloat(p), p += 4;
		}

		// Tags: version 3 stores the axes (name, 3 × 3, origin: 80 bytes); version 2 only the origin (name, origin, 12
		// unused bytes: 56) and the game fills in the identity
		p = readSection(tagCount, tagSize);
		model.mTags.resize(tagCount);
		for (ModelTag& tag : model.mTags)
		{
			const char* name = reinterpret_cast<const char*>(p);
			tag.mName.assign(name, std::find(name, name + 32, '\0'));
			const uint8* values = p + 32;
			if (model.mVersion == 3)
			{
				for (float& value : tag.mAxes)
					value = readFloat(values), values += 4;
			}
			for (float& value : tag.mOrigin)
				value = readFloat(values), values += 4;
			p += tagSize;
		}

		if (missing != 0 && warnings != nullptr)
			warnings->push_back(std::format("'{}': truncated, {} bytes missing (read as zeros)", fileName, missing));

		// What the game does next: the smooth normals (only when the file has normals), the radius
		if (model.mSmoothNormals)
			rebuildSmoothNormals(model);
		model.mRadius = computeModelRadius(model.mMins, model.mMaxs);
		return true;
	}

	bool loadModel(FileSystem& files, std::string_view path, Model& model, std::string& error, std::vector<std::string>* warnings)
	{
		const std::optional<std::vector<uint8>> data = files.read(path);
		if (!data)
		{
			model = Model {};
			error = std::format("Couldn't open model file '{}'.", path);
			return false;
		}
		return parseModel(path, *data, model, error, warnings);
	}

	void rebuildSmoothNormals(Model& model)
	{
		if (model.mNormals.empty())
			return;

		// Face normals; a face with an index out of range (none in the data) gets none
		std::vector<ModelVector> faceNormals(model.mFaces.size(), ModelVector {});
		const size_t vertexCount = model.mVertices.size();
		for (size_t i = 0; i < model.mFaces.size(); ++i)
		{
			const ModelFace& face = model.mFaces[i];
			if (face.mVertices[0] >= vertexCount || face.mVertices[1] >= vertexCount || face.mVertices[2] >= vertexCount)
				continue;
			const ModelVector& v0 = model.mVertices[face.mVertices[0]];
			const ModelVector& v1 = model.mVertices[face.mVertices[1]];
			const ModelVector& v2 = model.mVertices[face.mVertices[2]];
			const ModelVector a = { v1[0] - v0[0], v1[1] - v0[1], v1[2] - v0[2] };
			const ModelVector b = { v2[0] - v0[0], v2[1] - v0[1], v2[2] - v0[2] };
			ModelVector& n = faceNormals[i];
			n[0] = float(double(a[1]) * b[2] - double(a[2]) * b[1]);
			n[1] = float(double(b[0]) * a[2] - double(a[0]) * b[2]);
			n[2] = float(double(b[1]) * a[0] - double(a[1]) * b[0]);
			normalize(n);
		}

		// Vertex normals: index i sums the faces that use vertex i
		for (size_t i = 0; i < model.mNormals.size(); ++i)
		{
			ModelVector sum = {};
			for (size_t f = 0; f < model.mFaces.size(); ++f)
			{
				const ModelFace& face = model.mFaces[f];
				if (face.mVertices[0] == i || face.mVertices[1] == i || face.mVertices[2] == i)
				{
					for (size_t k = 0; k < 3; ++k)
						sum[k] += faceNormals[f][k];
				}
			}
			normalize(sum);
			model.mNormals[i] = sum;
		}
	}

	float computeModelRadius(const ModelVector& mins, const ModelVector& maxs)
	{
		float radius = 0.0f;
		for (int corner = 0; corner < 8; ++corner)
		{
			const float x = (corner & 1) ? maxs[0] : mins[0];
			const float y = (corner & 2) ? maxs[1] : mins[1];
			const float z = (corner & 4) ? maxs[2] : mins[2];
			const float squared = float(double(x) * x + double(y) * y + double(z) * z);
			const float length = float(std::sqrt(double(squared)));
			if (radius < length)
				radius = length;
		}
		return radius;
	}

}
