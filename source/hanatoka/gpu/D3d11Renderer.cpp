/*
*	The 3D renderer on Direct3D 11 (see D3d11Renderer.h).
*/

#include "hanatoka/gpu/D3d11Renderer.h"
#include "hanahanu/core/Log.h"
#include "hanahanu/platform/gpu/D3dCommon.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstring>


namespace hanatoka::gpu
{

	namespace
	{
		#include "hanatoka/gpu/d3d_renderer_vs_dxbc.h"
		#include "hanatoka/gpu/d3d_renderer_ps_dxbc.h"

		constexpr DXGI_FORMAT TEXTURE_FORMAT = DXGI_FORMAT_B8G8R8A8_UNORM;	// 0xAARRGGBB on little-endian machines
		constexpr UINT FIRST_VERTICES = 4 << 20;
		constexpr UINT FIRST_INDICES = 1 << 20;

		double millisecondsSince(std::chrono::steady_clock::time_point start)
		{
			return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
		}

		// Direct3D 11 keeps Direct3D 8's numbers for blends, blend ops, compares and addressing; a colour factor isn't
		// allowed for the alpha channel, where its alpha one does the same
		D3D11_BLEND alphaBlend(Blend blend)
		{
			switch (blend)
			{
			case Blend::SrcColor:		return D3D11_BLEND_SRC_ALPHA;
			case Blend::InvSrcColor:	return D3D11_BLEND_INV_SRC_ALPHA;
			case Blend::DestColor:		return D3D11_BLEND_DEST_ALPHA;
			case Blend::InvDestColor:	return D3D11_BLEND_INV_DEST_ALPHA;
			default:					return D3D11_BLEND(blend);
			}
		}

		D3D11_PRIMITIVE_TOPOLOGY topology(Primitive primitive)
		{
			switch (primitive)
			{
			case Primitive::PointList:		return D3D11_PRIMITIVE_TOPOLOGY_POINTLIST;
			case Primitive::LineList:		return D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
			case Primitive::LineStrip:		return D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP;
			case Primitive::TriangleStrip:	return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
			default:						return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;	// (fans as lists)
			}
		}
	}

