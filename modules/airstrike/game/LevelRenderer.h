/*
*	The AirStrike engine's 3D pass on the renderer (AirStrike 3D II's R_SetupScene 0x430a20 and what it calls;
*	docs/game/rendering.md): the device's defaults, the view and projection the world's camera set, the terrain, its
*	tiles, the entities' marks, skid marks, shadows, models, the water, particle systems and sprites; then the 2D layer
*	(R_Draw2D 0x4309b0: the HUD's records).
*
*	  LevelRenderer renderer(files, version);
*	  renderer.setLevel(level, map, terrain);
*	  renderer.draw(*context.mRenderer, world, hud.quads(), 1024, 768);		// each frame, after World::runFrame and Hud::update
*
*	Textures are made on the renderer as needed and made again when the backend changes (libhanahanu's gpu::getGeneration).
*	setLevel follows each World::startLevel (the shadow maps belong to the world's level).
*/

#pragma once

#include "airstrike/EngineVersion.h"
#include "airstrike/formats/LevelList.h"
#include "airstrike/formats/LevelMap.h"
#include "airstrike/formats/ObjectDefinitions.h"
#include "airstrike/game/Hud.h"
#include "airstrike/world/Marks.h"
#include "airstrike/world/Terrain.h"
#include "hanatoka/gpu/Renderer.h"

#include <array>
#include <map>
#include <span>
#include <string>
#include <vector>


namespace hanatoka::airstrike
{

	class FileSystem;
	class World;
	struct Beam;
	struct Entity;
	struct Model;
	struct ParticleSystem;
	struct Shadow;

	class LevelRenderer
	{
	public:
		LevelRenderer(FileSystem& files, EngineVersion version) : mFiles(files), mVersion(version) {}

		// The level's terrain (kept by reference) and its textures' sources
		void setLevel(const LevelDef& level, const LevelMap& map, const Terrain& terrain);
		// The level, then the 2D records; with a preview entity (Choose Helicopter's, AirStrike 3D's banner), the records up
		// to `previewSplit`, the entity in its own view (the viewport in the 800 × 600 space), then the rest
		void draw(gpu::Renderer& renderer, World& world, const std::vector<Quad2D>& quads, int width, int height,
			const Entity* preview = nullptr, size_t previewSplit = 0, const std::array<int, 4>& previewViewport = { 170, 160, 460, 270 });
		// The 2D records alone on black: a loading screen (nothing prepared: the next draw does that) or, with a world, the
		// intros' pages (the renderer prepared and the world's level textures made first, if they aren't)
		void drawLoading(gpu::Renderer& renderer, const std::vector<Quad2D>& quads, int width, int height, World* prepare = nullptr);
		// Whether draw has prepared this renderer (every pipeline state the draws use: Renderer::prepare); its first draw
		// does, after a loading screen
		bool isPrepared(const gpu::Renderer& renderer) const;
		// Options' Brightness (the gamma 0x49f898 / 0x49cb98, 0 … 1; 0.5 leaves the image as it is)
		void setBrightness(float brightness)			{ mBrightness = brightness; }
		// The 2D layer's texels sampled nearest (Hanatoka's: Options' Screen Filter Nearest) instead of the original's linear
		void setNearest2D(bool nearest)					{ mNearest2D = nearest; }
		// The touch controls' SVGs (AirStrikeTitle::mTouchArt, HudTexture::TouchArt's order): drawn rasterised at their size
		void setTouchArt(std::vector<std::span<const uint8>> art)	{ mTouchArt = std::move(art); }

	private:
		struct NormalAxes
		{
			std::array<int, 3> mFaces = {};			// cube faces 0 … 5: +x, +y, +z, -x, -y, -z
			std::array<float, 3> mWeights = {};
		};
		struct ModelCache
		{
			std::vector<gpu::Vertex> mVertices;	// per face corner
			std::vector<uint32> mNormalIndices;			// per face corner
			std::vector<NormalAxes> mNormalAxes;		// per normal
		};

		struct TerrainChunk
		{
			std::vector<gpu::Vertex> mVertices;
			std::vector<uint16> mIndices;
			float mMinY = 0.0f;
			float mMaxY = 0.0f;
		};
		struct TileSheet								// also the HUD's textures
		{
			gpu::TextureId mTexture = gpu::NO_TEXTURE;	// NO_TEXTURE if it can't load
			uint32 mWidth = 0;
			uint32 mHeight = 0;
		};
		struct TileBatch								// a chunk's tiles of one sheet
		{
			gpu::TextureId mTexture = gpu::NO_TEXTURE;
			std::vector<gpu::Vertex> mVertices;			// two triangles per tile
			std::vector<uint32> mTerrainVertices;		// per vertex its terrain vertex (the colour's)
		};

