#include "renderer/veilVulkanTargetInternal.h"

#include <string.h>

void veilVulkanTargetWaitIdle(VeilVulkanContext *ctx, VulkanTarget *t)
{
	if (t->hasSubmitted && t->inFlightFence != VK_NULL_HANDLE)
	{
		vkWaitForFences(ctx->device, 1, &t->inFlightFence, VK_TRUE, 2000000000ULL);
		t->hasSubmitted = false;
	}
}

void veilVulkanTargetDestroySwapchainViews(VeilVulkanContext *ctx, VulkanTarget *t)
{
	for (uint32_t i = 0; i < t->imageCount; i++)
	{
		if (t->framebuffers[i] != VK_NULL_HANDLE)
		{
			vkDestroyFramebuffer(ctx->device, t->framebuffers[i], NULL);
			t->framebuffers[i] = VK_NULL_HANDLE;
		}
		if (t->views[i] != VK_NULL_HANDLE)
		{
			vkDestroyImageView(ctx->device, t->views[i], NULL);
			t->views[i] = VK_NULL_HANDLE;
		}
	}
	t->imageCount = 0;
}

void veilVulkanTargetDestroyInstanceBuffer(VeilVulkanContext *ctx, VulkanTarget *t)
{
	if (t->instMapped != NULL)
	{
		vkUnmapMemory(ctx->device, t->instMemory);
		t->instMapped = NULL;
	}
	if (t->instBuffer != VK_NULL_HANDLE)
	{
		vkDestroyBuffer(ctx->device, t->instBuffer, NULL);
		t->instBuffer = VK_NULL_HANDLE;
	}
	if (t->instMemory != VK_NULL_HANDLE)
	{
		vkFreeMemory(ctx->device, t->instMemory, NULL);
		t->instMemory = VK_NULL_HANDLE;
	}
	t->instCapacity = 0;
}

