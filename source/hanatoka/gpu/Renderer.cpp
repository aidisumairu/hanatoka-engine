#include "hanatoka/gpu/Renderer.h"

#include "hanatoka/gpu/OpenGlRenderer.h"
#include "hanatoka/Hanahanu.h"
#include "hanahanu/core/Log.h"


namespace hanatoka::gpu
{

	std::unique_ptr<platform::gpu::BackendExtension> createRenderer(platform::gpu::GpuBackend& backend)
	{
		if (backend.getType() != platform::gpu::BackendType::OpenGl)
			return nullptr;
		auto renderer = std::make_unique<OpenGlRenderer>(static_cast<platform::gpu::OpenGlBackend&>(backend));
		std::string error;
		if (!renderer->create(&error))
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
