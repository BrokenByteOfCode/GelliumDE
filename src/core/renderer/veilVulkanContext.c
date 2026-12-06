#include "renderer/veilVulkanInternal.h"

#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static VeilGpuKind mapVulkanDeviceType(VkPhysicalDeviceType type)
{
	switch (type)
	{
		case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
			return VEIL_GPU_DISCRETE;
		case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
			return VEIL_GPU_INTEGRATED;
		case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
			return VEIL_GPU_VIRTUAL;
		case VK_PHYSICAL_DEVICE_TYPE_CPU:
			return VEIL_GPU_CPU;
		default:
			return VEIL_GPU_OTHER;
	}
}

uint32_t veilVulkanFindMemoryType(VkPhysicalDevice phys, uint32_t typeBits, VkMemoryPropertyFlags flags)
{
	VkPhysicalDeviceMemoryProperties memProps;
	vkGetPhysicalDeviceMemoryProperties(phys, &memProps);
	for (uint32_t i = 0; i < memProps.memoryTypeCount; i++)
	{
		if ((typeBits & (1u << i)) != 0 && (memProps.memoryTypes[i].propertyFlags & flags) == flags)
		{
			return i;
		}
	}

	return UINT32_MAX;
}

static bool deviceSupportsSwapchain(VkPhysicalDevice dev)
{
	uint32_t extCount = 0;
	if (vkEnumerateDeviceExtensionProperties(dev, NULL, &extCount, NULL) != VK_SUCCESS || extCount == 0)
	{
		return false;
	}

	VkExtensionProperties *exts = calloc(extCount, sizeof(VkExtensionProperties));
	if (exts == NULL)
	{
		return false;
	}

	bool found = false;
	if (vkEnumerateDeviceExtensionProperties(dev, NULL, &extCount, exts) == VK_SUCCESS)
	{
		for (uint32_t i = 0; i < extCount; i++)
		{
			if (strcmp(exts[i].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0)
			{
				found = true;
				break;
			}
		}
	}

	free(exts);
	return found;
}

static bool findGraphicsPresentQueue(VkPhysicalDevice dev, Display *dpy, VisualID visualId, uint32_t *outFamily)
{
	uint32_t qCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(dev, &qCount, NULL);
	if (qCount == 0)
	{
		return false;
	}

	VkQueueFamilyProperties *props = calloc(qCount, sizeof(VkQueueFamilyProperties));
	if (props == NULL)
	{
		return false;
	}

	vkGetPhysicalDeviceQueueFamilyProperties(dev, &qCount, props);
	bool found = false;
	for (uint32_t i = 0; i < qCount; i++)
	{
		if ((props[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0)
		{
			continue;
		}

		if (vkGetPhysicalDeviceXlibPresentationSupportKHR(dev, i, dpy, visualId) == VK_TRUE)
		{
			*outFamily = i;
			found = true;
			break;
		}
	}

	free(props);
	return found;
}

bool veilVulkanSyncAtlas(VeilVulkanContext *ctx, const VeilFont *font)
{
	if (ctx == NULL || font == NULL)
	{
		return false;
	}

	int size = 0;
	uint64_t ver = 0;
	const uint8_t *data = veilFontAtlasData(font, &size, &ver);
	if (data == NULL || ver == ctx->uploadedAtlasVersion)
	{
		return true;
	}

	memcpy(ctx->atlasStagingPtr, data, (size_t)size * (size_t)size);
	if (veilVulkanUploadBufferToImage(ctx, ctx->atlasStagingBuf, ctx->atlasImage, size, size))
	{
		ctx->uploadedAtlasVersion = ver;
		return true;
	}

	return false;
}

static void destroyTexSlot(VeilVulkanContext *ctx, VkTexCacheSlot *slot)
{
	if (slot->view != VK_NULL_HANDLE)
	{
		vkDestroyImageView(ctx->device, slot->view, NULL);
		slot->view = VK_NULL_HANDLE;
	}
	if (slot->image != VK_NULL_HANDLE)
	{
		vkDestroyImage(ctx->device, slot->image, NULL);
		slot->image = VK_NULL_HANDLE;
	}
	if (slot->memory != VK_NULL_HANDLE)
	{
		vkFreeMemory(ctx->device, slot->memory, NULL);
		slot->memory = VK_NULL_HANDLE;
	}
	slot->imageId = 0;
	slot->width = 0;
	slot->height = 0;
}

VkDescriptorSet veilVulkanResolveImageDescSet(VeilVulkanContext *ctx, const VeilImage *img)
{
	if (ctx == NULL || img == NULL || img->pixels == NULL || img->width <= 0 || img->height <= 0)
	{
		return ctx != NULL ? ctx->defaultDescSet : VK_NULL_HANDLE;
	}

	int freeIdx = -1;
	int oldestIdx = 0;
	uint64_t oldestFrame = UINT64_MAX;

	for (int i = 0; i < VK_TEX_CACHE_CAP; i++)
	{
		VkTexCacheSlot *s = &ctx->texCache[i];
		if (s->imageId == img->id && s->width == img->width && s->height == img->height && s->view != VK_NULL_HANDLE)
		{
			s->lastUsed = ctx->frameCounter;
			return s->descSet;
		}
		if (s->imageId == 0 && freeIdx < 0)
		{
			freeIdx = i;
		}
		if (s->lastUsed < oldestFrame)
		{
			oldestFrame = s->lastUsed;
			oldestIdx = i;
		}
	}

	int slotIdx = freeIdx >= 0 ? freeIdx : oldestIdx;
	VkTexCacheSlot *slot = &ctx->texCache[slotIdx];
	if (slot->view != VK_NULL_HANDLE)
	{
		vkQueueWaitIdle(ctx->queue);
		destroyTexSlot(ctx, slot);
	}

	VkDeviceSize bytes = (VkDeviceSize)img->width * (VkDeviceSize)img->height * 4;
	VkBuffer tmpBuf = VK_NULL_HANDLE;
	VkDeviceMemory tmpMem = VK_NULL_HANDLE;

	VkBufferCreateInfo bufInfo;
	memset(&bufInfo, 0, sizeof(bufInfo));
	bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	bufInfo.size = bytes;
	bufInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
	bufInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	if (vkCreateBuffer(ctx->device, &bufInfo, NULL, &tmpBuf) != VK_SUCCESS)
	{
		return ctx->defaultDescSet;
	}

	VkMemoryRequirements req;
	vkGetBufferMemoryRequirements(ctx->device, tmpBuf, &req);
	uint32_t memIdx = veilVulkanFindMemoryType(ctx->physDevice, req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	if (memIdx == UINT32_MAX)
	{
		vkDestroyBuffer(ctx->device, tmpBuf, NULL);
		return ctx->defaultDescSet;
	}

	VkMemoryAllocateInfo allocInfo;
	memset(&allocInfo, 0, sizeof(allocInfo));
	allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocInfo.allocationSize = req.size;
	allocInfo.memoryTypeIndex = memIdx;

	void *mapped = NULL;
	if (vkAllocateMemory(ctx->device, &allocInfo, NULL, &tmpMem) != VK_SUCCESS ||
		vkBindBufferMemory(ctx->device, tmpBuf, tmpMem, 0) != VK_SUCCESS ||
		vkMapMemory(ctx->device, tmpMem, 0, bytes, 0, &mapped) != VK_SUCCESS)
	{
		if (tmpMem != VK_NULL_HANDLE)
		{
			vkFreeMemory(ctx->device, tmpMem, NULL);
		}
		vkDestroyBuffer(ctx->device, tmpBuf, NULL);
		return ctx->defaultDescSet;
	}

	memcpy(mapped, img->pixels, (size_t)bytes);
	vkUnmapMemory(ctx->device, tmpMem);

	if (!veilVulkanCreateGpuImage(ctx, img->width, img->height, VK_FORMAT_B8G8R8A8_UNORM, &slot->image, &slot->memory, &slot->view) ||
		!veilVulkanUploadBufferToImage(ctx, tmpBuf, slot->image, img->width, img->height))
	{
		destroyTexSlot(ctx, slot);
		vkFreeMemory(ctx->device, tmpMem, NULL);
		vkDestroyBuffer(ctx->device, tmpBuf, NULL);
		return ctx->defaultDescSet;
	}

	vkFreeMemory(ctx->device, tmpMem, NULL);
	vkDestroyBuffer(ctx->device, tmpBuf, NULL);

	if (slot->descSet == VK_NULL_HANDLE)
	{
		VkDescriptorSetAllocateInfo dsAlloc;
		memset(&dsAlloc, 0, sizeof(dsAlloc));
		dsAlloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
		dsAlloc.descriptorPool = ctx->descPool;
		dsAlloc.descriptorSetCount = 1;
		dsAlloc.pSetLayouts = &ctx->descSetLayout;
		if (vkAllocateDescriptorSets(ctx->device, &dsAlloc, &slot->descSet) != VK_SUCCESS)
		{
			destroyTexSlot(ctx, slot);
			return ctx->defaultDescSet;
		}
	}

	veilVulkanUpdateDescSet(ctx, slot->descSet, slot->view);
	slot->imageId = img->id;
	slot->width = img->width;
	slot->height = img->height;
	slot->lastUsed = ctx->frameCounter;
	return slot->descSet;
}

VeilVulkanContext *veilVulkanContextCreate(Display *display, int screen, char *deviceNameOut, int deviceNameSize)
{
	VkApplicationInfo appInfo;
	memset(&appInfo, 0, sizeof(appInfo));
	appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	appInfo.pApplicationName = "GelliumDE";
	appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.pEngineName = "VeilRenderer";
	appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.apiVersion = VK_API_VERSION_1_1;

	const char *instanceExts[2] = {
		VK_KHR_SURFACE_EXTENSION_NAME,
		VK_KHR_XLIB_SURFACE_EXTENSION_NAME
	};

	VkInstanceCreateInfo instInfo;
	memset(&instInfo, 0, sizeof(instInfo));
	instInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	instInfo.pApplicationInfo = &appInfo;
	instInfo.enabledExtensionCount = 2;
	instInfo.ppEnabledExtensionNames = instanceExts;

	VkInstance instance = VK_NULL_HANDLE;
	if (vkCreateInstance(&instInfo, NULL, &instance) != VK_SUCCESS)
	{
		return NULL;
	}

	uint32_t devCount = 0;
	if (vkEnumeratePhysicalDevices(instance, &devCount, NULL) != VK_SUCCESS || devCount == 0)
	{
		vkDestroyInstance(instance, NULL);
		return NULL;
	}

	if (devCount > VK_MAX_DEVICES)
	{
		devCount = VK_MAX_DEVICES;
	}

	VkPhysicalDevice physDevs[VK_MAX_DEVICES];
	vkEnumeratePhysicalDevices(instance, &devCount, physDevs);

	VisualID defaultVisualId = XVisualIDFromVisual(DefaultVisual(display, screen));
	VeilGpuCandidate candidates[VK_MAX_DEVICES];
	uint32_t queueFamilies[VK_MAX_DEVICES];
	memset(candidates, 0, sizeof(candidates));

	for (uint32_t i = 0; i < devCount; i++)
	{
		VkPhysicalDeviceProperties props;
		vkGetPhysicalDeviceProperties(physDevs[i], &props);
		snprintf(candidates[i].name, sizeof(candidates[i].name), "%s", props.deviceName);
		candidates[i].kind = mapVulkanDeviceType(props.deviceType);

		uint32_t qf = 0;
		bool hasQueue = findGraphicsPresentQueue(physDevs[i], display, defaultVisualId, &qf);
		bool hasSwap = deviceSupportsSwapchain(physDevs[i]);
		candidates[i].supportsGraphics = hasQueue && hasSwap;
		candidates[i].supportsPresent = hasQueue && hasSwap;
		queueFamilies[i] = qf;
	}

	int chosen = veilRendererSelectGpuIndex(candidates, (int)devCount);
	if (chosen < 0)
	{
		vkDestroyInstance(instance, NULL);
		return NULL;
	}

	float queuePriority = 1.0f;
	VkDeviceQueueCreateInfo queueInfo;
	memset(&queueInfo, 0, sizeof(queueInfo));
	queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	queueInfo.queueFamilyIndex = queueFamilies[chosen];
	queueInfo.queueCount = 1;
	queueInfo.pQueuePriorities = &queuePriority;

	const char *devExts[1] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
	VkDeviceCreateInfo devInfo;
	memset(&devInfo, 0, sizeof(devInfo));
	devInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	devInfo.queueCreateInfoCount = 1;
	devInfo.pQueueCreateInfos = &queueInfo;
	devInfo.enabledExtensionCount = 1;
	devInfo.ppEnabledExtensionNames = devExts;

	VkDevice device = VK_NULL_HANDLE;
	if (vkCreateDevice(physDevs[chosen], &devInfo, NULL, &device) != VK_SUCCESS)
	{
		vkDestroyInstance(instance, NULL);
		return NULL;
	}

	VkCommandPoolCreateInfo poolInfo;
	memset(&poolInfo, 0, sizeof(poolInfo));
	poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	poolInfo.queueFamilyIndex = queueFamilies[chosen];

	VkCommandPool pool = VK_NULL_HANDLE;
	if (vkCreateCommandPool(device, &poolInfo, NULL, &pool) != VK_SUCCESS)
	{
		vkDestroyDevice(device, NULL);
		vkDestroyInstance(instance, NULL);
		return NULL;
	}

	VeilVulkanContext *ctx = calloc(1, sizeof(VeilVulkanContext));
	if (ctx == NULL)
	{
		vkDestroyCommandPool(device, pool, NULL);
		vkDestroyDevice(device, NULL);
		vkDestroyInstance(instance, NULL);
		return NULL;
	}

	ctx->display = display;
	ctx->screen = screen;
	ctx->instance = instance;
	ctx->physDevice = physDevs[chosen];
	ctx->device = device;
	ctx->queueFamily = queueFamilies[chosen];
	vkGetDeviceQueue(device, ctx->queueFamily, 0, &ctx->queue);
	ctx->commandPool = pool;

	if (!veilVulkanCreatePipelineResources(ctx) || !veilVulkanCreateAtlasAndDummy(ctx))
	{
		veilVulkanContextDestroy(ctx);
		return NULL;
	}

	if (deviceNameOut != NULL && deviceNameSize > 0)
	{
		snprintf(deviceNameOut, (size_t)deviceNameSize, "%s", candidates[chosen].name);
	}

	return ctx;
}

void veilVulkanContextDestroy(VeilVulkanContext *ctx)
{
	if (ctx == NULL)
	{
		return;
	}

	vkDeviceWaitIdle(ctx->device);

	for (int i = 0; i < VK_TEX_CACHE_CAP; i++)
	{
		destroyTexSlot(ctx, &ctx->texCache[i]);
	}

	if (ctx->dummyView != VK_NULL_HANDLE)
	{
		vkDestroyImageView(ctx->device, ctx->dummyView, NULL);
	}
	if (ctx->dummyImage != VK_NULL_HANDLE)
	{
		vkDestroyImage(ctx->device, ctx->dummyImage, NULL);
	}
	if (ctx->dummyMemory != VK_NULL_HANDLE)
	{
		vkFreeMemory(ctx->device, ctx->dummyMemory, NULL);
	}

	if (ctx->atlasStagingPtr != NULL)
	{
		vkUnmapMemory(ctx->device, ctx->atlasStagingMem);
	}
	if (ctx->atlasStagingBuf != VK_NULL_HANDLE)
	{
		vkDestroyBuffer(ctx->device, ctx->atlasStagingBuf, NULL);
	}
	if (ctx->atlasStagingMem != VK_NULL_HANDLE)
	{
		vkFreeMemory(ctx->device, ctx->atlasStagingMem, NULL);
	}
	if (ctx->atlasView != VK_NULL_HANDLE)
	{
		vkDestroyImageView(ctx->device, ctx->atlasView, NULL);
	}
	if (ctx->atlasImage != VK_NULL_HANDLE)
	{
		vkDestroyImage(ctx->device, ctx->atlasImage, NULL);
	}
	if (ctx->atlasMemory != VK_NULL_HANDLE)
	{
		vkFreeMemory(ctx->device, ctx->atlasMemory, NULL);
	}

	if (ctx->pipeline != VK_NULL_HANDLE)
	{
		vkDestroyPipeline(ctx->device, ctx->pipeline, NULL);
	}
	if (ctx->renderPass != VK_NULL_HANDLE)
	{
		vkDestroyRenderPass(ctx->device, ctx->renderPass, NULL);
	}
	if (ctx->pipelineLayout != VK_NULL_HANDLE)
	{
		vkDestroyPipelineLayout(ctx->device, ctx->pipelineLayout, NULL);
	}
	if (ctx->descPool != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorPool(ctx->device, ctx->descPool, NULL);
	}
	if (ctx->descSetLayout != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorSetLayout(ctx->device, ctx->descSetLayout, NULL);
	}
	if (ctx->linearSampler != VK_NULL_HANDLE)
	{
		vkDestroySampler(ctx->device, ctx->linearSampler, NULL);
	}
	if (ctx->commandPool != VK_NULL_HANDLE)
	{
		vkDestroyCommandPool(ctx->device, ctx->commandPool, NULL);
	}
	if (ctx->device != VK_NULL_HANDLE)
	{
		vkDestroyDevice(ctx->device, NULL);
	}
	if (ctx->instance != VK_NULL_HANDLE)
	{
		vkDestroyInstance(ctx->instance, NULL);
	}

	free(ctx);
}
