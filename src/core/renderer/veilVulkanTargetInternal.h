#ifndef VEIL_VULKAN_TARGET_INTERNAL_H
#define VEIL_VULKAN_TARGET_INTERNAL_H

#include "renderer/veilVulkanInternal.h"

typedef struct
{
	Window window;
	Visual *visual;
	int depth;
	int width;
	int height;
	VkSurfaceKHR surface;
	VkSwapchainKHR swapchain;
	VkFormat format;
	VkColorSpaceKHR colorSpace;
	VkExtent2D extent;
	VkImage images[VK_MAX_SWAP_IMAGES];
	VkImageView views[VK_MAX_SWAP_IMAGES];
	VkFramebuffer framebuffers[VK_MAX_SWAP_IMAGES];
	uint32_t imageCount;
	bool swapchainDirty;
	VkBuffer instBuffer;
	VkDeviceMemory instMemory;
	int instCapacity;
	VeilGpuQuad *instMapped;
	VkCommandBuffer cmdBuf;
	VkSemaphore imageAvailableSem;
	VkSemaphore renderFinishedSem;
	VkFence inFlightFence;
	bool hasSubmitted;
} VulkanTarget;

void veilVulkanTargetWaitIdle(VeilVulkanContext *ctx, VulkanTarget *t);
void veilVulkanTargetDestroySwapchainViews(VeilVulkanContext *ctx, VulkanTarget *t);
void veilVulkanTargetDestroyInstanceBuffer(VeilVulkanContext *ctx, VulkanTarget *t);
bool veilVulkanTargetEnsureInstanceBuffer(VeilVulkanContext *ctx, VulkanTarget *t, int needed);
bool veilVulkanTargetRebuildSwapchain(VeilVulkanContext *ctx, VulkanTarget *t, bool forceRebuild);

#endif
