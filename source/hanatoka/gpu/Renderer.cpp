#include "hanatoka/gpu/Renderer.h"

#include "hanatoka/gpu/OpenGlRenderer.h"
#include "hanatoka/gpu/VulkanRenderer.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Log.h"


namespace hanatoka::gpu
{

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