	bool D3d11Renderer::create(std::string* outError)
	{
		mCounters.mPipelineKind = "state objects";
		const auto started = std::chrono::steady_clock::now();
		mDevice = mBackend.getDevice();
		mContext = mBackend.getContext();
		if (nullptr == mDevice || nullptr == mContext)
		{
			*outError = "no Direct3D 11 device";
			return false;
		}
		static constexpr D3D11_INPUT_ELEMENT_DESC LAYOUT[5] = {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, UINT(offsetof(Vertex, mPosition)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, UINT(offsetof(Vertex, mNormal)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, UINT(offsetof(Vertex, mColor)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, UINT(offsetof(Vertex, mTexCoords0)), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, UINT(offsetof(Vertex, mTexCoords1)), D3D11_INPUT_PER_VERTEX_DATA, 0 } };
		const D3D11_BUFFER_DESC constants = { UINT(sizeof(DrawValues)), D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0 };
		if (FAILED(mDevice->CreateVertexShader(D3D_RENDERER_VS_DXBC, sizeof(D3D_RENDERER_VS_DXBC), nullptr, &mVertexShader))
			|| FAILED(mDevice->CreatePixelShader(D3D_RENDERER_PS_DXBC, sizeof(D3D_RENDERER_PS_DXBC), nullptr, &mPixelShader))
			|| FAILED(mDevice->CreateInputLayout(LAYOUT, 5, D3D_RENDERER_VS_DXBC, sizeof(D3D_RENDERER_VS_DXBC), &mInputLayout))
			|| FAILED(mDevice->CreateBuffer(&constants, nullptr, &mConstants)))
		{
			*outError = "can't create the renderer's shaders";
			destroy();
			return false;
		}

		// The white texture of stages without one
		const uint32 white = 0xffffffff;
		const TextureId id = createTexture(1, 1, &white, false);
		if (NO_TEXTURE == id)
		{
			*outError = "can't create the renderer's textures";
			destroy();
			return false;
		}
		mWhite = mTextures[id];
		mTextures.erase(id);
		if (mBackend.getCaps().mConstantBufferOffsets)
			mContext->QueryInterface(IID_PPV_ARGS(&mContext1));
		platform::gpu::setDebugName(mVertexShader.Get(), "renderer vertex shader");
		platform::gpu::setDebugName(mPixelShader.Get(), "renderer pixel shader");
		HANAHANU_LOG_INFO("d3d11 renderer: shaders (compiled at build time) and buffers made in {:.1f} ms; the draws' values {}",
			millisecondsSince(started), (nullptr != mContext1) ? "in a ring at offsets" : "in a buffer discarded per draw (the floor)");
		return true;
	}

	void D3d11Renderer::destroy()
	{
		if (nullptr == mDevice)
			return;
		HANAHANU_LOG_INFO("d3d11 renderer: {} state objects made in {:.2f} ms in all, {} lookups", mStats.mMade, mStats.mMs, mStats.mLookups);
		mBackend.setGameTexture(nullptr, 0, 0);
		if (nullptr != mContext)
			mContext->ClearState();
		mTextures.clear();
		mWhite = {};
		mVertices = {};
		mIndices = {};
		mOutputView.Reset();
		mOutputTarget.Reset();
		mOutput.Reset();
		mDepth.Reset();
		mWidth = mHeight = 0;
		mBlendStates.clear();
		mDepthStates.clear();
		mRasterizerStates.clear();
		mSamplers.clear();
		mStats = {};
		mConstants.Reset();
		mConstantRing = {};
		mContext1.Reset();
		mInputLayout.Reset();
		mPixelShader.Reset();
		mVertexShader.Reset();
		mInFrame = false;
		mDevice = nullptr;
		mContext = nullptr;
	}

	TextureId D3d11Renderer::createTexture(int width, int height, const uint32* pixels, bool mipmaps)
	{
		if (nullptr == mDevice || width <= 0 || height <= 0 || nullptr == pixels)
			return NO_TEXTURE;
		const std::vector<std::vector<uint32>> levels = makeMipmaps(pixels, width, height, mipmaps);
		std::vector<D3D11_SUBRESOURCE_DATA> data(levels.size());
		for (size_t i = 0; i < levels.size(); ++i)
			data[i] = { levels[i].data(), UINT(std::max(width >> i, 1)) * 4, 0 };
		D3D11_TEXTURE2D_DESC desc = {};
		desc.Width = UINT(width);
		desc.Height = UINT(height);
		desc.MipLevels = UINT(levels.size());
		desc.ArraySize = 1;
		desc.Format = TEXTURE_FORMAT;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_IMMUTABLE;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		ComPtr<ID3D11Texture2D> texture;
		Texture result;
		if (FAILED(mDevice->CreateTexture2D(&desc, data.data(), &texture))
			|| FAILED(mDevice->CreateShaderResourceView(texture.Get(), nullptr, &result.mView)))
			return NO_TEXTURE;
		result.mMipmaps = levels.size() > 1;
		const TextureId id = mNextTexture++;
		mTextures[id] = result;
		countTexture(width, height, mipmaps);
		return id;
	}

	void D3d11Renderer::destroyTexture(TextureId texture)
	{
		if (mTextures.erase(texture) != 0)		// (Direct3D 11 keeps it while queued draws use it)
			countTextureFreed();
	}

	bool D3d11Renderer::createOutput(int width, int height)
	{
		mOutputView.Reset();
		mOutputTarget.Reset();
		mOutput.Reset();
		mDepth.Reset();
		mWidth = mHeight = 0;
		D3D11_TEXTURE2D_DESC desc = {};
		desc.Width = UINT(width);
		desc.Height = UINT(height);
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = TEXTURE_FORMAT;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		D3D11_TEXTURE2D_DESC depthDesc = desc;
		depthDesc.Format = DXGI_FORMAT_D32_FLOAT;		// (as VulkanRenderer's first choice: the same depth bias steps)
		depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
		ComPtr<ID3D11Texture2D> depth;
		if (FAILED(mDevice->CreateTexture2D(&desc, nullptr, &mOutput))
			|| FAILED(mDevice->CreateRenderTargetView(mOutput.Get(), nullptr, &mOutputTarget))
			|| FAILED(mDevice->CreateShaderResourceView(mOutput.Get(), nullptr, &mOutputView))
			|| FAILED(mDevice->CreateTexture2D(&depthDesc, nullptr, &depth))
			|| FAILED(mDevice->CreateDepthStencilView(depth.Get(), nullptr, &mDepth)))
		{
			mOutputView.Reset();
			mOutputTarget.Reset();
			mOutput.Reset();
			mDepth.Reset();
			return false;
		}
		mWidth = width;
		mHeight = height;
		return true;
	}

	void D3d11Renderer::bindFrameState()
	{
		ID3D11RenderTargetView* const target = mOutputTarget.Get();
		mContext->OMSetRenderTargets(1, &target, mDepth.Get());
		mContext->IASetInputLayout(mInputLayout.Get());
		mContext->VSSetShader(mVertexShader.Get(), nullptr, 0);
		mContext->PSSetShader(mPixelShader.Get(), nullptr, 0);
		mContext->GSSetShader(nullptr, nullptr, 0);
		setViewport(mViewport[0], mViewport[1], mViewport[2], mViewport[3]);
	}

	void D3d11Renderer::beginFrame(int width, int height)
	{
		if (nullptr == mDevice || width <= 0 || height <= 0 || mInFrame)
			return;
		beginStatsFrame();
		mBackend.startTiming();
		// (the old output stays alive while the backend presents it: replaced at endFrame)
		if ((width != mWidth || height != mHeight) && !createOutput(width, height))
			return;
		mInFrame = true;
		mViewport = { 0, 0, width, height };
		bindFrameState();
		static constexpr float BLACK[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		mContext->ClearRenderTargetView(mOutputTarget.Get(), BLACK);
		mContext->ClearDepthStencilView(mDepth.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
	}

	void D3d11Renderer::setViewport(int x, int y, int width, int height)
	{
		mViewport = { x, y, width, height };
		if (!mInFrame)
			return;
		const D3D11_VIEWPORT viewport = { float(x), float(y), float(width), float(height), 0.0f, 1.0f };
		mContext->RSSetViewports(1, &viewport);
	}

	void D3d11Renderer::clear(bool color, uint32 argb, bool depth)
	{
		if (!mInFrame || (!color && !depth))
			return;
		if (mViewport == std::array<int, 4> { 0, 0, mWidth, mHeight })
		{
			const std::array<float, 4> c = unpackColor(argb);
			if (color)
				mContext->ClearRenderTargetView(mOutputTarget.Get(), c.data());
			if (depth)
				mContext->ClearDepthStencilView(mDepth.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
			return;
		}
		// Within a smaller viewport (Direct3D 11's clears take no rectangle): a quad over it at depth 1, the colour kept
		// unless asked, the depth written only if asked
		DrawState state;
		state.mDepthFunc = Compare::Always;
		state.mDepthWrite = depth;
		state.mBlend = !color;
		state.mSrcBlend = Blend::Zero;
		state.mDestBlend = Blend::One;
		state.mCull = Cull::None;
		Vertex quad[4];
		const float corners[4][2] = { { -1.0f, 1.0f }, { 1.0f, 1.0f }, { -1.0f, -1.0f }, { 1.0f, -1.0f } };
		for (int i = 0; i < 4; ++i)
		{
			quad[i].mPosition = { corners[i][0], corners[i][1], 1.0f };
			quad[i].mColor = argb;
		}
		const Matrix world = mWorld, view = mView, projection = mProjection;
		mWorld = mView = mProjection = IDENTITY_MATRIX;
		draw(state, Primitive::TriangleStrip, quad, 4, nullptr, 0);
		mWorld = world;
		mView = view;
		mProjection = projection;
	}

	void D3d11Renderer::setTransform(Transform transform, const Matrix& matrix)
	{
		(transform == Transform::World ? mWorld : transform == Transform::View ? mView : mProjection) = matrix;
	}

	void D3d11Renderer::setLighting(const Lighting& lighting)
	{
		mLighting = lighting;
	}

	void D3d11Renderer::setFog(Fog mode, uint32 argb, float start, float end)
	{
		mFogMode = mode;
		mFogColor = argb;
		mFogStart = start;
		mFogEnd = end;
	}

	UINT D3d11Renderer::stream(Ring& ring, UINT bind, const void* data, UINT size, UINT alignment)
	{
		D3D11_MAP map = D3D11_MAP_WRITE_NO_OVERWRITE;
		ring.mUsed = (ring.mUsed + alignment - 1) / alignment * alignment;
		if (nullptr == ring.mBuffer || size > ring.mSize)
		{
			const UINT first = (bind == D3D11_BIND_INDEX_BUFFER) ? FIRST_INDICES : FIRST_VERTICES;
			const D3D11_BUFFER_DESC desc = { std::max({ first, ring.mSize * 2, size * 2 }), D3D11_USAGE_DYNAMIC, bind, D3D11_CPU_ACCESS_WRITE, 0, 0 };
			ring.mBuffer.Reset();		// (Direct3D 11 keeps it for the draws that use it)
			ring.mSize = 0;
			if (FAILED(mDevice->CreateBuffer(&desc, nullptr, &ring.mBuffer)))
				return UINT_MAX;
			ring.mSize = desc.ByteWidth;
			ring.mUsed = 0;
			map = D3D11_MAP_WRITE_DISCARD;
		}
		else if (ring.mUsed + size > ring.mSize)
		{
			ring.mUsed = 0;
			map = D3D11_MAP_WRITE_DISCARD;		// (a fresh buffer while the GPU reads the old one)
		}
		D3D11_MAPPED_SUBRESOURCE mapped = {};
		if (FAILED(mContext->Map(ring.mBuffer.Get(), 0, map, 0, &mapped)))
			return UINT_MAX;
		std::memcpy(static_cast<uint8*>(mapped.pData) + ring.mUsed, data, size);
		mContext->Unmap(ring.mBuffer.Get(), 0);
		const UINT offset = ring.mUsed;
		ring.mUsed += size;
		return offset;
	}

	template<typename Object, typename Make>
	Object* D3d11Renderer::cached(std::unordered_map<uint64, ComPtr<Object>>& cache, uint64 key, Make make)
	{
		++mStats.mLookups;
		const auto it = cache.find(key);
		if (it != cache.end())
			return it->second.Get();
		// A new combination: made now, timed (made at first use: libhanahanu's docs/gpu_backend_design.md; Direct3D 11's
		// state objects are small, a failure isn't tried again)
		const auto started = std::chrono::steady_clock::now();
		ComPtr<Object> object;
		if (FAILED(make(object)))
			HANAHANU_LOG_WARNING("d3d11 renderer: can't make a state object (key 0x{:x})", key);
		const double ms = millisecondsSince(started);
		++mStats.mMade;
		countPipeline(mInFrame);
		mStats.mMs += ms;
		HANAHANU_LOG_DEBUG("d3d11 renderer: state object {} made in {:.3f} ms (key 0x{:x})", mStats.mMade, ms, key);
		return (cache[key] = object).Get();
	}

	ID3D11BlendState* D3d11Renderer::blendState(const DrawState& state)
	{
		const uint64 key = state.mBlend ? (1 | (uint64(state.mSrcBlend) << 1) | (uint64(state.mDestBlend) << 5) | (uint64(state.mBlendOp) << 9)) : 0;
		return cached(mBlendStates, key, [&](ComPtr<ID3D11BlendState>& object)
			{
				D3D11_BLEND_DESC desc = {};
				D3D11_RENDER_TARGET_BLEND_DESC& target = desc.RenderTarget[0];
				target.BlendEnable = state.mBlend ? TRUE : FALSE;
				target.SrcBlend = D3D11_BLEND(state.mSrcBlend);
				target.DestBlend = D3D11_BLEND(state.mDestBlend);
				target.BlendOp = D3D11_BLEND_OP(state.mBlendOp);
				target.SrcBlendAlpha = alphaBlend(state.mSrcBlend);
				target.DestBlendAlpha = alphaBlend(state.mDestBlend);
				target.BlendOpAlpha = D3D11_BLEND_OP(state.mBlendOp);
				target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
				return mDevice->CreateBlendState(&desc, &object);
			});
	}

	ID3D11DepthStencilState* D3d11Renderer::depthState(const DrawState& state)
	{
		const uint64 key = uint64(state.mDepthTest) | (uint64(state.mDepthWrite) << 1) | (uint64(state.mDepthFunc) << 2);
		return cached(mDepthStates, key, [&](ComPtr<ID3D11DepthStencilState>& object)
			{
				D3D11_DEPTH_STENCIL_DESC desc = {};
				desc.DepthEnable = state.mDepthTest ? TRUE : FALSE;
				desc.DepthWriteMask = state.mDepthWrite ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
				desc.DepthFunc = D3D11_COMPARISON_FUNC(state.mDepthFunc);
				return mDevice->CreateDepthStencilState(&desc, &object);
			});
	}

	ID3D11RasterizerState* D3d11Renderer::rasterizerState(const DrawState& state)
	{
		const uint64 key = uint64(state.mCull) | (uint64(uint32(state.mDepthBias)) << 8);
		return cached(mRasterizerStates, key, [&](ComPtr<ID3D11RasterizerState>& object)
			{
				D3D11_RASTERIZER_DESC desc = {};
				desc.FillMode = D3D11_FILL_SOLID;
				// Direct3D's front faces are clockwise on the screen; CounterClockwise culls the back ones
				desc.CullMode = (state.mCull == Cull::None) ? D3D11_CULL_NONE
					: (state.mCull == Cull::CounterClockwise) ? D3D11_CULL_BACK : D3D11_CULL_FRONT;
				desc.FrontCounterClockwise = FALSE;
				// shortcut: Direct3D 8's ZBIAS as a constant depth bias (as VulkanRenderer's); its depth steps are the driver's
				desc.DepthBias = -state.mDepthBias;
				desc.DepthClipEnable = TRUE;
				return mDevice->CreateRasterizerState(&desc, &object);
			});
	}

	ID3D11SamplerState* D3d11Renderer::sampler(const TextureStage& stage, bool mipmaps)
	{
		// As OpenGlRenderer: linear or nearest, mipmaps only when linear (between them by the texture filter)
		const bool levels = mipmaps && stage.mLinear;
		const TextureFilter filter = levels ? mTextureFilter : TextureFilter::Bilinear;
		const uint64 key = uint64(stage.mLinear) | (uint64(levels) << 1) | (uint64(stage.mAddressU) << 2) | (uint64(stage.mAddressV) << 4)
			| (uint64(filter) << 6);
		return cached(mSamplers, key, [&](ComPtr<ID3D11SamplerState>& object)
			{
				D3D11_SAMPLER_DESC desc = {};
				desc.Filter = !stage.mLinear ? D3D11_FILTER_MIN_MAG_MIP_POINT : (filter == TextureFilter::Anisotropic) ? D3D11_FILTER_ANISOTROPIC
					: (filter == TextureFilter::Trilinear) ? D3D11_FILTER_MIN_MAG_MIP_LINEAR : D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
				desc.MaxAnisotropy = (filter == TextureFilter::Anisotropic) ? UINT(MAX_ANISOTROPY) : 1;
				desc.AddressU = D3D11_TEXTURE_ADDRESS_MODE(stage.mAddressU);
				desc.AddressV = D3D11_TEXTURE_ADDRESS_MODE(stage.mAddressV);
				desc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
				desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
				desc.MaxLOD = levels ? D3D11_FLOAT32_MAX : 0.0f;
				return mDevice->CreateSamplerState(&desc, &object);
			});
	}

	void D3d11Renderer::draw(const DrawState& state, Primitive primitive, const Vertex* vertices, uint32 vertexCount,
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

		const DrawValues values = makeDrawValues(state, mWorld, mView, mProjection, mLighting, mFogMode, mFogColor, mFogStart, mFogEnd);
		if (!bindConstants(values))
			return;
		const UINT vertexOffset = stream(mVertices, D3D11_BIND_VERTEX_BUFFER, vertices, UINT(vertexCount * sizeof(Vertex)));
		const UINT indexOffset = (nullptr != indices) ? stream(mIndices, D3D11_BIND_INDEX_BUFFER, indices, UINT(indexCount * sizeof(uint16))) : 0;
		if (vertexOffset == UINT_MAX || indexOffset == UINT_MAX)
			return;

		ID3D11ShaderResourceView* views[TEXTURE_STAGES];
		ID3D11SamplerState* samplers[TEXTURE_STAGES];
		for (int i = 0; i < TEXTURE_STAGES; ++i)
		{
			const TextureStage& stage = state.mStages[size_t(i)];
			const auto it = mTextures.find(stage.mTexture);
			const Texture& texture = (it != mTextures.end()) ? it->second : mWhite;
			views[i] = texture.mView.Get();
			samplers[i] = sampler(stage, texture.mMipmaps);
		}
		mContext->PSSetShaderResources(0, TEXTURE_STAGES, views);
		mContext->PSSetSamplers(0, TEXTURE_STAGES, samplers);
		mContext->OMSetBlendState(blendState(state), nullptr, 0xffffffffu);
		mContext->OMSetDepthStencilState(depthState(state), 0);
		mContext->RSSetState(rasterizerState(state));
		mContext->IASetPrimitiveTopology(topology(primitive));
		ID3D11Buffer* const buffer = mVertices.mBuffer.Get();
		const UINT stride = sizeof(Vertex);
		mContext->IASetVertexBuffers(0, 1, &buffer, &stride, &vertexOffset);
		if (nullptr != indices)
		{
			mContext->IASetIndexBuffer(mIndices.mBuffer.Get(), DXGI_FORMAT_R16_UINT, indexOffset);
			mContext->DrawIndexed(indexCount, 0, 0);
		}
		else
			mContext->Draw(vertexCount, 0);
	}

	bool D3d11Renderer::bindConstants(const DrawValues& values)
	{
		if (nullptr != mContext1)
		{
			// The ring: 256-byte steps (16 constants of 16 bytes), the draw's block at its offset
			constexpr UINT STEP = 256;
			constexpr UINT SIZE = (UINT(sizeof(DrawValues)) + STEP - 1) / STEP * STEP;
			uint8 padded[SIZE] = {};
			std::memcpy(padded, &values, sizeof(values));
			const UINT offset = stream(mConstantRing, D3D11_BIND_CONSTANT_BUFFER, padded, SIZE, STEP);
			if (offset == UINT_MAX)
				return false;
			ID3D11Buffer* const buffer = mConstantRing.mBuffer.Get();
			const UINT first = offset / 16, count = SIZE / 16;
			mContext1->VSSetConstantBuffers1(0, 1, &buffer, &first, &count);
			mContext1->PSSetConstantBuffers1(0, 1, &buffer, &first, &count);
			return true;
		}
		D3D11_MAPPED_SUBRESOURCE mapped = {};
		if (FAILED(mContext->Map(mConstants.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
			return false;
		std::memcpy(mapped.pData, &values, sizeof(values));
		mContext->Unmap(mConstants.Get(), 0);
		ID3D11Buffer* const buffer = mConstants.Get();
		mContext->VSSetConstantBuffers(0, 1, &buffer);
		mContext->PSSetConstantBuffers(0, 1, &buffer);
		return true;
	}

	void D3d11Renderer::endFrame()
	{
		if (!mInFrame)
			return;
		mInFrame = false;
		mContext->OMSetRenderTargets(0, nullptr, nullptr);		// (read by the backend's presentation next)
		mBackend.setGameTexture(mOutputView.Get(), mWidth, mHeight);
	}

}