		void useRenderer(gpu::Renderer& renderer);	// another renderer or backend: the textures only forgotten
		void prepareStates(gpu::Renderer& renderer);
		void makeTextures(gpu::Renderer& renderer, World& world);
		// A skin by name, made once (NO_TEXTURE, logged, if it can't load; with `preload` quiet and not kept)
		gpu::TextureId loadTexture(gpu::Renderer& renderer, const std::string& name, bool preload = false);
		void makeTiles(gpu::Renderer& renderer);
		void drawTerrain(gpu::Renderer& renderer, World& world);
		void lightTerrainChunk(World& world, size_t chunk);
		void drawWater(gpu::Renderer& renderer, World& world);
		void drawWaterAirStrike3D(gpu::Renderer& renderer, World& world);
		void drawMark(gpu::Renderer& renderer, World& world, const Entity& e);
		void drawSkidMarks(gpu::Renderer& renderer, World& world);
		void drawShadow(gpu::Renderer& renderer, World& world, const Entity& e);
		void drawMarkVertices(gpu::Renderer& renderer, const gpu::DrawState& state, const std::vector<MarkVertex>& mark, uint32 color);
		gpu::TextureId shadowTexture(gpu::Renderer& renderer, const Shadow& shadow);
		void drawModel(gpu::Renderer& renderer, World& world, const Entity& e);
		void drawSprite(gpu::Renderer& renderer, World& world, const Entity& e);
		void drawParticleSystem(gpu::Renderer& renderer, World& world, const ParticleSystem& system);
		void drawBeam(gpu::Renderer& renderer, World& world, const Beam& beam);
		void draw2D(gpu::Renderer& renderer, std::span<const Quad2D> quads, int width, int height);
		void drawPreview(gpu::Renderer& renderer, World& world, const Entity& e, int width, int height,
			const std::array<int, 4>& viewport);
		void drawBrightness(gpu::Renderer& renderer, int width, int height);
		const TileSheet& hudTexture(gpu::Renderer& renderer, HudTexture texture);
		const TileSheet& touchTexture(gpu::Renderer& renderer, HudTexture texture, int pixels);	// remade when the size changes
		void setBlend(gpu::Renderer& renderer, gpu::DrawState& state, BlendMode blend);
		const std::vector<gpu::Vertex>& modelVertices(const Model& model);

	private:
		FileSystem& mFiles;
		EngineVersion mVersion;
		const LevelDef* mLevel = nullptr;
		gpu::Matrix mCurrentView = {};				// the view the models are drawn with (the environment map's)
		const LevelMap* mMap = nullptr;
		const Terrain* mTerrain = nullptr;
		std::vector<TerrainChunk> mChunks;
		struct WaterStrip
		{
			std::vector<gpu::Vertex> mVertices;
			std::vector<uint32> mTerrainVertices;		// per vertex its terrain vertex (the waves' z)
		};
		std::vector<std::vector<WaterStrip>> mChunkWater;	// per chunk its blocks' water strips
		float mBrightness = 0.6f;					// config.ini's default
		bool mNearest2D = false;
		float mWaterPhase = 0.0f;					// 0x2219360: + π / 10 a second

		gpu::Renderer* mRenderer = nullptr;	// the textures' renderer and generation
		uint32 mGeneration = 0;
		bool mTexturesMade = false;
		bool mStatesPrepared = false;				// on mRenderer
		std::vector<gpu::TextureId> mChunkTextures;
		gpu::TextureId mDetailTexture = gpu::NO_TEXTURE;
		std::map<uint8, TileSheet> mTileSheets;		// by set, kept like the skins
		std::vector<std::vector<TileBatch>> mChunkTiles;		// per chunk
		std::map<std::string, gpu::TextureId> mSkins;			// by name; NO_TEXTURE if it can't load
		std::map<HudTexture, TileSheet> mHudTextures;
		std::vector<std::span<const uint8>> mTouchArt;
		std::map<const Shadow*, gpu::TextureId> mShadowTextures;	// the level's shadow maps; NO_TEXTURE if none
		std::map<const Model*, ModelCache> mModels;
	};

}
