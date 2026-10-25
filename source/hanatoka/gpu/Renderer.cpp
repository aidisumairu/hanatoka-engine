#include "hanatoka/gpu/Renderer.h"

#include "hanatoka/gpu/OpenGlRenderer.h"
#include "hanatoka/gpu/VulkanRenderer.h"
#if defined(_WIN32)
#include "hanatoka/gpu/D3d11Renderer.h"
#include "hanatoka/gpu/D3d12Renderer.h"
#endif
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Log.h"

#include <algorithm>


namespace hanatoka::gpu
{

	void Renderer::prepare(const DrawState& state, Primitive primitive)
	{
		const std::array<Vertex, 3> nothing = {};
		draw(state, primitive, nothing.data(), uint32(nothing.size()));
	}

	Matrix multiply(const Matrix& a, const Matrix& b)
	{
		Matrix result = {};
		for (int row = 0; row < 4; ++row)
		{
			for (int column = 0; column < 4; ++column)
			{
				float sum = 0.0f;
				for (int k = 0; k < 4; ++k)
					sum += a[size_t(row * 4 + k)] * b[size_t(k * 4 + column)];
				result[size_t(row * 4 + column)] = sum;
			}
		}
		return result;
	}

	// The upper 3 × 3's inverse transpose, as a 4 × 4 (normals are row vectors times it)
	Matrix normalMatrix(const Matrix& m)
	{
		const auto at = [&m](int row, int column) { return m[size_t(row * 4 + column)]; };
		const float c00 = at(1, 1) * at(2, 2) - at(1, 2) * at(2, 1);
		const float c01 = at(1, 2) * at(2, 0) - at(1, 0) * at(2, 2);
		const float c02 = at(1, 0) * at(2, 1) - at(1, 1) * at(2, 0);
		const float determinant = at(0, 0) * c00 + at(0, 1) * c01 + at(0, 2) * c02;
		if (determinant == 0.0f)
			return IDENTITY_MATRIX;
		const float inverse = 1.0f / determinant;
		// The cofactor matrix over the determinant is the inverse transpose
		Matrix result = IDENTITY_MATRIX;
		result[0] = c00 * inverse;
		result[1] = c01 * inverse;
		result[2] = c02 * inverse;
		result[4] = (at(0, 2) * at(2, 1) - at(0, 1) * at(2, 2)) * inverse;
		result[5] = (at(0, 0) * at(2, 2) - at(0, 2) * at(2, 0)) * inverse;
		result[6] = (at(0, 1) * at(2, 0) - at(0, 0) * at(2, 1)) * inverse;
		result[8] = (at(0, 1) * at(1, 2) - at(0, 2) * at(1, 1)) * inverse;
		result[9] = (at(0, 2) * at(1, 0) - at(0, 0) * at(1, 2)) * inverse;
		result[10] = (at(0, 0) * at(1, 1) - at(0, 1) * at(1, 0)) * inverse;
		return result;
	}

	std::array<float, 4> unpackColor(uint32 argb)
	{
		return { float((argb >> 16) & 0xff) / 255.0f, float((argb >> 8) & 0xff) / 255.0f, float(argb & 0xff) / 255.0f,
			float(argb >> 24) / 255.0f };
	}

	namespace
	{
		// The next mipmap level: each texel the average of up to 2 × 2 (a box filter; a side of 1 stays)
		std::vector<uint32> halve(const std::vector<uint32>& pixels, int width, int height)
		{
			const int w = std::max(width / 2, 1);
			const int h = std::max(height / 2, 1);
			std::vector<uint32> result(size_t(w) * h);
			for (int y = 0; y < h; ++y)
			{
				for (int x = 0; x < w; ++x)
				{
					uint32 sums[4] = {};
					int count = 0;
					for (int dy = 0; dy < 2; ++dy)
					{
						for (int dx = 0; dx < 2; ++dx)
						{
							const int sx = std::min(x * 2 + dx, width - 1);
							const int sy = std::min(y * 2 + dy, height - 1);
							const uint32 texel = pixels[size_t(sy) * width + sx];
							for (int c = 0; c < 4; ++c)
								sums[c] += (texel >> (c * 8)) & 0xff;
							++count;
						}
					}
					uint32 texel = 0;
					for (int c = 0; c < 4; ++c)
						texel |= ((sums[c] + uint32(count / 2)) / uint32(count)) << (c * 8);
					result[size_t(y) * w + x] = texel;
				}
			}
			return result;
		}
	}

	std::vector<std::vector<uint32>> makeMipmaps(const uint32* pixels, int width, int height, bool mipmaps)
	{
		std::vector<std::vector<uint32>> levels;
		levels.emplace_back(pixels, pixels + size_t(width) * height);
		for (int w = width, h = height; mipmaps && (w > 1 || h > 1); w = std::max(w / 2, 1), h = std::max(h / 2, 1))
			levels.push_back(halve(levels.back(), w, h));
		return levels;
	}

