#include "renderer/veilVulkanInternal.h"
#include "ui_shaders_spv.h"

#include <string.h>

bool veilVulkanCreateGpuImage(
	VeilVulkanContext *ctx,
	int width,
	int height,
	VkFormat format,
	VkImage *outImg,
	VkDeviceMemory *outMem,
	VkImageView *outView
)
{
	VkImageCreateInfo imgInfo;
	memset(&imgInfo, 0, sizeof(imgInfo));
	imgInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	imgInfo.imageType = VK_IMAGE_TYPE_2D;
	imgInfo.format = format;
	imgInfo.extent.width = (uint32_t)width;
	imgInfo.extent.height = (uint32_t)height;
	imgInfo.extent.depth = 1;
	imgInfo.mipLevels = 1;
	imgInfo.arrayLayers = 1;
	imgInfo.samples = VK_SAMPLE_COUNT_1_BIT;
	imgInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	imgInfo.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
	imgInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	imgInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	if (vkCreateImage(ctx->device, &imgInfo, NULL, outImg) != VK_SUCCESS)
	{
		return false;
	}

	VkMemoryRequirements req;
	vkGetImageMemoryRequirements(ctx->device, *outImg, &req);
	uint32_t memIdx = veilVulkanFindMemoryType(ctx->physDevice, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	if (memIdx == UINT32_MAX)
	{
		vkDestroyImage(ctx->device, *outImg, NULL);
		*outImg = VK_NULL_HANDLE;
		return false;
	}

	VkMemoryAllocateInfo allocInfo;
	memset(&allocInfo, 0, sizeof(allocInfo));
	allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocInfo.allocationSize = req.size;
	allocInfo.memoryTypeIndex = memIdx;

	if (vkAllocateMemory(ctx->device, &allocInfo, NULL, outMem) != VK_SUCCESS ||
		vkBindImageMemory(ctx->device, *outImg, *outMem, 0) != VK_SUCCESS)
	{
		if (*outMem != VK_NULL_HANDLE)
		{
			vkFreeMemory(ctx->device, *outMem, NULL);
			*outMem = VK_NULL_HANDLE;
		}
		vkDestroyImage(ctx->device, *outImg, NULL);
		*outImg = VK_NULL_HANDLE;
		return false;
	}

	VkImageViewCreateInfo viewInfo;
	memset(&viewInfo, 0, sizeof(viewInfo));
	viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	viewInfo.image = *outImg;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
	viewInfo.format = format;
	viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	viewInfo.subresourceRange.levelCount = 1;
	viewInfo.subresourceRange.layerCount = 1;

	if (vkCreateImageView(ctx->device, &viewInfo, NULL, outView) != VK_SUCCESS)
	{
		vkFreeMemory(ctx->device, *outMem, NULL);
		vkDestroyImage(ctx->device, *outImg, NULL);
		*outMem = VK_NULL_HANDLE;
		*outImg = VK_NULL_HANDLE;
		return false;
	}

	return true;
}

bool veilVulkanUploadBufferToImage(VeilVulkanContext *ctx, VkBuffer srcBuf, VkImage dstImg, int width, int height)
{
	VkCommandBufferAllocateInfo cbAlloc;
	memset(&cbAlloc, 0, sizeof(cbAlloc));
	cbAlloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	cbAlloc.commandPool = ctx->commandPool;
	cbAlloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	cbAlloc.commandBufferCount = 1;

	VkCommandBuffer cmd = VK_NULL_HANDLE;
	if (vkAllocateCommandBuffers(ctx->device, &cbAlloc, &cmd) != VK_SUCCESS)
	{
		return false;
	}

	VkCommandBufferBeginInfo beginInfo;
	memset(&beginInfo, 0, sizeof(beginInfo));
	beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	vkBeginCommandBuffer(cmd, &beginInfo);

	VkImageMemoryBarrier toDst;
	memset(&toDst, 0, sizeof(toDst));
	toDst.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	toDst.srcAccessMask = 0;
	toDst.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	toDst.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	toDst.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	toDst.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	toDst.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	toDst.image = dstImg;
	toDst.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	toDst.subresourceRange.levelCount = 1;
	toDst.subresourceRange.layerCount = 1;

	vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &toDst);

	VkBufferImageCopy region;
	memset(&region, 0, sizeof(region));
	region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	region.imageSubresource.layerCount = 1;
	region.imageExtent.width = (uint32_t)width;
	region.imageExtent.height = (uint32_t)height;
	region.imageExtent.depth = 1;
	vkCmdCopyBufferToImage(cmd, srcBuf, dstImg, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

	VkImageMemoryBarrier toSample = toDst;
	toSample.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	toSample.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
	toSample.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	toSample.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1, &toSample);

	vkEndCommandBuffer(cmd);

	VkSubmitInfo sub;
	memset(&sub, 0, sizeof(sub));
	sub.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	sub.commandBufferCount = 1;
	sub.pCommandBuffers = &cmd;

	bool ok = vkQueueSubmit(ctx->queue, 1, &sub, VK_NULL_HANDLE) == VK_SUCCESS;
	vkQueueWaitIdle(ctx->queue);
	vkFreeCommandBuffers(ctx->device, ctx->commandPool, 1, &cmd);
	return ok;
}

