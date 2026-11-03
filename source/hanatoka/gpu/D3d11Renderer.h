/*
*	The 3D renderer on Direct3D 11 (Renderer.h), the d3d11 backend's extension: the same design as VulkanRenderer
*	(Direct3D 8's fixed-function pipeline as one shader pair, shaders/d3d_renderer.hlsl compiled at build time), the frame
*	drawn into a texture of the game's image size with a depth buffer, which the backend presents
*	(D3d11Backend::setGameTexture).
*
*	Per draw: the render states pick state objects (blend, depth-stencil, rasterizer with the depth bias; each made once per
*	combination, counted and timed: libhanahanu's docs/gpu_backend_design.md), the values go to a constant buffer:
*	where the device has constant buffer offsets (BackendCaps; docs/GRAPHICS_BACKENDS.md 4.3), one large ring bound at
*	each draw's offset, else (the floor) a small buffer discarded per draw; the vertices and indices to dynamic rings (written without overwriting what earlier draws use,
*	discarded when full: no waits on the GPU). Direct3D 11 has no triangle fans: they're drawn as lists
*	(triangleFanToList). Direct3D's clip space, culling and provoking vertex are the originals'.
*/

#pragma once

#include "hanatoka/Hanahanu.h"
#include "hanahanu/platform/gpu/D3d11Backend.h"
#include <d3d11_1.h>
#undef DrawState			// (winuser.h's DrawStateA / W: our DrawState instead)
#include "hanatoka/gpu/Renderer.h"

#include <string>
#include <unordered_map>


namespace hanatoka::gpu
{

	class D3d11Renderer : public Renderer
	{
	public:
		explicit D3d11Renderer(platform::gpu::D3d11Backend& backend) : mBackend(backend) {}
		~D3d11Renderer() override						{ destroy(); }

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
		void presentImage() override						{ mBackend.setGameTexture(nullptr, 0, 0); }

	private:
		template<typename T>
		using ComPtr = Microsoft::WRL::ComPtr<T>;

		struct Texture
		{
			ComPtr<ID3D11ShaderResourceView> mView;
			bool mMipmaps = false;
		};

		// A dynamic buffer written from where the last write ended (no overwrite), discarded when a write doesn't fit;
		// grown to twice the size a write needs when it never would
		struct Ring
		{
			ComPtr<ID3D11Buffer> mBuffer;
			UINT mSize = 0;
			UINT mUsed = 0;
		};

		// The cached state objects: made once per key (counted, the time spent kept)
		struct StateStats
		{
			uint32 mMade = 0;
			uint64 mLookups = 0;
			double mMs = 0.0;
		};

		bool createOutput(int width, int height);
		UINT stream(Ring& ring, UINT bind, const void* data, UINT size, UINT alignment = 1);	// the offset; UINT_MAX if it can't
		bool bindConstants(const DrawValues& values);
		ID3D11BlendState* blendState(const DrawState& state);
		ID3D11DepthStencilState* depthState(const DrawState& state);
		ID3D11RasterizerState* rasterizerState(const DrawState& state);
		ID3D11SamplerState* sampler(const TextureStage& stage, bool mipmaps);
		template<typename Object, typename Make>
		Object* cached(std::unordered_map<uint64, ComPtr<Object>>& cache, uint64 key, Make make);
		void bindFrameState();				// what drawGame and the dev UI changed since the last draw

	private:
		platform::gpu::D3d11Backend& mBackend;
		ID3D11Device* mDevice = nullptr;
		ID3D11DeviceContext* mContext = nullptr;
		ComPtr<ID3D11VertexShader> mVertexShader;
		ComPtr<ID3D11PixelShader> mPixelShader;
		ComPtr<ID3D11InputLayout> mInputLayout;
		ComPtr<ID3D11Buffer> mConstants;		// the floor's: discarded per draw
		ComPtr<ID3D11DeviceContext1> mContext1;	// with constant buffer offsets (BackendCaps): the draws' values in mConstantRing
		Ring mConstantRing;
		std::unordered_map<uint64, ComPtr<ID3D11BlendState>> mBlendStates;
		std::unordered_map<uint64, ComPtr<ID3D11DepthStencilState>> mDepthStates;
		std::unordered_map<uint64, ComPtr<ID3D11RasterizerState>> mRasterizerStates;
		std::unordered_map<uint64, ComPtr<ID3D11SamplerState>> mSamplers;
		StateStats mStats;

		ComPtr<ID3D11Texture2D> mOutput;
		ComPtr<ID3D11RenderTargetView> mOutputTarget;
		ComPtr<ID3D11ShaderResourceView> mOutputView;
		ComPtr<ID3D11DepthStencilView> mDepth;
		int mWidth = 0;
		int mHeight = 0;

		std::unordered_map<TextureId, Texture> mTextures;
		TextureId mNextTexture = 1;
		Texture mWhite;						// stages without a texture read it
		Ring mVertices;
		Ring mIndices;
		bool mInFrame = false;
		std::array<int, 4> mViewport = {};

		Matrix mWorld = IDENTITY_MATRIX;
		Matrix mView = IDENTITY_MATRIX;
		Matrix mProjection = IDENTITY_MATRIX;
		Lighting mLighting;
		Fog mFogMode = Fog::None;
		uint32 mFogColor = 0;
		float mFogStart = 0.0f;
		float mFogEnd = 1.0f;
	};

}
