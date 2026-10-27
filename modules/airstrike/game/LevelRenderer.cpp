#include "airstrike/game/LevelRenderer.h"

#include "airstrike/formats/FileSystem.h"
#include "airstrike/formats/ModelFile.h"
#include "airstrike/formats/ParticleDefinitions.h"
#include "airstrike/formats/Texture.h"
#include "airstrike/formats/TgaImage.h"
#include "airstrike/game/View.h"
#include "airstrike/game/World.h"
#include "hanatoka/Hanahanu.h"
#include "hanatoka/svg/Svg.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/platform/gpu/GpuBackend.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <unordered_set>


namespace hanatoka::airstrike
{

	using namespace gpu;

	namespace
	{
		uint32 packColor(float r, float g, float b)
		{
			const auto byte = [](float value) { return uint32(std::clamp(int(value * 255.0f), 0, 255)); };
			return 0xff000000u | (byte(r) << 16) | (byte(g) << 8) | byte(b);
		}

		// A TGA (RGBA, bottom row first) as the renderer's texels (0xAARRGGBB, top row first)
		std::vector<uint32> texelsOf(const TgaImage& image)
		{
			std::vector<uint32> texels(size_t(image.mWidth) * image.mHeight);
			for (uint32 y = 0; y < image.mHeight; ++y)
			{
				const uint8* in = &image.mPixels[size_t(image.mHeight - 1 - y) * image.mWidth * 4];
				uint32* out = &texels[size_t(y) * image.mWidth];
				for (uint32 x = 0; x < image.mWidth; ++x, in += 4)
					out[x] = (uint32(in[3]) << 24) | (uint32(in[0]) << 16) | (uint32(in[1]) << 8) | in[2];
			}
			return texels;
		}

		// The device's defaults (0x42f620) a draw starts from: no lighting, clockwise faces culled, linear filters, fog
		// when the level has it
		DrawState defaultState(bool fog)
		{
			DrawState state;
			state.mCull = Cull::Clockwise;
			state.mFlatShading = true;			// SHADEMODE flat outside the terrain (0x437f80 sets Gouraud around it)
			state.mFog = fog;
			return state;
		}

		// R_AddEntity's lists: the models' main one and sorts 2 and 3, the sprites', the marks'
		constexpr int MAIN_LIST = 0, SPRITE_LIST = 1, SORT2_LIST = 2, SORT3_LIST = 3, MARK_LIST = 4, LIST_COUNT = 5;

		// R_AddEntity (0x430740): the list an entity's draw record goes into when G_RunEntity submits it (not FL_NODRAW):
		// models by sort (2 and 3 their own lists, the rest the main one), sprites (types 1, 3, 4) theirs, marks theirs;
		// -1 none. Shortcut: the lists' caps (512 / 128 / 256 models, 512 sprites, 128 marks) not kept
		int recordList(World& world, const Entity& e)
		{
			if ((e.mFlags & EntityFlags::REMOVED) || (uint32(scriptTruncate(world.get(e, Field::FLAGS))) & ObjectFlags::NO_DRAW))
				return -1;
			ScriptMemory& memory = world.machine().memory();
			switch (ObjectType(memory.at(e.mBlock + Field::TYPE * 4)))
			{
			case ObjectType::Model:
			{
				const uint32 sort = memory.at(e.mBlock + Field::SORT * 4);
				return (sort == 2 || sort == 3) ? int(sort) : 0;
			}
			case ObjectType::Sprite:
			case ObjectType::HSprite:
			case ObjectType::VSprite:
				return SPRITE_LIST;
			case ObjectType::Mark:
				return MARK_LIST;
			default:
				return -1;
			}
		}

		// The record's colour (the entity's, clamped) as 0xAARRGGBB, each channel × 255 truncated
		uint32 recordColor(World& world, const Entity& e)
		{
			std::array<uint32, 4> c = {};
			for (uint32 i = 0; i < 4; ++i)
				c[i] = uint32(std::clamp(world.get(e, Field::COLOR + i), 0.0f, 1.0f) * 255.0f);
			return (c[3] << 24) | (c[0] << 16) | (c[1] << 8) | c[2];
		}

		// The texture stage of models and sprites (0x435ad0): the skin × the vertex colour, alpha too
		void setSkinStage(TextureStage& stage, TextureId skin)
		{
			stage.mTexture = skin;
			stage.mColorOp = TextureOp::Modulate;
			stage.mColorArg1 = TextureArg::Texture;
			stage.mColorArg2 = TextureArg::Diffuse;
			stage.mAlphaOp = TextureOp::Modulate;
			stage.mAlphaArg1 = TextureArg::Texture;
			stage.mAlphaArg2 = TextureArg::Diffuse;
		}

		// R_SetBlendMode's (0x42fb50) states: alpha; additive (one, one); filter, a multiply (destination colour, zero)
		void setBlendState(DrawState& state, BlendMode blend)
		{
			switch (blend)
			{
			case BlendMode::Alpha:
				state.mBlend = true;
				state.mSrcBlend = Blend::SrcAlpha;
				state.mDestBlend = Blend::InvSrcAlpha;
				break;
			case BlendMode::Add:
				state.mBlend = true;
				state.mSrcBlend = Blend::One;
				state.mDestBlend = Blend::One;
				break;
			case BlendMode::Filter:
				state.mBlend = true;
				state.mSrcBlend = Blend::DestColor;
				state.mDestBlend = Blend::Zero;
				break;
			default:
				break;
			}
		}
	}

	void LevelRenderer::setLevel(const LevelDef& level, const LevelMap& map, const Terrain& terrain)
	{
		mLevel = &level;
		mMap = &map;
		mTerrain = &terrain;
		mTexturesMade = false;
		mModels.clear();

		// Per generated texture (32 map rows) the vertex rows 32n … 32n + 32. Shortcut: the original draws strips from its
		// terrain tree (0x437c60); the cells here are split as AirStrike 3D's normals assume, (v, v + 1, v + W + 1) and
		// (v, v + W + 1, v + W)
		mChunks.clear();
		mChunkWater.clear();
		mWaterPhase = 0.0f;
		const uint32 columns = terrain.mColumns;
		for (uint32 firstRow = 0; firstRow + 1 < terrain.mRows; firstRow += TERRAIN_TEXTURE_ROWS)
		{
			const uint32 rows = std::min(TERRAIN_TEXTURE_ROWS, terrain.mRows - 1 - firstRow) + 1;
			TerrainChunk chunk;
			for (uint32 row = firstRow; row < firstRow + rows; ++row)
			{
				for (uint32 column = 0; column < columns; ++column)
				{
					const size_t i = size_t(row) * columns + column;
					Vertex v;
					v.mPosition = { terrain.mPositions[i][0], terrain.mPositions[i][1], terrain.mPositions[i][2] };
					v.mNormal = { terrain.mNormals[i][0], terrain.mNormals[i][1], terrain.mNormals[i][2] };
					const std::array<uint8, 3>& c = terrain.mColors[i];
					v.mColor = 0xff000000u | (uint32(c[0]) << 16) | (uint32(c[1]) << 8) | c[2];
					v.mTexCoords0 = terrain.mTexCoords[i];
					v.mTexCoords1 = terrain.mDetailTexCoords[i];
					chunk.mVertices.push_back(v);
				}
			}
			for (uint32 row = 0; row + 1 < rows; ++row)
			{
				for (uint32 column = 0; column + 1 < columns; ++column)
				{
					const uint16 v = uint16(row * columns + column);
					const uint16 w = uint16(columns);
					chunk.mIndices.insert(chunk.mIndices.end(), { v, uint16(v + 1), uint16(v + w + 1), v, uint16(v + w + 1), uint16(v + w) });
				}
			}
			// The water's strips of the chunk's 8-row blocks (0x438650): positions at the water height, the detail
			// coordinates, alpha (the vertex's) × the level's water value, rounded; the colour (the waves' lighting, 0x41d8d0)
			// unused by the stages: left 0
			std::vector<WaterStrip> water;
			for (uint32 block = firstRow / 8; block < (firstRow + TERRAIN_TEXTURE_ROWS) / 8 && block < terrain.mWaterStrips.size(); ++block)
			{
				for (const std::vector<uint32>& indices : terrain.mWaterStrips[block])
				{
					if (indices.size() >= 0x1000)
						continue;
					WaterStrip& strip = water.emplace_back();
					for (uint32 i : indices)
					{
						Vertex v;
						v.mPosition = { terrain.mPositions[i][0], terrain.mPositions[i][1], terrain.mWaterHeight };
						v.mColor = uint32(uint8(int32(std::nearbyint(terrain.mWaterAlpha[i] * level.mWaterValue * 255.0f)))) << 24;
						v.mTexCoords1 = terrain.mDetailTexCoords[i];
						strip.mVertices.push_back(v);
						strip.mTerrainVertices.push_back(i);
					}
				}
			}
			mChunkWater.push_back(std::move(water));
			chunk.mMinY = float(firstRow) * TERRAIN_CELL_SIZE;
			chunk.mMaxY = float(firstRow + rows - 1) * TERRAIN_CELL_SIZE;
			mChunks.push_back(std::move(chunk));
		}
	}

	TextureId LevelRenderer::loadTexture(Renderer& renderer, const std::string& name, bool preload)
	{
		if (const auto it = mSkins.find(name); it != mSkins.end())
			return it->second;
		TgaImage image;
		std::string path, error;
		TextureId texture = NO_TEXTURE;
		if (airstrike::loadTexture(mFiles, name, mVersion, image, path, error))
		{
			const std::vector<uint32> texels = texelsOf(image);
			texture = renderer.createTexture(int(image.mWidth), int(image.mHeight), texels.data(), true);
		}
		else if (preload)
			return NO_TEXTURE;		// (a type that may never appear: quiet, and logged if a draw asks for it)
		else
			HANAHANU_LOG_WARNING("texture '{}': {}", name, error);
		mSkins[name] = texture;
		return texture;
	}

	bool LevelRenderer::isPrepared(const Renderer& renderer) const
	{
		return mStatesPrepared && mRenderer == &renderer && mGeneration == platform::gpu::getGeneration();
	}

	void LevelRenderer::useRenderer(Renderer& renderer)
	{
		// The renderer's textures went with an older backend: only forget them
		if (mRenderer == &renderer && mGeneration == platform::gpu::getGeneration())
			return;
		mSkins.clear();
		mHudTextures.clear();
		mShadowTextures.clear();
		mChunkTextures.clear();
		mChunkTiles.clear();
		mTileSheets.clear();
		mDetailTexture = NO_TEXTURE;
		mTexturesMade = false;
		mStatesPrepared = false;
		mRenderer = &renderer;
		mGeneration = platform::gpu::getGeneration();
	}