void veilVulkanUpdateDescSet(VeilVulkanContext *ctx, VkDescriptorSet set, VkImageView imageView)
{
	VkDescriptorImageInfo atlasInfo;
	atlasInfo.sampler = ctx->linearSampler;
	atlasInfo.imageView = ctx->atlasView;
	atlasInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

	VkDescriptorImageInfo imgInfo;
	imgInfo.sampler = ctx->linearSampler;
	imgInfo.imageView = imageView;
	imgInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

	VkWriteDescriptorSet writes[2];
	memset(writes, 0, sizeof(writes));
	writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	writes[0].dstSet = set;
	writes[0].dstBinding = 0;
	writes[0].descriptorCount = 1;
	writes[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	writes[0].pImageInfo = &atlasInfo;

	writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	writes[1].dstSet = set;
	writes[1].dstBinding = 1;
	writes[1].descriptorCount = 1;
	writes[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	writes[1].pImageInfo = &imgInfo;

	vkUpdateDescriptorSets(ctx->device, 2, writes, 0, NULL);
}

bool veilVulkanCreatePipelineResources(VeilVulkanContext *ctx)
{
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
		return false;
	}

	VkDescriptorSetLayoutBinding bindings[2];
	memset(bindings, 0, sizeof(bindings));
	bindings[0].binding = 0;
	bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	bindings[0].descriptorCount = 1;
	bindings[0].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
	bindings[1].binding = 1;
	bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	bindings[1].descriptorCount = 1;
	bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

	VkDescriptorSetLayoutCreateInfo dslInfo;
	memset(&dslInfo, 0, sizeof(dslInfo));
	dslInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
	dslInfo.bindingCount = 2;
	dslInfo.pBindings = bindings;
	if (vkCreateDescriptorSetLayout(ctx->device, &dslInfo, NULL, &ctx->descSetLayout) != VK_SUCCESS)
	{
		return false;
	}

	VkDescriptorPoolSize poolSize;
	poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	poolSize.descriptorCount = (VK_TEX_CACHE_CAP + 4) * 2;

	VkDescriptorPoolCreateInfo dpInfo;
	memset(&dpInfo, 0, sizeof(dpInfo));
	dpInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	dpInfo.maxSets = VK_TEX_CACHE_CAP + 4;
	dpInfo.poolSizeCount = 1;
	dpInfo.pPoolSizes = &poolSize;
	if (vkCreateDescriptorPool(ctx->device, &dpInfo, NULL, &ctx->descPool) != VK_SUCCESS)
	{
		return false;
	}

	VkPushConstantRange pushRange;
	pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
	pushRange.offset = 0;
	pushRange.size = sizeof(float) * 2;

	VkPipelineLayoutCreateInfo plInfo;
	memset(&plInfo, 0, sizeof(plInfo));
	plInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	plInfo.setLayoutCount = 1;
	plInfo.pSetLayouts = &ctx->descSetLayout;
	plInfo.pushConstantRangeCount = 1;
	plInfo.pPushConstantRanges = &pushRange;
	if (vkCreatePipelineLayout(ctx->device, &plInfo, NULL, &ctx->pipelineLayout) != VK_SUCCESS)
	{
		return false;
	}

	VkAttachmentDescription colorAtt;
	memset(&colorAtt, 0, sizeof(colorAtt));
	colorAtt.format = VK_FORMAT_B8G8R8A8_UNORM;
	colorAtt.samples = VK_SAMPLE_COUNT_1_BIT;
	colorAtt.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	colorAtt.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	colorAtt.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	colorAtt.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	colorAtt.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	colorAtt.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

	VkAttachmentReference colorRef = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
	VkSubpassDescription subpass;
	memset(&subpass, 0, sizeof(subpass));
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subpass.colorAttachmentCount = 1;
	subpass.pColorAttachments = &colorRef;

	VkSubpassDependency dep;
	memset(&dep, 0, sizeof(dep));
	dep.srcSubpass = VK_SUBPASS_EXTERNAL;
	dep.dstSubpass = 0;
	dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

	VkRenderPassCreateInfo rpInfo;
	memset(&rpInfo, 0, sizeof(rpInfo));
	rpInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
	rpInfo.attachmentCount = 1;
	rpInfo.pAttachments = &colorAtt;
	rpInfo.subpassCount = 1;
	rpInfo.pSubpasses = &subpass;
	rpInfo.dependencyCount = 1;
	rpInfo.pDependencies = &dep;
	if (vkCreateRenderPass(ctx->device, &rpInfo, NULL, &ctx->renderPass) != VK_SUCCESS)
	{
		return false;
	}

	VkShaderModuleCreateInfo vertModInfo;
	memset(&vertModInfo, 0, sizeof(vertModInfo));
	vertModInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	vertModInfo.codeSize = sizeof(kUiVertSpv);
	vertModInfo.pCode = kUiVertSpv;

	VkShaderModuleCreateInfo fragModInfo;
	memset(&fragModInfo, 0, sizeof(fragModInfo));
	fragModInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	fragModInfo.codeSize = sizeof(kUiFragSpv);
	fragModInfo.pCode = kUiFragSpv;

	VkShaderModule vertMod = VK_NULL_HANDLE;
	VkShaderModule fragMod = VK_NULL_HANDLE;
	if (vkCreateShaderModule(ctx->device, &vertModInfo, NULL, &vertMod) != VK_SUCCESS ||
		vkCreateShaderModule(ctx->device, &fragModInfo, NULL, &fragMod) != VK_SUCCESS)
	{
		if (vertMod != VK_NULL_HANDLE)
		{
			vkDestroyShaderModule(ctx->device, vertMod, NULL);
		}
		if (fragMod != VK_NULL_HANDLE)
		{
			vkDestroyShaderModule(ctx->device, fragMod, NULL);
		}
		return false;
	}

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

	VkVertexInputBindingDescription bindingDesc;
	bindingDesc.binding = 0;
	bindingDesc.stride = sizeof(VeilGpuQuad);
	bindingDesc.inputRate = VK_VERTEX_INPUT_RATE_INSTANCE;

	VkVertexInputAttributeDescription attrs[6];
	for (uint32_t i = 0; i < 6; i++)
	{
		attrs[i].location = i;
		attrs[i].binding = 0;
		attrs[i].format = VK_FORMAT_R32G32B32A32_SFLOAT;
		attrs[i].offset = i * sizeof(float) * 4;
	}

	VkPipelineVertexInputStateCreateInfo viInfo;
	memset(&viInfo, 0, sizeof(viInfo));
	viInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	viInfo.vertexBindingDescriptionCount = 1;
	viInfo.pVertexBindingDescriptions = &bindingDesc;
	viInfo.vertexAttributeDescriptionCount = 6;
	viInfo.pVertexAttributeDescriptions = attrs;

	VkPipelineInputAssemblyStateCreateInfo iaInfo;
	memset(&iaInfo, 0, sizeof(iaInfo));
	iaInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	iaInfo.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

	VkPipelineViewportStateCreateInfo vpInfo;
	memset(&vpInfo, 0, sizeof(vpInfo));
	vpInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	vpInfo.viewportCount = 1;
	vpInfo.scissorCount = 1;

	VkPipelineRasterizationStateCreateInfo rsInfo;
	memset(&rsInfo, 0, sizeof(rsInfo));
	rsInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	rsInfo.polygonMode = VK_POLYGON_MODE_FILL;
	rsInfo.cullMode = VK_CULL_MODE_NONE;
	rsInfo.frontFace = VK_FRONT_FACE_CLOCKWISE;
	rsInfo.lineWidth = 1.0f;

	VkPipelineMultisampleStateCreateInfo msInfo;
	memset(&msInfo, 0, sizeof(msInfo));
	msInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	msInfo.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

	VkPipelineColorBlendAttachmentState blendAtt;
	memset(&blendAtt, 0, sizeof(blendAtt));
	blendAtt.blendEnable = VK_TRUE;
	blendAtt.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
	blendAtt.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blendAtt.colorBlendOp = VK_BLEND_OP_ADD;
	blendAtt.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
	blendAtt.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blendAtt.alphaBlendOp = VK_BLEND_OP_ADD;
	blendAtt.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

	VkPipelineColorBlendStateCreateInfo cbInfo;
	memset(&cbInfo, 0, sizeof(cbInfo));
	cbInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	cbInfo.attachmentCount = 1;
	cbInfo.pAttachments = &blendAtt;

	VkDynamicState dynStates[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dynInfo;
	memset(&dynInfo, 0, sizeof(dynInfo));
	dynInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
	dynInfo.dynamicStateCount = 2;
	dynInfo.pDynamicStates = dynStates;

	VkGraphicsPipelineCreateInfo gpInfo;
	memset(&gpInfo, 0, sizeof(gpInfo));
	gpInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	gpInfo.stageCount = 2;
	gpInfo.pStages = stages;
	gpInfo.pVertexInputState = &viInfo;
	gpInfo.pInputAssemblyState = &iaInfo;
	gpInfo.pViewportState = &vpInfo;
	gpInfo.pRasterizationState = &rsInfo;
	gpInfo.pMultisampleState = &msInfo;
	gpInfo.pColorBlendState = &cbInfo;
	gpInfo.pDynamicState = &dynInfo;
	gpInfo.layout = ctx->pipelineLayout;
	gpInfo.renderPass = ctx->renderPass;
	gpInfo.subpass = 0;

	VkResult res = vkCreateGraphicsPipelines(ctx->device, VK_NULL_HANDLE, 1, &gpInfo, NULL, &ctx->pipeline);
	vkDestroyShaderModule(ctx->device, vertMod, NULL);
	vkDestroyShaderModule(ctx->device, fragMod, NULL);
	return res == VK_SUCCESS;
}

bool veilVulkanCreateAtlasAndDummy(VeilVulkanContext *ctx)
{
	if (!veilVulkanCreateGpuImage(ctx, VEIL_FONT_ATLAS_SIZE, VEIL_FONT_ATLAS_SIZE, VK_FORMAT_R8_UNORM, &ctx->atlasImage, &ctx->atlasMemory, &ctx->atlasView))
	{
		return false;
	}

	VkDeviceSize atlasBytes = VEIL_FONT_ATLAS_SIZE * VEIL_FONT_ATLAS_SIZE;
	VkBufferCreateInfo bufInfo;
	memset(&bufInfo, 0, sizeof(bufInfo));
	bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	bufInfo.size = atlasBytes;
	bufInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
	bufInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	if (vkCreateBuffer(ctx->device, &bufInfo, NULL, &ctx->atlasStagingBuf) != VK_SUCCESS)
	{
		return false;
	}

	VkMemoryRequirements req;
	vkGetBufferMemoryRequirements(ctx->device, ctx->atlasStagingBuf, &req);
	uint32_t memIdx = veilVulkanFindMemoryType(ctx->physDevice, req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	if (memIdx == UINT32_MAX)
	{
		return false;
	}

	VkMemoryAllocateInfo allocInfo;
	memset(&allocInfo, 0, sizeof(allocInfo));
	allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocInfo.allocationSize = req.size;
	allocInfo.memoryTypeIndex = memIdx;
	if (vkAllocateMemory(ctx->device, &allocInfo, NULL, &ctx->atlasStagingMem) != VK_SUCCESS ||
		vkBindBufferMemory(ctx->device, ctx->atlasStagingBuf, ctx->atlasStagingMem, 0) != VK_SUCCESS ||
		vkMapMemory(ctx->device, ctx->atlasStagingMem, 0, atlasBytes, 0, &ctx->atlasStagingPtr) != VK_SUCCESS)
	{
		return false;
	}

	memset(ctx->atlasStagingPtr, 0, (size_t)atlasBytes);
	veilVulkanUploadBufferToImage(ctx, ctx->atlasStagingBuf, ctx->atlasImage, VEIL_FONT_ATLAS_SIZE, VEIL_FONT_ATLAS_SIZE);

	if (!veilVulkanCreateGpuImage(ctx, 1, 1, VK_FORMAT_B8G8R8A8_UNORM, &ctx->dummyImage, &ctx->dummyMemory, &ctx->dummyView))
	{
		return false;
	}

	uint32_t whitePx = 0xFFFFFFFFu;
	memcpy(ctx->atlasStagingPtr, &whitePx, 4);
	veilVulkanUploadBufferToImage(ctx, ctx->atlasStagingBuf, ctx->dummyImage, 1, 1);

	VkDescriptorSetAllocateInfo dsAlloc;
	memset(&dsAlloc, 0, sizeof(dsAlloc));
	dsAlloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
	dsAlloc.descriptorPool = ctx->descPool;
	dsAlloc.descriptorSetCount = 1;
	dsAlloc.pSetLayouts = &ctx->descSetLayout;
	if (vkAllocateDescriptorSets(ctx->device, &dsAlloc, &ctx->defaultDescSet) != VK_SUCCESS)
	{
		return false;
	}

	veilVulkanUpdateDescSet(ctx, ctx->defaultDescSet, ctx->dummyView);
	return true;
}
