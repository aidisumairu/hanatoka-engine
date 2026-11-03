/*
*	The 3D renderer the games draw with (docs/game/rendering.md): the fixed-function pipeline of the originals' Direct3D 8 /
*	OpenGL 1.x, so a game module sets states and draws as its original does. Made on each graphics backend as its
*	extension (libhanahanu's gpu::BackendExtension; createRenderer: on opengl, vulkan, d3d11 and d3d12), it presents what was drawn as the
*	game's image.
*
*	  renderer.beginFrame(640, 480);
*	  renderer.clear(true, 0xff000000, true);
*	  renderer.setTransform(Transform::View, view);  ...
*	  DrawState state;  state.mStages[0] = { texture, TextureOp::Modulate };
*	  renderer.draw(state, Primitive::TriangleList, vertices, count, indices, indexCount);
*	  renderer.endFrame();
*
*	Direct3D's conventions throughout: matrices are rows (a point is a row vector times the matrix), clip z from 0 to 1,
*	colours 0xAARRGGBB, culling by the winding seen on the screen, texture coordinate v = 0 at the image's top row. The
*	enums keep Direct3D 8's numbers, so the reverse engineering's values read as they are.
*/

#pragma once

#include "hanatoka/Hanahanu.h"
#include "hanahanu/platform/gpu/GpuBackend.h"

#include <array>
#include <filesystem>
#include <memory>
#include <vector>


namespace hanatoka::gpu
{

