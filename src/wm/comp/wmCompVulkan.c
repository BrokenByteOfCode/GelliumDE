#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompVulkanInternal.h"
#include "comp_shaders_spv.h"

#include <X11/Xutil.h>
#include <stdlib.h>
#include <string.h>

static bool hasInstanceExtension(const char *name)
{
	uint32_t count = 0;
	if (vkEnumerateInstanceExtensionProperties(NULL, &count, NULL) != VK_SUCCESS || count == 0)
	{
		return false;
	}
	VkExtensionProperties *list = calloc(count, sizeof(VkExtensionProperties));
	if (list == NULL)
	{
		return false;
	}
	vkEnumerateInstanceExtensionProperties(NULL, &count, list);
	bool found = false;
	for (uint32_t i = 0; i < count; i++)
	{
		if (strcmp(list[i].extensionName, name) == 0)
		{
			found = true;
			break;
		}
	}
	free(list);
	return found;
}

static bool hasDeviceExtension(VkPhysicalDevice phys, const char *name)
{
	uint32_t count = 0;
	if (vkEnumerateDeviceExtensionProperties(phys, NULL, &count, NULL) != VK_SUCCESS || count == 0)
	{
		return false;
	}
	VkExtensionProperties *list = calloc(count, sizeof(VkExtensionProperties));
	if (list == NULL)
	{
		return false;
	}
	vkEnumerateDeviceExtensionProperties(phys, NULL, &count, list);
	bool found = false;
	for (uint32_t i = 0; i < count; i++)
	{
		if (strcmp(list[i].extensionName, name) == 0)
		{
			found = true;
			break;
		}
	}
	free(list);
	return found;
}