	DrawValues makeDrawValues(const DrawState& state, const Matrix& world, const Matrix& view, const Matrix& projection,
		const Lighting& lighting, Fog fogMode, uint32 fogColor, float fogStart, float fogEnd)
	{
		DrawValues u {};
		u.mWorldView = multiply(world, view);
		u.mWorldViewProjection = multiply(u.mWorldView, projection);
		u.mTextureMatrix0 = state.mStages[0].mTransform;
		u.mTextureMatrix1 = state.mStages[1].mTransform;
		if (state.mLighting)
		{
			u.mNormalMatrix = normalMatrix(world);
			const std::array<float, 4> global = unpackColor(lighting.mGlobalAmbient);
			const std::array<float, 3>& d = lighting.mDirection;
			const float on = lighting.mLightOn ? 1.0f : 0.0f;
			u.mLighting = { lighting.mLightOn ? 1 : 2, int32(lighting.mDiffuseSource), int32(lighting.mAmbientSource), int32(lighting.mEmissiveSource) };
			u.mLightDirection = { d[0], d[1], d[2], 0.0f };
			u.mLightDiffuse = lighting.mDiffuse;
			u.mLightAmbient = { lighting.mAmbient[0] * on + global[0], lighting.mAmbient[1] * on + global[1], lighting.mAmbient[2] * on + global[2], 1.0f };
			u.mMaterialDiffuse = lighting.mMaterialDiffuse;
			u.mMaterialAmbient = lighting.mMaterialAmbient;
			u.mMaterialEmissive = lighting.mMaterialEmissive;
		}
		else
			u.mNormalMatrix = IDENTITY_MATRIX;
		const float mode = (state.mFog && fogMode != Fog::None) ? float(uint8(fogMode)) : 0.0f;
		u.mFogParameters = { mode, fogStart, fogEnd, 0.0f };
		u.mFogColor = unpackColor(fogColor);
		u.mTextureFactor = unpackColor(state.mTextureFactor);
		for (int stage = 0; stage < TEXTURE_STAGES; ++stage)
		{
			const TextureStage& s = state.mStages[size_t(stage)];
			u.mStageOps[size_t(stage * 2)] = int32(s.mColorOp);
			u.mStageOps[size_t(stage * 2 + 1)] = int32(s.mAlphaOp);
			u.mStageArgs[stage] = { int32(s.mColorArg1), int32(s.mColorArg2), int32(s.mAlphaArg1), int32(s.mAlphaArg2) };
			u.mStageCoords[size_t(stage * 2)] = int32(s.mTexCoords);
			u.mStageCoords[size_t(stage * 2 + 1)] = s.mTransformed ? 1 : 0;
		}
		u.mPixel = { state.mAlphaTest ? int32(state.mAlphaFunc) : int32(Compare::Always), int32(state.mAlphaRef), state.mFlatShading ? 1 : 0, 0 };
		return u;
	}

	std::vector<uint16> triangleFanToList(const uint16* indices, uint32 count)
	{
		std::vector<uint16> list;
		if (count < 3)
			return list;
		const auto at = [indices](uint32 i) { return (nullptr != indices) ? indices[i] : uint16(i); };
		list.reserve(size_t(count - 2) * 3);
		for (uint32 i = 1; i + 1 < count; ++i)
		{
			list.push_back(at(i));
			list.push_back(at(i + 1));
			list.push_back(at(0));
		}
		return list;
	}

	namespace
	{
		std::filesystem::path gCacheFolder;
	}

	void setRendererCacheFolder(const std::filesystem::path& folder)
	{
		gCacheFolder = folder;
	}

	const std::filesystem::path& getRendererCacheFolder()
	{
		return gCacheFolder;
	}

	std::unique_ptr<platform::gpu::BackendExtension> createRenderer(platform::gpu::GpuBackend& backend)
	{
		std::unique_ptr<Renderer> renderer;
		std::string error;
		bool created = false;
		if (backend.getType() == platform::gpu::BackendType::OpenGl)
		{
			auto opengl = std::make_unique<OpenGlRenderer>(static_cast<platform::gpu::OpenGlBackend&>(backend));
			created = opengl->create(&error);
			renderer = std::move(opengl);
		}
		else if (backend.getType() == platform::gpu::BackendType::Vulkan)
		{
			auto vulkan = std::make_unique<VulkanRenderer>(static_cast<platform::gpu::VulkanBackend&>(backend));
			created = vulkan->create(&error);
			renderer = std::move(vulkan);
		}
#if defined(_WIN32)
		else if (backend.getType() == platform::gpu::BackendType::Direct3D11)
		{
			auto d3d11 = std::make_unique<D3d11Renderer>(static_cast<platform::gpu::D3d11Backend&>(backend));
			created = d3d11->create(&error);
			renderer = std::move(d3d11);
		}
		else if (backend.getType() == platform::gpu::BackendType::Direct3D12)
		{
			auto d3d12 = std::make_unique<D3d12Renderer>(static_cast<platform::gpu::D3d12Backend&>(backend));
			created = d3d12->create(&error);
			renderer = std::move(d3d12);
		}
#endif
		else
			return nullptr;
		if (!created)
		{
			HANAHANU_LOG_WARNING("The 3D renderer can't start: {}", error);
			return nullptr;
		}
		return renderer;
	}

	Renderer* getRenderer(platform::gpu::GpuBackend* backend)
	{
		return (nullptr != backend) ? dynamic_cast<Renderer*>(backend->getExtension()) : nullptr;
	}

}
