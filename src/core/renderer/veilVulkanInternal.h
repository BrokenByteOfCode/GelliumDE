#ifndef VEIL_VULKAN_INTERNAL_H
#define VEIL_VULKAN_INTERNAL_H

#define VK_USE_PLATFORM_XLIB_KHR
#include "renderer/veilRendererInternal.h"

#include <vulkan/vulkan.h>

#define VK_MAX_DEVICES 16
#define VK_MAX_SWAP_IMAGES 8
#define VK_TEX_CACHE_CAP 64

typedef struct
{
	float rect[4];
	float clip[4];
	float color0[4];
	float color1[4];
	float uv[4];
	float style[4];
} VeilGpuQuad;

typedef struct
{
	uint64_t imageId;
	int width;
	int height;
	uint64_t lastUsed;
	VkImage image;
	VkDeviceMemory memory;
	VkImageView view;
	VkDescriptorSet descSet;
} VkTexCacheSlot;

struct VeilVulkanContext
{
	Display *display;
	int screen;
	VkInstance instance;
	VkPhysicalDevice physDevice;
	VkDevice device;
	uint32_t queueFamily;
	VkQueue queue;
	VkCommandPool commandPool;
	VkSampler linearSampler;
	VkDescriptorSetLayout descSetLayout;
	VkDescriptorPool descPool;
	VkPipelineLayout pipelineLayout;
	VkRenderPass renderPass;
	VkPipeline pipeline;

	VkImage atlasImage;
	VkDeviceMemory atlasMemory;
	VkImageView atlasView;
	VkBuffer atlasStagingBuf;
	VkDeviceMemory atlasStagingMem;
	void *atlasStagingPtr;
	uint64_t uploadedAtlasVersion;

	VkImage dummyImage;
	VkDeviceMemory dummyMemory;
	VkImageView dummyView;
	VkDescriptorSet defaultDescSet;

	VkTexCacheSlot texCache[VK_TEX_CACHE_CAP];
	uint64_t frameCounter;
};

uint32_t veilVulkanFindMemoryType(VkPhysicalDevice phys, uint32_t typeBits, VkMemoryPropertyFlags flags);
bool veilVulkanCreateGpuImage(
	VeilVulkanContext *ctx,
	int width,
	int height,
	VkFormat format,
	VkImage *outImg,
	VkDeviceMemory *outMem,
	VkImageView *outView
);
bool veilVulkanUploadBufferToImage(VeilVulkanContext *ctx, VkBuffer srcBuf, VkImage dstImg, int width, int height);
void veilVulkanUpdateDescSet(VeilVulkanContext *ctx, VkDescriptorSet set, VkImageView imageView);
bool veilVulkanCreatePipelineResources(VeilVulkanContext *ctx);
bool veilVulkanCreateAtlasAndDummy(VeilVulkanContext *ctx);
bool veilVulkanSyncAtlas(VeilVulkanContext *ctx, const VeilFont *font);
VkDescriptorSet veilVulkanResolveImageDescSet(VeilVulkanContext *ctx, const VeilImage *img);

#endif
