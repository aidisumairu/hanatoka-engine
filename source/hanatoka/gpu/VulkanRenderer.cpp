/*
*	The 3D renderer on Vulkan (see VulkanRenderer.h).
*/

#include "hanatoka/gpu/VulkanRenderer.h"
#include "hanahanu/core/Log.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>


namespace hanatoka::gpu
{

	using namespace platform::gpu;

	namespace
	{
		#include "hanatoka/gpu/shaders/spirv/vulkan_renderer.vert.h"
		#include "hanatoka/gpu/shaders/spirv/vulkan_renderer.frag.h"

		constexpr VkFormat OUTPUT_FORMAT = VK_FORMAT_R8G8B8A8_UNORM;
		constexpr VkFormat TEXTURE_FORMAT = VK_FORMAT_B8G8R8A8_UNORM;	// 0xAARRGGBB on little-endian machines
		constexpr uint32 SETS_PER_POOL = 512;
		constexpr VkDeviceSize FIRST_VERTICES = 8 << 20;
		constexpr VkDeviceSize FIRST_INDICES = 2 << 20;
		constexpr VkDeviceSize FIRST_UNIFORMS = 2 << 20;
		constexpr const char* PIPELINE_FILE = "vulkan_pipelines.txt";
		constexpr const char* PIPELINE_HEADER = "hanatoka vulkan pipeline keys 1";	// (the key's layout: pipelineKey)
		constexpr const char* CACHE_FILE = "vulkan_pipeline_cache.bin";

		double millisecondsSince(std::chrono::steady_clock::time_point start)
		{
			return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
		}

		VkBlendFactor vkBlend(Blend blend)
		{
			switch (blend)
			{
			case Blend::Zero:			return VK_BLEND_FACTOR_ZERO;
			case Blend::One:			return VK_BLEND_FACTOR_ONE;
			case Blend::SrcColor:		return VK_BLEND_FACTOR_SRC_COLOR;
			case Blend::InvSrcColor:	return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
			case Blend::SrcAlpha:		return VK_BLEND_FACTOR_SRC_ALPHA;
			case Blend::InvSrcAlpha:	return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
			case Blend::DestAlpha:		return VK_BLEND_FACTOR_DST_ALPHA;
			case Blend::InvDestAlpha:	return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
			case Blend::DestColor:		return VK_BLEND_FACTOR_DST_COLOR;
			case Blend::InvDestColor:	return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
			case Blend::SrcAlphaSat:	return VK_BLEND_FACTOR_SRC_ALPHA_SATURATE;
			}
			return VK_BLEND_FACTOR_ONE;
		}

		VkBlendOp vkBlendOp(BlendOp op)
		{
			switch (op)
			{
			case BlendOp::Add:			return VK_BLEND_OP_ADD;
			case BlendOp::Subtract:		return VK_BLEND_OP_SUBTRACT;
			case BlendOp::RevSubtract:	return VK_BLEND_OP_REVERSE_SUBTRACT;
			case BlendOp::Min:			return VK_BLEND_OP_MIN;
			case BlendOp::Max:			return VK_BLEND_OP_MAX;
			}
			return VK_BLEND_OP_ADD;
		}

		VkPrimitiveTopology vkTopology(Primitive primitive)
		{
			switch (primitive)
			{
			case Primitive::PointList:		return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
			case Primitive::LineList:		return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
			case Primitive::LineStrip:		return VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;
			case Primitive::TriangleList:	return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
			case Primitive::TriangleStrip:	return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
			case Primitive::TriangleFan:	return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN;
			}
			return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		}

		VkSamplerAddressMode vkAddress(Address address)
		{
			return (address == Address::Clamp) ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE
				: (address == Address::Mirror) ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT : VK_SAMPLER_ADDRESS_MODE_REPEAT;
		}
	}

