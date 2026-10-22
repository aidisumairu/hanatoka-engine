/*
*	The 3D renderer the games draw with (docs/game/rendering.md): the fixed-function pipeline of the originals' Direct3D 8 /
*	OpenGL 1.x, so a game module sets states and draws as its original does. Made on each graphics backend as its
*	extension (libhanahanu's gpu::BackendExtension; createRenderer: on opengl and vulkan), it presents what was drawn as the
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
#include <memory>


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
		bool mLinear = true;						// min / mag filter (mipmaps linear when the texture has them)
	};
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

	class Renderer : public platform::gpu::BackendExtension
	{
	public:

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
		virtual void endFrame() = 0;
	};

	// Shared by the backends' renderers: the product a × b (row vectors: a first), the upper 3 × 3's inverse transpose
	// as a 4 × 4 (normals are row vectors times it), 0xAARRGGBB as r, g, b, a from 0 to 1
	Matrix multiply(const Matrix& a, const Matrix& b);
	Matrix normalMatrix(const Matrix& m);
	std::array<float, 4> unpackColor(uint32 argb);

	// The renderer for a backend that has one (opengl, vulkan; logged and null if it can't start), as the backend's
	// extension: platform::Window::setExtensionFactory(createRenderer)
	std::unique_ptr<platform::gpu::BackendExtension> createRenderer(platform::gpu::GpuBackend& backend);

	// The backend's renderer; null without a backend or a renderer on it
	Renderer* getRenderer(platform::gpu::GpuBackend* backend);

}
