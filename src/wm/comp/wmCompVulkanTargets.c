#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompVulkanInternal.h"

#include <string.h>

uint32_t compVkFindMemoryType(VkPhysicalDevice phys, uint32_t typeBits, VkMemoryPropertyFlags flags)
{
	VkPhysicalDeviceMemoryProperties props;
	vkGetPhysicalDeviceMemoryProperties(phys, &props);
	for (uint32_t i = 0; i < props.memoryTypeCount; i++)
	{
		if ((typeBits & (1u << i)) != 0 && (props.memoryTypes[i].propertyFlags & flags) == flags)
		{
			return i;
		}
	}
	return UINT32_MAX;
}

void compVkTransitionImage(
	VkCommandBuffer cmd,
	VkImage image,
	VkImageLayout oldLayout,
	VkImageLayout newLayout,
	VkAccessFlags srcAccess,
	VkAccessFlags dstAccess,
	VkPipelineStageFlags srcStage,
	VkPipelineStageFlags dstStage
)
{
	VkImageMemoryBarrier barrier;
	memset(&barrier, 0, sizeof(barrier));
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	barrier.oldLayout = oldLayout;
	barrier.newLayout = newLayout;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = image;
	barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	barrier.subresourceRange.levelCount = 1;
	barrier.subresourceRange.layerCount = 1;
	barrier.srcAccessMask = srcAccess;
	barrier.dstAccessMask = dstAccess;
	vkCmdPipelineBarrier(cmd, srcStage, dstStage, 0, 0, NULL, 0, NULL, 1, &barrier);
}

VkDescriptorSet compVkAllocImageDescSet(CompVkContext *ctx, VkImageView view)
{
	VkDescriptorSetAllocateInfo allocInfo;
	memset(&allocInfo, 0, sizeof(allocInfo));
	allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
	allocInfo.descriptorPool = ctx->descPool;
	allocInfo.descriptorSetCount = 1;
	allocInfo.pSetLayouts = &ctx->descLayout;

	VkDescriptorSet set = VK_NULL_HANDLE;
	if (vkAllocateDescriptorSets(ctx->device, &allocInfo, &set) != VK_SUCCESS)
	{
		return VK_NULL_HANDLE;
	}

	VkDescriptorImageInfo imgInfo;
	memset(&imgInfo, 0, sizeof(imgInfo));
	imgInfo.sampler = ctx->linearSampler;
	imgInfo.imageView = view;
	imgInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

	VkWriteDescriptorSet write;
	memset(&write, 0, sizeof(write));
	write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	write.dstSet = set;
	write.dstBinding = 0;
	write.descriptorCount = 1;
	write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	write.pImageInfo = &imgInfo;
	vkUpdateDescriptorSets(ctx->device, 1, &write, 0, NULL);
	return set;
}

void compVkFreeDescSet(CompVkContext *ctx, VkDescriptorSet set)
{
	if (set != VK_NULL_HANDLE && ctx->descPool != VK_NULL_HANDLE)
	{
		vkFreeDescriptorSets(ctx->device, ctx->descPool, 1, &set);
	}
}

VkShaderModule compVkCreateShaderModule(VkDevice device, const uint32_t *code, size_t byteSize)
{
	VkShaderModuleCreateInfo info;
	memset(&info, 0, sizeof(info));
	info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	info.codeSize = byteSize;
	info.pCode = code;
	VkShaderModule mod = VK_NULL_HANDLE;
	if (vkCreateShaderModule(device, &info, NULL, &mod) != VK_SUCCESS)
	{
		return VK_NULL_HANDLE;
	}
	return mod;
}

VkRenderPass compVkCreateColorRenderPass(VkDevice device, VkAttachmentLoadOp loadOp, VkImageLayout initialLayout)
{
	VkAttachmentDescription color;
	memset(&color, 0, sizeof(color));
	color.format = VK_FORMAT_B8G8R8A8_UNORM;
	color.samples = VK_SAMPLE_COUNT_1_BIT;
	color.loadOp = loadOp;
	color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	color.initialLayout = initialLayout;
	color.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

	VkAttachmentReference ref;
	ref.attachment = 0;
	ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

	VkSubpassDescription subpass;
	memset(&subpass, 0, sizeof(subpass));
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subpass.colorAttachmentCount = 1;
	subpass.pColorAttachments = &ref;

	VkSubpassDependency deps[2];
	memset(deps, 0, sizeof(deps));
	deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
	deps[0].dstSubpass = 0;
	deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

	deps[1].srcSubpass = 0;
	deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
	deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
	deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;

	VkRenderPassCreateInfo info;
	memset(&info, 0, sizeof(info));
	info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
	info.attachmentCount = 1;
	info.pAttachments = &color;
	info.subpassCount = 1;
	info.pSubpasses = &subpass;
	info.dependencyCount = 2;
	info.pDependencies = deps;

	VkRenderPass pass = VK_NULL_HANDLE;
	if (vkCreateRenderPass(device, &info, NULL, &pass) != VK_SUCCESS)
	{
		return VK_NULL_HANDLE;
	}
	return pass;
}

