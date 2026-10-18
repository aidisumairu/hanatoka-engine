/*
*	Models (MDL): the sections, version 2 and 3 tags, the smooth normal rebuild, the radius, truncated and broken files.
*/

#include "framework/Test.h"
#include "airstrike/formats/ModelFile.h"

#include <cmath>
#include <cstring>
#include <limits>


using namespace hanatoka::airstrike;

namespace
{
	class ModelBuilder
	{
	public:
		void u16(uint16 value)				{ mBytes.push_back(uint8(value)); mBytes.push_back(uint8(value >> 8)); }
		void u32(uint32 value)				{ u16(uint16(value)); u16(uint16(value >> 16)); }
		void f32(float value)				{ uint32 bits; std::memcpy(&bits, &value, 4); u32(bits); }
		void vec(float x, float y, float z)	{ f32(x); f32(y); f32(z); }
		void text(std::string_view value, size_t size)
		{
			for (size_t i = 0; i < size; ++i)
				mBytes.push_back((i < value.size()) ? uint8(value[i]) : 0);
		}

		void header(uint32 version, uint32 smooth, std::string_view texture, uint32 vertices, uint32 texCoords, uint32 faces,
			uint32 normals, uint32 tags)
		{
			u32(MDL_MAGIC); u32(version); u32(smooth);
			text(texture, 64);
			u32(vertices); u32(texCoords); u32(faces); u32(normals); u32(tags);
		}

		void face(uint16 a, uint16 b, uint16 c, uint16 ta, uint16 tb, uint16 tc)	{ u16(a); u16(b); u16(c); u16(ta); u16(tb); u16(tc); }

		std::vector<uint8> mBytes;
	};

	// A flat (one normal per face) version 2 triangle with one tag
	std::vector<uint8> makeFlatModel()
	{
		ModelBuilder mdl;
		mdl.header(2, 0, "textures\\jeep.psd", 3, 3, 1, 1, 1);
		mdl.vec(-1.0f, -2.0f, -3.0f); mdl.vec(4.0f, 1.0f, 2.0f);		// box
		mdl.vec(-1.0f, -2.0f, -3.0f); mdl.vec(4.0f, -2.0f, 0.0f); mdl.vec(0.0f, 1.0f, 2.0f);
		mdl.f32(0.0f); mdl.f32(0.0f); mdl.f32(1.0f); mdl.f32(0.0f); mdl.f32(0.5f); mdl.f32(1.0f);
		mdl.face(0, 1, 2, 2, 1, 0);
		mdl.vec(0.0f, 0.0f, 1.0f);
		mdl.text("tag_gun", 32); mdl.vec(1.0f, 2.0f, 3.0f); mdl.vec(7.0f, 7.0f, 7.0f);		// origin, 12 unused bytes
		return mdl.mBytes;
	}

	bool near(float a, float b)				{ return std::fabs(a - b) < 1e-5f; }
}


HANATOKA_TEST(Model_ReadVersion2)
{
	Model model;
	std::string error;
	std::vector<std::string> warnings;
	HANATOKA_CHECK(parseModel("m.mdl", makeFlatModel(), model, error, &warnings));
	HANATOKA_CHECK(warnings.empty());
	HANATOKA_CHECK_EQUAL(model.mVersion, uint32(2));
	HANATOKA_CHECK(!model.mSmoothNormals);
	HANATOKA_CHECK_EQUAL(model.mTexture, "textures\\jeep.psd");
	HANATOKA_CHECK(model.mMins[2] == -3.0f && model.mMaxs[0] == 4.0f);
	HANATOKA_CHECK(near(model.mRadius, std::sqrt(29.0f)));				// corner (4, -2, -3)

	HANATOKA_CHECK_EQUAL(model.mVertices.size(), size_t(3));
	HANATOKA_CHECK(model.mVertices[1][0] == 4.0f && model.mVertices[2][2] == 2.0f);
	HANATOKA_CHECK(model.mTexCoords[1][1] == 0.0f && model.mTexCoords[2][0] == 0.5f);
	HANATOKA_CHECK_EQUAL(model.mFaces.size(), size_t(1));
	HANATOKA_CHECK(model.mFaces[0].mVertices[1] == 1 && model.mFaces[0].mTexCoords[0] == 2);
	HANATOKA_CHECK(model.mNormals.size() == 1 && model.mNormals[0][2] == 1.0f);	// kept: not smooth

	HANATOKA_CHECK_EQUAL(model.mTags.size(), size_t(1));
	const ModelTag& tag = model.mTags[0];
	HANATOKA_CHECK_EQUAL(tag.mName, "tag_gun");
	HANATOKA_CHECK(tag.mOrigin[0] == 1.0f && tag.mOrigin[2] == 3.0f);
	HANATOKA_CHECK(tag.mAxes[0] == 1.0f && tag.mAxes[1] == 0.0f && tag.mAxes[4] == 1.0f && tag.mAxes[8] == 1.0f);
}

