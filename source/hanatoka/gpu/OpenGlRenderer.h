/*
*	The 3D renderer on OpenGL 3.3 core / OpenGL ES 3.0 (Renderer.h), the opengl backend's extension: Direct3D 8's
*	fixed-function pipeline as one shader (lighting, fog, two texture stages and their ops, the alpha test), the vertices
*	streamed per draw, the frame drawn into a texture of the game's image size with a depth buffer, which the backend
*	presents (OpenGlBackend::setGameTexture).
*
*	Direct3D's conventions are kept by the shader: clip y is negated so the target's row 0 is the image's top row (as the
*	uploaded image), so the winding seen on the screen is the reverse of OpenGL's window winding; clip z goes from 0 … 1
*	to OpenGL's −1 … 1.
*/

#pragma once

#include "hanatoka/Hanahanu.h"
#include "hanahanu/platform/gpu/OpenGlBackend.h"
#include "hanatoka/gpu/Renderer.h"

#include <string>
#include <unordered_map>


namespace hanatoka::gpu
{

	class OpenGlRenderer : public Renderer
	{
	public:
		explicit OpenGlRenderer(platform::gpu::OpenGlBackend& backend) : mBackend(backend) {}
		~OpenGlRenderer() override						{ destroy(); }

		// With the backend's context current
		bool create(std::string* outError);
		void destroy();

		TextureId createTexture(int width, int height, const uint32* pixels, bool mipmaps) override;
		void destroyTexture(TextureId texture) override;

		void beginFrame(int width, int height) override;
		void setViewport(int x, int y, int width, int height) override;
		void clear(bool color, uint32 argb, bool depth) override;
		void setTransform(Transform transform, const Matrix& matrix) override;
		void setLighting(const Lighting& lighting) override;
		void setFog(Fog mode, uint32 argb, float start, float end) override;
		void draw(const DrawState& state, Primitive primitive, const Vertex* vertices, uint32 vertexCount,
			const uint16* indices, uint32 indexCount) override;
		void beginMarker(const char* name) override	{ mBackend.beginMarker(name); }
		void endMarker() override					{ mBackend.endMarker(); }
		void endFrame() override;
		void presentImage() override						{ mBackend.setGameTexture(0, 0, 0); }

	private:
		struct TextureInfo
		{
			platform::gpu::GLuint mName = 0;
			bool mMipmaps = false;
		};

		void applyState(const DrawState& state);
		void applyStage(int stage, const TextureStage& textureStage);
		// The persistent ring's draw (false: it doesn't fit this frame's part, the floor's buffers draw it)
		bool drawFromRing(Primitive primitive, const Vertex* vertices, uint32 vertexCount, const uint16* indices, uint32 indexCount);

	private:
		platform::gpu::OpenGlBackend& mBackend;
		platform::gpu::GlFunctions* mGl = nullptr;
		platform::gpu::GLuint mProgram = 0;
		platform::gpu::GLuint mVertexArray = 0;
		platform::gpu::GLuint mVertexBuffer = 0;
		platform::gpu::GLuint mIndexBuffer = 0;
		platform::gpu::GLuint mFramebuffer = 0;
		platform::gpu::GLuint mColor = 0;
		platform::gpu::GLuint mDepth = 0;
		int mWidth = 0;
		int mHeight = 0;
		std::array<int, 4> mViewport = {};
		bool mInFrame = false;

		std::unordered_map<TextureId, TextureInfo> mTextures;
		TextureId mNextTexture = 1;

		// The 4.x paths (docs/GRAPHICS_BACKENDS.md 3.3): with persistent mapping, the draws' vertices and indices written
		// into a persistently mapped, coherent ring of RING_PARTS frames' parts, each part fenced at its frame's end and
		// waited for before it's written again (the floor: glBufferData per draw); sampler objects per filter and address
		// (the floor too, where loaded: 3.3 / ES 3.0)
		static constexpr size_t RING_PART_BYTES = size_t(4) << 20;
		static constexpr int RING_PARTS = 3;
		platform::gpu::GLuint mRingBuffer = 0;
		platform::gpu::GLuint mRingArray = 0;
		uint8* mRingMapped = nullptr;
		std::array<platform::gpu::GLsync, RING_PARTS> mRingFences = {};
		int mRingPart = 0;
		size_t mRingUsed = 0;					// in the current part
		std::unordered_map<uint32, platform::gpu::GLuint> mSamplers;	// by filter, mipmaps, address u and v

		Matrix mWorld = IDENTITY_MATRIX;
		Matrix mView = IDENTITY_MATRIX;
		Matrix mProjection = IDENTITY_MATRIX;
		Lighting mLighting;
		Fog mFogMode = Fog::None;
		uint32 mFogColor = 0;
		float mFogStart = 0.0f;
		float mFogEnd = 1.0f;

		// Uniform locations
		platform::gpu::GLint mWorldViewProjection = -1, mWorldView = -1, mNormalMatrix = -1, mLightingOn = -1, mLightDirection = -1,
			mLightDiffuse = -1, mLightAmbient = -1, mMaterialDiffuse = -1, mMaterialAmbient = -1, mMaterialEmissive = -1,
			mMaterialSources = -1, mFogParameters = -1, mFogColorLocation = -1, mStageOps = -1, mStageArgs = -1,
			mStageCoords = -1, mTextureMatrix0 = -1, mTextureMatrix1 = -1, mTextureFactor = -1, mAlphaTest = -1,
			mFlatShading = -1;
	};

}