	bool VulkanRenderer::create(std::string* outError)
	{
		VulkanFunctions& vk = mBackend.getVk();
		const VkDevice device = mBackend.getDevice();
		VkPhysicalDeviceProperties properties;
		vk.vkGetPhysicalDeviceProperties(mBackend.getPhysicalDevice(), &properties);
		mUniformAlignment = std::max<VkDeviceSize>(properties.limits.minUniformBufferOffsetAlignment, 16);
		for (const VkFormat format : { VK_FORMAT_D32_SFLOAT, VK_FORMAT_X8_D24_UNORM_PACK32, VK_FORMAT_D16_UNORM })
		{
			VkFormatProperties support;
			vk.vkGetPhysicalDeviceFormatProperties(mBackend.getPhysicalDevice(), format, &support);
			if (support.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)
			{
				mDepthFormat = format;
				break;
			}
		}

		if (VK_FORMAT_UNDEFINED == mDepthFormat)
		{
			*outError = "no depth format";
			destroy();
			return false;
		}
		mDynamicRendering = mBackend.getCaps().mDynamicRendering;

		// The floor's passes: the output (read by the present pass afterwards) and the depth buffer, cleared or kept
		for (const bool clear : { true, false })
		{
			if (mDynamicRendering)
				break;
			VkAttachmentDescription attachments[2] = {};
			attachments[0].format = OUTPUT_FORMAT;
			attachments[1].format = mDepthFormat;
			for (VkAttachmentDescription& attachment : attachments)
			{
				attachment.samples = VK_SAMPLE_COUNT_1_BIT;
				attachment.loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
				attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
				attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
				attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			}
			attachments[0].initialLayout = clear ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			attachments[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			attachments[1].initialLayout = clear ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
			attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
			const VkAttachmentReference color { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
			const VkAttachmentReference depth { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
			VkSubpassDescription subpass {};
			subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
			subpass.colorAttachmentCount = 1;
			subpass.pColorAttachments = &color;
			subpass.pDepthStencilAttachment = &depth;
			VkSubpassDependency dependencies[2] = {};
			dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;		// after the earlier reads and writes of the images
			dependencies[0].dstSubpass = 0;
			dependencies[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT
				| VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			dependencies[0].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT
				| VK_ACCESS_TRANSFER_WRITE_BIT;
			dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT
				| VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_VERTEX_INPUT_BIT;
			dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT
				| VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT
				| VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT | VK_ACCESS_UNIFORM_READ_BIT;
			dependencies[1].srcSubpass = 0;							// before the reads of the new picture
			dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
			dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
			dependencies[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
			dependencies[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;
			VkRenderPassCreateInfo passInfo { VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO };
			passInfo.attachmentCount = 2;
			passInfo.pAttachments = attachments;
			passInfo.subpassCount = 1;
			passInfo.pSubpasses = &subpass;
			passInfo.dependencyCount = 2;
			passInfo.pDependencies = dependencies;
			if (vk.vkCreateRenderPass(device, &passInfo, nullptr, clear ? &mClearPass : &mLoadPass) != VK_SUCCESS)
			{
				*outError = "can't create the renderer's render passes";
				destroy();
				return false;
			}
		}

		// The layouts: set 0 the draw's values (a dynamic offset), set 1 the two stages' textures
		const VkDescriptorSetLayoutBinding uniformBinding { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1,
			VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr };
		const VkDescriptorSetLayoutBinding textureBindings[2] = {
			{ 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr },
			{ 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr } };
		VkDescriptorSetLayoutCreateInfo setInfo { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
		setInfo.bindingCount = 1;
		setInfo.pBindings = &uniformBinding;
		const bool uniformLayout = vk.vkCreateDescriptorSetLayout(device, &setInfo, nullptr, &mUniformLayout) == VK_SUCCESS;
		setInfo.bindingCount = 2;
		setInfo.pBindings = textureBindings;
		const bool textureLayout = vk.vkCreateDescriptorSetLayout(device, &setInfo, nullptr, &mTextureLayout) == VK_SUCCESS;
		const VkDescriptorSetLayout layouts[2] = { mUniformLayout, mTextureLayout };
		VkPipelineLayoutCreateInfo layoutInfo { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
		layoutInfo.setLayoutCount = 2;
		layoutInfo.pSetLayouts = layouts;
		if (!uniformLayout || !textureLayout || vk.vkCreatePipelineLayout(device, &layoutInfo, nullptr, &mPipelineLayout) != VK_SUCCESS)
		{
			*outError = "can't create the renderer's layouts";
			destroy();
			return false;
		}
		mVertexShader = mBackend.createShaderModule(SPIRV_VULKAN_RENDERER_VERT, sizeof(SPIRV_VULKAN_RENDERER_VERT));
		mFragmentShader = mBackend.createShaderModule(SPIRV_VULKAN_RENDERER_FRAG, sizeof(SPIRV_VULKAN_RENDERER_FRAG));
		if (VK_NULL_HANDLE == mVertexShader || VK_NULL_HANDLE == mFragmentShader)
		{
			*outError = "can't create the renderer's shaders";
			destroy();
			return false;
		}
		mCreated = true;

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
		preparePipelines();
		return true;
	}

	void VulkanRenderer::destroy()
	{
		const VkDevice device = mBackend.getDevice();
		if (VK_NULL_HANDLE == device)
			return;
		VulkanFunctions& vk = mBackend.getVk();
		vk.vkDeviceWaitIdle(device);
		mBackend.setGameTexture(nullptr);
		destroyOutput();
		for (auto& [id, image] : mTextures)
			destroyImage(image);
		mTextures.clear();
		for (auto& [frame, image] : mDeadTextures)
			destroyImage(image);
		mDeadTextures.clear();
		destroyImage(mWhite);
		for (FrameResources& frame : mFrames)
		{
			for (Stream* s : { &frame.mVertices, &frame.mIndices, &frame.mUniforms })
			{
				mBackend.destroyBuffer(s->mBuffer);
				for (Buffer& buffer : s->mRetired)
					mBackend.destroyBuffer(buffer);
				*s = Stream();
			}
			for (const VkDescriptorPool pool : frame.mPools)
				vk.vkDestroyDescriptorPool(device, pool, nullptr);
			frame = FrameResources();
		}
		savePipelines();
		for (const auto& [key, pipeline] : mPipelines)
			vk.vkDestroyPipeline(device, pipeline, nullptr);
		mPipelines.clear();
		if (VK_NULL_HANDLE != mPipelineCache)
			vk.vkDestroyPipelineCache(device, mPipelineCache, nullptr);
		mPipelineCache = VK_NULL_HANDLE;
		mCacheLoaded = false;
		mPipelinesAdded = false;
		for (const auto& [key, sampler] : mSamplers)
			vk.vkDestroySampler(device, sampler, nullptr);
		mSamplers.clear();
		for (VkShaderModule* module : { &mVertexShader, &mFragmentShader })
		{
			if (VK_NULL_HANDLE != *module)
				vk.vkDestroyShaderModule(device, *module, nullptr);
			*module = VK_NULL_HANDLE;
		}
		if (VK_NULL_HANDLE != mPipelineLayout)
			vk.vkDestroyPipelineLayout(device, mPipelineLayout, nullptr);
		for (VkDescriptorSetLayout* layout : { &mUniformLayout, &mTextureLayout })
		{
			if (VK_NULL_HANDLE != *layout)
				vk.vkDestroyDescriptorSetLayout(device, *layout, nullptr);
			*layout = VK_NULL_HANDLE;
		}
		for (VkRenderPass* pass : { &mClearPass, &mLoadPass })
		{
			if (VK_NULL_HANDLE != *pass)
				vk.vkDestroyRenderPass(device, *pass, nullptr);
			*pass = VK_NULL_HANDLE;
		}
		mPipelineLayout = VK_NULL_HANDLE;
		mInFrame = mInPass = mCreated = false;
	}

	bool VulkanRenderer::createImage(Image& image, int width, int height, uint32 levels, VkFormat format, VkImageUsageFlags usage,
		VkImageAspectFlags aspect)
	{
		VulkanFunctions& vk = mBackend.getVk();
		VkImageCreateInfo info { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
		info.imageType = VK_IMAGE_TYPE_2D;
		info.format = format;
		info.extent = { uint32(width), uint32(height), 1 };
		info.mipLevels = levels;
		info.arrayLayers = 1;
		info.samples = VK_SAMPLE_COUNT_1_BIT;
		info.tiling = VK_IMAGE_TILING_OPTIMAL;
		info.usage = usage;
		info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		VmaAllocationCreateInfo allocation {};
		allocation.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
		if (vmaCreateImage(mBackend.getAllocator(), &info, &allocation, &image.mImage, &image.mAllocation, nullptr) != VK_SUCCESS)
		{
			image = Image();
			return false;
		}
		VkImageViewCreateInfo viewInfo { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
		viewInfo.image = image.mImage;
		viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
		viewInfo.format = format;
		viewInfo.subresourceRange = { aspect, 0, levels, 0, 1 };
		if (vk.vkCreateImageView(mBackend.getDevice(), &viewInfo, nullptr, &image.mView) != VK_SUCCESS)
		{
			destroyImage(image);
			return false;
		}
		image.mLevels = levels;
		return true;
	}

	void VulkanRenderer::destroyImage(Image& image)
	{
		VulkanFunctions& vk = mBackend.getVk();
		const VkDevice device = mBackend.getDevice();
		if (VK_NULL_HANDLE != image.mView)
			vk.vkDestroyImageView(device, image.mView, nullptr);
		if (VK_NULL_HANDLE != image.mImage)
			vmaDestroyImage(mBackend.getAllocator(), image.mImage, image.mAllocation);
		image = Image();
	}

	TextureId VulkanRenderer::createTexture(int width, int height, const uint32* pixels, bool mipmaps)
	{
		if (!mCreated || width <= 0 || height <= 0 || nullptr == pixels || mBackend.isInPresentPass())
			return NO_TEXTURE;
		VulkanFunctions& vk = mBackend.getVk();

		// The levels (made here as OpenGL's glGenerateMipmap would: each halved), staged one after the other
		const std::vector<std::vector<uint32>> levels = makeMipmaps(pixels, width, height, mipmaps);
		Image image;
		if (!createImage(image, width, height, uint32(levels.size()), TEXTURE_FORMAT,
			VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT))
			return NO_TEXTURE;
		VkDeviceSize total = 0;
		for (const std::vector<uint32>& level : levels)
			total += level.size() * 4;
		Buffer staging;
		if (!mBackend.createBuffer(staging, total, VK_BUFFER_USAGE_TRANSFER_SRC_BIT))
		{
			destroyImage(image);
			return NO_TEXTURE;
		}

		// Recorded outside the frame's pass (left and taken up again with what it drew kept), then done at once
		const bool inPass = mInPass;
		if (inPass)
			endPass();
		const VkCommandBuffer commands = mBackend.beginRecording();
		// (synchronization2's barriers: the backend issues them as such or as the legacy call)
		VkImageMemoryBarrier2 barrier { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 };
		barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.image = image.mImage;
		barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, image.mLevels, 0, 1 };
		barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
		barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
		mBackend.pipelineBarrier(commands, &barrier, 1);
		std::vector<VkBufferImageCopy> regions;
		VkDeviceSize offset = 0;
		for (uint32 level = 0, w = uint32(width), h = uint32(height); level < image.mLevels; ++level, w = std::max(w / 2, 1u), h = std::max(h / 2, 1u))
		{
			std::memcpy(staging.mMapped + offset, levels[level].data(), levels[level].size() * 4);
			VkBufferImageCopy region {};
			region.bufferOffset = offset;
			region.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1 };
			region.imageExtent = { w, h, 1 };
			regions.push_back(region);
			offset += levels[level].size() * 4;
		}
		vk.vkCmdCopyBufferToImage(commands, staging.mBuffer, image.mImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, uint32(regions.size()), regions.data());
		barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
		barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
		barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
		barrier.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT;
		mBackend.pipelineBarrier(commands, &barrier, 1);
		mBackend.submitAndWait();
		mBackend.destroyBuffer(staging);
		if (inPass)
			beginPass(false);

		const TextureId id = mNextTexture++;
		mTextures[id] = image;
		countTexture(width, height, mipmaps);
		return id;
	}

	void VulkanRenderer::destroyTexture(TextureId texture)
	{
		const auto it = mTextures.find(texture);
		if (it == mTextures.end())
			return;
		countTextureFreed();
		mDeadTextures.emplace_back(mFrame, it->second);		// draws of this frame and the last may still read it
		mTextures.erase(it);
	}

	bool VulkanRenderer::createOutput(int width, int height)
	{
		VulkanFunctions& vk = mBackend.getVk();
		destroyOutput();
		if (!mBackend.createTexture(mOutput, width, height, OUTPUT_FORMAT, VulkanBackend::Kind::Output)
			|| !createImage(mDepth, width, height, 1, mDepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT))
		{
			destroyOutput();
			return false;
		}
		mWidth = width;
		mHeight = height;
		if (mDynamicRendering)
			return true;
		const VkImageView views[2] = { mOutput.mView, mDepth.mView };
		VkFramebufferCreateInfo info { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
		info.renderPass = mClearPass;
		info.attachmentCount = 2;
		info.pAttachments = views;
		info.width = uint32(width);
		info.height = uint32(height);
		info.layers = 1;
		if (vk.vkCreateFramebuffer(mBackend.getDevice(), &info, nullptr, &mFramebuffer) != VK_SUCCESS)
		{
			destroyOutput();
			return false;
		}
		return true;
	}

	void VulkanRenderer::destroyOutput()
	{
		if (VK_NULL_HANDLE != mFramebuffer)
			mBackend.getVk().vkDestroyFramebuffer(mBackend.getDevice(), mFramebuffer, nullptr);
		mFramebuffer = VK_NULL_HANDLE;
		mBackend.destroyTexture(mOutput);
		destroyImage(mDepth);
		mWidth = mHeight = 0;
	}

	bool VulkanRenderer::beginPass(bool clear)
	{
		VulkanFunctions& vk = mBackend.getVk();
		mCommands = mBackend.beginRecording();
		const VkClearValue clears[2] = { { { { 0.0f, 0.0f, 0.0f, 1.0f } } }, { { { 1.0f, 0 } } } };
		if (mDynamicRendering)
		{
			// The floor's render passes' dependency and layouts as barriers: after the earlier reads (the present pass,
			// copies) and writes of the images; cleared ones from undefined
			VkImageMemoryBarrier2 barriers[2] = { { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 }, { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 } };
			barriers[0].srcStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT
				| VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
			barriers[0].srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
			barriers[0].dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
			barriers[0].dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
			barriers[0].oldLayout = clear ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			barriers[0].newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			barriers[0].image = mOutput.mImage;
			barriers[0].subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
			barriers[1].srcStageMask = VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
			barriers[1].srcAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
			barriers[1].dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
			barriers[1].dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
			barriers[1].oldLayout = clear ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
			barriers[1].newLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
			barriers[1].image = mDepth.mImage;
			barriers[1].subresourceRange = { VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1 };
			for (VkImageMemoryBarrier2& barrier : barriers)
				barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			mBackend.pipelineBarrier(mCommands, barriers, 2);
			VkRenderingAttachmentInfo color { VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
			color.imageView = mOutput.mView;
			color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			color.loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
			color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			color.clearValue = clears[0];
			VkRenderingAttachmentInfo depth = color;
			depth.imageView = mDepth.mView;
			depth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
			depth.clearValue = clears[1];
			VkRenderingInfo rendering { VK_STRUCTURE_TYPE_RENDERING_INFO };
			rendering.renderArea = { { 0, 0 }, { uint32(mWidth), uint32(mHeight) } };
			rendering.layerCount = 1;
			rendering.colorAttachmentCount = 1;
			rendering.pColorAttachments = &color;
			rendering.pDepthAttachment = &depth;
			vk.vkCmdBeginRendering(mCommands, &rendering);
			mInPass = true;
			setViewport(mViewport[0], mViewport[1], mViewport[2], mViewport[3]);
			return true;
		}
		VkRenderPassBeginInfo info { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
		info.renderPass = clear ? mClearPass : mLoadPass;
		info.framebuffer = mFramebuffer;
		info.renderArea = { { 0, 0 }, { uint32(mWidth), uint32(mHeight) } };
		info.clearValueCount = clear ? 2 : 0;
		info.pClearValues = clears;
		vk.vkCmdBeginRenderPass(mCommands, &info, VK_SUBPASS_CONTENTS_INLINE);
		mInPass = true;
		setViewport(mViewport[0], mViewport[1], mViewport[2], mViewport[3]);
		return true;
	}

	void VulkanRenderer::endPass()
	{
		VulkanFunctions& vk = mBackend.getVk();
		if (mDynamicRendering)
		{
			// Before the reads of the new picture (the present pass, readbacks), in the floor's final layout
			vk.vkCmdEndRendering(mCommands);
			VkImageMemoryBarrier2 barrier { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 };
			barrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
			barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
			barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT;
			barrier.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_TRANSFER_READ_BIT;
			barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrier.image = mOutput.mImage;
			barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
			mBackend.pipelineBarrier(mCommands, &barrier, 1);
		}
		else
			vk.vkCmdEndRenderPass(mCommands);
		mOutput.mLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;		// the passes' final layout
		mInPass = false;
	}

	void VulkanRenderer::beginFrame(int width, int height)
	{
		if (!mCreated || width <= 0 || height <= 0 || mInFrame || mBackend.isInPresentPass())
			return;
		beginStatsFrame();
		VulkanFunctions& vk = mBackend.getVk();
		// The frame two before is done once the recording begins (its fence waited): its resources are free again
		mBackend.beginRecording();
		++mFrame;
		std::erase_if(mDeadTextures, [this](std::pair<uint64, Image>& dead)
			{
				if (dead.first + 2 > mFrame)
					return false;
				destroyImage(dead.second);
				return true;
			});
		FrameResources& frame = mFrames[mFrame % 2];
		for (Stream* s : { &frame.mVertices, &frame.mIndices, &frame.mUniforms })
		{
			for (Buffer& buffer : s->mRetired)
				mBackend.destroyBuffer(buffer);
			s->mRetired.clear();
			s->mUsed = 0;
		}
		for (const VkDescriptorPool pool : frame.mPools)
			vk.vkResetDescriptorPool(mBackend.getDevice(), pool, 0);
		frame.mPool = 0;
		frame.mUniformSet = VK_NULL_HANDLE;
		frame.mUniformSetBuffer = VK_NULL_HANDLE;
		frame.mTextureSets.clear();

		if (width != mWidth || height != mHeight)
		{
			// The old output is presented no more, and no frame in flight reads it
			mBackend.setGameTexture(nullptr);
			mBackend.submitAndWait();
			vk.vkDeviceWaitIdle(mBackend.getDevice());
			if (!createOutput(width, height))
				return;
		}
		mInFrame = true;
		mViewport = { 0, 0, width, height };
		beginPass(true);
	}

	void VulkanRenderer::setViewport(int x, int y, int width, int height)
	{
		mViewport = { x, y, width, height };
		if (!mInPass)
			return;
		VulkanFunctions& vk = mBackend.getVk();
		const VkViewport viewport { float(x), float(y), float(width), float(height), 0.0f, 1.0f };
		const VkRect2D scissor { { std::max(x, 0), std::max(y, 0) }, { uint32(std::max(width, 0)), uint32(std::max(height, 0)) } };
		vk.vkCmdSetViewport(mCommands, 0, 1, &viewport);
		vk.vkCmdSetScissor(mCommands, 0, 1, &scissor);
	}

	void VulkanRenderer::clear(bool color, uint32 argb, bool depth)
	{
		if (!mInPass || (!color && !depth))
			return;
		VkClearAttachment attachments[2] = {};
		uint32 count = 0;
		if (color)
		{
			const std::array<float, 4> c = unpackColor(argb);
			attachments[count].aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			attachments[count].colorAttachment = 0;
			attachments[count].clearValue.color = { { c[0], c[1], c[2], c[3] } };
			++count;
		}
		if (depth)
		{
			attachments[count].aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
			attachments[count].clearValue.depthStencil = { 1.0f, 0 };
			++count;
		}
		const int x = std::clamp(mViewport[0], 0, mWidth);
		const int y = std::clamp(mViewport[1], 0, mHeight);
		const int right = std::clamp(mViewport[0] + mViewport[2], x, mWidth);
		const int bottom = std::clamp(mViewport[1] + mViewport[3], y, mHeight);
		if (right == x || bottom == y)
			return;
		const VkClearRect rect { { { x, y }, { uint32(right - x), uint32(bottom - y) } }, 0, 1 };
		mBackend.getVk().vkCmdClearAttachments(mCommands, count, attachments, 1, &rect);
	}

	void VulkanRenderer::setTransform(Transform transform, const Matrix& matrix)
	{
		(transform == Transform::World ? mWorld : transform == Transform::View ? mView : mProjection) = matrix;
	}

	void VulkanRenderer::setLighting(const Lighting& lighting)
	{
		mLighting = lighting;
	}

	void VulkanRenderer::setFog(Fog mode, uint32 argb, float start, float end)
	{
		mFogMode = mode;
		mFogColor = argb;
		mFogStart = start;
		mFogEnd = end;
	}

	VkDeviceSize VulkanRenderer::stream(Stream& stream, VkBufferUsageFlags usage, const void* data, VkDeviceSize size, VkDeviceSize alignment)
	{
		VkDeviceSize offset = (stream.mUsed + alignment - 1) / alignment * alignment;
		if (VK_NULL_HANDLE == stream.mBuffer.mBuffer || offset + size > stream.mBuffer.mSize)
		{
			const VkDeviceSize first = (usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) ? FIRST_VERTICES
				: (usage & VK_BUFFER_USAGE_INDEX_BUFFER_BIT) ? FIRST_INDICES : FIRST_UNIFORMS;
			const VkDeviceSize newSize = std::max({ first, stream.mBuffer.mSize * 2, size * 2 });
			if (VK_NULL_HANDLE != stream.mBuffer.mBuffer)
				stream.mRetired.push_back(stream.mBuffer);		// (read by this frame's draws so far)
			stream.mBuffer = Buffer();
			if (!mBackend.createBuffer(stream.mBuffer, newSize, usage))
				return UINT64_MAX;
			offset = 0;
		}
		std::memcpy(stream.mBuffer.mMapped + offset, data, size_t(size));
		stream.mUsed = offset + size;
		return offset;
	}

	VkDescriptorSet VulkanRenderer::allocateSet(VkDescriptorSetLayout layout)
	{
		VulkanFunctions& vk = mBackend.getVk();
		FrameResources& frame = mFrames[mFrame % 2];
		VkDescriptorSetAllocateInfo info { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
		info.descriptorSetCount = 1;
		info.pSetLayouts = &layout;
		for (;; ++frame.mPool)
		{
			if (frame.mPool == frame.mPools.size())
			{
				const VkDescriptorPoolSize sizes[2] = { { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, SETS_PER_POOL * 2 },
					{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, SETS_PER_POOL } };
				VkDescriptorPoolCreateInfo poolInfo { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
				poolInfo.maxSets = SETS_PER_POOL;
				poolInfo.poolSizeCount = 2;
				poolInfo.pPoolSizes = sizes;
				VkDescriptorPool pool = VK_NULL_HANDLE;
				if (vk.vkCreateDescriptorPool(mBackend.getDevice(), &poolInfo, nullptr, &pool) != VK_SUCCESS)
					return VK_NULL_HANDLE;
				frame.mPools.push_back(pool);
			}
			info.descriptorPool = frame.mPools[frame.mPool];
			VkDescriptorSet set = VK_NULL_HANDLE;
			if (vk.vkAllocateDescriptorSets(mBackend.getDevice(), &info, &set) == VK_SUCCESS)
				return set;
		}
	}

	void VulkanRenderer::preparePipelines()
	{
		const std::filesystem::path& folder = getRendererCacheFolder();
		VulkanFunctions& vk = mBackend.getVk();
		// The driver's cache, used only if its header names this device (VkPipelineCacheHeaderVersionOne)
		std::vector<char> data;
		if (!folder.empty())
		{
			std::ifstream file(folder / CACHE_FILE, std::ios::binary);
			data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
			VkPhysicalDeviceProperties properties {};
			vk.vkGetPhysicalDeviceProperties(mBackend.getPhysicalDevice(), &properties);
			uint32 header[4] = {};
			if (data.size() >= 32)
				std::memcpy(header, data.data(), sizeof(header));
			mCacheLoaded = data.size() >= 32 && header[0] >= 32 && header[1] == VK_PIPELINE_CACHE_HEADER_VERSION_ONE
				&& header[2] == properties.vendorID && header[3] == properties.deviceID
				&& std::memcmp(data.data() + 16, properties.pipelineCacheUUID, VK_UUID_SIZE) == 0;
			if (!mCacheLoaded)
				data.clear();			// (none yet, or another device or driver: made afresh, then saved)
		}
		VkPipelineCacheCreateInfo cacheInfo { VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO };
		cacheInfo.initialDataSize = data.size();
		cacheInfo.pInitialData = data.empty() ? nullptr : data.data();
		if (vk.vkCreatePipelineCache(mBackend.getDevice(), &cacheInfo, nullptr, &mPipelineCache) != VK_SUCCESS)
			mPipelineCache = VK_NULL_HANDLE;	// (pipelines made without one)

		if (folder.empty())
			return;
		std::ifstream file(folder / PIPELINE_FILE);
		std::string line;
		if (!file || !std::getline(file, line) || line != PIPELINE_HEADER)
			return;
		const auto started = std::chrono::steady_clock::now();
		uint32 prepared = 0;
		while (std::getline(file, line))
		{
			const uint64 key = std::strtoull(line.c_str(), nullptr, 16);
			if (key != 0 && !mPipelines.contains(key))
			{
				makePipeline(key, false);
				++prepared;
			}
		}
		HANAHANU_LOG_INFO("vulkan renderer: {} pipelines prepared in {:.1f} ms ({})", prepared, millisecondsSince(started),
			mCacheLoaded ? "the driver's cache loaded" : "no cache for this device");
	}

	void VulkanRenderer::savePipelines() const
	{
		const std::filesystem::path& folder = getRendererCacheFolder();
		if (folder.empty() || (!mPipelinesAdded && mCacheLoaded))
			return;			// (nothing new since the start)
		std::vector<uint64> keys;
		for (const auto& [key, pipeline] : mPipelines)
		{
			if (VK_NULL_HANDLE != pipeline)
				keys.push_back(key);
		}
		std::sort(keys.begin(), keys.end());
		std::ofstream file(folder / PIPELINE_FILE, std::ios::trunc);
		file << PIPELINE_HEADER << '\n';
		for (const uint64 key : keys)
			file << std::hex << key << '\n';
		if (!file)
			HANAHANU_LOG_WARNING("vulkan renderer: can't save {}", (folder / PIPELINE_FILE).string());

		if (VK_NULL_HANDLE == mPipelineCache)
			return;
		VulkanFunctions& vk = mBackend.getVk();
		size_t size = 0;
		std::vector<char> data;
		if (vk.vkGetPipelineCacheData(mBackend.getDevice(), mPipelineCache, &size, nullptr) == VK_SUCCESS)
		{
			data.resize(size);
			if (vk.vkGetPipelineCacheData(mBackend.getDevice(), mPipelineCache, &size, data.data()) != VK_SUCCESS)
				size = 0;
		}
		std::ofstream cache(folder / CACHE_FILE, std::ios::binary | std::ios::trunc);
		cache.write(data.data(), std::streamsize(size));
		if (!cache)
			HANAHANU_LOG_WARNING("vulkan renderer: can't save {}", (folder / CACHE_FILE).string());
	}

	uint64 VulkanRenderer::pipelineKey(const DrawState& state, Primitive primitive)
	{
		// The states a pipeline fixes; makePipeline reads them back
		const bool blend = state.mBlend;
		return uint64(primitive) | (uint64(state.mDepthTest) << 3) | (uint64(state.mDepthWrite) << 4)
			| (uint64(state.mDepthFunc) << 5) | (uint64(blend) << 9) | (blend ? (uint64(state.mSrcBlend) << 10) | (uint64(state.mDestBlend) << 14)
			| (uint64(state.mBlendOp) << 18) : 0) | (uint64(state.mCull) << 21);
	}

	VkPipeline VulkanRenderer::pipeline(const DrawState& state, Primitive primitive)
	{
		const uint64 key = pipelineKey(state, primitive);
		const auto it = mPipelines.find(key);
		if (it != mPipelines.end())
			return it->second;
		// Not prepared at the start (a combination no earlier run used): made now and reported
		const auto started = std::chrono::steady_clock::now();
		const VkPipeline made = makePipeline(key, mInFrame);
		mPipelinesAdded = true;
		HANAHANU_LOG_INFO("vulkan renderer: pipeline 0x{:x} not prepared, made {}in {:.3f} ms (prepared from the next start)",
			key, mInFrame ? "mid-frame " : "", millisecondsSince(started));
		return made;
	}

	void VulkanRenderer::prepare(const DrawState& state, Primitive primitive)
	{
		const uint64 key = pipelineKey(state, primitive);
		if (mPipelines.contains(key))
			return;
		makePipeline(key, false);
		mPipelinesAdded = true;
	}

	VkPipeline VulkanRenderer::makePipeline(uint64 key, bool midFrame)
	{
		const auto field = [key](int shift, int bits) { return uint32((key >> shift) & ((uint64(1) << bits) - 1)); };
		const Primitive primitive = Primitive(field(0, 3));
		const bool blend = field(9, 1) != 0;
		const Cull cull = Cull(field(21, 2));

		const VkPipelineShaderStageCreateInfo stages[2] = {
			{ VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, mVertexShader, "main", nullptr },
			{ VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, mFragmentShader, "main", nullptr } };
		const VkVertexInputBindingDescription binding { 0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX };
		const VkVertexInputAttributeDescription attributes[5] = {
			{ 0, 0, VK_FORMAT_R32G32B32_SFLOAT, uint32(offsetof(Vertex, mPosition)) },
			{ 1, 0, VK_FORMAT_R32G32B32_SFLOAT, uint32(offsetof(Vertex, mNormal)) },
			{ 2, 0, VK_FORMAT_B8G8R8A8_UNORM, uint32(offsetof(Vertex, mColor)) },
			{ 3, 0, VK_FORMAT_R32G32_SFLOAT, uint32(offsetof(Vertex, mTexCoords0)) },
			{ 4, 0, VK_FORMAT_R32G32_SFLOAT, uint32(offsetof(Vertex, mTexCoords1)) } };
		VkPipelineVertexInputStateCreateInfo vertexInput { VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
		vertexInput.vertexBindingDescriptionCount = 1;
		vertexInput.pVertexBindingDescriptions = &binding;
		vertexInput.vertexAttributeDescriptionCount = 5;
		vertexInput.pVertexAttributeDescriptions = attributes;
		VkPipelineInputAssemblyStateCreateInfo assembly { VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
		assembly.topology = vkTopology(primitive);
		VkPipelineViewportStateCreateInfo viewport { VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
		viewport.viewportCount = 1;
		viewport.scissorCount = 1;
		VkPipelineRasterizationStateCreateInfo raster { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
		raster.polygonMode = VK_POLYGON_MODE_FILL;
		// Direct3D culls by the winding seen on the screen: counter-clockwise ones are its back faces (see the header)
		raster.cullMode = (cull == Cull::None) ? VK_CULL_MODE_NONE
			: (cull == Cull::CounterClockwise) ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_FRONT_BIT;
		raster.frontFace = VK_FRONT_FACE_CLOCKWISE;
		raster.depthBiasEnable = VK_TRUE;					// (0 without a bias: vkCmdSetDepthBias per draw)
		raster.lineWidth = 1.0f;
		VkPipelineMultisampleStateCreateInfo multisample { VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
		multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
		VkPipelineDepthStencilStateCreateInfo depth { VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
		depth.depthTestEnable = field(3, 1) ? VK_TRUE : VK_FALSE;
		depth.depthWriteEnable = field(4, 1) ? VK_TRUE : VK_FALSE;
		depth.depthCompareOp = VkCompareOp(field(5, 4) - 1);		// Direct3D's Never … Always are 1 … 8
		VkPipelineColorBlendAttachmentState attachment {};
		attachment.blendEnable = blend ? VK_TRUE : VK_FALSE;
		attachment.srcColorBlendFactor = attachment.srcAlphaBlendFactor = blend ? vkBlend(Blend(field(10, 4))) : VK_BLEND_FACTOR_ONE;
		attachment.dstColorBlendFactor = attachment.dstAlphaBlendFactor = blend ? vkBlend(Blend(field(14, 4))) : VK_BLEND_FACTOR_ZERO;
		attachment.colorBlendOp = attachment.alphaBlendOp = blend ? vkBlendOp(BlendOp(field(18, 3))) : VK_BLEND_OP_ADD;
		attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
		VkPipelineColorBlendStateCreateInfo colorBlend { VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
		colorBlend.attachmentCount = 1;
		colorBlend.pAttachments = &attachment;
		const VkDynamicState dynamicStates[3] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS };
		VkPipelineDynamicStateCreateInfo dynamic { VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
		dynamic.dynamicStateCount = 3;
		dynamic.pDynamicStates = dynamicStates;
		VkGraphicsPipelineCreateInfo info { VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
		info.stageCount = 2;
		info.pStages = stages;
		info.pVertexInputState = &vertexInput;
		info.pInputAssemblyState = &assembly;
		info.pViewportState = &viewport;
		info.pRasterizationState = &raster;
		info.pMultisampleState = &multisample;
		info.pDepthStencilState = &depth;
		info.pColorBlendState = &colorBlend;
		info.pDynamicState = &dynamic;
		info.layout = mPipelineLayout;
		info.renderPass = mClearPass;						// (compatible with mLoadPass; none with dynamic rendering)
		VkPipelineRenderingCreateInfo rendering { VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO };
		rendering.colorAttachmentCount = 1;
		rendering.pColorAttachmentFormats = &OUTPUT_FORMAT;
		rendering.depthAttachmentFormat = mDepthFormat;
		if (mDynamicRendering)
			info.pNext = &rendering;
		VkPipeline pipeline = VK_NULL_HANDLE;
		if (mBackend.getVk().vkCreateGraphicsPipelines(mBackend.getDevice(), mPipelineCache, 1, &info, nullptr, &pipeline) != VK_SUCCESS)
			pipeline = VK_NULL_HANDLE;
		countPipeline(midFrame);
		mPipelines[key] = pipeline;							// (a failure isn't tried again)
		return pipeline;
	}

	VkSampler VulkanRenderer::sampler(const TextureStage& stage, bool mipmaps)
	{
		// As OpenGlRenderer: linear or nearest, mipmaps only when linear (between them by the texture filter)
		const bool levels = mipmaps && stage.mLinear;
		const TextureFilter filter = levels ? mTextureFilter : TextureFilter::Bilinear;
		const uint32 key = uint32(stage.mLinear) | (uint32(levels) << 1) | (uint32(stage.mAddressU) << 2) | (uint32(stage.mAddressV) << 4)
			| (uint32(filter) << 6);
		const auto it = mSamplers.find(key);
		if (it != mSamplers.end())
			return it->second;
		VkSamplerCreateInfo info { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
		info.magFilter = info.minFilter = stage.mLinear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
		info.mipmapMode = (filter != TextureFilter::Bilinear) ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
		info.anisotropyEnable = (filter == TextureFilter::Anisotropic && mBackend.getMaxAnisotropy() > 1.0f) ? VK_TRUE : VK_FALSE;
		info.maxAnisotropy = std::min(mBackend.getMaxAnisotropy(), MAX_ANISOTROPY);
		info.addressModeU = vkAddress(stage.mAddressU);
		info.addressModeV = vkAddress(stage.mAddressV);
		info.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
		info.maxLod = levels ? VK_LOD_CLAMP_NONE : 0.0f;
		VkSampler sampler = VK_NULL_HANDLE;
		mBackend.getVk().vkCreateSampler(mBackend.getDevice(), &info, nullptr, &sampler);
		mSamplers[key] = sampler;
		return sampler;
	}

	VkDescriptorSet VulkanRenderer::textureSet(const DrawState& state)
	{
		// One set per pair of (texture, sampler) a frame. shortcut: the key keeps 26 bits of each texture id
		VkDescriptorImageInfo images[2];
		uint64 key = 0;
		for (int i = 0; i < TEXTURE_STAGES; ++i)
		{
			const TextureStage& stage = state.mStages[size_t(i)];
			const auto it = mTextures.find(stage.mTexture);
			const bool used = it != mTextures.end();
			const Image& image = used ? it->second : mWhite;
			const VkSampler s = sampler(stage, image.mLevels > 1);
			images[i] = { s, image.mView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			const uint32 samplerKey = uint32(stage.mLinear) | (uint32(stage.mLinear && image.mLevels > 1) << 1) | (uint32(stage.mAddressU) << 2)
				| (uint32(stage.mAddressV) << 4);
			key |= uint64(((used ? stage.mTexture : 0) & 0x3ffffff) | (samplerKey << 26)) << (i * 32);
		}
		FrameResources& frame = mFrames[mFrame % 2];
		const auto it = frame.mTextureSets.find(key);
		if (it != frame.mTextureSets.end())
			return it->second;
		const VkDescriptorSet set = allocateSet(mTextureLayout);
		if (VK_NULL_HANDLE == set)
			return VK_NULL_HANDLE;
		VkWriteDescriptorSet writes[2];
		for (uint32 i = 0; i < 2; ++i)
		{
			writes[i] = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
			writes[i].dstSet = set;
			writes[i].dstBinding = i;
			writes[i].descriptorCount = 1;
			writes[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			writes[i].pImageInfo = &images[i];
		}
		mBackend.getVk().vkUpdateDescriptorSets(mBackend.getDevice(), 2, writes, 0, nullptr);
		frame.mTextureSets[key] = set;
		return set;
	}

	void VulkanRenderer::draw(const DrawState& state, Primitive primitive, const Vertex* vertices, uint32 vertexCount,
		const uint16* indices, uint32 indexCount)
	{
		if (!mInPass || nullptr == vertices || vertexCount == 0 || (nullptr != indices && indexCount == 0))
			return;
		countDraw(vertexCount, (nullptr != indices) ? indexCount : 0);
		VulkanFunctions& vk = mBackend.getVk();
		FrameResources& frame = mFrames[mFrame % 2];
		const VkPipeline drawPipeline = pipeline(state, primitive);
		const VkDescriptorSet textures = textureSet(state);
		if (VK_NULL_HANDLE == drawPipeline || VK_NULL_HANDLE == textures)
			return;

		// The draw's values (as OpenGlRenderer::applyState sets its uniforms)
		const DrawValues u = makeDrawValues(state, mWorld, mView, mProjection, mLighting, mFogMode, mFogColor, mFogStart, mFogEnd);

		const VkDeviceSize uniformOffset = stream(frame.mUniforms, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, &u, sizeof(u), mUniformAlignment);
		const VkDeviceSize vertexOffset = stream(frame.mVertices, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, vertices, VkDeviceSize(vertexCount) * sizeof(Vertex), 16);
		const VkDeviceSize indexOffset = (nullptr != indices)
			? stream(frame.mIndices, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, indices, VkDeviceSize(indexCount) * sizeof(uint16), 4) : 0;
		if (uniformOffset == UINT64_MAX || vertexOffset == UINT64_MAX || indexOffset == UINT64_MAX)
			return;
		if (frame.mUniformSetBuffer != frame.mUniforms.mBuffer.mBuffer)
		{
			frame.mUniformSet = allocateSet(mUniformLayout);
			if (VK_NULL_HANDLE == frame.mUniformSet)
				return;
			const VkDescriptorBufferInfo bufferInfo { frame.mUniforms.mBuffer.mBuffer, 0, sizeof(DrawValues) };
			VkWriteDescriptorSet write { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
			write.dstSet = frame.mUniformSet;
			write.dstBinding = 0;
			write.descriptorCount = 1;
			write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
			write.pBufferInfo = &bufferInfo;
			vk.vkUpdateDescriptorSets(mBackend.getDevice(), 1, &write, 0, nullptr);
			frame.mUniformSetBuffer = frame.mUniforms.mBuffer.mBuffer;
		}

		vk.vkCmdBindPipeline(mCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, drawPipeline);
		const VkDescriptorSet sets[2] = { frame.mUniformSet, textures };
		const uint32 dynamicOffset = uint32(uniformOffset);
		vk.vkCmdBindDescriptorSets(mCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, mPipelineLayout, 0, 2, sets, 1, &dynamicOffset);
		// shortcut: Direct3D 8's ZBIAS as a constant depth bias (OpenGlRenderer's polygon offset); its depth steps are the driver's
		vk.vkCmdSetDepthBias(mCommands, -float(state.mDepthBias), 0.0f, 0.0f);
		vk.vkCmdBindVertexBuffers(mCommands, 0, 1, &frame.mVertices.mBuffer.mBuffer, &vertexOffset);
		if (nullptr != indices)
		{
			vk.vkCmdBindIndexBuffer(mCommands, frame.mIndices.mBuffer.mBuffer, indexOffset, VK_INDEX_TYPE_UINT16);
			vk.vkCmdDrawIndexed(mCommands, indexCount, 1, 0, 0, 0);
		}
		else
			vk.vkCmdDraw(mCommands, vertexCount, 1, 0, 0);
	}

	void VulkanRenderer::endFrame()
	{
		if (!mInFrame)
			return;
		if (mInPass)
			endPass();
		mInFrame = false;
		mBackend.setGameTexture(&mOutput);		// (a new output image: named in the present sets after this recording ran)
	}

}
