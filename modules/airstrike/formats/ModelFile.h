/*
*	The AirStrike engine's models (`*.mdl`, magic `MDL!`, version 2 or 3; `R_LoadModel`; docs/formats/mdl.md): one
*	textured triangle mesh with normals and named tags (attachment points). One format for both engine branches.
*
*	  Model model;
*	  std::string error;
*	  std::vector<std::string> warnings;
*	  if (!loadModel(files, "models\\jeeps\\uaz\\uaz.mdl", model, error, &warnings))
*	      report(error);
*
*	Loading does what the game does at load time: per-vertex normals rebuilt from the faces when the model asks for it,
*	identity axes for version 2 tags, the radius from the bounding box. Missing bytes (truncated files) are zeros and a
*	warning; the game reads whatever was in its buffers there.
*/

#pragma once

#include "airstrike/Vector.h"
#include "hanatoka/core/Types.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem;

	inline constexpr uint32 MDL_MAGIC = 0x214c444d;		// "MDL!"
	inline constexpr size_t MDL_HEADER_SIZE = 0x78;
	inline constexpr size_t MDL_TAG_SIZE_V2 = 56;
	inline constexpr size_t MDL_TAG_SIZE_V3 = 80;

	using ModelVector = Vector3;

	struct ModelFace
	{
		std::array<uint16, 3> mVertices = {};		// into Model::mVertices
		std::array<uint16, 3> mTexCoords = {};		// into Model::mTexCoords
	};

	// A named point on the model where other objects attach (the object definitions' `attach … at <tag>`)
	struct ModelTag
	{
		std::string mName;
		std::array<float, 9> mAxes = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };	// 3 × 3, row by row; identity in version 2
		ModelVector mOrigin = {};
	};

	struct Model
	{
		uint32 mVersion = 0;						// 2 (all the data) or 3
		bool mSmoothNormals = false;				// the header flag: one normal per vertex, rebuilt at load; else one per face
		std::string mTexture;						// as stored; the lookup is findTexture() (Texture.h)
		ModelVector mMins = {};						// as stored (not recomputed from the vertices)
		ModelVector mMaxs = {};
		float mRadius = 0.0f;						// the farthest box corner from the origin
		std::vector<ModelVector> mVertices;
		std::vector<std::array<float, 2>> mTexCoords;	// u, v with v = 0 at the bottom row of the image (OpenGL's convention)
		std::vector<ModelFace> mFaces;
		std::vector<ModelVector> mNormals;			// per vertex when mSmoothNormals, else per face (as the data has them)
		std::vector<ModelTag> mTags;
	};

	// False with `error` where the game logs and gives up ("File header corrupted.", "Illegal model version."); `warnings`
	// for truncated data and face indices out of range
	bool parseModel(std::string_view fileName, const std::vector<uint8>& data, Model& model, std::string& error,
		std::vector<std::string>* warnings = nullptr);

	bool loadModel(FileSystem& files, std::string_view path, Model& model, std::string& error,
		std::vector<std::string>* warnings = nullptr);

	// The game's normal rebuild: each face's normal (v1 − v0) × (v2 − v0), normalised; each vertex's normal the normalised
	// sum of the normals of the faces that use it. One normal per vertex index below the normal count.
	void rebuildSmoothNormals(Model& model);

	// The game's radius: the longest of the bounding box's 8 corners, in float (a broken box can make it infinite)
	float computeModelRadius(const ModelVector& mins, const ModelVector& maxs);

}
