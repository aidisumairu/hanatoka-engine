/*
*	The Vulkan functions (see VulkanFunctions.h).
*/

#include "hanatoka/platform/gpu/VulkanFunctions.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>


namespace hanatoka::platform::gpu
{

	bool VulkanFunctions::loadGlobal(std::string* outError)
	{
		vkGetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
		if (nullptr == vkGetInstanceProcAddr)
		{
			if (nullptr != outError)
				*outError = std::string("no Vulkan loader: ") + SDL_GetError();
			return false;
		}
		#define HANATOKA_VK_LOAD(name) name = reinterpret_cast<PFN_##name>(vkGetInstanceProcAddr(VK_NULL_HANDLE, #name));
		HANATOKA_VK_GLOBAL_FUNCTIONS(HANATOKA_VK_LOAD)
		#undef HANATOKA_VK_LOAD
		if (nullptr == vkCreateInstance)
		{
			if (nullptr != outError)
				*outError = "missing vkCreateInstance";
			return false;
		}
		return true;
	}

	bool VulkanFunctions::loadInstance(VkInstance instance, std::string* outError)
	{
		bool ok = true;
		#define HANATOKA_VK_LOAD(name) \
			name = reinterpret_cast<PFN_##name>(vkGetInstanceProcAddr(instance, #name)); \
			if (nullptr == name && ok) \
			{ \
				ok = false; \
				if (nullptr != outError) \
					*outError = "missing " #name; \
			}
		HANATOKA_VK_INSTANCE_FUNCTIONS(HANATOKA_VK_LOAD)
		#undef HANATOKA_VK_LOAD
		return ok;
	}

	bool VulkanFunctions::loadDevice(VkDevice device, std::string* outError)
	{
		bool ok = true;
		#define HANATOKA_VK_LOAD(name) \
			name = reinterpret_cast<PFN_##name>(vkGetDeviceProcAddr(device, #name)); \
			if (nullptr == name && ok) \
			{ \
				ok = false; \
				if (nullptr != outError) \
					*outError = "missing " #name; \
			}
		HANATOKA_VK_DEVICE_FUNCTIONS(HANATOKA_VK_LOAD)
		#undef HANATOKA_VK_LOAD
		return ok;
	}

}
