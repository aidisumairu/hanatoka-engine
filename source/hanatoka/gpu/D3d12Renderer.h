/*
*	The 3D renderer on Direct3D 12 (Renderer.h), the d3d12 backend's extension: the same design as VulkanRenderer and
*	D3d11Renderer (shaders/d3d_renderer.hlsl compiled at build time), recorded into the backend's command list before its
*	presentation; the frame drawn into a texture of the game's image size with a depth buffer, which the backend presents
*	(D3d12Backend::setGameTexture).
*
*	Per draw: the render states pick a pipeline state object (one per combination: topology type, depth, blend, culling,
*	depth bias). Pipelines aren't made mid-frame if it can be helped (libhanahanu's docs/GRAPHICS_BACKENDS.md 5.4): the
*	keys a run made are saved in the renderer cache folder (d3d12_pipelines.txt) and made at the next start, before any
*	frame; one still made at a draw is reported. Counted and timed (docs/gpu_backend_design.md); the values, vertices and indices go
*	to the frame slot's upload ring (the draw's values as a root constant buffer view), the two stages' textures and
*	samplers to descriptor tables in shader-visible heaps (each pair copied once a frame from the CPU heaps the textures
*	and samplers are made in). A slot's ring and descriptors are reused when the backend's frame number shows its last
*	frame done; every resource is made through the backend's D3D12MA allocator (createResource), and those let go (re-made
*	outputs, destroyed textures, outgrown rings) go to the backend's releaseLater.
*	Textures are uploaded in the backend's command list (executed at the next present). Direct3D 12 has no triangle fans:
*	they're drawn as lists (triangleFanToList).
*/

#pragma once

#include "hanatoka/Hanahanu.h"
#include "hanahanu/platform/gpu/D3d12Backend.h"
#undef DrawState			// (winuser.h's DrawStateA / W: our DrawState instead)
#include "hanatoka/gpu/Renderer.h"

#include <string>
#include <unordered_map>
#include <vector>


namespace hanatoka::gpu
{

	class D3d12Renderer : public Renderer
	{
	public:
		explicit D3d12Renderer(platform::gpu::D3d12Backend& backend) : mBackend(backend) {}
		~D3d12Renderer() override						{ destroy(); }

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
		void prepare(const DrawState& state, Primitive primitive) override;
		void beginMarker(const char* name) override	{ mBackend.beginMarker(name); }
		void endMarker() override					{ mBackend.endMarker(); }
		void endFrame() override;
		void presentImage() override						{ mBackend.setGameTexture(nullptr, 0, 0); }

	private:
		template<typename T>
		using ComPtr = Microsoft::WRL::ComPtr<T>;
		static constexpr int FRAMES = platform::gpu::D3d12Backend::FRAME_COUNT;

		struct Texture
		{
			ComPtr<D3D12MA::Allocation> mAllocation;		// (owns the resource: D3D12MA, through the backend)
			uint32 mDescriptor = 0;					// in mTextureHeap
			bool mMipmaps = false;
		};

		// A slot's upload ring (filled from its start each time the slot comes round; grown when a frame needs more) and
		// its share of the shader-visible heaps, with the pairs copied there this frame
		struct Frame
		{
			ComPtr<D3D12MA::Allocation> mUpload;
			uint8* mMapped = nullptr;
			uint64 mSize = 0;
			uint64 mUsed = 0;
			uint32 mViews = 0;						// pairs used in the slot's part of the heaps
			uint32 mSamplers = 0;
			std::unordered_map<uint64, uint32> mViewPairs;		// by the two textures' ids: the pair's first descriptor
			std::unordered_map<uint64, uint32> mSamplerPairs;	// by the two samplers' keys
			std::vector<uint32> mFreedDescriptors;	// textures' descriptors let go in the slot's frame: free when it comes round
		};

		struct PipelineStats
		{
			uint32 mMade = 0;
			uint32 mPrepared = 0;					// made at the start from the last run's keys
			uint32 mLoading = 0;					// made by prepare (a loading screen)
			uint32 mMidFrame = 0;					// made at a draw: not prepared
			uint64 mLookups = 0;
			double mMs = 0.0;
			double mMaxMs = 0.0;
		};

		bool createOutput(int width, int height);
		void beginSlot();							// the slot of the backend's frame, reset when its frame number moved on
		// Copies `size` bytes into the slot's upload ring at an `alignment` multiple: the GPU address; 0 if it can't
		D3D12_GPU_VIRTUAL_ADDRESS stream(const void* data, uint64 size, uint64 alignment);
		static uint64 pipelineKey(const DrawState& state, Primitive primitive);
		ID3D12PipelineState* pipeline(const DrawState& state, Primitive primitive);		// made mid-frame if not prepared
		ID3D12PipelineState* makePipeline(uint64 key);
		void preparePipelines();				// the keys the last run made (getRendererCacheFolder), made now
		void savePipelineKeys() const;
		uint32 samplerDescriptor(const TextureStage& stage, bool mipmaps);		// in mSamplerHeap (CPU), made once per key
		bool bindTextures(const DrawState& state);
		void transitionOutput(D3D12_RESOURCE_STATES state);
		D3D12_CPU_DESCRIPTOR_HANDLE cpu(ID3D12DescriptorHeap* heap, UINT size, uint32 index) const;
		D3D12_GPU_DESCRIPTOR_HANDLE gpu(ID3D12DescriptorHeap* heap, UINT size, uint32 index) const;

	private:
		platform::gpu::D3d12Backend& mBackend;
		ID3D12Device* mDevice = nullptr;
		ComPtr<ID3D12RootSignature> mRootSignature;
		std::unordered_map<uint64, ComPtr<ID3D12PipelineState>> mPipelines;
		PipelineStats mStats;

		// Descriptors: textures and samplers made in CPU heaps, copied per draw pair into the shader-visible ones (half of
		// each per slot)
		bool mBindless = false;						// BackendCaps::mBindless: the heaps below shader-visible, indices at b1
		ComPtr<ID3D12DescriptorHeap> mTextureHeap;
		ComPtr<ID3D12DescriptorHeap> mSamplerHeap;
		ComPtr<ID3D12DescriptorHeap> mShaderViews;
		ComPtr<ID3D12DescriptorHeap> mShaderSamplers;
		ComPtr<ID3D12DescriptorHeap> mTargetHeap;		// the output's RTV
		ComPtr<ID3D12DescriptorHeap> mDepthHeap;		// its DSV
		UINT mViewSize = 0;
		UINT mSamplerSize = 0;
		std::vector<uint32> mFreeTextureDescriptors;
		std::unordered_map<uint64, uint32> mSamplerDescriptors;		// by key: the index in mSamplerHeap

		ComPtr<D3D12MA::Allocation> mOutput;
		ComPtr<D3D12MA::Allocation> mDepth;
		D3D12_RESOURCE_STATES mOutputState = D3D12_RESOURCE_STATE_RENDER_TARGET;
		int mWidth = 0;
		int mHeight = 0;

		std::unordered_map<TextureId, Texture> mTextures;
		TextureId mNextTexture = 1;
		Texture mWhite;							// stages without a texture read it
		Frame mFrames[FRAMES];
		int mSlot = 0;
		uint64 mFrameNumber = UINT64_MAX;		// the backend's when mSlot was last reset
		ID3D12GraphicsCommandList* mList = nullptr;		// the backend's, during a frame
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