	using Matrix = std::array<float, 16>;
	inline constexpr Matrix IDENTITY_MATRIX = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };

	using TextureId = uint32;							// 0: none
	inline constexpr TextureId NO_TEXTURE = 0;

	enum class Transform : uint8 { World, View, Projection };
	enum class Primitive : uint8 { PointList = 1, LineList, LineStrip, TriangleList, TriangleStrip, TriangleFan };
	enum class Blend : uint8 { Zero = 1, One, SrcColor, InvSrcColor, SrcAlpha, InvSrcAlpha, DestAlpha, InvDestAlpha,
		DestColor, InvDestColor, SrcAlphaSat };
	enum class BlendOp : uint8 { Add = 1, Subtract, RevSubtract, Min, Max };
	enum class Compare : uint8 { Never = 1, Less, Equal, LessEqual, Greater, NotEqual, GreaterEqual, Always };
	enum class Cull : uint8 { None = 1, Clockwise, CounterClockwise };
	enum class TextureOp : uint8 { Disable = 1, SelectArg1, SelectArg2, Modulate, Modulate2x, Modulate4x, Add, AddSigned,
		AddSigned2x, Subtract, AddSmooth, BlendDiffuseAlpha, BlendTextureAlpha, BlendFactorAlpha };
	enum class TextureArg : uint8 { Diffuse = 0, Current, Texture, Factor };
	enum class TexCoordSource : uint8 { Set0, Set1, CameraSpaceNormal, CameraSpacePosition, CameraSpaceReflection };
	enum class Address : uint8 { Wrap = 1, Mirror, Clamp };
	enum class MaterialSource : uint8 { Material = 0, Color1 };		// (the vertex colour; Direct3D's colour 2 unused)
	enum class Fog : uint8 { None, Vertex, Table };		// linear by the view depth (clip w): per vertex or per pixel

	// One texture stage (Direct3D's SetTexture and texture stage states)
	struct TextureStage
	{
		TextureId mTexture = NO_TEXTURE;
		TextureOp mColorOp = TextureOp::Disable;
		TextureArg mColorArg1 = TextureArg::Texture;
		TextureArg mColorArg2 = TextureArg::Current;
		TextureOp mAlphaOp = TextureOp::Disable;
		TextureArg mAlphaArg1 = TextureArg::Texture;
		TextureArg mAlphaArg2 = TextureArg::Current;
		TexCoordSource mTexCoords = TexCoordSource::Set0;
		bool mTransformed = false;					// the coordinates (2 of them) times mTransform
		Matrix mTransform = IDENTITY_MATRIX;
		Address mAddressU = Address::Wrap;
		Address mAddressV = Address::Wrap;
		bool mLinear = true;						// min / mag filter (mipmaps by the renderer's TextureFilter)
	};
	// How a linear stage samples a texture with mipmaps (the originals' TextureFilter: 0 Bilinear, the nearest level, as
	// their default; 1 Trilinear, between levels), Anisotropic Hanatoka's: trilinear at the backend's highest anisotropy
	// (16 at most)
	enum class TextureFilter : uint8 { Bilinear, Trilinear, Anisotropic };
	inline constexpr int TEXTURE_STAGES = 2;

	// The render states a draw uses
	struct DrawState
	{
		bool mDepthTest = true;
		bool mDepthWrite = true;
		Compare mDepthFunc = Compare::LessEqual;
		int mDepthBias = 0;							// Direct3D 8's ZBIAS: 0 … 16, larger draws nearer
		bool mBlend = false;
		Blend mSrcBlend = Blend::One;
		Blend mDestBlend = Blend::Zero;
		BlendOp mBlendOp = BlendOp::Add;
		bool mAlphaTest = false;
		Compare mAlphaFunc = Compare::Always;
		uint8 mAlphaRef = 0;
		Cull mCull = Cull::CounterClockwise;
		bool mFlatShading = false;					// SHADEMODE 1 (flat) instead of 2 (Gouraud)
		bool mLighting = false;
		bool mFog = false;							// with the fog set by setFog
		uint32 mTextureFactor = 0xffffffff;
		std::array<TextureStage, TEXTURE_STAGES> mStages = {};
	};

	// Lighting (with DrawState::mLighting): one directional light, the global ambient, the material and where its
	// colours come from. The vertex normal is transformed by the world matrix; colours are 0 … 1 per channel
	struct Lighting
	{
		std::array<float, 3> mDirection = { 0.0f, 0.0f, -1.0f };	// where the light shines to
		std::array<float, 4> mDiffuse = { 1.0f, 1.0f, 1.0f, 1.0f };
		std::array<float, 4> mAmbient = { 0.0f, 0.0f, 0.0f, 0.0f };	// the light's own ambient
		bool mLightOn = true;
		uint32 mGlobalAmbient = 0;					// AMBIENT, 0xAARRGGBB
		std::array<float, 4> mMaterialDiffuse = { 1.0f, 1.0f, 1.0f, 1.0f };
		std::array<float, 4> mMaterialAmbient = { 1.0f, 1.0f, 1.0f, 1.0f };
		std::array<float, 4> mMaterialEmissive = { 0.0f, 0.0f, 0.0f, 0.0f };
		MaterialSource mDiffuseSource = MaterialSource::Color1;
		MaterialSource mAmbientSource = MaterialSource::Material;
		MaterialSource mEmissiveSource = MaterialSource::Material;
	};

	// The vertex every draw takes (Direct3D's flexible formats map onto it: no normal = 0, no colour = 0xffffffff)
	struct Vertex
	{
		std::array<float, 3> mPosition = {};
		std::array<float, 3> mNormal = {};
		uint32 mColor = 0xffffffff;					// 0xAARRGGBB
		std::array<float, 2> mTexCoords0 = {};
		std::array<float, 2> mTexCoords1 = {};
	};

	// What a renderer did, for the dev mode's Renderer panel: the last whole frame's counts (what was made between two
	// beginFrames: a level's textures count in the frame after their loading) and running totals
	struct RendererStats
	{
		struct Frame
		{
			uint32 mDraws = 0;
			uint32 mVertices = 0;
			uint32 mIndices = 0;
			uint32 mTextureUploads = 0;
			uint64 mUploadBytes = 0;				// the textures' texels, mipmaps included
			uint32 mPipelinesMade = 0;
		};
		Frame mLastFrame;
		Frame mThisFrame;
		uint32 mTextures = 0;						// alive
		uint32 mPipelines = 0;						// made in all (prepared at the start or not)
		uint32 mMidFramePipelines = 0;				// ... of them, during a frame (what stutters)
		const char* mPipelineKind = "pipelines";	// what the renderer caches per state combination
	};

	class Renderer : public platform::gpu::BackendExtension
	{
	public:
		const RendererStats& getStats() const		{ return mCounters; }
		// For the draws from now on (a sampler per filter, made when first used: no pipeline changes)
		void setTextureFilter(TextureFilter filter)	{ mTextureFilter = filter; }

		// RGBA texels 0xAARRGGBB, row 0 the image's top; mipmaps made from it when asked. NO_TEXTURE if it can't
		virtual TextureId createTexture(int width, int height, const uint32* pixels, bool mipmaps) = 0;
		virtual void destroyTexture(TextureId texture) = 0;

		// A frame into the game's image of that size (presented instead of the uploaded image); the viewport the whole
		// image until set
		virtual void beginFrame(int width, int height) = 0;
		virtual void setViewport(int x, int y, int width, int height) = 0;			// pixels from the top-left corner
		virtual void clear(bool color, uint32 argb, bool depth) = 0;				// in the viewport; depth to 1
		virtual void setTransform(Transform transform, const Matrix& matrix) = 0;
		virtual void setLighting(const Lighting& lighting) = 0;
		virtual void setFog(Fog mode, uint32 argb, float start, float end) = 0;	// for draws with DrawState::mFog
		virtual void draw(const DrawState& state, Primitive primitive, const Vertex* vertices, uint32 vertexCount,
			const uint16* indices = nullptr, uint32 indexCount = 0) = 0;
		// Makes what a draw with these states needs (its pipeline, state objects, the driver's shader variant) without
		// drawing anything, so the first real draw doesn't stall: for a loading screen. Within a frame. By default a draw
		// of one zero-area triangle (OpenGL's driver and Direct3D 11's state objects build theirs at the draw)
		virtual void prepare(const DrawState& state, Primitive primitive);
		// A debug marker around the draws until endMarker (RenderDoc, PIX: the backend's beginMarker), within a frame
		virtual void beginMarker(const char* name) = 0;
		virtual void endMarker() = 0;
		virtual void endFrame() = 0;
		// The game's uploaded image presented again (as before the first frame), until the next frame: a game that drew a
		// frame (a splash) and goes on in its image
		virtual void presentImage() = 0;

	protected:
		// For the implementations: at beginFrame, at each draw, made and freed textures, made pipelines (or state objects)
		void beginStatsFrame()						{ mCounters.mLastFrame = mCounters.mThisFrame; mCounters.mThisFrame = {}; }
		void countDraw(uint32 vertices, uint32 indices)
		{
			++mCounters.mThisFrame.mDraws;
			mCounters.mThisFrame.mVertices += vertices;
			mCounters.mThisFrame.mIndices += indices;
		}
		void countTexture(int width, int height, bool mipmaps)
		{
			++mCounters.mTextures;
			++mCounters.mThisFrame.mTextureUploads;
			const uint64 bytes = uint64(width) * uint64(height) * 4;
			mCounters.mThisFrame.mUploadBytes += mipmaps ? bytes * 4 / 3 : bytes;		// (the levels: a third more)
		}
		void countTextureFreed()					{ mCounters.mTextures -= (mCounters.mTextures > 0) ? 1 : 0; }
		void countPipeline(bool midFrame)
		{
			++mCounters.mPipelines;
			++mCounters.mThisFrame.mPipelinesMade;
			mCounters.mMidFramePipelines += midFrame ? 1 : 0;
		}

		RendererStats mCounters;
		TextureFilter mTextureFilter = TextureFilter::Bilinear;
		static constexpr float MAX_ANISOTROPY = 16.0f;
	};

	// The shaders' per-draw values (vulkan_renderer's std140 block, d3d_renderer.hlsl's cbuffer: the same layout), as
	// OpenGlRenderer sets its uniforms
	struct DrawValues
	{
		Matrix mWorldViewProjection;
		Matrix mWorldView;
		Matrix mNormalMatrix;
		Matrix mTextureMatrix0;
		Matrix mTextureMatrix1;
		std::array<float, 4> mLightDirection;
		std::array<float, 4> mLightDiffuse;
		std::array<float, 4> mLightAmbient;
		std::array<float, 4> mMaterialDiffuse;
		std::array<float, 4> mMaterialAmbient;
		std::array<float, 4> mMaterialEmissive;
		std::array<float, 4> mFogParameters;
		std::array<float, 4> mFogColor;
		std::array<float, 4> mTextureFactor;
		std::array<int32, 4> mLighting;
		std::array<int32, 4> mStageOps;
		std::array<int32, 4> mStageArgs[2];
		std::array<int32, 4> mStageCoords;
		std::array<int32, 4> mPixel;
	};
	static_assert(sizeof(DrawValues) == 5 * 64 + 9 * 16 + 6 * 16);
	DrawValues makeDrawValues(const DrawState& state, const Matrix& world, const Matrix& view, const Matrix& projection,
		const Lighting& lighting, Fog fogMode, uint32 fogColor, float fogStart, float fogEnd);

	// Shared by the backends' renderers: the product a × b (row vectors: a first), the upper 3 × 3's inverse transpose
	// as a 4 × 4 (normals are row vectors times it), 0xAARRGGBB as r, g, b, a from 0 to 1
	Matrix multiply(const Matrix& a, const Matrix& b);
	Matrix normalMatrix(const Matrix& m);
	std::array<float, 4> unpackColor(uint32 argb);
	// A triangle fan's indices (or 0 … count − 1 without) as a list, for the APIs without fans (Direct3D 10 and later):
	// triangle i as (i + 1, i + 2, 0), the winding kept and its first vertex the fan's provoking one (flat shading, as
	// Vulkan's fans)
	std::vector<uint16> triangleFanToList(const uint16* indices, uint32 count);
	// A texture's levels: the image, then (with mipmaps) each halved by a 2 × 2 box filter down to 1 × 1, as OpenGL's
	// glGenerateMipmap would (the Vulkan and Direct3D renderers)
	std::vector<std::vector<uint32>> makeMipmaps(const uint32* pixels, int width, int height, bool mipmaps);

	// Where the renderers keep what they prepare at their start (D3d12Renderer's and VulkanRenderer's pipeline keys,
	// Vulkan's driver cache): the app's user data folder; empty (the default): nothing kept
	void setRendererCacheFolder(const std::filesystem::path& folder);
	const std::filesystem::path& getRendererCacheFolder();

	// The renderer for a backend that has one (opengl, vulkan, d3d11, d3d12; logged and null if it can't start), as the backend's
	// extension: platform::Window::setExtensionFactory(createRenderer)
	std::unique_ptr<platform::gpu::BackendExtension> createRenderer(platform::gpu::GpuBackend& backend);

	// The backend's renderer; null without a backend or a renderer on it
	Renderer* getRenderer(platform::gpu::GpuBackend* backend);

}
