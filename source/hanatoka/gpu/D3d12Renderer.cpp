/*
*	The 3D renderer on Direct3D 12 (see D3d12Renderer.h).
*/

#include "hanatoka/gpu/D3d12Renderer.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/platform/gpu/D3dCommon.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>


namespace hanatoka::gpu
{

	namespace
	{
		#include "hanatoka/gpu/d3d_renderer_vs_dxil.h"		// (DXIL, Shader Model 6.0: the d3d12 floor)
		#include "hanatoka/gpu/d3d_renderer_ps_dxil.h"
		#include "hanatoka/gpu/d3d_renderer_ps_dxil66.h"		// (Shader Model 6.6, BINDLESS)

		constexpr DXGI_FORMAT TEXTURE_FORMAT = DXGI_FORMAT_B8G8R8A8_UNORM;	// 0xAARRGGBB on little-endian machines
		constexpr DXGI_FORMAT DEPTH_FORMAT = DXGI_FORMAT_D32_FLOAT;		// (as VulkanRenderer's first choice)
		constexpr uint32 TEXTURE_DESCRIPTORS = 16384;
		constexpr uint32 SAMPLER_DESCRIPTORS = 64;			// (45 combinations at most: 18 without levels, 27 with)
		constexpr uint32 VIEWS_PER_SLOT = 16384;				// two per pair
		constexpr uint32 SAMPLERS_PER_SLOT = 1024;			// (a shader-visible sampler heap holds 2,048 at most)
		constexpr uint64 FIRST_UPLOAD = 8 << 20;

		double millisecondsSince(std::chrono::steady_clock::time_point start)
		{
			return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
		}

		D3D12_RESOURCE_DESC textureDesc(int width, int height, UINT16 levels, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags)
		{
			D3D12_RESOURCE_DESC desc = {};
			desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
			desc.Width = UINT64(width);
			desc.Height = UINT(height);
			desc.DepthOrArraySize = 1;
			desc.MipLevels = levels;
			desc.Format = format;
			desc.SampleDesc.Count = 1;
			desc.Flags = flags;
			return desc;
		}

		// Direct3D 12 keeps Direct3D 8's numbers for blends, blend ops, compares and addressing; a colour factor isn't
		// allowed for the alpha channel, where its alpha one does the same
		D3D12_BLEND alphaBlend(Blend blend)
		{
			switch (blend)
			{
			case Blend::SrcColor:		return D3D12_BLEND_SRC_ALPHA;
			case Blend::InvSrcColor:	return D3D12_BLEND_INV_SRC_ALPHA;
			case Blend::DestColor:		return D3D12_BLEND_DEST_ALPHA;
			case Blend::InvDestColor:	return D3D12_BLEND_INV_DEST_ALPHA;
			default:					return D3D12_BLEND(blend);
			}
		}

		D3D_PRIMITIVE_TOPOLOGY topology(Primitive primitive)
		{
			switch (primitive)
			{
			case Primitive::PointList:		return D3D_PRIMITIVE_TOPOLOGY_POINTLIST;
			case Primitive::LineList:		return D3D_PRIMITIVE_TOPOLOGY_LINELIST;
			case Primitive::LineStrip:		return D3D_PRIMITIVE_TOPOLOGY_LINESTRIP;
			case Primitive::TriangleStrip:	return D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
			default:						return D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;	// (fans as lists)
			}
		}

		D3D12_PRIMITIVE_TOPOLOGY_TYPE topologyType(Primitive primitive)
		{
			return (primitive == Primitive::PointList) ? D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT
				: (primitive == Primitive::LineList || primitive == Primitive::LineStrip) ? D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE
				: D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		}
	}

