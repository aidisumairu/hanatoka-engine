/*
*	The AirStrike engine's 3D pass on the renderer (AirStrike 3D II's R_SetupScene 0x430a20 and what it calls;
*	docs/game/rendering.md): the device's defaults, the view and projection the world's camera set, the terrain, the
*	entities' models.
*
*	  LevelRenderer renderer(files, version);
*	  renderer.setLevel(level, map, terrain);
*	  renderer.draw(*context.mRenderer, world, 1024, 768);		// each frame, after World::runFrame
*
*	Textures are made on the renderer as needed and made again when the backend changes (platform::gpu::getGeneration).
*/

#pragma once

#include "airstrike/EngineVersion.h"
#include "airstrike/formats/LevelList.h"
#include "airstrike/formats/LevelMap.h"
#include "airstrike/world/Terrain.h"
#include "hanatoka/platform/gpu/Renderer.h"

#include <array>
#include <map>
#include <string>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem;
	class World;
	struct Entity;
	struct Model;

	class LevelRenderer
	{
	public:
		LevelRenderer(FileSystem& files, EngineVersion version) : mFiles(files), mVersion(version) {}

		// The level's terrain (kept by reference) and its textures' sources
		void setLevel(const LevelDef& level, const LevelMap& map, const Terrain& terrain);
		void draw(platform::gpu::Renderer& renderer, World& world, int width, int height);

	private:
		struct NormalAxes
		{
			std::array<int, 3> mFaces = {};			// cube faces 0 … 5: +x, +y, +z, -x, -y, -z
			std::array<float, 3> mWeights = {};
		};
		struct ModelCache
		{
			std::vector<platform::gpu::Vertex> mVertices;	// per face corner
			std::vector<uint32> mNormalIndices;			// per face corner
			std::vector<NormalAxes> mNormalAxes;		// per normal
		};

		struct TerrainChunk
		{
			std::vector<platform::gpu::Vertex> mVertices;
			std::vector<uint16> mIndices;
			float mMinY = 0.0f;
			float mMaxY = 0.0f;
		};

		void makeTextures(platform::gpu::Renderer& renderer);
		platform::gpu::TextureId loadTexture(platform::gpu::Renderer& renderer, const std::string& name);
		void drawTerrain(platform::gpu::Renderer& renderer, World& world);
		void drawEntity(platform::gpu::Renderer& renderer, World& world, const Entity& e, int sortList);
		void drawModel(platform::gpu::Renderer& renderer, World& world, const Entity& e, int sortList);
		const std::vector<platform::gpu::Vertex>& modelVertices(const Model& model);

	private:
		FileSystem& mFiles;
		EngineVersion mVersion;
		const LevelDef* mLevel = nullptr;
		const LevelMap* mMap = nullptr;
		const Terrain* mTerrain = nullptr;
		std::vector<TerrainChunk> mChunks;

		platform::gpu::Renderer* mRenderer = nullptr;	// the textures' renderer and generation
		uint32 mGeneration = 0;
		bool mTexturesMade = false;
		std::vector<platform::gpu::TextureId> mChunkTextures;
		platform::gpu::TextureId mDetailTexture = platform::gpu::NO_TEXTURE;
		std::map<std::string, platform::gpu::TextureId> mSkins;			// by name; NO_TEXTURE if it can't load
		std::map<const Model*, ModelCache> mModels;
	};

}