VkPipeline compVkCreateCompPipeline(
	CompVkContext *ctx,
	VkRenderPass pass,
	VkShaderModule vertMod,
	VkShaderModule fragMod,
	bool enableBlend
)
{
	VkPipelineShaderStageCreateInfo stages[2];
	memset(stages, 0, sizeof(stages));
	stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
	stages[0].module = vertMod;
	stages[0].pName = "main";
	stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
	stages[1].module = fragMod;
	stages[1].pName = "main";

	VkPipelineVertexInputStateCreateInfo vi;
	memset(&vi, 0, sizeof(vi));
	vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

	VkPipelineInputAssemblyStateCreateInfo ia;
	memset(&ia, 0, sizeof(ia));
	ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

	VkPipelineViewportStateCreateInfo vp;
	memset(&vp, 0, sizeof(vp));
	vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	vp.viewportCount = 1;
	vp.scissorCount = 1;

	VkPipelineRasterizationStateCreateInfo rs;
	memset(&rs, 0, sizeof(rs));
	rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	rs.polygonMode = VK_POLYGON_MODE_FILL;
	rs.cullMode = VK_CULL_MODE_NONE;
	rs.frontFace = VK_FRONT_FACE_CLOCKWISE;
	rs.lineWidth = 1.0f;

	VkPipelineMultisampleStateCreateInfo ms;
	memset(&ms, 0, sizeof(ms));
	ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

	VkPipelineColorBlendAttachmentState blendAtt;
	memset(&blendAtt, 0, sizeof(blendAtt));
	blendAtt.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
	blendAtt.blendEnable = enableBlend ? VK_TRUE : VK_FALSE;
	blendAtt.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
	blendAtt.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blendAtt.colorBlendOp = VK_BLEND_OP_ADD;
	blendAtt.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
	blendAtt.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blendAtt.alphaBlendOp = VK_BLEND_OP_ADD;

	VkPipelineColorBlendStateCreateInfo cb;
	memset(&cb, 0, sizeof(cb));
	cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	cb.attachmentCount = 1;
	cb.pAttachments = &blendAtt;

	VkDynamicState dynStates[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dyn;
	memset(&dyn, 0, sizeof(dyn));
	dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
	dyn.dynamicStateCount = 2;
	dyn.pDynamicStates = dynStates;

	VkGraphicsPipelineCreateInfo info;
	memset(&info, 0, sizeof(info));
	info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	info.stageCount = 2;
	info.pStages = stages;
	info.pVertexInputState = &vi;
	info.pInputAssemblyState = &ia;
	info.pViewportState = &vp;
	info.pRasterizationState = &rs;
	info.pMultisampleState = &ms;
	info.pColorBlendState = &cb;
	info.pDynamicState = &dyn;
	info.layout = ctx->pipeLayout;
	info.renderPass = pass;

	VkPipeline pipe = VK_NULL_HANDLE;
	if (vkCreateGraphicsPipelines(ctx->device, VK_NULL_HANDLE, 1, &info, NULL, &pipe) != VK_SUCCESS)
	{
		return VK_NULL_HANDLE;
	}
	return pipe;
}

void compVkDestroyOffscreen(CompVkContext *ctx, CompVkOffscreen *off)
{
	if (off->descSet != VK_NULL_HANDLE)
	{
		compVkFreeDescSet(ctx, off->descSet);
		off->descSet = VK_NULL_HANDLE;
	}
	if (off->fbLoad != VK_NULL_HANDLE)
	{
		vkDestroyFramebuffer(ctx->device, off->fbLoad, NULL);
		off->fbLoad = VK_NULL_HANDLE;
	}
	if (off->fbClear != VK_NULL_HANDLE)
	{
		vkDestroyFramebuffer(ctx->device, off->fbClear, NULL);
		off->fbClear = VK_NULL_HANDLE;
	}
	if (off->view != VK_NULL_HANDLE)
	{
		vkDestroyImageView(ctx->device, off->view, NULL);
		off->view = VK_NULL_HANDLE;
	}
	if (off->image != VK_NULL_HANDLE)
	{
		vkDestroyImage(ctx->device, off->image, NULL);
		off->image = VK_NULL_HANDLE;
	}
	if (off->memory != VK_NULL_HANDLE)
	{
		vkFreeMemory(ctx->device, off->memory, NULL);
		off->memory = VK_NULL_HANDLE;
	}
	off->width = 0;
	off->height = 0;
}

static bool createOffscreen(CompVkContext *ctx, CompVkOffscreen *off, int width, int height, bool isScene)
{
	compVkDestroyOffscreen(ctx, off);
	int w = width > 1 ? width : 1;
	int h = height > 1 ? height : 1;

	VkImageCreateInfo imgInfo;
	memset(&imgInfo, 0, sizeof(imgInfo));
	imgInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	imgInfo.imageType = VK_IMAGE_TYPE_2D;
	imgInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
	imgInfo.extent.width = (uint32_t)w;
	imgInfo.extent.height = (uint32_t)h;
	imgInfo.extent.depth = 1;
	imgInfo.mipLevels = 1;
	imgInfo.arrayLayers = 1;
	imgInfo.samples = VK_SAMPLE_COUNT_1_BIT;
	imgInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	imgInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
		(isScene ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0u);
	imgInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	imgInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	if (vkCreateImage(ctx->device, &imgInfo, NULL, &off->image) != VK_SUCCESS)
	{
		return false;
	}

	VkMemoryRequirements req;
	vkGetImageMemoryRequirements(ctx->device, off->image, &req);
	uint32_t memIdx = compVkFindMemoryType(ctx->physDevice, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	if (memIdx == UINT32_MAX)
	{
		memIdx = compVkFindMemoryType(ctx->physDevice, req.memoryTypeBits, 0);
	}

	VkMemoryAllocateInfo alloc;
	memset(&alloc, 0, sizeof(alloc));
	alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	alloc.allocationSize = req.size;
	alloc.memoryTypeIndex = memIdx;

	if (memIdx == UINT32_MAX ||
		vkAllocateMemory(ctx->device, &alloc, NULL, &off->memory) != VK_SUCCESS ||
		vkBindImageMemory(ctx->device, off->image, off->memory, 0) != VK_SUCCESS)
	{
		compVkDestroyOffscreen(ctx, off);
		return false;
	}

	VkImageViewCreateInfo viewInfo;
	memset(&viewInfo, 0, sizeof(viewInfo));
	viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	viewInfo.image = off->image;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
	viewInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
	viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	viewInfo.subresourceRange.levelCount = 1;
	viewInfo.subresourceRange.layerCount = 1;

	if (vkCreateImageView(ctx->device, &viewInfo, NULL, &off->view) != VK_SUCCESS)
	{
		compVkDestroyOffscreen(ctx, off);
		return false;
	}

	VkFramebufferCreateInfo fbInfo;
	memset(&fbInfo, 0, sizeof(fbInfo));
	fbInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
	fbInfo.renderPass = isScene ? ctx->passClear : ctx->passBlur;
	fbInfo.attachmentCount = 1;
	fbInfo.pAttachments = &off->view;
	fbInfo.width = (uint32_t)w;
	fbInfo.height = (uint32_t)h;
	fbInfo.layers = 1;

	if (vkCreateFramebuffer(ctx->device, &fbInfo, NULL, &off->fbClear) != VK_SUCCESS)
	{
		compVkDestroyOffscreen(ctx, off);
		return false;
	}

	if (isScene)
	{
		fbInfo.renderPass = ctx->passLoad;
		if (vkCreateFramebuffer(ctx->device, &fbInfo, NULL, &off->fbLoad) != VK_SUCCESS)
		{
			compVkDestroyOffscreen(ctx, off);
			return false;
		}
	}

	off->descSet = compVkAllocImageDescSet(ctx, off->view);
	if (off->descSet == VK_NULL_HANDLE)
	{
		compVkDestroyOffscreen(ctx, off);
		return false;
	}

	off->width = w;
	off->height = h;
	return true;
}

bool compVkRebuildOffscreens(CompVkContext *ctx, int width, int height)
{
	int w = width > 1 ? width : 1;
	int h = height > 1 ? height : 1;
	int halfW = w / 2 > 1 ? w / 2 : 1;
	int halfH = h / 2 > 1 ? h / 2 : 1;
	int qtrW = w / 4 > 1 ? w / 4 : 1;
	int qtrH = h / 4 > 1 ? h / 4 : 1;
	int eighthW = w / 8 > 1 ? w / 8 : 1;
	int eighthH = h / 8 > 1 ? h / 8 : 1;

	return createOffscreen(ctx, &ctx->scene, w, h, true) &&
		createOffscreen(ctx, &ctx->blurHalf, halfW, halfH, false) &&
		createOffscreen(ctx, &ctx->blurQuarter, qtrW, qtrH, false) &&
		createOffscreen(ctx, &ctx->blurEighth, eighthW, eighthH, false);
}

bool compVkRebuildSwapchain(CompVkContext *ctx)
{
	vkDeviceWaitIdle(ctx->device);
	ctx->inFlightPending = false;
	ctx->uploadPending = false;
	XSync(ctx->display, False);
	if (ctx->vkDisplay != NULL)
	{
		XSync(ctx->vkDisplay, False);
	}

	VkSurfaceCapabilitiesKHR caps;
	if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx->physDevice, ctx->surface, &caps) != VK_SUCCESS)
	{
		return false;
	}

	VkExtent2D ext = caps.currentExtent;
	if (ext.width == UINT32_MAX || ext.height == UINT32_MAX)
	{
		ext.width = (uint32_t)(ctx->width > 1 ? ctx->width : 1);
		ext.height = (uint32_t)(ctx->height > 1 ? ctx->height : 1);
	}
	if (ext.width < caps.minImageExtent.width)
	{
		ext.width = caps.minImageExtent.width;
	}
	if (ext.width > caps.maxImageExtent.width)
	{
		ext.width = caps.maxImageExtent.width;
	}
	if (ext.height < caps.minImageExtent.height)
	{
		ext.height = caps.minImageExtent.height;
	}
	if (ext.height > caps.maxImageExtent.height)
	{
		ext.height = caps.maxImageExtent.height;
	}
	if (ext.width == 0 || ext.height == 0)
	{
		return false;
	}

	uint32_t fmtCount = 0;
	vkGetPhysicalDeviceSurfaceFormatsKHR(ctx->physDevice, ctx->surface, &fmtCount, NULL);
	if (fmtCount == 0)
	{
		return false;
	}
	VkSurfaceFormatKHR fmts[32];
	if (fmtCount > 32)
	{
		fmtCount = 32;
	}
	vkGetPhysicalDeviceSurfaceFormatsKHR(ctx->physDevice, ctx->surface, &fmtCount, fmts);
	ctx->swapFormat = fmts[0].format;
	ctx->swapColorSpace = fmts[0].colorSpace;
	for (uint32_t i = 0; i < fmtCount; i++)
	{
		if (fmts[i].format == VK_FORMAT_B8G8R8A8_UNORM)
		{
			ctx->swapFormat = fmts[i].format;
			ctx->swapColorSpace = fmts[i].colorSpace;
			break;
		}
	}

	uint32_t imgCount = caps.minImageCount + 1;
	if (caps.maxImageCount > 0 && imgCount > caps.maxImageCount)
	{
		imgCount = caps.maxImageCount;
	}
	if (imgCount > COMP_VK_MAX_SWAP_IMAGES)
	{
		imgCount = COMP_VK_MAX_SWAP_IMAGES;
	}

	VkCompositeAlphaFlagBitsKHR alphaMode = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	if ((caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) == 0)
	{
		alphaMode = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
	}

	VkSwapchainKHR oldSwap = ctx->swapchain;
	VkSwapchainCreateInfoKHR scInfo;
	memset(&scInfo, 0, sizeof(scInfo));
	scInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	scInfo.surface = ctx->surface;
	scInfo.minImageCount = imgCount;
	scInfo.imageFormat = ctx->swapFormat;
	scInfo.imageColorSpace = ctx->swapColorSpace;
	scInfo.imageExtent = ext;
	scInfo.imageArrayLayers = 1;
	scInfo.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	scInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	scInfo.preTransform = caps.currentTransform;
	scInfo.compositeAlpha = alphaMode;
	scInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
	scInfo.clipped = VK_TRUE;
	scInfo.oldSwapchain = oldSwap;

	VkSwapchainKHR newSwap = VK_NULL_HANDLE;
	if (vkCreateSwapchainKHR(ctx->device, &scInfo, NULL, &newSwap) != VK_SUCCESS)
	{
		return false;
	}
	if (oldSwap != VK_NULL_HANDLE)
	{
		vkDestroySwapchainKHR(ctx->device, oldSwap, NULL);
	}

	ctx->swapchain = newSwap;
	ctx->swapExtent = ext;
	uint32_t actualCount = COMP_VK_MAX_SWAP_IMAGES;
	vkGetSwapchainImagesKHR(ctx->device, ctx->swapchain, &actualCount, ctx->swapImages);
	ctx->swapImageCount = actualCount;
	ctx->swapDirty = false;
	return true;
}