static bool pickPhysicalDevice(CompVkContext *ctx)
{
	uint32_t count = 0;
	if (vkEnumeratePhysicalDevices(ctx->instance, &count, NULL) != VK_SUCCESS || count == 0)
	{
		return false;
	}
	if (count > 16)
	{
		count = 16;
	}
	VkPhysicalDevice devs[16];
	vkEnumeratePhysicalDevices(ctx->instance, &count, devs);

	VkPhysicalDevice best = VK_NULL_HANDLE;
	uint32_t bestQueue = UINT32_MAX;
	int bestScore = -1;

	for (uint32_t i = 0; i < count; i++)
	{
		VkPhysicalDeviceProperties props;
		vkGetPhysicalDeviceProperties(devs[i], &props);
		if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU)
		{
			continue;
		}
		if (!hasDeviceExtension(devs[i], VK_KHR_SWAPCHAIN_EXTENSION_NAME))
		{
			continue;
		}

		uint32_t qCount = 0;
		vkGetPhysicalDeviceQueueFamilyProperties(devs[i], &qCount, NULL);
		if (qCount == 0)
		{
			continue;
		}
		if (qCount > 32)
		{
			qCount = 32;
		}
		VkQueueFamilyProperties qProps[32];
		vkGetPhysicalDeviceQueueFamilyProperties(devs[i], &qCount, qProps);

		uint32_t foundQ = UINT32_MAX;
		for (uint32_t q = 0; q < qCount; q++)
		{
			VkBool32 presentOk = VK_FALSE;
			vkGetPhysicalDeviceSurfaceSupportKHR(devs[i], q, ctx->surface, &presentOk);
			if ((qProps[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 && presentOk)
			{
				foundQ = q;
				break;
			}
		}
		if (foundQ == UINT32_MAX)
		{
			continue;
		}

		int score = (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) ? 200
			: ((props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) ? 100 : 10);
		if (score > bestScore)
		{
			bestScore = score;
			best = devs[i];
			bestQueue = foundQ;
		}
	}

	if (best == VK_NULL_HANDLE)
	{
		return false;
	}
	ctx->physDevice = best;
	ctx->queueFamily = bestQueue;
	return true;
}

static void compVkShutdown(WmComp *comp)
{
	if (comp == NULL || comp->backendData == NULL)
	{
		return;
	}
	CompVkContext *ctx = (CompVkContext *)comp->backendData;
	comp->backendData = NULL;

	if (ctx->device != VK_NULL_HANDLE)
	{
		vkDeviceWaitIdle(ctx->device);
	}

	compVkTexShutdownScratch(ctx);
	compVkDestroyOffscreen(ctx, &ctx->scene);
	compVkDestroyOffscreen(ctx, &ctx->blurHalf);
	compVkDestroyOffscreen(ctx, &ctx->blurQuarter);
	compVkDestroyOffscreen(ctx, &ctx->blurEighth);

	if (ctx->pipeWindow != VK_NULL_HANDLE)
	{
		vkDestroyPipeline(ctx->device, ctx->pipeWindow, NULL);
	}
	if (ctx->pipeShadow != VK_NULL_HANDLE)
	{
		vkDestroyPipeline(ctx->device, ctx->pipeShadow, NULL);
	}
	if (ctx->pipeBlurDown != VK_NULL_HANDLE)
	{
		vkDestroyPipeline(ctx->device, ctx->pipeBlurDown, NULL);
	}
	if (ctx->pipeBlurUp != VK_NULL_HANDLE)
	{
		vkDestroyPipeline(ctx->device, ctx->pipeBlurUp, NULL);
	}
	if (ctx->passClear != VK_NULL_HANDLE)
	{
		vkDestroyRenderPass(ctx->device, ctx->passClear, NULL);
	}
	if (ctx->passLoad != VK_NULL_HANDLE)
	{
		vkDestroyRenderPass(ctx->device, ctx->passLoad, NULL);
	}
	if (ctx->passBlur != VK_NULL_HANDLE)
	{
		vkDestroyRenderPass(ctx->device, ctx->passBlur, NULL);
	}
	if (ctx->pipeLayout != VK_NULL_HANDLE)
	{
		vkDestroyPipelineLayout(ctx->device, ctx->pipeLayout, NULL);
	}
	if (ctx->descPool != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorPool(ctx->device, ctx->descPool, NULL);
	}
	if (ctx->descLayout != VK_NULL_HANDLE)
	{
		vkDestroyDescriptorSetLayout(ctx->device, ctx->descLayout, NULL);
	}
	if (ctx->linearSampler != VK_NULL_HANDLE)
	{
		vkDestroySampler(ctx->device, ctx->linearSampler, NULL);
	}
	if (ctx->swapchain != VK_NULL_HANDLE)
	{
		vkDestroySwapchainKHR(ctx->device, ctx->swapchain, NULL);
	}
	if (ctx->inFlightFence != VK_NULL_HANDLE)
	{
		vkDestroyFence(ctx->device, ctx->inFlightFence, NULL);
	}
	if (ctx->uploadFence != VK_NULL_HANDLE)
	{
		vkDestroyFence(ctx->device, ctx->uploadFence, NULL);
	}
	if (ctx->imageAvailSem != VK_NULL_HANDLE)
	{
		vkDestroySemaphore(ctx->device, ctx->imageAvailSem, NULL);
	}
	if (ctx->renderDoneSem != VK_NULL_HANDLE)
	{
		vkDestroySemaphore(ctx->device, ctx->renderDoneSem, NULL);
	}
	if (ctx->cmdPool != VK_NULL_HANDLE)
	{
		vkDestroyCommandPool(ctx->device, ctx->cmdPool, NULL);
	}
	if (ctx->device != VK_NULL_HANDLE)
	{
		vkDestroyDevice(ctx->device, NULL);
	}
	if (ctx->surface != VK_NULL_HANDLE)
	{
		vkDestroySurfaceKHR(ctx->instance, ctx->surface, NULL);
	}
	if (ctx->instance != VK_NULL_HANDLE)
	{
		vkDestroyInstance(ctx->instance, NULL);
	}
	if (ctx->vkDisplay != NULL)
	{
		XCloseDisplay(ctx->vkDisplay);
		ctx->vkDisplay = NULL;
	}
	free(ctx);
}

static bool compVkInit(WmComp *comp, Display *dpy, int screen, Window outputWin, int width, int height)
{
	CompVkContext *ctx = calloc(1, sizeof(CompVkContext));
	if (ctx == NULL)
	{
		return false;
	}

	ctx->display = dpy;
	ctx->vkDisplay = XOpenDisplay(DisplayString(dpy));
	ctx->screen = screen;
	ctx->outputWin = outputWin;
	ctx->width = width > 1 ? width : 1;
	ctx->height = height > 1 ? height : 1;
	ctx->hasShm = XShmQueryExtension(dpy) != 0;
	ctx->xcb = XGetXCBConnection(dpy);
	if (ctx->xcb != NULL)
	{
		const xcb_query_extension_reply_t *ext = xcb_get_extension_data(ctx->xcb, &xcb_dri3_id);
		if (ext != NULL && ext->present)
		{
			xcb_dri3_query_version_cookie_t vc = xcb_dri3_query_version(ctx->xcb, 1, 2);
			xcb_dri3_query_version_reply_t *vr = xcb_dri3_query_version_reply(ctx->xcb, vc, NULL);
			if (vr != NULL)
			{
				ctx->hasDri3 = true;
				ctx->hasDri3Modifiers = (vr->major_version > 1 || (vr->major_version == 1 && vr->minor_version >= 2));
				free(vr);
			}
		}
	}

	comp->backendData = ctx;

	const char *instExts[4];
	uint32_t instExtCount = 0;
	instExts[instExtCount++] = VK_KHR_SURFACE_EXTENSION_NAME;
	instExts[instExtCount++] = VK_KHR_XLIB_SURFACE_EXTENSION_NAME;
	if (hasInstanceExtension(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME))
	{
		instExts[instExtCount++] = VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME;
	}
	if (hasInstanceExtension(VK_KHR_EXTERNAL_MEMORY_CAPABILITIES_EXTENSION_NAME))
	{
		instExts[instExtCount++] = VK_KHR_EXTERNAL_MEMORY_CAPABILITIES_EXTENSION_NAME;
	}

	VkApplicationInfo appInfo;
	memset(&appInfo, 0, sizeof(appInfo));
	appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	appInfo.pApplicationName = "GelliumCompositor";
	appInfo.apiVersion = VK_API_VERSION_1_1;

	VkInstanceCreateInfo instInfo;
	memset(&instInfo, 0, sizeof(instInfo));
	instInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	instInfo.pApplicationInfo = &appInfo;
	instInfo.enabledExtensionCount = instExtCount;
	instInfo.ppEnabledExtensionNames = instExts;

	if (vkCreateInstance(&instInfo, NULL, &ctx->instance) != VK_SUCCESS)
	{
		compVkShutdown(comp);
		return false;
	}

	VkXlibSurfaceCreateInfoKHR surfInfo;
	memset(&surfInfo, 0, sizeof(surfInfo));
	surfInfo.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
	surfInfo.dpy = ctx->vkDisplay != NULL ? ctx->vkDisplay : dpy;
	surfInfo.window = outputWin;
	if (vkCreateXlibSurfaceKHR(ctx->instance, &surfInfo, NULL, &ctx->surface) != VK_SUCCESS)
	{
		compVkShutdown(comp);
		return false;
	}

	if (!pickPhysicalDevice(ctx))
	{
		compVkShutdown(comp);
		return false;
	}

	const char *devExts[8];
	uint32_t devExtCount = 0;
	devExts[devExtCount++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;

	bool hasExtMemFd = hasDeviceExtension(ctx->physDevice, VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME);
	bool hasExtDmaBuf = hasDeviceExtension(ctx->physDevice, VK_EXT_EXTERNAL_MEMORY_DMA_BUF_EXTENSION_NAME);
	bool hasImgMod = hasDeviceExtension(ctx->physDevice, VK_EXT_IMAGE_DRM_FORMAT_MODIFIER_EXTENSION_NAME);
	bool hasFmtList = hasDeviceExtension(ctx->physDevice, VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME);

	if (hasExtMemFd && hasExtDmaBuf)
	{
		devExts[devExtCount++] = VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME;
		devExts[devExtCount++] = VK_EXT_EXTERNAL_MEMORY_DMA_BUF_EXTENSION_NAME;
		ctx->hasDmaBuf = true;
		if (hasImgMod)
		{
			if (hasFmtList)
			{
				devExts[devExtCount++] = VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME;
			}
			devExts[devExtCount++] = VK_EXT_IMAGE_DRM_FORMAT_MODIFIER_EXTENSION_NAME;
			ctx->hasDrmModifier = true;
		}
	}

	float prio = 1.0f;
	VkDeviceQueueCreateInfo qInfo;
	memset(&qInfo, 0, sizeof(qInfo));
	qInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	qInfo.queueFamilyIndex = ctx->queueFamily;
	qInfo.queueCount = 1;
	qInfo.pQueuePriorities = &prio;

	VkDeviceCreateInfo devInfo;
	memset(&devInfo, 0, sizeof(devInfo));
	devInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	devInfo.queueCreateInfoCount = 1;
	devInfo.pQueueCreateInfos = &qInfo;
	devInfo.enabledExtensionCount = devExtCount;
	devInfo.ppEnabledExtensionNames = devExts;

	if (vkCreateDevice(ctx->physDevice, &devInfo, NULL, &ctx->device) != VK_SUCCESS)
	{
		compVkShutdown(comp);
		return false;
	}

	vkGetDeviceQueue(ctx->device, ctx->queueFamily, 0, &ctx->queue);
	if (ctx->hasDmaBuf)
	{
		ctx->pfnGetMemoryFdPropertiesKHR = (PFN_vkGetMemoryFdPropertiesKHR)vkGetDeviceProcAddr(
			ctx->device,
			"vkGetMemoryFdPropertiesKHR"
		);
	}

	VkCommandPoolCreateInfo cpInfo;
	memset(&cpInfo, 0, sizeof(cpInfo));
	cpInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	cpInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	cpInfo.queueFamilyIndex = ctx->queueFamily;
	if (vkCreateCommandPool(ctx->device, &cpInfo, NULL, &ctx->cmdPool) != VK_SUCCESS)
	{
		compVkShutdown(comp);
		return false;
	}

	VkCommandBufferAllocateInfo cbAlloc;
	memset(&cbAlloc, 0, sizeof(cbAlloc));
	cbAlloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	cbAlloc.commandPool = ctx->cmdPool;
	cbAlloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	cbAlloc.commandBufferCount = 2;
	VkCommandBuffer bufs[2] = { VK_NULL_HANDLE, VK_NULL_HANDLE };
	if (vkAllocateCommandBuffers(ctx->device, &cbAlloc, bufs) != VK_SUCCESS)
	{
		compVkShutdown(comp);
		return false;
	}
	ctx->cmdBuf = bufs[0];
	ctx->uploadCmdBuf = bufs[1];

	VkFenceCreateInfo fInfo;
	memset(&fInfo, 0, sizeof(fInfo));
	fInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	fInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
	VkSemaphoreCreateInfo sInfo;
	memset(&sInfo, 0, sizeof(sInfo));
	sInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

	if (vkCreateFence(ctx->device, &fInfo, NULL, &ctx->inFlightFence) != VK_SUCCESS ||
		vkCreateFence(ctx->device, &fInfo, NULL, &ctx->uploadFence) != VK_SUCCESS ||
		vkCreateSemaphore(ctx->device, &sInfo, NULL, &ctx->imageAvailSem) != VK_SUCCESS ||
		vkCreateSemaphore(ctx->device, &sInfo, NULL, &ctx->renderDoneSem) != VK_SUCCESS)
	{
		compVkShutdown(comp);
		return false;
	}

	VkSamplerCreateInfo sampInfo;
	memset(&sampInfo, 0, sizeof(sampInfo));
	sampInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	sampInfo.magFilter = VK_FILTER_LINEAR;
	sampInfo.minFilter = VK_FILTER_LINEAR;
	sampInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	sampInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	sampInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	if (vkCreateSampler(ctx->device, &sampInfo, NULL, &ctx->linearSampler) != VK_SUCCESS)
	{
		compVkShutdown(comp);
		return false;
	}

	VkDescriptorSetLayoutBinding bind;
	memset(&bind, 0, sizeof(bind));
	bind.binding = 0;
	bind.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	bind.descriptorCount = 1;
	bind.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

	VkDescriptorSetLayoutCreateInfo dlInfo;
	memset(&dlInfo, 0, sizeof(dlInfo));
	dlInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
	dlInfo.bindingCount = 1;
	dlInfo.pBindings = &bind;
	if (vkCreateDescriptorSetLayout(ctx->device, &dlInfo, NULL, &ctx->descLayout) != VK_SUCCESS)
	{
		compVkShutdown(comp);
		return false;
	}

	VkDescriptorPoolSize pSize;
	pSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	pSize.descriptorCount = COMP_VK_MAX_DESC_SETS;
	VkDescriptorPoolCreateInfo dpInfo;
	memset(&dpInfo, 0, sizeof(dpInfo));
	dpInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	dpInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
	dpInfo.maxSets = COMP_VK_MAX_DESC_SETS;
	dpInfo.poolSizeCount = 1;
	dpInfo.pPoolSizes = &pSize;
	if (vkCreateDescriptorPool(ctx->device, &dpInfo, NULL, &ctx->descPool) != VK_SUCCESS)
	{
		compVkShutdown(comp);
		return false;
	}

	VkPushConstantRange pushRange;
	pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
	pushRange.offset = 0;
	pushRange.size = sizeof(CompVkPush);

	VkPipelineLayoutCreateInfo plInfo;
	memset(&plInfo, 0, sizeof(plInfo));
	plInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	plInfo.setLayoutCount = 1;
	plInfo.pSetLayouts = &ctx->descLayout;
	plInfo.pushConstantRangeCount = 1;
	plInfo.pPushConstantRanges = &pushRange;
	if (vkCreatePipelineLayout(ctx->device, &plInfo, NULL, &ctx->pipeLayout) != VK_SUCCESS)
	{
		compVkShutdown(comp);
		return false;
	}

	ctx->passClear = compVkCreateColorRenderPass(ctx->device, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_IMAGE_LAYOUT_UNDEFINED);
	ctx->passLoad = compVkCreateColorRenderPass(ctx->device, VK_ATTACHMENT_LOAD_OP_LOAD, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
	ctx->passBlur = compVkCreateColorRenderPass(ctx->device, VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_IMAGE_LAYOUT_UNDEFINED);

	VkShaderModule vMod = compVkCreateShaderModule(ctx->device, kCompVertSpv, sizeof(kCompVertSpv));
	VkShaderModule wMod = compVkCreateShaderModule(ctx->device, kCompWindowFragSpv, sizeof(kCompWindowFragSpv));
	VkShaderModule sMod = compVkCreateShaderModule(ctx->device, kCompShadowFragSpv, sizeof(kCompShadowFragSpv));
	VkShaderModule bdMod = compVkCreateShaderModule(ctx->device, kCompBlurDownFragSpv, sizeof(kCompBlurDownFragSpv));
	VkShaderModule buMod = compVkCreateShaderModule(ctx->device, kCompBlurUpFragSpv, sizeof(kCompBlurUpFragSpv));

	if (ctx->passClear != VK_NULL_HANDLE && ctx->passLoad != VK_NULL_HANDLE && ctx->passBlur != VK_NULL_HANDLE &&
		vMod != VK_NULL_HANDLE && wMod != VK_NULL_HANDLE && sMod != VK_NULL_HANDLE && bdMod != VK_NULL_HANDLE && buMod != VK_NULL_HANDLE)
	{
		ctx->pipeWindow = compVkCreateCompPipeline(ctx, ctx->passClear, vMod, wMod, true);
		ctx->pipeShadow = compVkCreateCompPipeline(ctx, ctx->passClear, vMod, sMod, true);
		ctx->pipeBlurDown = compVkCreateCompPipeline(ctx, ctx->passBlur, vMod, bdMod, false);
		ctx->pipeBlurUp = compVkCreateCompPipeline(ctx, ctx->passBlur, vMod, buMod, false);
	}

	if (vMod != VK_NULL_HANDLE)
	{
		vkDestroyShaderModule(ctx->device, vMod, NULL);
	}
	if (wMod != VK_NULL_HANDLE)
	{
		vkDestroyShaderModule(ctx->device, wMod, NULL);
	}
	if (sMod != VK_NULL_HANDLE)
	{
		vkDestroyShaderModule(ctx->device, sMod, NULL);
	}
	if (bdMod != VK_NULL_HANDLE)
	{
		vkDestroyShaderModule(ctx->device, bdMod, NULL);
	}
	if (buMod != VK_NULL_HANDLE)
	{
		vkDestroyShaderModule(ctx->device, buMod, NULL);
	}

	if (ctx->pipeWindow == VK_NULL_HANDLE || ctx->pipeShadow == VK_NULL_HANDLE ||
		ctx->pipeBlurDown == VK_NULL_HANDLE || ctx->pipeBlurUp == VK_NULL_HANDLE ||
		!compVkRebuildOffscreens(ctx, ctx->width, ctx->height) ||
		!compVkRebuildSwapchain(ctx))
	{
		compVkShutdown(comp);
		return false;
	}

	return true;
}

static void compVkResize(WmComp *comp, int width, int height)
{
	if (comp == NULL || comp->backendData == NULL)
	{
		return;
	}
	CompVkContext *ctx = (CompVkContext *)comp->backendData;
	ctx->width = width > 1 ? width : 1;
	ctx->height = height > 1 ? height : 1;
	vkDeviceWaitIdle(ctx->device);
	if (!compVkRebuildOffscreens(ctx, ctx->width, ctx->height))
	{
		ctx->swapDirty = true;
		return;
	}
	ctx->swapDirty = true;
}

const WmCompBackend kWmCompVulkanBackend = {
	"Vulkan",
	compVkInit,
	compVkShutdown,
	compVkResize,
	compVkTexCreate,
	compVkTexUpdate,
	compVkTexUpdateRegion,
	compVkTexDestroy,
	compVkRenderFrame
};