	bool D3d12Renderer::create(std::string* outError)
	{
		const auto started = std::chrono::steady_clock::now();
		mDevice = mBackend.getDevice();
		if (nullptr == mDevice)
		{
			*outError = "no Direct3D 12 device";
			return false;
		}
		const auto fail = [&](const char* what)
		{
			*outError = what;
			destroy();
			return false;
		};

		// The root signature: the draw's values (b0, a root constant buffer view), the stages' textures (t0, t1) and
		// samplers (s0, s1) as tables; bindless (docs/GRAPHICS_BACKENDS.md 5.4): their indices in the heaps as root
		// constants (b1), the heaps indexed by the shader
		mBindless = mBackend.getCaps().mBindless;
		const D3D12_DESCRIPTOR_RANGE views = { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 2, 0, 0, 0 };
		const D3D12_DESCRIPTOR_RANGE samplers = { D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, 2, 0, 0, 0 };
		D3D12_ROOT_PARAMETER parameters[3] = {};
		parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
		parameters[0].Descriptor = { 0, 0 };
		parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
		parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		parameters[1].DescriptorTable = { 1, &views };
		parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
		parameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		parameters[2].DescriptorTable = { 1, &samplers };
		parameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
		D3D12_ROOT_SIGNATURE_DESC signature = { 3, parameters, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
		if (mBindless)
		{
			parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
			parameters[1].Constants = { 1, 0, 4 };
			signature.NumParameters = 2;
			signature.Flags |= D3D12_ROOT_SIGNATURE_FLAG_CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED | D3D12_ROOT_SIGNATURE_FLAG_SAMPLER_HEAP_DIRECTLY_INDEXED;
		}
		if (FAILED(platform::gpu::createRootSignature(mDevice, signature, mBackend.getCaps().mRootSignature11, mRootSignature)))
			return fail("can't create the renderer's root signature");

		// (bindless: the textures' and samplers' own heaps are the shader's; the copies' heaps unused)
		const D3D12_DESCRIPTOR_HEAP_FLAGS own = mBindless ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
		const D3D12_DESCRIPTOR_HEAP_DESC heaps[6] = {
			{ D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, TEXTURE_DESCRIPTORS, own, 0 },
			{ D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, SAMPLER_DESCRIPTORS, own, 0 },
			{ D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, VIEWS_PER_SLOT * FRAMES, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 },
			{ D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, SAMPLERS_PER_SLOT * FRAMES, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 },
			{ D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 },
			{ D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 } };
		ComPtr<ID3D12DescriptorHeap>* const targets[6] = { std::addressof(mTextureHeap), std::addressof(mSamplerHeap),
			std::addressof(mShaderViews), std::addressof(mShaderSamplers), std::addressof(mTargetHeap), std::addressof(mDepthHeap) };
		for (int i = 0; i < 6; ++i)
		{
			if (FAILED(mDevice->CreateDescriptorHeap(&heaps[i], IID_PPV_ARGS(targets[i]->ReleaseAndGetAddressOf()))))
				return fail("can't create the renderer's descriptor heaps");
		}
		mViewSize = mDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		mSamplerSize = mDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
		for (uint32 i = TEXTURE_DESCRIPTORS; i-- > 0;)
			mFreeTextureDescriptors.push_back(i);

		// The white texture of stages without one
		const uint32 white = 0xffffffff;
		const TextureId id = createTexture(1, 1, &white, false);
		if (NO_TEXTURE == id)
			return fail("can't create the renderer's textures");
		mWhite = mTextures[id];
		mTextures.erase(id);
		HANAHANU_LOG_INFO("d3d12 renderer: root signature and heaps made in {:.1f} ms (shaders compiled at build time)", millisecondsSince(started));
		preparePipelines();
		return true;
	}

	void D3d12Renderer::destroy()
	{
		if (nullptr == mDevice)
			return;
		HANAHANU_LOG_INFO("d3d12 renderer: {} pipelines ({} prepared at the start, {} at loading, {} mid-frame) made in {:.2f} ms in all (at most {:.3f}), {} lookups",
			mStats.mMade, mStats.mPrepared, mStats.mLoading, mStats.mMidFrame, mStats.mMs, mStats.mMaxMs, mStats.mLookups);
		savePipelineKeys();
		mBackend.setGameTexture(nullptr, 0, 0);
		mBackend.waitForGpu();		// (nothing of ours is read any more)
		mTextures.clear();
		mWhite = {};
		for (Frame& frame : mFrames)
			frame = {};
		mFrameNumber = UINT64_MAX;
		mOutput.Reset();
		mDepth.Reset();
		mWidth = mHeight = 0;
		mPipelines.clear();
		mStats = {};
		mSamplerDescriptors.clear();
		mFreeTextureDescriptors.clear();
		for (ID3D12DescriptorHeap* heap : { mTextureHeap.Detach(), mSamplerHeap.Detach(), mShaderViews.Detach(), mShaderSamplers.Detach(),
			mTargetHeap.Detach(), mDepthHeap.Detach() })
		{
			if (nullptr != heap)
				heap->Release();
		}
		mRootSignature.Reset();
		mList = nullptr;
		mInFrame = false;
		mDevice = nullptr;
	}

	D3D12_CPU_DESCRIPTOR_HANDLE D3d12Renderer::cpu(ID3D12DescriptorHeap* heap, UINT size, uint32 index) const
	{
		D3D12_CPU_DESCRIPTOR_HANDLE handle = heap->GetCPUDescriptorHandleForHeapStart();
		handle.ptr += SIZE_T(index) * size;
		return handle;
	}

	D3D12_GPU_DESCRIPTOR_HANDLE D3d12Renderer::gpu(ID3D12DescriptorHeap* heap, UINT size, uint32 index) const
	{
		D3D12_GPU_DESCRIPTOR_HANDLE handle = heap->GetGPUDescriptorHandleForHeapStart();
		handle.ptr += UINT64(index) * size;
		return handle;
	}

	TextureId D3d12Renderer::createTexture(int width, int height, const uint32* pixels, bool mipmaps)
	{
		ID3D12GraphicsCommandList* const list = mBackend.getCommandList();
		if (nullptr == mDevice || nullptr == list || width <= 0 || height <= 0 || nullptr == pixels || mFreeTextureDescriptors.empty())
			return NO_TEXTURE;
		const std::vector<std::vector<uint32>> levels = makeMipmaps(pixels, width, height, mipmaps);
		const D3D12_RESOURCE_DESC desc = textureDesc(width, height, UINT16(levels.size()), TEXTURE_FORMAT, D3D12_RESOURCE_FLAG_NONE);
		Texture texture;
		if (FAILED(mBackend.createResource(D3D12_HEAP_TYPE_DEFAULT, desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, texture.mAllocation)))
			return NO_TEXTURE;

		// Every level through one upload buffer, copied in the backend's command list (run at the next present)
		std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> footprints(levels.size());
		std::vector<UINT> rows(levels.size());
		std::vector<UINT64> rowSizes(levels.size());
		UINT64 size = 0;
		mDevice->GetCopyableFootprints(&desc, 0, UINT(levels.size()), 0, footprints.data(), rows.data(), rowSizes.data(), &size);
		D3D12_RESOURCE_DESC bufferDesc = {};
		bufferDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
		bufferDesc.Width = size;
		bufferDesc.Height = 1;
		bufferDesc.DepthOrArraySize = 1;
		bufferDesc.MipLevels = 1;
		bufferDesc.SampleDesc.Count = 1;
		bufferDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
		ComPtr<D3D12MA::Allocation> upload;
		void* mapped = nullptr;
		if (FAILED(mBackend.createResource(D3D12_HEAP_TYPE_UPLOAD, bufferDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, upload))
			|| FAILED(upload->GetResource()->Map(0, nullptr, &mapped)))
			return NO_TEXTURE;
		for (size_t level = 0; level < levels.size(); ++level)
		{
			const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& footprint = footprints[level];
			const size_t rowBytes = size_t(footprint.Footprint.Width) * 4;
			for (UINT y = 0; y < rows[level]; ++y)
				std::memcpy(static_cast<uint8*>(mapped) + footprint.Offset + size_t(y) * footprint.Footprint.RowPitch,
					levels[level].data() + size_t(y) * footprint.Footprint.Width, rowBytes);
			D3D12_TEXTURE_COPY_LOCATION source = {};
			source.pResource = upload->GetResource();
			source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
			source.PlacedFootprint = footprint;
			D3D12_TEXTURE_COPY_LOCATION destination = {};
			destination.pResource = texture.mAllocation->GetResource();
			destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
			destination.SubresourceIndex = UINT(level);
			list->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
		}
		upload->GetResource()->Unmap(0, nullptr);
		mBackend.releaseLater(upload);
		mBackend.transition(texture.mAllocation->GetResource(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

		texture.mDescriptor = mFreeTextureDescriptors.back();
		mFreeTextureDescriptors.pop_back();
		mDevice->CreateShaderResourceView(texture.mAllocation->GetResource(), nullptr, cpu(mTextureHeap.Get(), mViewSize, texture.mDescriptor));
		texture.mMipmaps = levels.size() > 1;
		const TextureId id = mNextTexture++;
		mTextures[id] = texture;
		countTexture(width, height, mipmaps);
		return id;
	}

	void D3d12Renderer::destroyTexture(TextureId texture)
	{
		const auto it = mTextures.find(texture);
		if (it == mTextures.end())
			return;
		countTextureFreed();
		// Freed once the frames in flight are done, its descriptor too (bindless draws read it in place)
		mBackend.releaseLater(it->second.mAllocation);
		mFrames[mSlot].mFreedDescriptors.push_back(it->second.mDescriptor);
		mTextures.erase(it);
	}

	bool D3d12Renderer::createOutput(int width, int height)
	{
		// The old ones perhaps still read by frames in flight (the backend presents the old output until endFrame)
		mBackend.releaseLater(mOutput);
		mBackend.releaseLater(mDepth);
		mOutput.Reset();
		mDepth.Reset();
		mWidth = mHeight = 0;
		const D3D12_RESOURCE_DESC output = textureDesc(width, height, 1, TEXTURE_FORMAT, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
		const D3D12_RESOURCE_DESC depth = textureDesc(width, height, 1, DEPTH_FORMAT, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);
		D3D12_CLEAR_VALUE farthest = {};
		farthest.Format = DEPTH_FORMAT;
		farthest.DepthStencil = { 1.0f, 0 };
		// (the output cleared to each level's fog colour: no one clear value)
		if (FAILED(mBackend.createResource(D3D12_HEAP_TYPE_DEFAULT, output, D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, mOutput))
			|| FAILED(mBackend.createResource(D3D12_HEAP_TYPE_DEFAULT, depth, D3D12_RESOURCE_STATE_DEPTH_WRITE, &farthest, mDepth)))
		{
			mOutput.Reset();
			mDepth.Reset();
			return false;
		}
		mOutputState = D3D12_RESOURCE_STATE_RENDER_TARGET;
		mDevice->CreateRenderTargetView(mOutput->GetResource(), nullptr, mTargetHeap->GetCPUDescriptorHandleForHeapStart());
		mDevice->CreateDepthStencilView(mDepth->GetResource(), nullptr, mDepthHeap->GetCPUDescriptorHandleForHeapStart());
		mWidth = width;
		mHeight = height;
		return true;
	}

	void D3d12Renderer::transitionOutput(D3D12_RESOURCE_STATES state)
	{
		if (mOutputState == state)
			return;
		mBackend.transition(mOutput->GetResource(), mOutputState, state);
		mOutputState = state;
	}

	void D3d12Renderer::beginSlot()
	{
		const uint64 number = mBackend.getFrameNumber();
		if (number == mFrameNumber)
			return;					// (another frame in the same present: the slot goes on)
		mFrameNumber = number;
		mSlot = mBackend.getFrameSlot();
		Frame& frame = mFrames[mSlot];
		frame.mUsed = 0;
		frame.mViews = 0;
		frame.mSamplers = 0;
		frame.mViewPairs.clear();
		frame.mSamplerPairs.clear();
		mFreeTextureDescriptors.insert(mFreeTextureDescriptors.end(), frame.mFreedDescriptors.begin(), frame.mFreedDescriptors.end());
		frame.mFreedDescriptors.clear();
	}

	void D3d12Renderer::beginFrame(int width, int height)
	{
		if (nullptr == mDevice || width <= 0 || height <= 0 || mInFrame)
			return;
		beginStatsFrame();
		mList = mBackend.getCommandList();
		if (nullptr == mList)
			return;
		beginSlot();
		if ((width != mWidth || height != mHeight) && !createOutput(width, height))
			return;
		mInFrame = true;
		transitionOutput(D3D12_RESOURCE_STATE_RENDER_TARGET);
		const D3D12_CPU_DESCRIPTOR_HANDLE target = mTargetHeap->GetCPUDescriptorHandleForHeapStart();
		const D3D12_CPU_DESCRIPTOR_HANDLE depth = mDepthHeap->GetCPUDescriptorHandleForHeapStart();
		mList->OMSetRenderTargets(1, &target, FALSE, &depth);
		ID3D12DescriptorHeap* const heaps[2] = { mBindless ? mTextureHeap.Get() : mShaderViews.Get(), mBindless ? mSamplerHeap.Get() : mShaderSamplers.Get() };
		mList->SetDescriptorHeaps(2, heaps);
		mList->SetGraphicsRootSignature(mRootSignature.Get());
		static constexpr float BLACK[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		mList->ClearRenderTargetView(target, BLACK, 0, nullptr);
		mList->ClearDepthStencilView(depth, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
		setViewport(0, 0, width, height);
	}

	void D3d12Renderer::setViewport(int x, int y, int width, int height)
	{
		mViewport = { x, y, width, height };
		if (!mInFrame)
			return;
		const D3D12_VIEWPORT viewport = { float(x), float(y), float(width), float(height), 0.0f, 1.0f };
		const D3D12_RECT scissor = { std::clamp(x, 0, mWidth), std::clamp(y, 0, mHeight),
			std::clamp(x + width, 0, mWidth), std::clamp(y + height, 0, mHeight) };
		mList->RSSetViewports(1, &viewport);
		mList->RSSetScissorRects(1, &scissor);
	}

	void D3d12Renderer::clear(bool color, uint32 argb, bool depth)
	{
		if (!mInFrame || (!color && !depth))
			return;
		const D3D12_RECT rect = { std::clamp(mViewport[0], 0, mWidth), std::clamp(mViewport[1], 0, mHeight),
			std::clamp(mViewport[0] + mViewport[2], 0, mWidth), std::clamp(mViewport[1] + mViewport[3], 0, mHeight) };
		if (rect.right <= rect.left || rect.bottom <= rect.top)
			return;
		if (color)
		{
			const std::array<float, 4> c = unpackColor(argb);
			mList->ClearRenderTargetView(mTargetHeap->GetCPUDescriptorHandleForHeapStart(), c.data(), 1, &rect);
		}
		if (depth)
			mList->ClearDepthStencilView(mDepthHeap->GetCPUDescriptorHandleForHeapStart(), D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 1, &rect);
	}

	void D3d12Renderer::setTransform(Transform transform, const Matrix& matrix)
	{
		(transform == Transform::World ? mWorld : transform == Transform::View ? mView : mProjection) = matrix;
	}

	void D3d12Renderer::setLighting(const Lighting& lighting)
	{
		mLighting = lighting;
	}

	void D3d12Renderer::setFog(Fog mode, uint32 argb, float start, float end)
	{
		mFogMode = mode;
		mFogColor = argb;
		mFogStart = start;
		mFogEnd = end;
	}

	D3D12_GPU_VIRTUAL_ADDRESS D3d12Renderer::stream(const void* data, uint64 size, uint64 alignment)
	{
		Frame& frame = mFrames[mSlot];
		uint64 offset = (frame.mUsed + alignment - 1) / alignment * alignment;
		if (nullptr == frame.mUpload || offset + size > frame.mSize)
		{
			// A larger ring; the old one kept until this frame is done (its earlier draws read it)
			const uint64 capacity = std::max({ FIRST_UPLOAD, frame.mSize * 2, size * 2 });
			D3D12_RESOURCE_DESC desc = {};
			desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
			desc.Width = capacity;
			desc.Height = 1;
			desc.DepthOrArraySize = 1;
			desc.MipLevels = 1;
			desc.SampleDesc.Count = 1;
			desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
			ComPtr<D3D12MA::Allocation> buffer;
			void* mapped = nullptr;
			if (FAILED(mBackend.createResource(D3D12_HEAP_TYPE_UPLOAD, desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, buffer))
				|| FAILED(buffer->GetResource()->Map(0, nullptr, &mapped)))
				return 0;
			mBackend.releaseLater(frame.mUpload);
			frame.mUpload = buffer;
			frame.mMapped = static_cast<uint8*>(mapped);
			frame.mSize = capacity;
			offset = 0;
		}
		std::memcpy(frame.mMapped + offset, data, size_t(size));
		frame.mUsed = offset + size;
		return frame.mUpload->GetResource()->GetGPUVirtualAddress() + offset;
	}

	namespace
	{
		constexpr const char* PIPELINE_FILE = "d3d12_pipelines.txt";
		constexpr const char* PIPELINE_HEADER = "hanatoka d3d12 pipeline keys 1";		// (the key's layout: pipelineKey)
	}

	void D3d12Renderer::preparePipelines()
	{
		const std::filesystem::path& folder = getRendererCacheFolder();
		if (folder.empty())
			return;
		std::ifstream file(folder / PIPELINE_FILE);
		std::string line;
		if (!file || !std::getline(file, line) || line != PIPELINE_HEADER)
			return;			// (none yet, or another layout: made as they're met, then saved)
		const auto started = std::chrono::steady_clock::now();
		while (std::getline(file, line))
		{
			const uint64 key = std::strtoull(line.c_str(), nullptr, 16);
			if (key != 0 && !mPipelines.contains(key))
			{
				makePipeline(key);
				++mStats.mPrepared;
				countPipeline(false);
			}
		}
		HANAHANU_LOG_INFO("d3d12 renderer: {} pipelines prepared in {:.1f} ms", mStats.mPrepared, millisecondsSince(started));
	}

	void D3d12Renderer::savePipelineKeys() const
	{
		const std::filesystem::path& folder = getRendererCacheFolder();
		if (folder.empty() || (mStats.mMidFrame == 0 && mStats.mLoading == 0))
			return;			// (nothing new since the start)
		std::vector<uint64> keys;
		for (const auto& [key, pipeline] : mPipelines)
		{
			if (nullptr != pipeline)
				keys.push_back(key);
		}
		std::sort(keys.begin(), keys.end());
		std::ofstream file(folder / PIPELINE_FILE, std::ios::trunc);
		file << PIPELINE_HEADER << '\n';
		for (const uint64 key : keys)
			file << std::hex << key << '\n';
		if (!file)
			HANAHANU_LOG_WARNING("d3d12 renderer: can't save {}", (folder / PIPELINE_FILE).string());
	}

	uint64 D3d12Renderer::pipelineKey(const DrawState& state, Primitive primitive)
	{
		// The states a pipeline fixes (the depth bias is one here: a rasterizer state); makePipeline reads them back
		const bool blend = state.mBlend;
		return uint64(topologyType(primitive)) | (uint64(state.mDepthTest) << 3) | (uint64(state.mDepthWrite) << 4)
			| (uint64(state.mDepthFunc) << 5) | (uint64(blend) << 9) | (blend ? (uint64(state.mSrcBlend) << 10) | (uint64(state.mDestBlend) << 14)
			| (uint64(state.mBlendOp) << 18) : 0) | (uint64(state.mCull) << 21) | (uint64(uint32(state.mDepthBias)) << 32);
	}

	ID3D12PipelineState* D3d12Renderer::pipeline(const DrawState& state, Primitive primitive)
	{
		const uint64 key = pipelineKey(state, primitive);
		++mStats.mLookups;
		const auto it = mPipelines.find(key);
		if (it != mPipelines.end())
			return it->second.Get();
		// Not prepared at the start (a combination no earlier run used): made now, mid-frame, and reported
		const auto started = std::chrono::steady_clock::now();
		ID3D12PipelineState* const made = makePipeline(key);
		++mStats.mMidFrame;
		countPipeline(true);
		HANAHANU_LOG_INFO("d3d12 renderer: pipeline 0x{:x} not prepared, made mid-frame in {:.3f} ms (prepared from the next start)",
			key, millisecondsSince(started));
		return made;
	}

	void D3d12Renderer::prepare(const DrawState& state, Primitive primitive)
	{
		const uint64 key = pipelineKey(state, primitive);
		if (mPipelines.contains(key))
			return;
		makePipeline(key);
		++mStats.mLoading;
		countPipeline(false);
	}

	ID3D12PipelineState* D3d12Renderer::makePipeline(uint64 key)
	{
		const auto started = std::chrono::steady_clock::now();
		const auto field = [key](int shift, int bits) { return uint32((key >> shift) & ((uint64(1) << bits) - 1)); };
		const bool blend = field(9, 1) != 0;
		const Blend srcBlend = blend ? Blend(field(10, 4)) : Blend::One;
		const Blend destBlend = blend ? Blend(field(14, 4)) : Blend::Zero;
		const BlendOp blendOp = blend ? BlendOp(field(18, 3)) : BlendOp::Add;
		const Cull cull = Cull(field(21, 2));
		static constexpr D3D12_INPUT_ELEMENT_DESC LAYOUT[5] = {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, UINT(offsetof(Vertex, mPosition)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, UINT(offsetof(Vertex, mNormal)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, UINT(offsetof(Vertex, mColor)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, UINT(offsetof(Vertex, mTexCoords0)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, UINT(offsetof(Vertex, mTexCoords1)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 } };
		D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
		desc.pRootSignature = mRootSignature.Get();
		desc.VS = { D3D_RENDERER_VS_DXIL, sizeof(D3D_RENDERER_VS_DXIL) };
		desc.PS = mBindless ? D3D12_SHADER_BYTECODE { D3D_RENDERER_PS_DXIL66, sizeof(D3D_RENDERER_PS_DXIL66) }
			: D3D12_SHADER_BYTECODE { D3D_RENDERER_PS_DXIL, sizeof(D3D_RENDERER_PS_DXIL) };
		D3D12_RENDER_TARGET_BLEND_DESC& target = desc.BlendState.RenderTarget[0];
		target.BlendEnable = blend ? TRUE : FALSE;
		target.SrcBlend = D3D12_BLEND(srcBlend);
		target.DestBlend = D3D12_BLEND(destBlend);
		target.BlendOp = D3D12_BLEND_OP(blendOp);
		target.SrcBlendAlpha = alphaBlend(srcBlend);
		target.DestBlendAlpha = alphaBlend(destBlend);
		target.BlendOpAlpha = D3D12_BLEND_OP(blendOp);
		target.LogicOp = D3D12_LOGIC_OP_NOOP;
		target.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
		desc.SampleMask = UINT_MAX;
		desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
		// Direct3D's front faces are clockwise on the screen; CounterClockwise culls the back ones
		desc.RasterizerState.CullMode = (cull == Cull::None) ? D3D12_CULL_MODE_NONE
			: (cull == Cull::CounterClockwise) ? D3D12_CULL_MODE_BACK : D3D12_CULL_MODE_FRONT;
		desc.RasterizerState.FrontCounterClockwise = FALSE;
		// shortcut: Direct3D 8's ZBIAS as a constant depth bias (as VulkanRenderer's); its depth steps are the driver's
		desc.RasterizerState.DepthBias = -int32(uint32(key >> 32));
		desc.RasterizerState.DepthClipEnable = TRUE;
		desc.DepthStencilState.DepthEnable = field(3, 1) ? TRUE : FALSE;
		desc.DepthStencilState.DepthWriteMask = field(4, 1) ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
		desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC(field(5, 4));
		desc.InputLayout = { LAYOUT, 5 };
		desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE(field(0, 3));
		desc.NumRenderTargets = 1;
		desc.RTVFormats[0] = TEXTURE_FORMAT;
		desc.DSVFormat = DEPTH_FORMAT;
		desc.SampleDesc.Count = 1;
		ComPtr<ID3D12PipelineState> pipeline;
		if (FAILED(mDevice->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&pipeline))))
			HANAHANU_LOG_WARNING("d3d12 renderer: can't make the pipeline 0x{:x}", key);
		const double ms = millisecondsSince(started);
		++mStats.mMade;
		mStats.mMs += ms;
		mStats.mMaxMs = std::max(mStats.mMaxMs, ms);
		return (mPipelines[key] = pipeline).Get();		// (a failure isn't tried again)
	}

	uint32 D3d12Renderer::samplerDescriptor(const TextureStage& stage, bool mipmaps)
	{
		// As OpenGlRenderer: linear or nearest, mipmaps only when linear (between them by the texture filter)
		const bool levels = mipmaps && stage.mLinear;
		const TextureFilter filter = levels ? mTextureFilter : TextureFilter::Bilinear;
		const uint64 key = uint64(stage.mLinear) | (uint64(levels) << 1) | (uint64(stage.mAddressU) << 2) | (uint64(stage.mAddressV) << 4)
			| (uint64(filter) << 6);
		const auto it = mSamplerDescriptors.find(key);
		if (it != mSamplerDescriptors.end())
			return it->second;
		const uint32 index = uint32(mSamplerDescriptors.size());		// (45 keys at most: the heap holds them)
		D3D12_SAMPLER_DESC desc = {};
		desc.Filter = !stage.mLinear ? D3D12_FILTER_MIN_MAG_MIP_POINT : (filter == TextureFilter::Anisotropic) ? D3D12_FILTER_ANISOTROPIC
			: (filter == TextureFilter::Trilinear) ? D3D12_FILTER_MIN_MAG_MIP_LINEAR : D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
		desc.MaxAnisotropy = (filter == TextureFilter::Anisotropic) ? UINT(MAX_ANISOTROPY) : 1;
		desc.AddressU = D3D12_TEXTURE_ADDRESS_MODE(stage.mAddressU);
		desc.AddressV = D3D12_TEXTURE_ADDRESS_MODE(stage.mAddressV);
		desc.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
		desc.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
		desc.MaxLOD = levels ? D3D12_FLOAT32_MAX : 0.0f;
		mDevice->CreateSampler(&desc, cpu(mSamplerHeap.Get(), mSamplerSize, index));
		mSamplerDescriptors[key] = index;
		return index;
	}

	bool D3d12Renderer::bindTextures(const DrawState& state)
	{
		// The pair of views and the pair of samplers, each copied once a frame into the slot's part of the heaps
		Frame& frame = mFrames[mSlot];
		uint32 views[TEXTURE_STAGES];
		uint32 samplers[TEXTURE_STAGES];
		uint64 viewKey = 0;
		uint64 samplerKey = 0;
		for (int i = 0; i < TEXTURE_STAGES; ++i)
		{
			const TextureStage& stage = state.mStages[size_t(i)];
			const auto it = mTextures.find(stage.mTexture);
			const Texture& texture = (it != mTextures.end()) ? it->second : mWhite;
			views[i] = texture.mDescriptor;
			samplers[i] = samplerDescriptor(stage, texture.mMipmaps);
			viewKey |= uint64((it != mTextures.end()) ? stage.mTexture : 0) << (i * 32);
			samplerKey |= uint64(samplers[i]) << (i * 32);
		}
		if (mBindless)
		{
			const uint32 indices[4] = { views[0], views[1], samplers[0], samplers[1] };
			mList->SetGraphicsRoot32BitConstants(1, 4, indices, 0);
			return true;
		}
		const auto copyPair = [&](std::unordered_map<uint64, uint32>& pairs, uint64 key, uint32& used, uint32 perSlot,
			ID3D12DescriptorHeap* source, ID3D12DescriptorHeap* destination, UINT size, const uint32* indices,
			D3D12_DESCRIPTOR_HEAP_TYPE type) -> int64
		{
			const auto found = pairs.find(key);
			if (found != pairs.end())
				return found->second;
			if (used + TEXTURE_STAGES > perSlot)
				return -1;
			const uint32 first = uint32(mSlot) * perSlot + used;
			for (int i = 0; i < TEXTURE_STAGES; ++i)
				mDevice->CopyDescriptorsSimple(1, cpu(destination, size, first + uint32(i)), cpu(source, size, indices[i]), type);
			used += TEXTURE_STAGES;
			pairs[key] = first;
			return first;
		};
		const int64 viewPair = copyPair(frame.mViewPairs, viewKey, frame.mViews, VIEWS_PER_SLOT, mTextureHeap.Get(), mShaderViews.Get(),
			mViewSize, views, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		const int64 samplerPair = copyPair(frame.mSamplerPairs, samplerKey, frame.mSamplers, SAMPLERS_PER_SLOT, mSamplerHeap.Get(),
			mShaderSamplers.Get(), mSamplerSize, samplers, D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
		if (viewPair < 0 || samplerPair < 0)
		{
			HANAHANU_LOG_WARNING("d3d12 renderer: a frame used more texture pairs than its descriptor heaps hold; draw skipped");
			return false;
		}
		mList->SetGraphicsRootDescriptorTable(1, gpu(mShaderViews.Get(), mViewSize, uint32(viewPair)));
		mList->SetGraphicsRootDescriptorTable(2, gpu(mShaderSamplers.Get(), mSamplerSize, uint32(samplerPair)));
		return true;
	}

	void D3d12Renderer::draw(const DrawState& state, Primitive primitive, const Vertex* vertices, uint32 vertexCount,
		const uint16* indices, uint32 indexCount)
	{
		if (!mInFrame || nullptr == vertices || vertexCount == 0 || (nullptr != indices && indexCount == 0))
			return;
		countDraw(vertexCount, (nullptr != indices) ? indexCount : 0);
		std::vector<uint16> fan;
		if (primitive == Primitive::TriangleFan)
		{
			fan = triangleFanToList(indices, (nullptr != indices) ? indexCount : vertexCount);
			if (fan.empty())
				return;
			indices = fan.data();
			indexCount = uint32(fan.size());
		}
		ID3D12PipelineState* const drawPipeline = pipeline(state, primitive);
		if (nullptr == drawPipeline)
			return;

		// The draw's values (padded to the 256 bytes a constant buffer view's address steps in), vertices, indices
		const DrawValues values = makeDrawValues(state, mWorld, mView, mProjection, mLighting, mFogMode, mFogColor, mFogStart, mFogEnd);
		uint8 padded[(sizeof(DrawValues) + 255) / 256 * 256] = {};
		std::memcpy(padded, &values, sizeof(values));
		const D3D12_GPU_VIRTUAL_ADDRESS constants = stream(padded, sizeof(padded), D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
		const uint64 vertexBytes = uint64(vertexCount) * sizeof(Vertex);
		const D3D12_GPU_VIRTUAL_ADDRESS vertexAddress = stream(vertices, vertexBytes, 16);
		const uint64 indexBytes = uint64(indexCount) * sizeof(uint16);
		const D3D12_GPU_VIRTUAL_ADDRESS indexAddress = (nullptr != indices) ? stream(indices, indexBytes, 4) : 1;
		if (0 == constants || 0 == vertexAddress || 0 == indexAddress || !bindTextures(state))
			return;

		mList->SetPipelineState(drawPipeline);
		mList->SetGraphicsRootConstantBufferView(0, constants);
		mList->IASetPrimitiveTopology(topology(primitive));
		const D3D12_VERTEX_BUFFER_VIEW vertexView = { vertexAddress, UINT(vertexBytes), UINT(sizeof(Vertex)) };
		mList->IASetVertexBuffers(0, 1, &vertexView);
		if (nullptr != indices)
		{
			const D3D12_INDEX_BUFFER_VIEW indexView = { indexAddress, UINT(indexBytes), DXGI_FORMAT_R16_UINT };
			mList->IASetIndexBuffer(&indexView);
			mList->DrawIndexedInstanced(indexCount, 1, 0, 0, 0);
		}
		else
			mList->DrawInstanced(vertexCount, 1, 0, 0);
	}

	void D3d12Renderer::endFrame()
	{
		if (!mInFrame)
			return;
		mInFrame = false;
		transitionOutput(D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);		// (read by the backend's presentation next)
		mBackend.setGameTexture(mOutput->GetResource(), mWidth, mHeight);
		mList = nullptr;
	}

}
