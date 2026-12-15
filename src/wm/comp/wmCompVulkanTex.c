#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompVulkanInternal.h"

#include <X11/Xutil.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>

#define COMP_DRM_MOD_INVALID 0x00ffffffffffffffULL

static bool supportsDrmModifierSampled(CompVkContext *ctx, VkFormat fmt, uint64_t modifier)
{
	VkDrmFormatModifierPropertiesListEXT modList;
	memset(&modList, 0, sizeof(modList));
	modList.sType = VK_STRUCTURE_TYPE_DRM_FORMAT_MODIFIER_PROPERTIES_LIST_EXT;

	VkFormatProperties2 props;
	memset(&props, 0, sizeof(props));
	props.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2;
	props.pNext = &modList;

	vkGetPhysicalDeviceFormatProperties2(ctx->physDevice, fmt, &props);
	if (modList.drmFormatModifierCount == 0)
	{
		return false;
	}

	VkDrmFormatModifierPropertiesEXT *mods = calloc(modList.drmFormatModifierCount, sizeof(VkDrmFormatModifierPropertiesEXT));
	if (mods == NULL)
	{
		return false;
	}

	modList.pDrmFormatModifierProperties = mods;
	vkGetPhysicalDeviceFormatProperties2(ctx->physDevice, fmt, &props);

	bool supported = false;
	for (uint32_t i = 0; i < modList.drmFormatModifierCount; i++)
	{
		if (mods[i].drmFormatModifier == modifier &&
			mods[i].drmFormatModifierPlaneCount == 1 &&
			(mods[i].drmFormatModifierTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0)
		{
			supported = true;
			break;
		}
	}

	free(mods);
	return supported;
}

static bool submitSingleTimeUploadRect(CompVkContext *ctx, CompVkTexture *tex, bool firstInit, int rx, int ry, int rw, int rh)
{
	if (ctx->uploadPending)
	{
		VkResult waitRes = vkWaitForFences(ctx->device, 1, &ctx->uploadFence, VK_TRUE, 2000000000ULL);
		if (waitRes != VK_SUCCESS)
		{
			return false;
		}
		ctx->uploadPending = false;
	}
	vkResetCommandBuffer(ctx->uploadCmdBuf, 0);

	VkCommandBufferBeginInfo beginInfo;
	memset(&beginInfo, 0, sizeof(beginInfo));
	beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	if (vkBeginCommandBuffer(ctx->uploadCmdBuf, &beginInfo) != VK_SUCCESS)
	{
		return false;
	}

	if (tex->isDmaBuf)
	{
		compVkTransitionImage(
			ctx->uploadCmdBuf,
			tex->image,
			VK_IMAGE_LAYOUT_UNDEFINED,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			0,
			VK_ACCESS_SHADER_READ_BIT,
			VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
		);
	}
	else
	{
		compVkTransitionImage(
			ctx->uploadCmdBuf,
			tex->image,
			firstInit ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			firstInit ? 0 : VK_ACCESS_SHADER_READ_BIT,
			VK_ACCESS_TRANSFER_WRITE_BIT,
			firstInit ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT : VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT
		);

		VkBufferImageCopy region;
		memset(&region, 0, sizeof(region));
		region.bufferOffset = ((VkDeviceSize)ry * (VkDeviceSize)tex->width + (VkDeviceSize)rx) * 4u;
		region.bufferRowLength = (uint32_t)tex->width;
		region.bufferImageHeight = (uint32_t)tex->height;
		region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		region.imageSubresource.layerCount = 1;
		region.imageOffset.x = rx;
		region.imageOffset.y = ry;
		region.imageExtent.width = (uint32_t)rw;
		region.imageExtent.height = (uint32_t)rh;
		region.imageExtent.depth = 1;
		vkCmdCopyBufferToImage(ctx->uploadCmdBuf, tex->stagingBuf, tex->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

		compVkTransitionImage(
			ctx->uploadCmdBuf,
			tex->image,
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			VK_ACCESS_TRANSFER_WRITE_BIT,
			VK_ACCESS_SHADER_READ_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
		);
	}

	if (vkEndCommandBuffer(ctx->uploadCmdBuf) != VK_SUCCESS)
	{
		return false;
	}

	vkResetFences(ctx->device, 1, &ctx->uploadFence);

	VkSubmitInfo submit;
	memset(&submit, 0, sizeof(submit));
	submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &ctx->uploadCmdBuf;

	if (vkQueueSubmit(ctx->queue, 1, &submit, ctx->uploadFence) != VK_SUCCESS)
	{
		return false;
	}
	ctx->uploadPending = true;
	return true;
}

static bool submitSingleTimeUpload(CompVkContext *ctx, CompVkTexture *tex, bool firstInit)
{
	return submitSingleTimeUploadRect(ctx, tex, firstInit, 0, 0, tex->width, tex->height);
}

static CompVkTexture *tryCreateDmaBufTex(CompVkContext *ctx, Pixmap pixmap, int width, int height, int depth)
{
	if (!ctx->hasDri3 || !ctx->hasDmaBuf || ctx->pfnGetMemoryFdPropertiesKHR == NULL || ctx->xcb == NULL)
	{
		return NULL;
	}

	int dmabufFd = -1;
	uint32_t stride = 0;
	uint32_t offset = 0;
	uint64_t modifier = COMP_DRM_MOD_INVALID;

	if (ctx->hasDri3Modifiers)
	{
		xcb_dri3_buffers_from_pixmap_cookie_t cookie = xcb_dri3_buffers_from_pixmap(ctx->xcb, (xcb_pixmap_t)pixmap);
		xcb_dri3_buffers_from_pixmap_reply_t *reply = xcb_dri3_buffers_from_pixmap_reply(ctx->xcb, cookie, NULL);
		if (reply != NULL)
		{
			int *fds = xcb_dri3_buffers_from_pixmap_reply_fds(ctx->xcb, reply);
			uint32_t *strides = xcb_dri3_buffers_from_pixmap_strides(reply);
			uint32_t *offsets = xcb_dri3_buffers_from_pixmap_offsets(reply);

			bool valid = (reply->nfd == 1 && fds != NULL && strides != NULL && offsets != NULL && reply->bpp == 32);
			if (valid && reply->modifier != COMP_DRM_MOD_INVALID)
			{
				valid = ctx->hasDrmModifier && supportsDrmModifierSampled(ctx, VK_FORMAT_B8G8R8A8_UNORM, reply->modifier);
			}

			if (valid)
			{
				dmabufFd = fds[0];
				stride = strides[0];
				offset = offsets[0];
				modifier = reply->modifier;
			}
			else if (fds != NULL)
			{
				for (int i = 0; i < reply->nfd; i++)
				{
					if (fds[i] >= 0)
					{
						close(fds[i]);
					}
				}
			}
			free(reply);
		}
	}
	else
	{
		xcb_dri3_buffer_from_pixmap_cookie_t cookie = xcb_dri3_buffer_from_pixmap(ctx->xcb, (xcb_pixmap_t)pixmap);
		xcb_dri3_buffer_from_pixmap_reply_t *reply = xcb_dri3_buffer_from_pixmap_reply(ctx->xcb, cookie, NULL);
		if (reply != NULL)
		{
			int *fds = xcb_dri3_buffer_from_pixmap_reply_fds(ctx->xcb, reply);
			if (reply->nfd >= 1 && fds != NULL && reply->bpp == 32 && fds[0] >= 0)
			{
				dmabufFd = fds[0];
				stride = reply->stride;
				offset = 0;
				modifier = COMP_DRM_MOD_INVALID;
			}
			else if (fds != NULL)
			{
				for (int i = 0; i < reply->nfd; i++)
				{
					if (fds[i] >= 0)
					{
						close(fds[i]);
					}
				}
			}
			free(reply);
		}
	}

	if (dmabufFd < 0 || modifier == COMP_DRM_MOD_INVALID)
	{
		if (dmabufFd >= 0)
		{
			close(dmabufFd);
		}
		return NULL;
	}

	CompVkTexture *tex = calloc(1, sizeof(CompVkTexture));
	if (tex == NULL)
	{
		close(dmabufFd);
		return NULL;
	}

	tex->width = width;
	tex->height = height;
	tex->depth = depth;
	tex->isDmaBuf = true;

	VkSubresourceLayout planeLayout;
	memset(&planeLayout, 0, sizeof(planeLayout));
	planeLayout.offset = offset;
	planeLayout.rowPitch = stride;

	VkImageDrmFormatModifierExplicitCreateInfoEXT modInfo;
	memset(&modInfo, 0, sizeof(modInfo));
	modInfo.sType = VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT;
	modInfo.drmFormatModifier = modifier;
	modInfo.drmFormatModifierPlaneCount = 1;
	modInfo.pPlaneLayouts = &planeLayout;

	bool useExplicitMod = (modifier != COMP_DRM_MOD_INVALID);

	VkExternalMemoryImageCreateInfo extInfo;
	memset(&extInfo, 0, sizeof(extInfo));
	extInfo.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO;
	extInfo.pNext = useExplicitMod ? &modInfo : NULL;
	extInfo.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;

	VkImageCreateInfo imgInfo;
	memset(&imgInfo, 0, sizeof(imgInfo));
	imgInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	imgInfo.pNext = &extInfo;
	imgInfo.imageType = VK_IMAGE_TYPE_2D;
	imgInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
	imgInfo.extent.width = (uint32_t)width;
	imgInfo.extent.height = (uint32_t)height;
	imgInfo.extent.depth = 1;
	imgInfo.mipLevels = 1;
	imgInfo.arrayLayers = 1;
	imgInfo.samples = VK_SAMPLE_COUNT_1_BIT;
	imgInfo.tiling = useExplicitMod ? VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT : VK_IMAGE_TILING_OPTIMAL;
	imgInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT;
	imgInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	imgInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	if (vkCreateImage(ctx->device, &imgInfo, NULL, &tex->image) != VK_SUCCESS)
	{
		close(dmabufFd);
		free(tex);
		return NULL;
	}

	VkMemoryFdPropertiesKHR fdProps;
	memset(&fdProps, 0, sizeof(fdProps));
	fdProps.sType = VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR;
	if (ctx->pfnGetMemoryFdPropertiesKHR(ctx->device, VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT, dmabufFd, &fdProps) != VK_SUCCESS)
	{
		vkDestroyImage(ctx->device, tex->image, NULL);
		close(dmabufFd);
		free(tex);
		return NULL;
	}

	VkMemoryRequirements memReq;
	vkGetImageMemoryRequirements(ctx->device, tex->image, &memReq);
	uint32_t memIdx = compVkFindMemoryType(ctx->physDevice, memReq.memoryTypeBits & fdProps.memoryTypeBits, 0);
	if (memIdx == UINT32_MAX)
	{
		vkDestroyImage(ctx->device, tex->image, NULL);
		close(dmabufFd);
		free(tex);
		return NULL;
	}

	VkMemoryDedicatedAllocateInfo dedInfo;
	memset(&dedInfo, 0, sizeof(dedInfo));
	dedInfo.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO;
	dedInfo.image = tex->image;

	VkImportMemoryFdInfoKHR importInfo;
	memset(&importInfo, 0, sizeof(importInfo));
	importInfo.sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR;
	importInfo.pNext = &dedInfo;
	importInfo.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
	importInfo.fd = dmabufFd;

	VkMemoryAllocateInfo allocInfo;
	memset(&allocInfo, 0, sizeof(allocInfo));
	allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocInfo.pNext = &importInfo;
	allocInfo.allocationSize = memReq.size;
	allocInfo.memoryTypeIndex = memIdx;

	if (vkAllocateMemory(ctx->device, &allocInfo, NULL, &tex->memory) != VK_SUCCESS)
	{
		vkDestroyImage(ctx->device, tex->image, NULL);
		close(dmabufFd);
		free(tex);
		return NULL;
	}

	if (vkBindImageMemory(ctx->device, tex->image, tex->memory, 0) != VK_SUCCESS)
	{
		vkFreeMemory(ctx->device, tex->memory, NULL);
		vkDestroyImage(ctx->device, tex->image, NULL);
		free(tex);
		return NULL;
	}

	VkImageViewCreateInfo viewInfo;
	memset(&viewInfo, 0, sizeof(viewInfo));
	viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	viewInfo.image = tex->image;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
	viewInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
	viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	viewInfo.subresourceRange.levelCount = 1;
	viewInfo.subresourceRange.layerCount = 1;

	if (vkCreateImageView(ctx->device, &viewInfo, NULL, &tex->view) != VK_SUCCESS)
	{
		vkFreeMemory(ctx->device, tex->memory, NULL);
		vkDestroyImage(ctx->device, tex->image, NULL);
		free(tex);
		return NULL;
	}

	tex->descSet = compVkAllocImageDescSet(ctx, tex->view);
	if (tex->descSet == VK_NULL_HANDLE)
	{
		vkDestroyImageView(ctx->device, tex->view, NULL);
		vkFreeMemory(ctx->device, tex->memory, NULL);
		vkDestroyImage(ctx->device, tex->image, NULL);
		free(tex);
		return NULL;
	}

	tex->needsAcquireBarrier = true;
	return tex;
}

static bool copyPixmapToStaging(CompVkContext *ctx, CompVkTexture *tex, Pixmap pixmap)
{
	return compVkCopyPixmapRectToStaging(ctx, tex, pixmap, 0, 0, tex->width, tex->height);
}

static CompVkTexture *createStagingTex(CompVkContext *ctx, Pixmap pixmap, int width, int height, int depth)
{
	CompVkTexture *tex = calloc(1, sizeof(CompVkTexture));
	if (tex == NULL)
	{
		return NULL;
	}

	tex->width = width;
	tex->height = height;
	tex->depth = depth;
	tex->isDmaBuf = false;
	tex->stagingSize = (VkDeviceSize)width * (VkDeviceSize)height * 4u;

	VkBufferCreateInfo bufInfo;
	memset(&bufInfo, 0, sizeof(bufInfo));
	bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	bufInfo.size = tex->stagingSize;
	bufInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
	bufInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	if (vkCreateBuffer(ctx->device, &bufInfo, NULL, &tex->stagingBuf) != VK_SUCCESS)
	{
		free(tex);
		return NULL;
	}

	VkMemoryRequirements bufReq;
	vkGetBufferMemoryRequirements(ctx->device, tex->stagingBuf, &bufReq);
	uint32_t bufMemIdx = compVkFindMemoryType(
		ctx->physDevice,
		bufReq.memoryTypeBits,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
	);
	if (bufMemIdx == UINT32_MAX)
	{
		vkDestroyBuffer(ctx->device, tex->stagingBuf, NULL);
		free(tex);
		return NULL;
	}

	VkMemoryAllocateInfo bufAlloc;
	memset(&bufAlloc, 0, sizeof(bufAlloc));
	bufAlloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	bufAlloc.allocationSize = bufReq.size;
	bufAlloc.memoryTypeIndex = bufMemIdx;

	if (vkAllocateMemory(ctx->device, &bufAlloc, NULL, &tex->stagingMem) != VK_SUCCESS ||
		vkBindBufferMemory(ctx->device, tex->stagingBuf, tex->stagingMem, 0) != VK_SUCCESS ||
		vkMapMemory(ctx->device, tex->stagingMem, 0, tex->stagingSize, 0, &tex->stagingPtr) != VK_SUCCESS)
	{
		if (tex->stagingMem != VK_NULL_HANDLE)
		{
			vkFreeMemory(ctx->device, tex->stagingMem, NULL);
		}
		vkDestroyBuffer(ctx->device, tex->stagingBuf, NULL);
		free(tex);
		return NULL;
	}

	VkImageCreateInfo imgInfo;
	memset(&imgInfo, 0, sizeof(imgInfo));
	imgInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	imgInfo.imageType = VK_IMAGE_TYPE_2D;
	imgInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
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

	if (vkCreateImage(ctx->device, &imgInfo, NULL, &tex->image) != VK_SUCCESS)
	{
		vkUnmapMemory(ctx->device, tex->stagingMem);
		vkFreeMemory(ctx->device, tex->stagingMem, NULL);
		vkDestroyBuffer(ctx->device, tex->stagingBuf, NULL);
		free(tex);
		return NULL;
	}

	VkMemoryRequirements imgReq;
	vkGetImageMemoryRequirements(ctx->device, tex->image, &imgReq);
	uint32_t imgMemIdx = compVkFindMemoryType(ctx->physDevice, imgReq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	if (imgMemIdx == UINT32_MAX)
	{
		imgMemIdx = compVkFindMemoryType(ctx->physDevice, imgReq.memoryTypeBits, 0);
	}

	VkMemoryAllocateInfo imgAlloc;
	memset(&imgAlloc, 0, sizeof(imgAlloc));
	imgAlloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	imgAlloc.allocationSize = imgReq.size;
	imgAlloc.memoryTypeIndex = imgMemIdx;

	if (imgMemIdx == UINT32_MAX ||
		vkAllocateMemory(ctx->device, &imgAlloc, NULL, &tex->memory) != VK_SUCCESS ||
		vkBindImageMemory(ctx->device, tex->image, tex->memory, 0) != VK_SUCCESS)
	{
		vkUnmapMemory(ctx->device, tex->stagingMem);
		vkFreeMemory(ctx->device, tex->stagingMem, NULL);
		vkDestroyBuffer(ctx->device, tex->stagingBuf, NULL);
		if (tex->memory != VK_NULL_HANDLE)
		{
			vkFreeMemory(ctx->device, tex->memory, NULL);
		}
		vkDestroyImage(ctx->device, tex->image, NULL);
		free(tex);
		return NULL;
	}

	VkImageViewCreateInfo viewInfo;
	memset(&viewInfo, 0, sizeof(viewInfo));
	viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	viewInfo.image = tex->image;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
	viewInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
	viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	viewInfo.subresourceRange.levelCount = 1;
	viewInfo.subresourceRange.layerCount = 1;

	if (vkCreateImageView(ctx->device, &viewInfo, NULL, &tex->view) != VK_SUCCESS)
	{
		vkUnmapMemory(ctx->device, tex->stagingMem);
		vkFreeMemory(ctx->device, tex->stagingMem, NULL);
		vkDestroyBuffer(ctx->device, tex->stagingBuf, NULL);
		vkFreeMemory(ctx->device, tex->memory, NULL);
		vkDestroyImage(ctx->device, tex->image, NULL);
		free(tex);
		return NULL;
	}

	tex->descSet = compVkAllocImageDescSet(ctx, tex->view);
	if (tex->descSet == VK_NULL_HANDLE || !copyPixmapToStaging(ctx, tex, pixmap) || !submitSingleTimeUpload(ctx, tex, true))
	{
		if (tex->descSet != VK_NULL_HANDLE)
		{
			compVkFreeDescSet(ctx, tex->descSet);
		}
		vkDestroyImageView(ctx->device, tex->view, NULL);
		vkFreeMemory(ctx->device, tex->memory, NULL);
		vkDestroyImage(ctx->device, tex->image, NULL);
		vkUnmapMemory(ctx->device, tex->stagingMem);
		vkFreeMemory(ctx->device, tex->stagingMem, NULL);
		vkDestroyBuffer(ctx->device, tex->stagingBuf, NULL);
		free(tex);
		return NULL;
	}

	return tex;
}

void *compVkTexCreate(WmComp *comp, Pixmap pixmap, int width, int height, int depth)
{
	if (comp == NULL || comp->backendData == NULL || pixmap == None || width <= 0 || height <= 0)
	{
		return NULL;
	}
	CompVkContext *ctx = (CompVkContext *)comp->backendData;

	CompVkTexture *dmabuf = tryCreateDmaBufTex(ctx, pixmap, width, height, depth);
	if (dmabuf != NULL)
	{
		return dmabuf;
	}

	return createStagingTex(ctx, pixmap, width, height, depth);
}

void compVkTexUpdate(WmComp *comp, void *texHandle, Pixmap pixmap, int width, int height, int depth)
{
	compVkTexUpdateRegion(comp, texHandle, pixmap, width, height, depth, 0, 0, width, height);
}

void compVkTexUpdateRegion(
	WmComp *comp,
	void *texHandle,
	Pixmap pixmap,
	int width,
	int height,
	int depth,
	int rx,
	int ry,
	int rw,
	int rh
)
{
	if (comp == NULL || comp->backendData == NULL || texHandle == NULL || pixmap == None)
	{
		return;
	}
	CompVkContext *ctx = (CompVkContext *)comp->backendData;
	CompVkTexture *tex = (CompVkTexture *)texHandle;
	if (tex->width != width || tex->height != height || tex->depth != depth)
	{
		return;
	}
	if (tex->isDmaBuf)
	{
		tex->needsAcquireBarrier = true;
		return;
	}

	if (rx < 0)
	{
		rw += rx;
		rx = 0;
	}
	if (ry < 0)
	{
		rh += ry;
		ry = 0;
	}
	if (rx + rw > width)
	{
		rw = width - rx;
	}
	if (ry + rh > height)
	{
		rh = height - ry;
	}
	if (rw <= 0 || rh <= 0)
	{
		return;
	}

	if (ctx->uploadPending)
	{
		VkResult waitRes = vkWaitForFences(ctx->device, 1, &ctx->uploadFence, VK_TRUE, 2000000000ULL);
		if (waitRes != VK_SUCCESS)
		{
			return;
		}
		ctx->uploadPending = false;
	}
	if (compVkCopyPixmapRectToStaging(ctx, tex, pixmap, rx, ry, rw, rh))
	{
		submitSingleTimeUploadRect(ctx, tex, false, rx, ry, rw, rh);
	}
}

void compVkTexDestroy(WmComp *comp, void *texHandle)
{
	if (comp == NULL || comp->backendData == NULL || texHandle == NULL)
	{
		return;
	}
	CompVkContext *ctx = (CompVkContext *)comp->backendData;
	CompVkTexture *tex = (CompVkTexture *)texHandle;

	if (ctx->inFlightPending)
	{
		if (vkWaitForFences(ctx->device, 1, &ctx->inFlightFence, VK_TRUE, 2000000000ULL) == VK_SUCCESS)
		{
			ctx->inFlightPending = false;
		}
	}

	if (tex->descSet != VK_NULL_HANDLE)
	{
		compVkFreeDescSet(ctx, tex->descSet);
	}
	if (tex->view != VK_NULL_HANDLE)
	{
		vkDestroyImageView(ctx->device, tex->view, NULL);
	}
	if (tex->image != VK_NULL_HANDLE)
	{
		vkDestroyImage(ctx->device, tex->image, NULL);
	}
	if (tex->memory != VK_NULL_HANDLE)
	{
		vkFreeMemory(ctx->device, tex->memory, NULL);
	}
	if (tex->stagingPtr != NULL)
	{
		vkUnmapMemory(ctx->device, tex->stagingMem);
	}
	if (tex->stagingBuf != VK_NULL_HANDLE)
	{
		vkDestroyBuffer(ctx->device, tex->stagingBuf, NULL);
	}
	if (tex->stagingMem != VK_NULL_HANDLE)
	{
		vkFreeMemory(ctx->device, tex->stagingMem, NULL);
	}
	free(tex);
}
