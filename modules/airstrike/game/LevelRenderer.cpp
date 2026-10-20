#include "airstrike/game/LevelRenderer.h"

#include "airstrike/formats/FileSystem.h"
#include "airstrike/formats/ModelFile.h"
#include "airstrike/formats/Texture.h"
#include "airstrike/formats/TgaImage.h"
#include "airstrike/game/World.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/platform/gpu/GpuBackend.h"

#include <algorithm>
#include <cmath>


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
			chunk.mMinY = float(firstRow) * TERRAIN_CELL_SIZE;
			chunk.mMaxY = float(firstRow + rows - 1) * TERRAIN_CELL_SIZE;
			mChunks.push_back(std::move(chunk));
		}
	}

	TextureId LevelRenderer::loadTexture(Renderer& renderer, const std::string& name)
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
		else
			HANAHANU_LOG_WARNING("texture '{}': {}", name, error);
		mSkins[name] = texture;
		return texture;
	}

	void LevelRenderer::makeTextures(Renderer& renderer)
	{
		// The renderer's textures went with an older backend: only forget them
		if (mRenderer != &renderer || mGeneration != platform::gpu::getGeneration())
		{
			mSkins.clear();
			mChunkTextures.clear();
			mDetailTexture = NO_TEXTURE;
			mTexturesMade = false;
			mRenderer = &renderer;
			mGeneration = platform::gpu::getGeneration();
		}
		if (mTexturesMade || nullptr == mLevel)
			return;
		for (TextureId texture : mChunkTextures)
			renderer.destroyTexture(texture);
		mChunkTextures.clear();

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
		mTexturesMade = true;
	}

	void LevelRenderer::draw(Renderer& renderer, World& world, int width, int height)
	{
		makeTextures(renderer);
		const View& view = world.view();
		const bool fog = nullptr != mLevel && mLevel->mFog;
		const uint32 fogColor = fog ? packColor(mLevel->mFogColor[0], mLevel->mFogColor[1], mLevel->mFogColor[2]) : 0xff000000u;

		renderer.beginFrame(width, height);
		// (the original clears only the depth, 0x430e00: the terrain covers the view; the colour here keeps it clean)
		renderer.clear(true, fogColor, true);
		const std::array<int32, 4>& viewport = view.mSettings.mViewport;
		renderer.setViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
		renderer.setTransform(Transform::Projection, view.mProjection);
		renderer.setTransform(Transform::View, view.mView);
		renderer.setTransform(Transform::World, IDENTITY_MATRIX);
		// The fog (0x42f620): linear per pixel from the level's near to its far distance
		renderer.setFog(fog ? Fog::Table : Fog::None, fogColor, fog ? mLevel->mFogNear : 0.0f, fog ? mLevel->mFogFar : 1.0f);

		if (nullptr != mTerrain)
			drawTerrain(renderer, world);
		// The model lists in R_SetupScene's order: the main one, (the water: shortcut, not yet), sort 2, sort 3
		for (int sortList : { 0, 2, 3 })
		{
			for (const Entity* e : world.entities())
				drawEntity(renderer, world, *e, sortList);
		}
		renderer.endFrame();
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

		const View& view = world.view();
		renderer.setTransform(Transform::World, IDENTITY_MATRIX);
		for (size_t chunk = 0; chunk < mChunks.size(); ++chunk)
		{
			const TerrainChunk& c = mChunks[chunk];
			const Vector3 min = { 0.0f, c.mMinY, mLevel->mHeightMin };
			const Vector3 max = { float(mTerrain->mColumns - 1) * TERRAIN_CELL_SIZE, c.mMaxY, mLevel->mHeightMax };
			if (!boxInFrustum(view, min, max))
				continue;
			base.mTexture = (chunk < mChunkTextures.size()) ? mChunkTextures[chunk] : NO_TEXTURE;
			renderer.draw(state, Primitive::TriangleList, c.mVertices.data(), uint32(c.mVertices.size()), c.mIndices.data(),
				uint32(c.mIndices.size()));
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

	void LevelRenderer::drawEntity(Renderer& renderer, World& world, const Entity& e, int sortList)
	{
		// The entity before its attachments (submitted as they think: the parent first)
		drawModel(renderer, world, e, sortList);
		for (const std::unique_ptr<Entity>& child : e.mChildren)
			drawEntity(renderer, world, *child, sortList);
	}

	void LevelRenderer::drawModel(Renderer& renderer, World& world, const Entity& e, int sortList)
	{
		ScriptMemory& memory = world.machine().memory();
		// G_RunEntity's submit (0x40cc67): not FL_NODRAW; the record (+0x11c, field 38 on) into its sort's list (R_AddEntity
		// 0x430740: sorts 2 and 3 their own lists, the rest the main one). Shortcut: models only (sprites and marks later)
		if (nullptr == e.mModel || (e.mFlags & EntityFlags::REMOVED)
			|| (uint32(scriptTruncate(world.get(e, Field::FLAGS))) & ObjectFlags::NO_DRAW)
			|| memory.at(e.mBlock + Field::TYPE * 4) != uint32(ObjectType::Model))
			return;
		const uint32 sort = memory.at(e.mBlock + Field::SORT * 4);
		if (int((sort == 2 || sort == 3) ? sort : 0) != sortList)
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
		// R_SetBlendMode (0x42fb50): the definition's blend; additive draws with the fog black, filter with it white
		switch (def.mBlend)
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
			state.mDestBlend = Blend::One;
			break;
		default:
			break;
		}
		if (fog)
		{
			const uint32 fogColor = (def.mBlend == BlendMode::Add) ? 0xff000000u : (def.mBlend == BlendMode::Filter) ? 0xffffffffu
				: packColor(mLevel->mFogColor[0], mLevel->mFogColor[1], mLevel->mFogColor[2]);
			renderer.setFog(Fog::Table, fogColor, mLevel->mFogNear, mLevel->mFogFar);
		}

		// The texture stage (0x435ad0: texture × colour, alpha too; render flag 0x80: the colour alone, 0x435a30).
		// Shortcut: the environment map (render flag 0x20, 0x433e60 / 0x435e70) not yet
		TextureStage& stage = state.mStages[0];
		if (flags & 0x80)
		{
			stage.mColorOp = TextureOp::SelectArg2;
			stage.mColorArg2 = TextureArg::Diffuse;
		}
		else
		{
			const std::string& skin = !def.mSkin.empty() ? def.mSkin : e.mModel->mTexture;
			stage.mTexture = skin.empty() ? NO_TEXTURE : loadTexture(renderer, skin);
			stage.mColorOp = TextureOp::Modulate;
			stage.mColorArg1 = TextureArg::Texture;
			stage.mColorArg2 = TextureArg::Diffuse;
			stage.mAlphaOp = TextureOp::Modulate;
			stage.mAlphaArg1 = TextureArg::Texture;
			stage.mAlphaArg2 = TextureArg::Diffuse;
		}

		// The vertex colours: with RF_NOLIGHTING the record's colour (the entity's colour, clamped), else R_LightModel
		// (0x433800): six cube faces from the ambient, the sun's colour times its direction in the model's axes added to
		// the faces it shines on; per normal its three faces by weight, each channel at most 1, × 255 truncated, alpha
		// 255. Shortcut: the dynamic lights (PlaceLight) not yet
		std::vector<Vertex> vertices = modelVertices(*e.mModel);
		const ModelCache& cache = mModels[e.mModel];
		if (flags & RenderFlags::NO_LIGHTING)
		{
			std::array<uint32, 4> c = {};
			for (uint32 i = 0; i < 4; ++i)
				c[i] = uint32(std::clamp(world.get(e, Field::COLOR + i), 0.0f, 1.0f) * 255.0f);
			const uint32 color = (c[3] << 24) | (c[0] << 16) | (c[1] << 8) | c[2];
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

}