HANATOKA_TEST(Model_Version3Tags)
{
	ModelBuilder mdl;
	mdl.header(3, 0, "", 0, 0, 0, 0, 2);
	mdl.vec(0, 0, 0); mdl.vec(0, 0, 0);
	for (int t = 0; t < 2; ++t)
	{
		mdl.text(t == 0 ? "tag_a" : "tag_b", 32);
		for (int i = 0; i < 9; ++i)
			mdl.f32(float(10 * t + i));
		mdl.vec(5.0f, 6.0f, float(t));
	}
	Model model;
	std::string error;
	HANATOKA_CHECK(parseModel("m", mdl.mBytes, model, error));
	HANATOKA_CHECK_EQUAL(model.mTags.size(), size_t(2));
	HANATOKA_CHECK_EQUAL(model.mTags[1].mName, "tag_b");
	HANATOKA_CHECK(model.mTags[1].mAxes[0] == 10.0f && model.mTags[1].mAxes[8] == 18.0f);
	HANATOKA_CHECK(model.mTags[1].mOrigin[0] == 5.0f && model.mTags[1].mOrigin[2] == 1.0f);
	HANATOKA_CHECK_EQUAL(model.mRadius, 0.0f);
}

HANATOKA_TEST(Model_SmoothNormals)
{
	// Two faces at a right angle sharing the edge v0 v1; the stored normals are junk the game replaces
	ModelBuilder mdl;
	mdl.header(2, 1, "t", 4, 1, 2, 4, 0);
	mdl.vec(0, 0, 0); mdl.vec(1, 1, 1);
	mdl.vec(0, 0, 0); mdl.vec(1, 0, 0); mdl.vec(0, 1, 0); mdl.vec(0, 0, 1);
	mdl.f32(0.0f); mdl.f32(0.0f);
	mdl.face(0, 1, 2, 0, 0, 0);			// (1,0,0) × (0,1,0) = +z
	mdl.face(0, 3, 1, 0, 0, 0);			// (0,0,1) × (1,0,0) = +y
	for (int i = 0; i < 4; ++i)
		mdl.vec(9.0f, 9.0f, 9.0f);

	Model model;
	std::string error;
	std::vector<std::string> warnings;
	HANATOKA_CHECK(parseModel("m", mdl.mBytes, model, error, &warnings));
	HANATOKA_CHECK(warnings.empty());
	const float half = std::sqrt(0.5f);
	HANATOKA_CHECK(near(model.mNormals[0][0], 0.0f) && near(model.mNormals[0][1], half) && near(model.mNormals[0][2], half));
	HANATOKA_CHECK(near(model.mNormals[1][1], half) && near(model.mNormals[1][2], half));
	HANATOKA_CHECK(near(model.mNormals[2][2], 1.0f) && near(model.mNormals[2][1], 0.0f));
	HANATOKA_CHECK(near(model.mNormals[3][1], 1.0f) && near(model.mNormals[3][2], 0.0f));
}

HANATOKA_TEST(Model_Errors)
{
	Model model;
	std::string error;
	const std::vector<uint8> good = makeFlatModel();

	std::vector<uint8> bad = good;
	bad[3] = 'X';
	HANATOKA_CHECK(!parseModel("m", bad, model, error));
	HANATOKA_CHECK_EQUAL(error, "'m': File header corrupted.");

	HANATOKA_CHECK(!parseModel("m", {}, model, error));					// the data's 0-byte models
	HANATOKA_CHECK_EQUAL(error, "'m': File header corrupted.");

	bad = good;
	bad[4] = 4;
	HANATOKA_CHECK(!parseModel("m", bad, model, error));
	HANATOKA_CHECK_EQUAL(error, "'m': Illegal model version.");

	bad = good;
	bad[0x4c + 3] = 0x10;													// 0x10000003 vertices
	HANATOKA_CHECK(!parseModel("m", bad, model, error));

	// Truncated (as two models in the data): zeros and a warning
	bad = good;
	bad.resize(bad.size() - 20);
	std::vector<std::string> warnings;
	HANATOKA_CHECK(parseModel("m", bad, model, error, &warnings));
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(1));
	HANATOKA_CHECK_EQUAL(warnings[0], "'m': truncated, 20 bytes missing (read as zeros)");
	HANATOKA_CHECK(model.mTags[0].mOrigin[2] == 0.0f && model.mTags[0].mOrigin[0] == 1.0f);

	// A face index past the end
	bad = good;
	bad[MDL_HEADER_SIZE + 3 * 12 + 3 * 8 + 2] = 3;							// face 0, second vertex
	warnings.clear();
	HANATOKA_CHECK(parseModel("m", bad, model, error, &warnings));
	HANATOKA_CHECK_EQUAL(warnings.size(), size_t(1));
	HANATOKA_CHECK_EQUAL(warnings[0], "'m': face 0 uses vertex 3 of 3");
}

HANATOKA_TEST(Model_Radius)
{
	HANATOKA_CHECK(near(computeModelRadius({ -1, -2, -3 }, { 4, 1, 2 }), std::sqrt(29.0f)));
	HANATOKA_CHECK(near(computeModelRadius({ 0, 0, 0 }, { 3, 4, 0 }), 5.0f));
	// A junk box (as two bridge models have): the squared length overflows the float, the radius is infinite
	HANATOKA_CHECK_EQUAL(computeModelRadius({ -4.2e37f, 0, 0 }, { 1, 1, 1 }), std::numeric_limits<float>::infinity());
}
