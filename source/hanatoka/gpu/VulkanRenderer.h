/*
*	The 3D renderer on Vulkan (Renderer.h), the vulkan backend's extension: the same design as OpenGlRenderer (Direct3D 8's
*	fixed-function pipeline as one shader pair, shaders/vulkan_renderer.*: their SPIR-V committed in shaders/spirv/),
*	the frame drawn into an image of the game's image size with a depth buffer, which the backend presents
*	(VulkanBackend::setGameTexture).
*
*	Per draw: the render states pick a pipeline (made once per combination: primitive, depth, blend, culling; viewport,
*	scissor and depth bias dynamic; prepared at the start from the keys the last run made, through a VkPipelineCache
*	kept beside them, as D3d12Renderer's), the values go to a uniform buffer at a dynamic offset, the vertices and indices to
*	streamed buffers, the two stages' textures to a descriptor set (one per pair a frame). The streamed buffers and the
*	descriptor pools come in two sets used by alternate frames: the backend's beginRecording waits for the frame two
*	before, so a set is free again when its frame comes round. Textures are freed two frames after destroyTexture.
*
*	The passes: dynamic rendering where the device has it (BackendCaps::mDynamicRendering: the output's layouts moved by
*	barriers around each pass), else (the floor) two render passes, cleared or kept, with a framebuffer.
*
*	Direct3D's conventions: Vulkan's clip space is Direct3D's but for y (negated by the shader), so the winding seen on
*	the screen is the framebuffer's: Direct3D's front faces (clockwise) are Vulkan's clockwise ones; the provoking vertex
*	is the first in both (flat shading).
*/

#pragma once

#include "hanatoka/Hanahanu.h"
#include "hanahanu/platform/gpu/VulkanBackend.h"
#include "hanatoka/gpu/Renderer.h"

#include <string>
#include <unordered_map>
#include <vector>


namespace hanatoka::gpu
{

	class VulkanRenderer : public Renderer
	{
	public:
		explicit VulkanRenderer(platform::gpu::VulkanBackend& backend) : mBackend(backend) {}
		~VulkanRenderer() override						{ destroy(); }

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
		void presentImage() override						{ mBackend.setGameTexture(nullptr); }

	private:
		using Buffer = platform::gpu::VulkanBackend::Buffer;

		struct Image
		{
			VkImage mImage = VK_NULL_HANDLE;
			VmaAllocation mAllocation = nullptr;
			VkImageView mView = VK_NULL_HANDLE;
			uint32 mLevels = 1;
		};

		// A host-visible buffer filled from its start each time its frame comes round; a draw that doesn't fit retires it
		// (freed when the frame comes round again) for one twice the size
		struct Stream
		{
			Buffer mBuffer;
			std::vector<Buffer> mRetired;
			VkDeviceSize mUsed = 0;
		};

		struct FrameResources
		{
			Stream mVertices;
			Stream mIndices;
			Stream mUniforms;
			std::vector<VkDescriptorPool> mPools;
			size_t mPool = 0;								// the one allocated from
			VkBuffer mUniformSetBuffer = VK_NULL_HANDLE;		// the buffer mUniformSet names
			VkDescriptorSet mUniformSet = VK_NULL_HANDLE;
			std::unordered_map<uint64, VkDescriptorSet> mTextureSets;	// by the two stages' (texture, sampler)
		};

		bool createImage(Image& image, int width, int height, uint32 levels, VkFormat format, VkImageUsageFlags usage,
			VkImageAspectFlags aspect);
		void destroyImage(Image& image);
		bool createOutput(int width, int height);
		void destroyOutput();
		bool beginPass(bool clear);
		void endPass();
		// Copies `size` bytes into the stream at an `alignment` multiple; UINT64_MAX if a larger buffer can't be made
		VkDeviceSize stream(Stream& stream, VkBufferUsageFlags usage, const void* data, VkDeviceSize size, VkDeviceSize alignment);
		VkDescriptorSet allocateSet(VkDescriptorSetLayout layout);
		// Pipelines: the keys the last run made (and the driver's cache) loaded at the start and saved at the end
		void preparePipelines();
		void savePipelines() const;
		static uint64 pipelineKey(const DrawState& state, Primitive primitive);
		VkPipeline pipeline(const DrawState& state, Primitive primitive);
		VkPipeline makePipeline(uint64 key, bool midFrame);
		VkSampler sampler(const TextureStage& stage, bool mipmaps);
		VkDescriptorSet textureSet(const DrawState& state);

	private:
		platform::gpu::VulkanBackend& mBackend;
		bool mCreated = false;
		bool mDynamicRendering = false;					// else the render passes (the floor)
		VkFormat mDepthFormat = VK_FORMAT_UNDEFINED;
		VkDeviceSize mUniformAlignment = 256;
		VkRenderPass mClearPass = VK_NULL_HANDLE;			// the frame's start: both attachments cleared (the floor)
		VkRenderPass mLoadPass = VK_NULL_HANDLE;			// after a texture upload in the frame: both kept (the floor)
		VkDescriptorSetLayout mUniformLayout = VK_NULL_HANDLE;
		VkDescriptorSetLayout mTextureLayout = VK_NULL_HANDLE;
		VkPipelineLayout mPipelineLayout = VK_NULL_HANDLE;
		VkShaderModule mVertexShader = VK_NULL_HANDLE;
		VkShaderModule mFragmentShader = VK_NULL_HANDLE;
		std::unordered_map<uint64, VkPipeline> mPipelines;
		VkPipelineCache mPipelineCache = VK_NULL_HANDLE;
		bool mCacheLoaded = false;							// the saved cache matched this device
		bool mPipelinesAdded = false;						// made after the start (by prepare or a draw): saved at the end
		std::unordered_map<uint32, VkSampler> mSamplers;

		platform::gpu::VulkanBackend::Texture mOutput;		// presented
		Image mDepth;
		VkFramebuffer mFramebuffer = VK_NULL_HANDLE;
		int mWidth = 0;
		int mHeight = 0;

		std::unordered_map<TextureId, Image> mTextures;
		TextureId mNextTexture = 1;
		Image mWhite;										// stages without a texture read it
		std::vector<std::pair<uint64, Image>> mDeadTextures;	// with the frame they were let go in

		FrameResources mFrames[2];
		uint64 mFrame = 0;									// counted by beginFrame
		VkCommandBuffer mCommands = VK_NULL_HANDLE;
		bool mInFrame = false;
		bool mInPass = false;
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