bool veilVulkanTargetEnsureInstanceBuffer(VeilVulkanContext *ctx, VulkanTarget *t, int needed)
{
	int cap = needed > 1024 ? needed : 1024;
	if (t->instBuffer != VK_NULL_HANDLE && cap <= t->instCapacity)
	{
		return true;
	}

	veilVulkanTargetWaitIdle(ctx, t);
	veilVulkanTargetDestroyInstanceBuffer(ctx, t);

	int allocCount = 1024;
	while (allocCount < cap)
	{
		allocCount *= 2;
	}

	VkDeviceSize bytes = (VkDeviceSize)allocCount * sizeof(VeilGpuQuad);
	VkBufferCreateInfo bufInfo;
	memset(&bufInfo, 0, sizeof(bufInfo));
	bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	bufInfo.size = bytes;
	bufInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
	bufInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	if (vkCreateBuffer(ctx->device, &bufInfo, NULL, &t->instBuffer) != VK_SUCCESS)
	{
		return false;
	}

	VkMemoryRequirements req;
	vkGetBufferMemoryRequirements(ctx->device, t->instBuffer, &req);
	uint32_t memIdx = veilVulkanFindMemoryType(ctx->physDevice, req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	if (memIdx == UINT32_MAX)
	{
		veilVulkanTargetDestroyInstanceBuffer(ctx, t);
		return false;
	}

	VkMemoryAllocateInfo allocInfo;
	memset(&allocInfo, 0, sizeof(allocInfo));
	allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocInfo.allocationSize = req.size;
	allocInfo.memoryTypeIndex = memIdx;

	void *ptr = NULL;
	if (vkAllocateMemory(ctx->device, &allocInfo, NULL, &t->instMemory) != VK_SUCCESS ||
		vkBindBufferMemory(ctx->device, t->instBuffer, t->instMemory, 0) != VK_SUCCESS ||
		vkMapMemory(ctx->device, t->instMemory, 0, bytes, 0, &ptr) != VK_SUCCESS)
	{
		veilVulkanTargetDestroyInstanceBuffer(ctx, t);
		return false;
	}

	t->instMapped = (VeilGpuQuad *)ptr;
	t->instCapacity = allocCount;
	return true;
}

static VkCompositeAlphaFlagBitsKHR chooseCompositeAlpha(VkCompositeAlphaFlagsKHR supported, int depth)
{
	if (depth == 32)
	{
		if (supported & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR)
		{
			return VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
		}
		if (supported & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR)
		{
			return VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
		}
	}

	if (supported & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
	{
		return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	}

	return VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
}

static VkPresentModeKHR choosePresentMode(VkPhysicalDevice phys, VkSurfaceKHR surface)
{
	uint32_t count = 0;
	if (vkGetPhysicalDeviceSurfacePresentModesKHR(phys, surface, &count, NULL) != VK_SUCCESS || count == 0)
	{
		return VK_PRESENT_MODE_FIFO_KHR;
	}

	VkPresentModeKHR modes[16];
	if (count > 16)
	{
		count = 16;
	}
	vkGetPhysicalDeviceSurfacePresentModesKHR(phys, surface, &count, modes);
	for (uint32_t i = 0; i < count; i++)
	{
		if (modes[i] == VK_PRESENT_MODE_MAILBOX_KHR)
		{
			return VK_PRESENT_MODE_MAILBOX_KHR;
		}
	}

	return VK_PRESENT_MODE_FIFO_KHR;
}

bool veilVulkanTargetRebuildSwapchain(VeilVulkanContext *ctx, VulkanTarget *t, bool forceRebuild)
{
	veilVulkanTargetWaitIdle(ctx, t);
	XSync(ctx->display, False);

	VkSurfaceCapabilitiesKHR caps;
	if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx->physDevice, t->surface, &caps) != VK_SUCCESS)
	{
		return false;
	}

	VkExtent2D extent = caps.currentExtent;
	if (extent.width == UINT32_MAX || extent.height == UINT32_MAX)
	{
		extent.width = (uint32_t)t->width;
		extent.height = (uint32_t)t->height;
	}
	if (extent.width < caps.minImageExtent.width)
	{
		extent.width = caps.minImageExtent.width;
	}
	if (extent.width > caps.maxImageExtent.width)
	{
		extent.width = caps.maxImageExtent.width;
	}
	if (extent.height < caps.minImageExtent.height)
	{
		extent.height = caps.minImageExtent.height;
	}
	if (extent.height > caps.maxImageExtent.height)
	{
		extent.height = caps.maxImageExtent.height;
	}
	if (extent.width == 0 || extent.height == 0)
	{
		return false;
	}

	if (!forceRebuild && t->swapchain != VK_NULL_HANDLE &&
		extent.width == t->extent.width && extent.height == t->extent.height)
	{
		t->swapchainDirty = false;
		return true;
	}

	uint32_t desiredImages = caps.minImageCount + 1;
	if (caps.maxImageCount > 0 && desiredImages > caps.maxImageCount)
	{
		desiredImages = caps.maxImageCount;
	}
	if (desiredImages > VK_MAX_SWAP_IMAGES)
	{
		desiredImages = VK_MAX_SWAP_IMAGES;
	}

	VkSwapchainKHR oldSwap = t->swapchain;
	VkSwapchainCreateInfoKHR scInfo;
	memset(&scInfo, 0, sizeof(scInfo));
	scInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	scInfo.surface = t->surface;
	scInfo.minImageCount = desiredImages;
	scInfo.imageFormat = t->format;
	scInfo.imageColorSpace = t->colorSpace;
	scInfo.imageExtent = extent;
	scInfo.imageArrayLayers = 1;
	scInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	scInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	scInfo.preTransform = caps.currentTransform;
	scInfo.compositeAlpha = chooseCompositeAlpha(caps.supportedCompositeAlpha, t->depth);
	scInfo.presentMode = choosePresentMode(ctx->physDevice, t->surface);
	scInfo.clipped = VK_TRUE;
	scInfo.oldSwapchain = oldSwap;

	VkSwapchainKHR newSwap = VK_NULL_HANDLE;
	if (vkCreateSwapchainKHR(ctx->device, &scInfo, NULL, &newSwap) != VK_SUCCESS)
	{
		return false;
	}

	if (oldSwap != VK_NULL_HANDLE)
	{
		vkQueueWaitIdle(ctx->queue);
		veilVulkanTargetDestroySwapchainViews(ctx, t);
		vkDestroySwapchainKHR(ctx->device, oldSwap, NULL);
	}

	t->swapchain = newSwap;
	t->extent = extent;
	t->width = (int)extent.width;
	t->height = (int)extent.height;
	t->imageCount = VK_MAX_SWAP_IMAGES;
	if (vkGetSwapchainImagesKHR(ctx->device, t->swapchain, &t->imageCount, t->images) != VK_SUCCESS || t->imageCount == 0)
	{
		return false;
	}

	for (uint32_t i = 0; i < t->imageCount; i++)
	{
		VkImageViewCreateInfo viewInfo;
		memset(&viewInfo, 0, sizeof(viewInfo));
		viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
		viewInfo.image = t->images[i];
		viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
		viewInfo.format = t->format;
		viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		viewInfo.subresourceRange.levelCount = 1;
		viewInfo.subresourceRange.layerCount = 1;
		if (vkCreateImageView(ctx->device, &viewInfo, NULL, &t->views[i]) != VK_SUCCESS)
		{
			return false;
		}

		VkFramebufferCreateInfo fbInfo;
		memset(&fbInfo, 0, sizeof(fbInfo));
		fbInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
		fbInfo.renderPass = ctx->renderPass;
		fbInfo.attachmentCount = 1;
		fbInfo.pAttachments = &t->views[i];
		fbInfo.width = extent.width;
		fbInfo.height = extent.height;
		fbInfo.layers = 1;
		if (vkCreateFramebuffer(ctx->device, &fbInfo, NULL, &t->framebuffers[i]) != VK_SUCCESS)
		{
			return false;
		}
	}

	t->swapchainDirty = false;
	return true;
}