	void LevelRenderer::prepareStates(Renderer& renderer)
	{
		// Every combination of what a pipeline fixes (topology, depth test / writes, blend, culling, depth bias) that the
		// draws below make, whatever the level: made once per renderer, so no effect's first appearance stalls a frame
		const auto started = std::chrono::steady_clock::now();
		const auto prepare = [&](Primitive primitive, Cull cull, bool depthTest, bool depthWrite, int bias, BlendMode blend)
		{
			DrawState state = defaultState(false);
			state.mCull = cull;
			state.mDepthTest = depthTest;
			state.mDepthWrite = depthWrite;
			state.mDepthBias = bias;
			setBlendState(state, blend);
			renderer.prepare(state, primitive);
		};
		for (BlendMode blend : { BlendMode::None, BlendMode::Alpha, BlendMode::Add, BlendMode::Filter })
		{
			for (bool test : { true, false })
			{
				for (bool write : { true, false })
				{
					prepare(Primitive::TriangleList, Cull::Clockwise, test, write, 0, blend);	// models, particles, the terrain
					prepare(Primitive::TriangleList, Cull::None, test, write, 0, blend);		// models without culling, beams
					prepare(Primitive::TriangleStrip, Cull::None, test, write, 0, blend);		// sprites
				}
			}
			prepare(Primitive::TriangleList, Cull::Clockwise, true, false, 2, blend);			// marks
			prepare(Primitive::TriangleStrip, Cull::Clockwise, false, false, 0, blend);		// the 2D layer
		}
		prepare(Primitive::TriangleList, Cull::Clockwise, true, false, 1, BlendMode::Alpha);	// the terrain's tiles
		prepare(Primitive::TriangleStrip, Cull::Clockwise, true, false, 3, BlendMode::Alpha);	// skid marks
		prepare(Primitive::TriangleList, Cull::Clockwise, true, false, 4, BlendMode::Filter);	// shadows
		prepare(Primitive::TriangleStrip, Cull::Clockwise, true, true, 0, BlendMode::Alpha);	// the water
		DrawState brightness = defaultState(false);											// drawBrightness's
		brightness.mDepthTest = brightness.mDepthWrite = false;
		brightness.mBlend = true;
		brightness.mSrcBlend = Blend::DestColor;
		brightness.mDestBlend = Blend::SrcColor;
		renderer.prepare(brightness, Primitive::TriangleStrip);
		HANAHANU_LOG_INFO("level renderer: the draws' states prepared in {:.1f} ms",
			std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
	}

	void LevelRenderer::drawLoading(Renderer& renderer, const std::vector<Quad2D>& quads, int width, int height, World* prepare)
	{
		useRenderer(renderer);
		if (nullptr != prepare)
			makeTextures(renderer, *prepare);
		renderer.beginFrame(width, height);
		if (nullptr != prepare && !mStatesPrepared)
		{
			prepareStates(renderer);
			mStatesPrepared = true;
		}
		renderer.clear(true, 0xff000000u, true);
		renderer.setFog(Fog::None, 0xff000000u, 0.0f, 1.0f);
		draw2D(renderer, quads, width, height);
		drawBrightness(renderer, width, height);
		renderer.endFrame();
	}

	void LevelRenderer::makeTextures(Renderer& renderer, World& world)
	{
		useRenderer(renderer);
		if (mTexturesMade || nullptr == mLevel)
			return;
		for (TextureId texture : mChunkTextures)
			renderer.destroyTexture(texture);
		mChunkTextures.clear();
		for (const auto& [shadow, texture] : mShadowTextures)
		{
			if (NO_TEXTURE != texture)
				renderer.destroyTexture(texture);
		}
		mShadowTextures.clear();

		// The generated textures from the level's texture1 … 4 (read through the file system, the game's TGA reader)
		std::array<TgaImage, TERRAIN_TEXTURE_LAYERS> layers;
		std::array<const TgaImage*, TERRAIN_TEXTURE_LAYERS> sources = {};
		for (uint32 i = 0; i < TERRAIN_TEXTURE_LAYERS; ++i)
		{
			const std::string path = terrainTexturePath(*mLevel, i + 1);
			std::string error;
			const std::optional<std::vector<uint8>> data = mFiles.read(path);
			if (data && parseTga(path, *data, layers[i], error))
				sources[i] = &layers[i];
			else
				HANAHANU_LOG_WARNING("terrain texture '{}': {}", path, data ? error : std::string("not found"));
		}
		for (uint32 chunk = 0; chunk < terrainTextureCount(*mMap); ++chunk)
		{
			const std::vector<uint8> rgb = buildTerrainTexture(*mMap, chunk, sources);
			std::vector<uint32> texels(size_t(TERRAIN_TEXTURE_SIZE) * TERRAIN_TEXTURE_SIZE);
			for (size_t i = 0; i < texels.size(); ++i)
				texels[i] = 0xff000000u | (uint32(rgb[i * 3]) << 16) | (uint32(rgb[i * 3 + 1]) << 8) | rgb[i * 3 + 2];
			mChunkTextures.push_back(renderer.createTexture(int(TERRAIN_TEXTURE_SIZE), int(TERRAIN_TEXTURE_SIZE), texels.data(), true));
		}
		mDetailTexture = loadTexture(renderer, terrainDetailPath(*mLevel));
		makeTiles(renderer);

		// What G_StartLevel (0x40e1e0) registers per map object, made here before the first frame rather than when first
		// drawn: its shadow, whose map is rasterised on the CPU (4 to 23 ms each in a Debug build: the hitches as they came
		// into view). And every object type's skin and environment map and every particle system's textures (the original
		// loads the ones the scripts create at the create: here behind the loading screen too)
		for (const std::unique_ptr<Shadow>& shadow : world.shadows())
			shadowTexture(renderer, *shadow);
		const ObjectTable& objects = world.objects();
		for (int type = 1; type <= int(objects.size()); ++type)
		{
			const ObjectDef& def = objects.get(type);
			for (const std::string* name : { &def.mSkin, &def.mEnvironmentMap })
			{
				if (!name->empty())
					loadTexture(renderer, *name, true);
			}
		}
		if (nullptr != world.particles())
		{
			for (size_t i = 0; i < world.particles()->size(); ++i)
			{
				const ParticleDef& def = world.particles()->get(i);
				if (!def.mTexture.empty())
					loadTexture(renderer, def.mTexture, true);
				for (const std::string& name : def.mTextureSet)
				{
					if (!name.empty())
						loadTexture(renderer, name, true);
				}
			}
		}
		mTexturesMade = true;
	}

	void LevelRenderer::makeTiles(Renderer& renderer)
	{
		// R_BuildTerrainBlocks (0x41b780) / R_TerrainTile (0x41b020): per cell with a tile its corners i0 = (x, y),
		// i1 = (x + 1, y), i2 = (x + 1, y + 1), i3 = (x, y + 1) with the sheet's coordinates; drawn (0x4377d0) as the
		// triangles (i2, i3, i0), (i0, i1, i2) with the terrain's positions and colours (alpha 255) and v flipped. The
		// original batches by texture per 8-row block; one tile per cell, so the order doesn't show
		mChunkTiles.assign(mChunks.size(), {});
		if (nullptr == mTerrain || mTerrain->mColumns < 2)
			return;
		const uint32 width = mTerrain->mColumns - 1;
		for (size_t cell = 0; cell < mMap->mTiles.size(); ++cell)
		{
			const MapTile& tile = mMap->mTiles[cell];
			if (tile.mSet == 0)
				continue;
			auto [it, added] = mTileSheets.try_emplace(tile.mSet);
			if (added)
			{
				TgaImage image;
				std::string path, error;
				const std::string name = tileSheetPath(tile.mSet);
				if (airstrike::loadTexture(mFiles, name, mVersion, image, path, error))
				{
					const std::vector<uint32> texels = texelsOf(image);
					it->second = { renderer.createTexture(int(image.mWidth), int(image.mHeight), texels.data(), true), image.mWidth, image.mHeight };
				}
				else
					HANAHANU_LOG_WARNING("tile sheet '{}': {}", name, error);
			}
			const TileSheet& sheet = it->second;
			const uint32 x = uint32(cell % width), y = uint32(cell / width);
			const size_t chunk = y / TERRAIN_TEXTURE_ROWS;
			const std::optional<TileTexCoords> coords = (NO_TEXTURE != sheet.mTexture)
				? computeTileTexCoords(tile, sheet.mWidth, sheet.mHeight, mVersion) : std::nullopt;
			if (!coords || y + 1 >= mTerrain->mRows || chunk >= mChunkTiles.size())
				continue;
			std::vector<TileBatch>& batches = mChunkTiles[chunk];
			auto batch = std::find_if(batches.begin(), batches.end(), [&](const TileBatch& b) { return b.mTexture == sheet.mTexture; });
			if (batch == batches.end())
				batch = batches.insert(batches.end(), TileBatch { sheet.mTexture, {}, {} });
			const size_t v = size_t(y) * mTerrain->mColumns + x;
			const std::array<size_t, 4> corners = { v, v + 1, v + mTerrain->mColumns + 1, v + mTerrain->mColumns };
			for (int corner : { 2, 3, 0, 0, 1, 2 })
			{
				const size_t i = corners[size_t(corner)];
				Vertex out;
				out.mPosition = { mTerrain->mPositions[i][0], mTerrain->mPositions[i][1], mTerrain->mPositions[i][2] };
				const std::array<uint8, 3>& c = mTerrain->mColors[i];
				out.mColor = 0xff000000u | (uint32(c[0]) << 16) | (uint32(c[1]) << 8) | c[2];
				out.mTexCoords0 = { (*coords)[size_t(corner)][0], 1.0f - (*coords)[size_t(corner)][1] };
				batch->mVertices.push_back(out);
				batch->mTerrainVertices.push_back(uint32(i));
			}
		}
	}

	void LevelRenderer::draw(Renderer& renderer, World& world, const std::vector<Quad2D>& quads, int width, int height,
		const Entity* preview, size_t previewSplit, const std::array<int, 4>& previewViewport)
	{
		makeTextures(renderer, world);
		const View& view = world.view();
		const bool fog = nullptr != mLevel && mLevel->mFog;
		const uint32 fogColor = fog ? packColor(mLevel->mFogColor[0], mLevel->mFogColor[1], mLevel->mFogColor[2]) : 0xff000000u;

		renderer.beginFrame(width, height);
		if (!mStatesPrepared)
		{
			prepareStates(renderer);
			mStatesPrepared = true;
		}
		// (the original clears only the depth, 0x430e00: the terrain covers the view; the colour here keeps it clean)
		renderer.clear(true, fogColor, true);
		const std::array<int32, 4>& viewport = view.mSettings.mViewport;
		renderer.setViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
		renderer.setTransform(Transform::Projection, view.mProjection);
		renderer.setTransform(Transform::View, view.mView);
		renderer.setTransform(Transform::World, IDENTITY_MATRIX);
		mCurrentView = view.mView;
		// The fog (0x42f620): linear per pixel from the level's near to its far distance
		renderer.setFog(fog ? Fog::Table : Fog::None, fogColor, fog ? mLevel->mFogNear : 0.0f, fog ? mLevel->mFogFar : 1.0f);

		// The records as G_RunEntity submits them this frame: each entity before its attachments, and (G_RunEntities,
		// 0x40cdc0) an entity not yet thought has its parent thought first, so an `AttachEntity` one (the player's shield,
		// newer on the list) comes after its parent's tree
		std::array<std::vector<const Entity*>, LIST_COUNT> lists;
		std::unordered_set<const Entity*> submitted;
		const auto submit = [&](const auto& self, const Entity& e) -> void
		{
			if (!submitted.insert(&e).second)
				return;
			if (nullptr != e.mParent)
				self(self, *e.mParent);
			if (const int list = recordList(world, e); list >= 0)
				lists[size_t(list)].push_back(&e);
			for (const std::unique_ptr<Entity>& child : e.mChildren)
				self(self, *child);
		};
		for (const Entity* e : world.entities())
			submit(submit, *e);

		// R_SetupScene's order: the terrain, the marks, the skid marks, the shadows; the model lists: the main one, the
		// water, sort 2, sort 3; the particle systems, the sprites (each pass a debug marker: RenderDoc, PIX)
		renderer.beginMarker("terrain");
		if (nullptr != mTerrain)
			drawTerrain(renderer, world);
		renderer.endMarker();
		renderer.beginMarker("marks, skid marks, shadows");
		renderer.setTransform(Transform::World, IDENTITY_MATRIX);
		for (const Entity* e : lists[MARK_LIST])
			drawMark(renderer, world, *e);
		drawSkidMarks(renderer, world);
		if (nullptr != mTerrain)
		{
			for (const Entity* e : lists[MAIN_LIST])
			{
				if (nullptr != e->mModel)
					drawShadow(renderer, world, *e);
			}
			for (const Entity* e : lists[SORT2_LIST])
				drawShadow(renderer, world, *e);
		}
		renderer.endMarker();
		renderer.beginMarker("models, water");
		for (int list : { MAIN_LIST, SORT2_LIST, SORT3_LIST })
		{
			for (const Entity* e : lists[size_t(list)])
				drawModel(renderer, world, *e);
			// Shortcut: `Lightning`'s beams are sort-3 records just before their caster's own; drawn after the list
			if (list == SORT3_LIST)
			{
				renderer.setTransform(Transform::World, IDENTITY_MATRIX);
				for (const Beam& beam : world.beams())
					drawBeam(renderer, world, beam);
			}
			if (list == MAIN_LIST && nullptr != mTerrain)
			{
				renderer.setTransform(Transform::World, IDENTITY_MATRIX);
				drawWater(renderer, world);
			}
		}
		renderer.endMarker();
		renderer.beginMarker("particles, sprites");
		renderer.setTransform(Transform::World, IDENTITY_MATRIX);
		for (const ParticleSystem& system : world.particleSystems())
			drawParticleSystem(renderer, world, system);
		for (const Entity* e : lists[SPRITE_LIST])
			drawSprite(renderer, world, *e);
		renderer.endMarker();
		renderer.beginMarker("2D layer");
		const size_t split = (nullptr != preview) ? std::min(previewSplit, quads.size()) : quads.size();
		draw2D(renderer, std::span<const Quad2D>(quads).first(split), width, height);
		if (nullptr != preview)
		{
			drawPreview(renderer, world, *preview, width, height, previewViewport);
			draw2D(renderer, std::span<const Quad2D>(quads).subspan(split), width, height);
		}
		drawBrightness(renderer, width, height);
		renderer.endMarker();
		renderer.endFrame();
	}

	void LevelRenderer::drawBrightness(Renderer& renderer, int width, int height)
	{
		// 0x430eb0 at the frame's end (0x431110, before EndScene), over the 2D layer's transforms: a quad over the screen in
		// grey c = (int)(the brightness × 255), no texture, blended DESTCOLOR / SRCCOLOR: every pixel × 2c / 255 (0.5
		// leaves it, config.ini's 0.6 brightens by 1.2, 0 is black)
		DrawState state = defaultState(false);
		state.mDepthTest = false;
		state.mDepthWrite = false;
		state.mBlend = true;
		state.mSrcBlend = Blend::DestColor;
		state.mDestBlend = Blend::SrcColor;
		state.mStages[0].mColorOp = TextureOp::SelectArg2;
		state.mStages[0].mColorArg2 = TextureArg::Diffuse;
		const uint32 c = uint32(std::clamp(int(mBrightness * 255.0f), 0, 255));
		const uint32 color = 0xff000000u | (c << 16) | (c << 8) | c;
		const auto corner = [color](float x, float y)
		{
			Vertex out;
			out.mPosition = { x, y, 0.0f };
			out.mColor = color;
			return out;
		};
		// Without the original's Direct3D 9 half-pixel shift (as draw2D); over the whole image, past the 4:3 layer's sides
		const Rect2D area = layer2DRect(width, height);
		const float x0 = -float(area.mX) * SCREEN_2D_WIDTH / float(area.mWidth), x1 = float(width - area.mX) * SCREEN_2D_WIDTH / float(area.mWidth);
		const float y0 = -float(area.mY) * SCREEN_2D_HEIGHT / float(area.mHeight), y1 = float(height - area.mY) * SCREEN_2D_HEIGHT / float(area.mHeight);
		const std::array<Vertex, 4> vertices = { corner(x0, y0), corner(x0, y1), corner(x1, y0), corner(x1, y1) };
		renderer.draw(state, Primitive::TriangleStrip, vertices.data(), uint32(vertices.size()));
	}

	void LevelRenderer::drawPreview(Renderer& renderer, World& world, const Entity& e, int width, int height,
		const std::array<int, 4>& viewport)
	{
		// 0x4079c0: R_SetupScene (0x430a20) again with a view record of its own, models only (+0x34): the depth cleared
		// (0x430e00), the viewport of the 800 × 600 layer (Choose Helicopter's (170, 160) 460 × 270; the original: × the
		// display's width / 800, both axes; here per axis, as the 2D layer is stretched), the field of view 60, the camera
		// at the origin unturned (the far plane as the level's); the entity and its attachments in the main lists' way,
		// then their sprites: R_SetupScene skips the terrain, marks, shadows, water and particles with +0x34, not the
		// sprite pass (0x42fe80), so the helicopter's attached light sprites (its red nose and tail glows) show.
		// (AirStrike 3D's banner, 0x401b30: the same with its own viewport, through 0x40e0d0, its sprites too)
		ViewSettings settings = world.view().mSettings;
		const Rect2D area = layer2DRect(width, height);
		const float sx = float(area.mWidth) / SCREEN_2D_WIDTH, sy = float(area.mHeight) / SCREEN_2D_HEIGHT;
		settings.mViewport = { area.mX + int32(float(viewport[0]) * sx), area.mY + int32(float(viewport[1]) * sy),
			int32(float(viewport[2]) * sx), int32(float(viewport[3]) * sy) };
		settings.mWindowWidth = width;
		settings.mWindowHeight = height;
		settings.mFieldOfView = 60.0f;
		settings.mPosition = {};
		settings.mAngles = {};
		const View view = setupView(settings);
		renderer.clear(false, 0, true);
		renderer.setViewport(settings.mViewport[0], settings.mViewport[1], settings.mViewport[2], settings.mViewport[3]);
		renderer.setTransform(Transform::Projection, view.mProjection);
		renderer.setTransform(Transform::View, view.mView);
		mCurrentView = view.mView;
		std::vector<const Entity*> sprites;
		const auto drawTree = [&](const auto& self, const Entity& entity) -> void
		{
			if (const int list = recordList(world, entity); list == SPRITE_LIST)
				sprites.push_back(&entity);
			else if (list >= 0 && list != MARK_LIST)
				drawModel(renderer, world, entity);
			for (const std::unique_ptr<Entity>& child : entity.mChildren)
				self(self, *child);
		};
		drawTree(drawTree, e);
		for (const Entity* sprite : sprites)
			drawSprite(renderer, world, *sprite);
	}

	void LevelRenderer::drawBeam(Renderer& renderer, World& world, const Beam& beam)
	{
		// 0x433260 (a model record with render flag 0x1000): no depth test, no culling, additive, gfx\lightning2.tga ×
		// white. Two crossed quads 16 wide from the start to the end: across a perpendicular p of the direction d, and
		// across q = p × d; u from `time` × 3 at the start, one repeat per 96 units, v 1 on the − side, 0 on the +
		DrawState state = defaultState(nullptr != mLevel && mLevel->mFog);
		state.mDepthTest = false;
		state.mCull = Cull::None;
		setBlend(renderer, state, BlendMode::Add);
		setSkinStage(state.mStages[0], loadTexture(renderer, "gfx\\lightning2.tga"));

		const Vector3& a = beam.mFrom;
		const Vector3& b = beam.mTo;
		Vector3 d = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
		const float repeats = float(double(normalizeVectorSingle(d)) / 96.0);
		const Vector3 p = perpendicularVector(d);
		const Vector3 q = { p[1] * d[2] - p[2] * d[1], p[2] * d[0] - p[0] * d[2], p[0] * d[1] - p[1] * d[0] };
		const float u0 = float(double(world.clock()) * 3.0);
		const float u1 = u0 + repeats;
		std::array<Vertex, 8> vertices;
		const auto corner = [&](size_t i, const Vector3& at, const Vector3& across, float side, float u, float v)
		{
			for (size_t k = 0; k < 3; ++k)
				vertices[i].mPosition[k] = at[k] + side * (across[k] * 8.0f);
			vertices[i].mColor = 0xffffffffu;
			vertices[i].mTexCoords0 = { u, v };
		};
		for (size_t quad = 0; quad < 2; ++quad)
		{
			const Vector3& across = (quad == 0) ? p : q;
			corner(quad * 4 + 0, a, across, -1.0f, u0, 1.0f);
			corner(quad * 4 + 1, a, across, 1.0f, u0, 0.0f);
			corner(quad * 4 + 2, b, across, 1.0f, u1, 0.0f);
			corner(quad * 4 + 3, b, across, -1.0f, u1, 1.0f);
		}
		static constexpr std::array<uint16, 12> INDICES = { 0, 1, 2, 2, 3, 0, 4, 5, 6, 6, 7, 4 };
		renderer.draw(state, Primitive::TriangleList, vertices.data(), uint32(vertices.size()), INDICES.data(), uint32(INDICES.size()));
	}

	const LevelRenderer::TileSheet& LevelRenderer::hudTexture(Renderer& renderer, HudTexture texture)
	{
		const auto [it, added] = mHudTextures.try_emplace(texture);
		if (added && texture != HudTexture::None)
		{
			const HudTextureFile file = hudTextureFile(texture);
			TgaImage image;
			std::string path, error;
			if (airstrike::loadTexture(mFiles, file.mPath, mVersion, image, path, error))
			{
				const std::vector<uint32> texels = texelsOf(image);
				it->second = { renderer.createTexture(int(image.mWidth), int(image.mHeight), texels.data(), file.mMipmaps),
					image.mWidth, image.mHeight };
			}
			else
				HANAHANU_LOG_WARNING("texture '{}': {}", file.mPath, error);
		}
		return it->second;
	}

	const LevelRenderer::TileSheet& LevelRenderer::touchTexture(Renderer& renderer, HudTexture texture, int pixels)
	{
		pixels = std::clamp(pixels, 1, 4096);
		TileSheet& sheet = mHudTextures[texture];
		if (sheet.mWidth == uint32(pixels))
			return sheet;
		if (sheet.mTexture != NO_TEXTURE)
			renderer.destroyTexture(sheet.mTexture);
		sheet = {};
		sheet.mWidth = sheet.mHeight = uint32(pixels);			// (also when it fails: not tried again at this size)
		const size_t art = size_t(texture) - size_t(HudTexture::TouchArt);
		if (const std::vector<uint32> texels = (art < mTouchArt.size()) ? rasterizeSvg(mTouchArt[art], pixels, pixels) : std::vector<uint32>();
			!texels.empty())
			sheet.mTexture = renderer.createTexture(pixels, pixels, texels.data(), false);
		return sheet;
	}

	void LevelRenderer::draw2D(Renderer& renderer, std::span<const Quad2D> quads, int width, int height)
	{
		// R_Setup2D (0x430880): the viewport the whole screen, an orthographic projection of 800 × 600 with y down
		// (D3DXMatrixOrthoOffCenterLH, z ±99,999), view and world identity, no depth; fog off. The culling stays the
		// device's (clockwise faces): a quad of negative width is mirrored to clockwise and culled, as the original's.
		// (Hanatoka's Aspect Ratio: the 800 × 600 at 4:3 in the image's middle, the projection reaching past its sides)
		renderer.setViewport(0, 0, width, height);
		constexpr float Z_RANGE = 99999.0f;
		const Rect2D area = layer2DRect(width, height);
		const float layerWidth = SCREEN_2D_WIDTH * float(width) / float(area.mWidth);
		const float layerHeight = SCREEN_2D_HEIGHT * float(height) / float(area.mHeight);
		const float left = float(area.mX) * SCREEN_2D_WIDTH / float(area.mWidth), top = float(area.mY) * SCREEN_2D_HEIGHT / float(area.mHeight);
		const float right = layerWidth - SCREEN_2D_WIDTH - left;
		renderer.setTransform(Transform::Projection, { 2.0f / layerWidth, 0, 0, 0, 0, -2.0f / layerHeight, 0, 0,
			0, 0, 1.0f / (2.0f * Z_RANGE), 0, 2.0f * left / layerWidth - 1.0f, 1.0f - 2.0f * top / layerHeight, 0.5f, 1 });
		renderer.setTransform(Transform::View, IDENTITY_MATRIX);
		renderer.setTransform(Transform::World, IDENTITY_MATRIX);

		for (const Quad2D& quad : quads)
		{
			// R_Draw2DQuad (0x42e1c0): the blend, the texture × the colour (none: the colour alone, 0x435a30), the corners
			// (moved by half a pixel there, see below), a strip of four with the texture's rectangle (v flipped)
			DrawState state = defaultState(false);
			state.mDepthTest = false;
			state.mDepthWrite = false;
			setBlend(renderer, state, quad.mBlend);
			TextureStage& stage = state.mStages[0];
			stage.mLinear = state.mStages[1].mLinear = !mNearest2D;
			float w = quad.mWidth, h = quad.mHeight;
			std::array<float, 4> rect = quad.mTexRect;
			if (quad.mTexture == HudTexture::None)
			{
				stage.mColorOp = TextureOp::SelectArg2;
				stage.mColorArg2 = TextureArg::Diffuse;
			}
			else
			{
				// (the touch controls' SVGs at their size in the image's pixels)
				const TileSheet& sheet = isTouchArt(quad.mTexture)
					? touchTexture(renderer, quad.mTexture, int(std::lround(std::abs(w) * float(area.mWidth) / SCREEN_2D_WIDTH)))
					: hudTexture(renderer, quad.mTexture);
				setSkinStage(stage, sheet.mTexture);
				if (quad.mTextureSize && sheet.mWidth > 0 && sheet.mHeight > 0)
				{
					// 0x417c60: the texture's size, its rectangle inset by half a texel
					w = float(sheet.mWidth);
					h = float(sheet.mHeight);
					rect = { 0.5f / w, 0.5f / h, 1.0f - 0.5f / w, 1.0f - 0.5f / h };
				}
				else if (quad.mTexelRect && sheet.mWidth > 0 && sheet.mHeight > 0)
				{
					// 0x417b60: texels u, v (from the image's top), width, height over the texture's size, v up
					const float sw = float(sheet.mWidth), sh = float(sheet.mHeight);
					rect = { quad.mTexRect[0] / sw, 1.0f - quad.mTexRect[1] / sh - quad.mTexRect[3] / sh,
						quad.mTexRect[0] / sw + quad.mTexRect[2] / sw, 1.0f - quad.mTexRect[1] / sh };
				}
				if (quad.mTexture2 != HudTexture::None)
				{
					// 0x435bf0: stage 1 the second texture (its own coordinates) over stage 0's texture × colour, by the
					// record's op; alpha modulated
					TextureStage& second = state.mStages[1];
					setSkinStage(second, hudTexture(renderer, quad.mTexture2).mTexture);
					second.mColorOp = (quad.mStage2 == 1) ? TextureOp::BlendTextureAlpha : (quad.mStage2 == 2) ? TextureOp::Add
						: (quad.mStage2 == 3) ? TextureOp::Modulate : TextureOp::SelectArg1;
					second.mColorArg1 = TextureArg::Texture;
					second.mColorArg2 = TextureArg::Current;
					second.mAlphaOp = TextureOp::Modulate;
					second.mAlphaArg1 = TextureArg::Texture;
					second.mAlphaArg2 = TextureArg::Current;
					second.mTexCoords = TexCoordSource::Set1;
				}
			}
			const auto channel = [&](size_t i) { return uint32(std::clamp(int(quad.mColor[i] * 255.0f), 0, 255)); };
			const uint32 color = (channel(3) << 24) | (channel(0) << 16) | (channel(1) << 8) | channel(2);
			// The original's −0.5 is Direct3D 9's texel-to-pixel shift; the backends' pixel centres are already at +0.5, so
			// the quad stays where it is (shifted, every texel straddled two pixels: the text blurred)
			float x = quad.mX, y = quad.mY;
			// (Hanatoka's anchors: the 4:3 layer's sides moved out to a wider image's edges)
			if (quad.mAnchor == Anchor::Left || quad.mAnchor == Anchor::Across)
				x -= left;
			if (quad.mAnchor == Anchor::Right)
				x += right;
			if (quad.mAnchor == Anchor::Across)
				w += left + right;
			// Hanatoka's: an upright quad's edges snapped to whole image pixels at the image's scale (the original's 800 × 600
			// edges fall between pixels at other sizes: half-covered pixels, softer edges)
			if (quad.mAngle == 0.0f)
			{
				const float sx = float(area.mWidth) / SCREEN_2D_WIDTH, sy = float(area.mHeight) / SCREEN_2D_HEIGHT;
				const float x1 = std::round((x + w) * sx) / sx, y1 = std::round((y + h) * sy) / sy;
				x = std::round(x * sx) / sx;
				y = std::round(y * sy) / sy;
				w = x1 - x;
				h = y1 - y;
			}
			// An angle turns the quad about its centre (the world matrix Translation(−c) × RotationZ × Translation(c))
			const float radians = float(double(quad.mAngle) * 3.1415927 / 180.0);
			const float cosine = std::cos(radians), sine = std::sin(radians);
			const float cx0 = x + w * 0.5f, cy0 = y + h * 0.5f;
			const std::array<float, 4>& rect2 = quad.mTexRect2;
			const auto corner = [&](float cx, float cy, float u, float v, float u2, float v2)
			{
				Vertex out;
				out.mPosition = { cx, cy, 0.0f };
				if (quad.mAngle != 0.0f)
					out.mPosition = { cx0 + (cx - cx0) * cosine - (cy - cy0) * sine, cy0 + (cx - cx0) * sine + (cy - cy0) * cosine, 0.0f };
				out.mColor = color;
				out.mTexCoords0 = { u, 1.0f - v };
				out.mTexCoords1 = { u2, 1.0f - v2 };
				return out;
			};
			const std::array<Vertex, 4> vertices = { corner(x, y, rect[0], rect[3], rect2[0], rect2[3]),
				corner(x, y + h, rect[0], rect[1], rect2[0], rect2[1]), corner(x + w, y, rect[2], rect[3], rect2[2], rect2[3]),
				corner(x + w, y + h, rect[2], rect[1], rect2[2], rect2[1]) };
			renderer.draw(state, Primitive::TriangleStrip, vertices.data(), uint32(vertices.size()));
		}
	}

	void LevelRenderer::drawTerrain(Renderer& renderer, World& world)
	{
		// 0x437f80 / 0x437c60 / 0x4362a0: Gouraud shading; stage 0 the chunk's generated texture × the vertex colour (the
		// sunlight), stage 1 that plus the detail texture, signed (add signed where the card has it, as every card has:
		// the device's TextureOpCaps, else modulate 2×, else modulate), no alpha
		DrawState state = defaultState(nullptr != mLevel && mLevel->mFog);
		state.mFlatShading = false;
		TextureStage& base = state.mStages[0];
		base.mColorOp = TextureOp::Modulate;
		base.mColorArg1 = TextureArg::Texture;
		base.mColorArg2 = TextureArg::Diffuse;
		TextureStage& detail = state.mStages[1];
		detail.mTexture = mDetailTexture;
		detail.mColorOp = (NO_TEXTURE != mDetailTexture) ? TextureOp::AddSigned : TextureOp::Disable;
		detail.mColorArg1 = TextureArg::Texture;
		detail.mColorArg2 = TextureArg::Current;
		detail.mTexCoords = TexCoordSource::Set1;

		// The tiles (0x4377d0, after the terrain under them): Gouraud, blend mode 1 (alpha), depth writes off, z-bias 1;
		// the sheet × the vertex colour, alpha too
		DrawState tileState = defaultState(nullptr != mLevel && mLevel->mFog);
		tileState.mFlatShading = false;
		tileState.mDepthWrite = false;
		tileState.mDepthBias = 1;
		const auto drawTiles = [&](const std::vector<TileBatch>& batches)
		{
			setBlend(renderer, tileState, BlendMode::Alpha);
			for (const TileBatch& batch : batches)
			{
				setSkinStage(tileState.mStages[0], batch.mTexture);
				renderer.draw(tileState, Primitive::TriangleList, batch.mVertices.data(), uint32(batch.mVertices.size()));
			}
		};

		const View& view = world.view();
		renderer.setTransform(Transform::World, IDENTITY_MATRIX);
		for (size_t chunk = 0; chunk < mChunks.size(); ++chunk)
		{
			const TerrainChunk& c = mChunks[chunk];
			const Vector3 min = { 0.0f, c.mMinY, mLevel->mHeightMin };
			const Vector3 max = { float(mTerrain->mColumns - 1) * TERRAIN_CELL_SIZE, c.mMaxY, mLevel->mHeightMax };
			if (!boxInFrustum(view, min, max))
				continue;
			lightTerrainChunk(world, chunk);
			base.mTexture = (chunk < mChunkTextures.size()) ? mChunkTextures[chunk] : NO_TEXTURE;
			renderer.draw(state, Primitive::TriangleList, c.mVertices.data(), uint32(c.mVertices.size()), c.mIndices.data(),
				uint32(c.mIndices.size()));
			if (chunk < mChunkTiles.size() && !mChunkTiles[chunk].empty())
				drawTiles(mChunkTiles[chunk]);
		}
	}

	void LevelRenderer::lightTerrainChunk(World& world, size_t chunk)
	{
		// The sequels' 0x41a7d0, per visible leaf each frame before its draw: every vertex's colour the sunlight plus each
		// of this frame's dynamic lights within its radius whose direction t̂ faces the vertex's normal (n · t̂ > 0):
		// (radius − distance) / radius × (0.7 n · t̂ + 0.3) × a spot's cone (as the models'), × the light's colour × 255;
		// each channel at most 255, truncated. The leaf's tiles take the same colours. AirStrike 3D's leaf draw (0x415730)
		// does the same inline
		TerrainChunk& c = mChunks[chunk];
		const size_t first = size_t(chunk) * TERRAIN_TEXTURE_ROWS * mTerrain->mColumns;
		const std::vector<DynamicLight>& lights = world.lights();
		for (size_t v = 0; v < c.mVertices.size() && first + v < mTerrain->mColors.size(); ++v)
		{
			const size_t i = first + v;
			const Vector3& p = mTerrain->mPositions[i];
			const Vector3& n = mTerrain->mNormals[i];
			std::array<float, 3> sum = {};
			for (const DynamicLight& light : lights)
			{
				Vector3 to = { light.mPosition[0] - p[0], light.mPosition[1] - p[1], light.mPosition[2] - p[2] };
				const float distance = float(std::sqrt(double(to[0] * to[0] + to[1] * to[1] + to[2] * to[2])));
				if (distance != 0.0f)
				{
					const float inverse = 1.0f / distance;
					for (float& component : to)
						component = component * inverse;
				}
				float cone = 1.0f;
				if (light.mSpot)
				{
					const float s = (-to[0] * light.mDirection[0] - light.mDirection[1] * to[1]) - light.mDirection[2] * to[2];
					if (s < light.mCosOuter)
						continue;
					if (s < light.mCosInner)
						cone = (s - light.mCosOuter) / (light.mCosInner - light.mCosOuter);
				}
				const float facing = n[2] * to[2] + n[0] * to[0] + n[1] * to[1];
				if (distance > light.mRadius || !(0.0f < facing))
					continue;
				const float amount = (light.mRadius - distance) / light.mRadius * (facing * 0.7f + 0.3f) * cone;
				for (uint32 k = 0; k < 3; ++k)
					sum[k] = sum[k] + amount * light.mColor[k];
			}
			uint32 color = 0xff000000u;
			for (uint32 k = 0; k < 3; ++k)
				color |= (uint32(int32(std::min(float(mTerrain->mColors[i][k]) + sum[k] * 255.0f, 255.0f))) & 0xffu) << (16 - 8 * k);
			c.mVertices[v].mColor = color;
			c.mVertices[v].mPosition[2] = p[2];		// (TerraMorph's changes: the original draws the vertices as they are)
		}
		if (chunk < mChunkTiles.size())
			for (TileBatch& batch : mChunkTiles[chunk])
				for (size_t v = 0; v < batch.mVertices.size(); ++v)
				{
					batch.mVertices[v].mColor = c.mVertices[batch.mTerrainVertices[v] - first].mColor;
					batch.mVertices[v].mPosition[2] = c.mVertices[batch.mTerrainVertices[v] - first].mPosition[2];
				}
	}

	void LevelRenderer::drawWater(Renderer& renderer, World& world)
	{
		// R_DrawWater (0x438860, the sequels with water): the phase on; blend mode 1, Gouraud. With two texture stages
		// (every card: 0x436440) the shine texture, its colour as it is and its alpha × the vertex's, the coordinates × 2
		// and drifting; over it the water texture blended by its own alpha, × 1.5 and drifting; the alpha the vertex's
		mWaterPhase = world.machine().frameTime() * 3.1415927f * 0.1f + mWaterPhase;
		if (mVersion == EngineVersion::AirStrike3D)
		{
			drawWaterAirStrike3D(renderer, world);
			return;
		}
		if (nullptr == mLevel || !mTerrain->mWater || mChunkWater.empty())
			return;
		DrawState state = defaultState(mLevel->mFog);
		state.mFlatShading = false;
		setBlend(renderer, state, BlendMode::Alpha);
		const float phase = mWaterPhase;
		const auto sine = [](float x) { return float(std::sin(double(x))); };
		TextureStage& shine = state.mStages[0];
		shine.mTexture = mLevel->mWaterShine.empty() ? NO_TEXTURE : loadTexture(renderer, mLevel->mWaterShine);
		shine.mColorOp = TextureOp::SelectArg1;
		shine.mColorArg1 = TextureArg::Texture;
		shine.mColorArg2 = TextureArg::Diffuse;
		shine.mAlphaOp = TextureOp::Modulate;
		shine.mAlphaArg1 = TextureArg::Texture;
		shine.mAlphaArg2 = TextureArg::Diffuse;
		shine.mTexCoords = TexCoordSource::Set1;
		shine.mTransformed = true;
		shine.mTransform = { 2, 0, 0, 0, 0, 2, 0, 0, sine(phase * 0.5f) * 0.4f + 0.2f, sine(phase * 0.25f) * -0.2f - 0.3f, 0, 0, 0, 0, 0, 1 };
		TextureStage& water = state.mStages[1];
		water.mTexture = loadTexture(renderer, mLevel->mWaterTexture);
		water.mColorOp = TextureOp::BlendTextureAlpha;
		water.mColorArg1 = TextureArg::Texture;
		water.mColorArg2 = TextureArg::Current;
		water.mAlphaOp = TextureOp::SelectArg2;
		water.mAlphaArg1 = TextureArg::Texture;
		water.mAlphaArg2 = TextureArg::Diffuse;
		water.mTexCoords = TexCoordSource::Set1;
		water.mTransformed = true;
		water.mTransform = { 1.5f, 0, 0, 0, 0, 1.5f, 0, 0, sine(phase) * 0.4f, sine(phase * 0.5f) * 0.4f, 0, 0, 0, 0, 0, 1 };

		const View& view = world.view();
		for (size_t chunk = 0; chunk < mChunks.size() && chunk < mChunkWater.size(); ++chunk)
		{
			const TerrainChunk& c = mChunks[chunk];
			const Vector3 min = { 0.0f, c.mMinY, mLevel->mHeightMin };
			const Vector3 max = { float(mTerrain->mColumns - 1) * TERRAIN_CELL_SIZE, c.mMaxY, mLevel->mHeightMax };
			if (!boxInFrustum(view, min, max))
				continue;
			// The waves (R_WaterWaves 0x41d8d0, per visible leaf before its draw) at the clock
			for (WaterStrip& strip : mChunkWater[chunk])
			{
				for (size_t v = 0; v < strip.mVertices.size(); ++v)
					strip.mVertices[v].mPosition[2] = waveHeight(*mTerrain, strip.mTerrainVertices[v], world.clock());
				renderer.draw(state, Primitive::TriangleStrip, strip.mVertices.data(), uint32(strip.mVertices.size()));
			}
		}
	}

	void LevelRenderer::drawWaterAirStrike3D(Renderer& renderer, World& world)
	{
		// R_DrawWater (AirStrike 3D's January build 0x4160d0; docs/game/rendering.md): per visible 8-row block a flat quad
		// 1280 × 320 at the water height + sin φ, the water texture repeated 8 × 2 and drifting by the texture matrix
		// (0.4 sin φ, 0.4 sin(φ / 2)), alpha-blended in one colour: the sun's × its normalised direction's z + the ambient,
		// alpha the level's water value. The block list holds every visible block: the terrain hides it where higher.
		// (OpenGL's t is from the image's bottom: v = −t here, the drift's v negated)
		if (nullptr == mLevel || !mTerrain->mWater || mChunks.empty())
			return;
		DrawState state = defaultState(mLevel->mFog);
		state.mCull = Cull::None;
		setBlend(renderer, state, BlendMode::Alpha);
		const float phase = mWaterPhase;
		const float wave = float(std::sin(double(phase)));
		TextureStage& stage = state.mStages[0];
		setSkinStage(stage, loadTexture(renderer, mLevel->mWaterTexture));
		stage.mTransformed = true;
		stage.mTransform = { 1, 0, 0, 0, 0, 1, 0, 0, 0.4f * wave, -0.4f * float(std::sin(double(phase) * 0.5)), 0, 0, 0, 0, 0, 1 };
		Vector3 sun = { mLevel->mSun[3], mLevel->mSun[4], mLevel->mSun[5] };
		normalizeVectorSingle(sun);
		const auto channel = [&](size_t i) { return std::clamp(mLevel->mSun[i] * sun[2] + mLevel->mSun[6 + i], 0.0f, 1.0f); };
		const uint32 color = (packColor(channel(0), channel(1), channel(2)) & 0xffffffu)
			| (uint32(std::clamp(mLevel->mWaterValue, 0.0f, 1.0f) * 255.0f) << 24);
		const float z = mTerrain->mWaterHeight + wave;

		const View& view = world.view();
		for (const TerrainChunk& c : mChunks)
		{
			const Vector3 min = { 0.0f, c.mMinY, mLevel->mHeightMin };
			const Vector3 max = { float(mTerrain->mColumns - 1) * TERRAIN_CELL_SIZE, c.mMaxY, mLevel->mHeightMax };
			if (!boxInFrustum(view, min, max))
				continue;
			// (the chunk's 8-row blocks, as the original's leaves)
			for (float y0 = c.mMinY; y0 < c.mMaxY; y0 += 320.0f)
			{
				const auto corner = [&](float x, float y, float u, float v)
				{
					Vertex out;
					out.mPosition = { x, y, z };
					out.mNormal = { 0.0f, 0.0f, 1.0f };
					out.mColor = color;
					out.mTexCoords0 = { u, v };
					return out;
				};
				// (GL_QUADS' corners as a strip: a state prepareStates has)
				const std::array<Vertex, 4> quad = { corner(0.0f, y0, 0.0f, 0.0f), corner(1280.0f, y0, 8.0f, 0.0f),
					corner(0.0f, y0 + 320.0f, 0.0f, -2.0f), corner(1280.0f, y0 + 320.0f, 8.0f, -2.0f) };
				renderer.draw(state, Primitive::TriangleStrip, quad.data(), uint32(quad.size()));
			}
		}
	}

	const std::vector<Vertex>& LevelRenderer::modelVertices(const Model& model)
	{
		ModelCache& cache = mModels[&model];
		if (!cache.mVertices.empty() || model.mFaces.empty())
			return cache.mVertices;
		// Each face's corners; the sequels' Direct3D flips v (docs/formats/mdl.md)
		for (size_t f = 0; f < model.mFaces.size(); ++f)
		{
			const ModelFace& face = model.mFaces[f];
			for (int k = 0; k < 3; ++k)
			{
				Vertex v;
				const uint16 index = face.mVertices[size_t(k)];
				if (index < model.mVertices.size())
					v.mPosition = { model.mVertices[index][0], model.mVertices[index][1], model.mVertices[index][2] };
				const size_t normal = model.mSmoothNormals ? index : f;
				if (normal < model.mNormals.size())
					v.mNormal = { model.mNormals[normal][0], model.mNormals[normal][1], model.mNormals[normal][2] };
				const uint16 uv = face.mTexCoords[size_t(k)];
				if (uv < model.mTexCoords.size())
					v.mTexCoords0 = { model.mTexCoords[uv][0], 1.0f - model.mTexCoords[uv][1] };
				cache.mVertices.push_back(v);
				cache.mNormalIndices.push_back(uint32(normal));
			}
		}
		// R_ModelNormalAxes (0x4180a0): per normal the three cube faces it faces (the axis, + 3 for a negative component)
		// and their weights from its angles to the x and z axes: a = acos |x| / 90 degrees, c = acos |z| / 90 degrees;
		// x: c (1 - a), y: a c, z: 1 - c
		for (const ModelVector& n : model.mNormals)
		{
			NormalAxes axes;
			std::array<float, 3> absolute = {};
			for (int i = 0; i < 3; ++i)
			{
				const bool negative = 0.0f > n[size_t(i)];
				axes.mFaces[size_t(i)] = i + (negative ? 3 : 0);
				absolute[size_t(i)] = negative ? n[size_t(i)] * -1.0f : n[size_t(i)];
			}
			const float a = float(std::acos(double(absolute[0])) / 1.5707963267948966);
			const float c = float(std::acos(double(absolute[2])) / 1.5707963267948966);
			axes.mWeights = { c - a * c, a * c, 1.0f - c };
			cache.mNormalAxes.push_back(axes);
		}
		return cache.mVertices;
	}

	void LevelRenderer::drawMarkVertices(Renderer& renderer, const DrawState& state, const std::vector<MarkVertex>& mark, uint32 color)
	{
		// 0x4331f0: the mark's vertices with one colour, a triangle list (fewer than 0x1000 vertices)
		if (mark.empty() || mark.size() >= 0x1000)
			return;
		std::vector<Vertex> vertices(mark.size());
		for (size_t i = 0; i < mark.size(); ++i)
		{
			vertices[i].mPosition = mark[i].mPosition;
			vertices[i].mColor = color;
			vertices[i].mTexCoords0 = mark[i].mTexCoords;
		}
		renderer.draw(state, Primitive::TriangleList, vertices.data(), uint32(vertices.size()));
	}

	void LevelRenderer::drawMark(Renderer& renderer, World& world, const Entity& e)
	{
		// R_DrawMarks (0x42ff70): depth writes off, z-bias 2; per mark its blend, its skin × the record's colour
		const ObjectDef& def = world.objects().get(e.mType);
		DrawState state = defaultState(nullptr != mLevel && mLevel->mFog);
		state.mDepthWrite = false;
		state.mDepthBias = 2;
		setBlend(renderer, state, def.mBlend);
		setSkinStage(state.mStages[0], def.mSkin.empty() ? NO_TEXTURE : loadTexture(renderer, def.mSkin));
		drawMarkVertices(renderer, state, e.mMark, recordColor(world, e));
	}

	void LevelRenderer::drawSkidMarks(Renderer& renderer, World& world)
	{
		// 0x430280 / 0x4300e0: blend mode 1, depth writes off, z-bias 3, Gouraud; per mark (as the update listed them) its
		// texture × the colour, a strip of its points' left and right edges (fewer than 0x1000 vertices): white, alpha by
		// the point's age, u 0 and 1, v the mark's length there / its width
		if (world.skidMarksToDraw().empty())
			return;
		DrawState state = defaultState(nullptr != mLevel && mLevel->mFog);
		state.mFlatShading = false;
		state.mDepthWrite = false;
		state.mDepthBias = 3;
		setBlend(renderer, state, BlendMode::Alpha);
		std::vector<Vertex> vertices;
		for (const SkidMark& mark : world.skidMarksToDraw())
		{
			if (mark.mCount <= 0 || mark.mCount * 2 >= 0x1000)
				continue;
			setSkinStage(state.mStages[0], mark.mTexture.empty() ? NO_TEXTURE : loadTexture(renderer, mark.mTexture));
			const float repeat = 1.0f / mark.mWidth;
			vertices.clear();
			for (int32 i = 0; i < mark.mCount; ++i)
			{
				const SkidPoint& point = mark.mPoints[size_t(i)];
				const uint32 color = (uint32(int64(std::nearbyint(skidPointAlpha(point.mAge) * 255.0f))) << 24) | 0xffffffu;	// rounded (FISTP)
				const float v = point.mDistance * repeat;
				Vertex left, right;
				left.mPosition = point.mLeft;
				left.mColor = color;
				left.mTexCoords0 = { 0.0f, v };
				right.mPosition = point.mRight;
				right.mColor = color;
				right.mTexCoords0 = { 1.0f, v };
				vertices.push_back(left);
				vertices.push_back(right);
			}
			renderer.draw(state, Primitive::TriangleStrip, vertices.data(), uint32(vertices.size()));
		}
	}

	TextureId LevelRenderer::shadowTexture(Renderer& renderer, const Shadow& shadow)
	{
		if (const auto it = mShadowTextures.find(&shadow); it != mShadowTextures.end())
			return it->second;
		// The silhouette masked by the shadow's skin, else the model's own texture (0x4366f0); one level, no mipmaps
		TextureId texture = NO_TEXTURE;
		if (nullptr != shadow.mModel)
		{
			const std::string& name = !shadow.mSkin.empty() ? shadow.mSkin : shadow.mModel->mTexture;
			TgaImage skin;
			std::string path, error;
			const bool masked = !name.empty() && airstrike::loadTexture(mFiles, name, mVersion, skin, path, error);
			const std::vector<uint32> texels = renderShadowMap(*shadow.mModel, shadow.mShape, masked ? &skin : nullptr);
			if (!texels.empty())
				texture = renderer.createTexture(shadow.mShape.mWidth, shadow.mShape.mHeight, texels.data(), false);
		}
		mShadowTextures[&shadow] = texture;
		return texture;
	}

	void LevelRenderer::drawShadow(Renderer& renderer, World& world, const Entity& e)
	{
		// R_DrawShadows (0x430440): blend 3 (a multiply, the fog white), z-bias 4, depth writes off; the shadow map × white
		// on a mark: a planar shadow's (kind 7) built each frame under the entity, turned by its yaw; a projected one's
		// (kind 1) where it spawned. Kind 4 (0x430340) sets a texture matrix and draws nothing
		if (nullptr == e.mShadow)
			return;
		const ShadowShape& shape = e.mShadow->mShape;
		std::vector<MarkVertex> planar;
		const std::vector<MarkVertex>* mark = &e.mShadowMark;
		if (shape.mKind == 7)
		{
			planar = buildTurnedMark(*mTerrain, shape.mMinX, shape.mMinY, shape.mMaxX, shape.mMaxY,
				world.getVector(e, Field::WORLD_POSITION), world.get(e, Field::ANGLES + 2));
			mark = &planar;
		}
		else if (shape.mKind != 1)
			return;
		if (mark->empty())
			return;
		DrawState state = defaultState(nullptr != mLevel && mLevel->mFog);
		state.mDepthWrite = false;
		state.mDepthBias = 4;
		setBlend(renderer, state, BlendMode::Filter);
		setSkinStage(state.mStages[0], shadowTexture(renderer, *e.mShadow));
		drawMarkVertices(renderer, state, *mark, 0xffffffffu);
	}

	void LevelRenderer::setBlend(Renderer& renderer, DrawState& state, BlendMode blend)
	{
		// R_SetBlendMode (0x42fb50): the blend, the fog black for additive, white for filter
		setBlendState(state, blend);
		if (nullptr != mLevel && mLevel->mFog)
		{
			const uint32 fogColor = (blend == BlendMode::Add) ? 0xff000000u : (blend == BlendMode::Filter) ? 0xffffffffu
				: packColor(mLevel->mFogColor[0], mLevel->mFogColor[1], mLevel->mFogColor[2]);
			renderer.setFog(Fog::Table, fogColor, mLevel->mFogNear, mLevel->mFogFar);
		}
	}

	void LevelRenderer::drawModel(Renderer& renderer, World& world, const Entity& e)
	{
		ScriptMemory& memory = world.machine().memory();
		if (nullptr == e.mModel)
			return;
		const uint32 flags = memory.at(e.mBlock + Field::RENDER_FLAGS * 4);
		const ObjectDef& def = world.objects().get(e.mType);

		// The world matrix (0x433f40): the record's scale (when above 0.001), its axes and position
		const Vector3 position = world.getVector(e, Field::WORLD_POSITION);
		const float scaleField = world.get(e, Field::DEFINITION_SCALE);
		const float scale = (double(scaleField) > 0.001) ? scaleField : 1.0f;
		Matrix matrix = IDENTITY_MATRIX;
		for (uint32 row = 0; row < 3; ++row)
		{
			for (uint32 column = 0; column < 3; ++column)
				matrix[row * 4 + column] = world.get(e, Field::AXES + row * 3 + column) * scale;
			matrix[12 + row] = position[row];
		}
		renderer.setTransform(Transform::World, matrix);

		const bool fog = nullptr != mLevel && mLevel->mFog;
		DrawState state = defaultState(fog);
		if (flags & RenderFlags::NO_CULLING)
			state.mCull = Cull::None;
		state.mDepthTest = !(flags & RenderFlags::NO_DEPTH_TEST);
		state.mDepthWrite = !(flags & RenderFlags::NO_DEPTH_WRITE);
		state.mFlatShading = !e.mModel->mSmoothNormals;		// Gouraud for a model with smooth normals
		setBlend(renderer, state, def.mBlend);

		// The texture stage (0x435ad0: texture × colour, alpha too; render flag 0x80: the colour alone, 0x435a30)
		TextureStage& stage = state.mStages[0];
		if (flags & 0x80)
		{
			stage.mColorOp = TextureOp::SelectArg2;
			stage.mColorArg2 = TextureArg::Diffuse;
		}
		else
		{
			const std::string& skin = !def.mSkin.empty() ? def.mSkin : e.mModel->mTexture;
			setSkinStage(stage, skin.empty() ? NO_TEXTURE : loadTexture(renderer, skin));
		}

		// The vertex colours: with RF_NOLIGHTING the record's colour (the entity's colour, clamped), else R_LightModel
		// (0x433800): six cube faces from the ambient, the sun's colour times its direction in the model's axes added to
		// the faces it shines on; per normal its three faces by weight, each channel at most 1, × 255 truncated, alpha
		// 255; then the dynamic lights
		std::vector<Vertex> vertices = modelVertices(*e.mModel);
		const ModelCache& cache = mModels[e.mModel];

		// The environment map (render flag 0x20): per normal (made absolute at load, R_ModelNormalAxes) its direction
		// through world × view, x and y × 0.5 + 0.5, as the second coordinate set (0x433e60); unless 0x80, the stages
		// by `envmode` (0x435e70): GLITTER the skin × colour plus the map; CHROME the map × colour (alpha the colour's)
		// with the skin over it by its alpha; QUAD the map × colour alone, turned 30° a second of `time`; else the skin.
		// Only for a model with smooth normals: a flat one is drawn with its skin whatever its flags (so the player's
		// invincibility map never shows on a flat helicopter). AirStrike 3D (0x410ac0, 0x4127e0: the same gate and modes)
		// has OpenGL make the coordinates (GL_SPHERE_MAP): per vertex the view ray reflected about the eye-space normal
		if ((flags & RenderFlags::ENVIRONMENT_MAP) && e.mModel->mSmoothNormals)
		{
			const Matrix m = multiply(matrix, mCurrentView);
			if (mVersion == EngineVersion::AirStrike3D)
			{
				for (size_t v = 0; v < vertices.size(); ++v)
				{
					const uint32 n = cache.mNormalIndices[v];
					if (n >= e.mModel->mNormals.size())
						continue;
					const ModelVector& normal = e.mModel->mNormals[n];
					const float x = std::fabs(normal[0]), y = std::fabs(normal[1]), z = std::fabs(normal[2]);
					// shortcut: the eye-space normal normalised (OpenGL only rescales with GL_NORMALIZE), the same for unscaled models
					Vector3 ne = { z * m[8] + y * m[4] + x * m[0], z * m[9] + y * m[5] + x * m[1], z * m[10] + y * m[6] + x * m[2] };
					normalizeVectorSingle(ne);
					const auto& p = vertices[v].mPosition;
					Vector3 u = { p[2] * m[8] + p[1] * m[4] + p[0] * m[0] + m[12], p[2] * m[9] + p[1] * m[5] + p[0] * m[1] + m[13],
						p[2] * m[10] + p[1] * m[6] + p[0] * m[2] + m[14] };
					normalizeVectorSingle(u);
					const float d = 2.0f * (ne[0] * u[0] + ne[1] * u[1] + ne[2] * u[2]);
					const Vector3 r = { u[0] - ne[0] * d, u[1] - ne[1] * d, u[2] - ne[2] * d };
					const float sphere = 2.0f * float(std::sqrt(double(r[0] * r[0] + r[1] * r[1] + (r[2] + 1.0f) * (r[2] + 1.0f))));
					if (sphere != 0.0f)
						vertices[v].mTexCoords1 = { r[0] / sphere + 0.5f, 1.0f - (r[1] / sphere + 0.5f) };	// OpenGL's t from the bottom
				}
			}
			else
			{
				std::vector<std::array<float, 2>> coords(e.mModel->mNormals.size());
				for (size_t n = 0; n < coords.size(); ++n)
				{
					const ModelVector& normal = e.mModel->mNormals[n];
					const float x = std::fabs(normal[0]), y = std::fabs(normal[1]), z = std::fabs(normal[2]);
					coords[n] = { (z * m[8] + y * m[4] + x * m[0]) * 0.5f + 0.5f, (z * m[9] + y * m[5] + x * m[1]) * 0.5f + 0.5f };
				}
				for (size_t v = 0; v < vertices.size(); ++v)
				{
					const uint32 n = cache.mNormalIndices[v];
					if (n < coords.size())
						vertices[v].mTexCoords1 = coords[n];
				}
			}
			if (!(flags & 0x80))
			{
				const TextureId skin = stage.mTexture;
				const TextureId map = def.mEnvironmentMap.empty() ? NO_TEXTURE : loadTexture(renderer, def.mEnvironmentMap);
				TextureStage& second = state.mStages[1];
				switch (def.mEnvMode)
				{
				case EnvMode::Glitter:
					second.mTexture = map;
					second.mColorOp = TextureOp::Add;
					second.mColorArg1 = TextureArg::Texture;
					second.mColorArg2 = TextureArg::Current;
					second.mAlphaOp = TextureOp::SelectArg2;
					second.mAlphaArg1 = TextureArg::Texture;
					second.mAlphaArg2 = TextureArg::Current;
					second.mTexCoords = TexCoordSource::Set1;
					break;
				case EnvMode::Chrome:
					stage.mTexture = map;
					stage.mAlphaOp = TextureOp::SelectArg2;
					stage.mTexCoords = TexCoordSource::Set1;
					second.mTexture = skin;
					second.mColorOp = TextureOp::BlendTextureAlpha;
					second.mColorArg1 = TextureArg::Texture;
					second.mColorArg2 = TextureArg::Current;
					second.mAlphaOp = TextureOp::Modulate;
					second.mAlphaArg1 = TextureArg::Texture;
					second.mAlphaArg2 = TextureArg::Current;
					break;
				case EnvMode::Quad:
				{
					stage.mTexture = map;
					stage.mTexCoords = TexCoordSource::Set1;
					stage.mTransformed = true;
					const float angle = float(double(world.clock()) * 30.0 * 3.1415927 / 180.0);
					const float c = float(std::cos(double(angle))), s = float(std::sin(double(angle)));
					stage.mTransform = { c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
					break;
				}
				default:
					break;
				}
			}
		}
		if (flags & RenderFlags::NO_LIGHTING)
		{
			const uint32 color = recordColor(world, e);
			for (Vertex& v : vertices)
				v.mColor = color;
		}
		else if (nullptr != mLevel)
		{
			std::array<std::array<float, 3>, 6> faces;
			for (std::array<float, 3>& face : faces)
				face = { mLevel->mSun[6], mLevel->mSun[7], mLevel->mSun[8] };
			Vector3 sun = { mLevel->mSun[3], mLevel->mSun[4], mLevel->mSun[5] };
			normalizeVectorSingle(sun);
			for (uint32 axis = 0; axis < 3; ++axis)
			{
				float d = world.get(e, Field::AXES + axis * 3) * sun[0] + world.get(e, Field::AXES + axis * 3 + 1) * sun[1]
					+ world.get(e, Field::AXES + axis * 3 + 2) * sun[2];
				std::array<float, 3>& face = faces[(d < 0.0f) ? axis + 3 : axis];
				if (d < 0.0f)
					d = -d;
				for (uint32 i = 0; i < 3; ++i)
					face[i] = mLevel->mSun[i] * d + face[i];
			}
			// The dynamic lights (unless RF_NODLIGHT) within their radius: towards the light, (radius − distance) /
			// radius, a spot's cone (none outside cos(angle / 2), fading in to cos(0.4 angle)); per axis its + face
			// (0.7 t + 0.3) or its − face −(0.7 t − 0.3) of that × the light's colour
			if (!(flags & RenderFlags::NO_DYNAMIC_LIGHT))
			{
				for (const DynamicLight& light : world.lights())
				{
					Vector3 to = { light.mPosition[0] - position[0], light.mPosition[1] - position[1], light.mPosition[2] - position[2] };
					const float distance = float(std::sqrt(double(to[0] * to[0] + to[1] * to[1] + to[2] * to[2])));
					if (distance != 0.0f)
					{
						const float inverse = 1.0f / distance;
						for (float& component : to)
							component = component * inverse;
					}
					if (distance > light.mRadius)
						continue;
					float cone = 1.0f;
					if (light.mSpot)
					{
						const float c = (-to[0] * light.mDirection[0] - light.mDirection[1] * to[1]) - light.mDirection[2] * to[2];
						if (c < light.mCosOuter)
							continue;
						if (c < light.mCosInner)
							cone = (c - light.mCosOuter) / (light.mCosInner - light.mCosOuter);
					}
					const float falloff = (light.mRadius - distance) / light.mRadius;
					for (uint32 axis = 0; axis < 3; ++axis)
					{
						const float t = world.get(e, Field::AXES + axis * 3 + 2) * to[2] + world.get(e, Field::AXES + axis * 3 + 1) * to[1]
							+ world.get(e, Field::AXES + axis * 3) * to[0];
						const float wrapped = t * 0.7f;
						const float amount = (0.0f <= t) ? (wrapped + 0.3f) * falloff * cone : -((wrapped - 0.3f) * falloff * cone);
						std::array<float, 3>& face = faces[(0.0f <= t) ? axis : axis + 3];
						for (uint32 i = 0; i < 3; ++i)
							face[i] = amount * light.mColor[i] + face[i];
					}
				}
			}
			std::vector<uint32> colors(cache.mNormalAxes.size());
			for (size_t n = 0; n < colors.size(); ++n)
			{
				const NormalAxes& axes = cache.mNormalAxes[n];
				uint32 color = 0xff000000u;
				for (uint32 i = 0; i < 3; ++i)
				{
					const float value = faces[size_t(axes.mFaces[0])][i] * axes.mWeights[0]
						+ faces[size_t(axes.mFaces[1])][i] * axes.mWeights[1] + faces[size_t(axes.mFaces[2])][i] * axes.mWeights[2];
					color |= uint32(std::min(value, 1.0f) * 255.0f) << (16 - 8 * i);
				}
				colors[n] = color;
			}
			for (size_t v = 0; v < vertices.size(); ++v)
			{
				const uint32 n = cache.mNormalIndices[v];
				vertices[v].mColor = (n < colors.size()) ? colors[n] : 0xffffffffu;
			}
		}
		renderer.draw(state, Primitive::TriangleList, vertices.data(), uint32(vertices.size()));
	}

	void LevelRenderer::drawSprite(Renderer& renderer, World& world, const Entity& e)
	{
		// R_DrawSprite (0x4371e0) in the sprite pass (0x42fe80: culling off): render flags 0x4 / 0x8 the depth test /
		// writes off, the blend, the skin × the record's colour
		ScriptMemory& memory = world.machine().memory();
		const uint32 flags = memory.at(e.mBlock + Field::RENDER_FLAGS * 4);
		const ObjectType type = ObjectType(memory.at(e.mBlock + Field::TYPE * 4));
		const ObjectDef& def = world.objects().get(e.mType);
		DrawState state = defaultState(nullptr != mLevel && mLevel->mFog);
		state.mCull = Cull::None;
		state.mDepthTest = !(flags & RenderFlags::NO_DEPTH_TEST);
		state.mDepthWrite = !(flags & RenderFlags::NO_DEPTH_WRITE);
		setBlend(renderer, state, def.mBlend);
		setSkinStage(state.mStages[0], def.mSkin.empty() ? NO_TEXTURE : loadTexture(renderer, def.mSkin));

		// The rectangle (min x, y to max x, y) and its texture's (min u, v to max u, v; v up). With a frame grid the
		// frame's cell instead: frame % columns across, frame / columns down from the top
		const float x0 = world.get(e, Field::SPRITE_MIN), y0 = world.get(e, Field::SPRITE_MIN + 1);
		const float x1 = world.get(e, Field::SPRITE_MAX), y1 = world.get(e, Field::SPRITE_MAX + 1);
		float u0 = world.get(e, Field::SPRITE_MIN + 3), v0 = world.get(e, Field::SPRITE_MIN + 4);
		float u1 = world.get(e, Field::SPRITE_MAX + 3), v1 = world.get(e, Field::SPRITE_MAX + 4);
		const int32 columns = int32(memory.at(e.mBlock + Field::FRAME_COLUMNS * 4));
		if (columns != 0)
		{
			const int32 frame = scriptTruncate(world.get(e, Field::FRAME));
			const float width = 1.0f / float(columns);
			const float height = 1.0f / float(int32(memory.at(e.mBlock + Field::FRAME_ROWS * 4)));
			u0 = width * float(frame % columns);
			v0 = (1.0f - height) - float(frame / columns) * height;
			u1 = u0 + width;
			v1 = v0 + height;
		}

		// The world matrix: turned about z by the record's angle (the entity's third angle, degrees). A sprite (type 1)
		// faces the camera: × the scale in x and y (when above 0.001), × the view's columns as its axes, at the position.
		// The horizontal / vertical sprites (3 / 4) are placed, then turned about the world's z axis (the original's
		// order, kept)
		const float angle = toRadians(world.get(e, Field::ANGLES + 2));
		const float c = float(std::cos(double(angle))), s = float(std::sin(double(angle)));
		const Matrix rotation = { c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
		const Vector3 position = world.getVector(e, Field::WORLD_POSITION);
		Matrix matrix;
		if (type == ObjectType::Sprite)
		{
			matrix = rotation;
			const float scale = world.get(e, Field::DEFINITION_SCALE);
			if (double(scale) > 0.001)
				matrix = multiply(matrix, { scale, 0, 0, 0, 0, scale, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 });
			const Matrix& v = mCurrentView;		// (0x20e4510: this scene's view, the preview's in its pass)
			matrix = multiply(matrix, { v[0], v[4], v[8], 0, v[1], v[5], v[9], 0, v[2], v[6], v[10], 0,
				position[0], position[1], position[2], 1 });
		}
		else
			matrix = multiply({ 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, position[0], position[1], position[2], 1 }, rotation);
		renderer.setTransform(Transform::World, matrix);

		// Four corners as a strip (types 1 and 3 in the xy plane, 4 in xz); Direct3D's v down
		const uint32 color = recordColor(world, e);
		const auto corner = [&](float x, float y, float u, float v)
		{
			Vertex out;
			out.mPosition = (type == ObjectType::VSprite) ? std::array<float, 3>{ x, 0.0f, y } : std::array<float, 3>{ x, y, 0.0f };
			out.mColor = color;
			out.mTexCoords0 = { u, 1.0f - v };
			return out;
		};
		const std::array<Vertex, 4> vertices = { corner(x0, y0, u0, v0), corner(x1, y0, u1, v0), corner(x0, y1, u0, v1),
			corner(x1, y1, u1, v1) };
		renderer.draw(state, Primitive::TriangleStrip, vertices.data(), uint32(vertices.size()));
	}

	void LevelRenderer::drawParticleSystem(Renderer& renderer, World& world, const ParticleSystem& system)
	{
		// R_DrawParticleSystem (0x435070, depth writes off for the pass, 0x435970): with any living particle, its blend,
		// RF_NODEPTHTEST the depth test off, the texture × the particle's colour (BLEND_FILTER: added instead); a quad per
		// living particle (fewer than 0x1000 vertices), (0, 1, 2), (2, 3, 0)
		if (nullptr == world.particles())
			return;
		const ParticleDef& def = world.particles()->get(size_t(system.mDefinition));
		const size_t alive = size_t(std::count_if(system.mParticles.begin(), system.mParticles.end(),
			[&](const Particle& p) { return particleAlive(p, def); }));
		if (alive == 0 || alive * 4 >= 0x1000)
			return;
		DrawState state = defaultState(nullptr != mLevel && mLevel->mFog);
		state.mDepthWrite = false;
		state.mDepthTest = !(def.mRenderFlags & 0x4);
		setBlend(renderer, state, BlendMode(def.mBlend));
		const std::string* texture = (system.mTexture < 0) ? &def.mTexture
			: (size_t(system.mTexture) < def.mTextureSet.size()) ? &def.mTextureSet[size_t(system.mTexture)] : nullptr;
		setSkinStage(state.mStages[0], (nullptr == texture || texture->empty()) ? NO_TEXTURE : loadTexture(renderer, *texture));
		if (def.mBlend == 3)
			state.mStages[0].mColorOp = TextureOp::Add;

		// The billboard's axes: the view's first two columns (0x20e4510)
		const Matrix& view = world.view().mView;
		const Vector3 right = { view[0], view[4], view[8] };
		const Vector3 up = { view[1], view[5], view[9] };
		// The frame's cell: frame % columns across, frame / rows (sic) down; shortcut: a grid of 0 (the original divides
		// by zero) draws the whole texture
		const int32 columns = std::max(def.mTextureColumns, 1), rows = std::max(def.mTextureRows, 1);
		const float width = 1.0f / float(columns), height = 1.0f / float(rows);

		std::vector<Vertex> vertices;
		std::vector<uint16> indices;
		vertices.reserve(alive * 4);
		indices.reserve(alive * 6);
		for (const Particle& p : system.mParticles)
		{
			if (!particleAlive(p, def))
				continue;
			// Where: as it is (COORD_DECART), or around the instance: a cylinder (angle, radius, height) or a sphere
			// (angle, elevation, radius)
			Vector3 at = p.mPosition;
			if (def.mCoords == 1)
				at = { tableCos(p.mPosition[0]) * p.mPosition[1] + system.mPosition[0],
					tableSin(p.mPosition[0]) * p.mPosition[1] + system.mPosition[1], p.mPosition[2] + system.mPosition[2] };
			else if (def.mCoords == 2)
			{
				const float ring = tableCos(p.mPosition[1]);
				at = { tableCos(p.mPosition[0]) * p.mPosition[2] * ring + system.mPosition[0],
					tableSin(p.mPosition[0]) * p.mPosition[2] * ring + system.mPosition[1],
					tableSin(p.mPosition[1]) * p.mPosition[2] + system.mPosition[2] };
			}
			// The corners (−1, −1), (1, −1), (1, 1), (−1, 1) × the size: on the view's axes (spin unused), or turned by
			// the particle's angle in the xz plane (DRAW_VERT) or the xy plane (DRAW_HORIZ)
			const float c = p.mSize * tableCos(p.mAngle), n = p.mSize * tableSin(p.mAngle);
			const float u0 = width * float(p.mFrame % columns);
			const float row = float(p.mFrame / rows);
			const std::array<std::array<float, 2>, 4> corners = { { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } } };
			const std::array<std::array<float, 2>, 4> uv = { { { u0, (row + 1.0f) * height }, { u0 + width, (row + 1.0f) * height },
				{ u0 + width, row * height }, { u0, row * height } } };
			// (the sequels: × 255, the low byte; AirStrike 3D's glColor4fv, 0x413a50: clamped to 0 … 1)
			const auto byte = [this](float value)
			{
				return (mVersion == EngineVersion::AirStrike3D) ? uint32(std::clamp(value, 0.0f, 1.0f) * 255.0f)
					: uint32(uint8(int64(value * 255.0f)));
			};
			const uint32 color = (byte(p.mColor[3]) << 24) | (byte(p.mColor[0]) << 16) | (byte(p.mColor[1]) << 8) | byte(p.mColor[2]);
			const uint16 base = uint16(vertices.size());
			for (size_t k = 0; k < 4; ++k)
			{
				const float x = corners[k][0], y = corners[k][1];
				Vertex v;
				if (def.mDrawMode == 1)
					v.mPosition = { at[0] + (x * c - y * n), at[1], at[2] + (x * n + y * c) };
				else if (def.mDrawMode == 2)
					v.mPosition = { at[0] + (x * c - y * n), at[1] + (x * n + y * c), at[2] };
				else
					for (size_t i = 0; i < 3; ++i)
						v.mPosition[i] = at[i] + x * p.mSize * right[i] + y * p.mSize * up[i];
				v.mColor = color;
				v.mTexCoords0 = uv[k];
				vertices.push_back(v);
			}
			indices.insert(indices.end(), { base, uint16(base + 1), uint16(base + 2), uint16(base + 2), uint16(base + 3), base });
		}
		renderer.draw(state, Primitive::TriangleList, vertices.data(), uint32(vertices.size()), indices.data(), uint32(indices.size()));
	}

}
