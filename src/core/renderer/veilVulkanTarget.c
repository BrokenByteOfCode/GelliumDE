#include "renderer/veilVulkanTargetInternal.h"

#include <X11/Xutil.h>
#include <stdlib.h>
#include <string.h>

void *veilVulkanTargetCreate(VeilVulkanContext *ctx, Window window, Visual *visual, int depth, int width, int height)
{
	if (ctx == NULL || window == None || visual == NULL)
	{
		return NULL;
	}

	VisualID visualId = XVisualIDFromVisual(visual);
	if (vkGetPhysicalDeviceXlibPresentationSupportKHR(ctx->physDevice, ctx->queueFamily, ctx->display, visualId) != VK_TRUE)
	{
		return NULL;
	}

	VkXlibSurfaceCreateInfoKHR surfInfo;
	memset(&surfInfo, 0, sizeof(surfInfo));
	surfInfo.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
	surfInfo.dpy = ctx->display;
	surfInfo.window = window;

	VkSurfaceKHR surface = VK_NULL_HANDLE;
	if (vkCreateXlibSurfaceKHR(ctx->instance, &surfInfo, NULL, &surface) != VK_SUCCESS)
	{
		return NULL;
	}

	VkBool32 supported = VK_FALSE;
	if (vkGetPhysicalDeviceSurfaceSupportKHR(ctx->physDevice, ctx->queueFamily, surface, &supported) != VK_SUCCESS || supported != VK_TRUE)
	{
		vkDestroySurfaceKHR(ctx->instance, surface, NULL);
		return NULL;
	}

	uint32_t fmtCount = 0;
	if (vkGetPhysicalDeviceSurfaceFormatsKHR(ctx->physDevice, surface, &fmtCount, NULL) != VK_SUCCESS || fmtCount == 0)
	{
		vkDestroySurfaceKHR(ctx->instance, surface, NULL);
		return NULL;
	}

	VkSurfaceFormatKHR fmts[32];
	if (fmtCount > 32)
	{
		fmtCount = 32;
	}
	vkGetPhysicalDeviceSurfaceFormatsKHR(ctx->physDevice, surface, &fmtCount, fmts);

	bool foundFormat = false;
	VkFormat chosenFmt = VK_FORMAT_B8G8R8A8_UNORM;
	VkColorSpaceKHR chosenSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
	for (uint32_t i = 0; i < fmtCount; i++)
	{
		if (fmts[i].format == VK_FORMAT_B8G8R8A8_UNORM)
		{
			chosenFmt = fmts[i].format;
			chosenSpace = fmts[i].colorSpace;
			foundFormat = true;
			break;
		}
	}

	if (!foundFormat)
	{
		vkDestroySurfaceKHR(ctx->instance, surface, NULL);
		return NULL;
	}

	VulkanTarget *t = calloc(1, sizeof(VulkanTarget));
	if (t == NULL)
	{
		vkDestroySurfaceKHR(ctx->instance, surface, NULL);
		return NULL;
	}

	t->window = window;
	t->visual = visual;
	t->depth = depth;
	t->width = width;
	t->height = height;
	t->surface = surface;
	t->format = chosenFmt;
	t->colorSpace = chosenSpace;
	t->swapchainDirty = true;

	VkCommandBufferAllocateInfo cbInfo;
	memset(&cbInfo, 0, sizeof(cbInfo));
	cbInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	cbInfo.commandPool = ctx->commandPool;
	cbInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	cbInfo.commandBufferCount = 1;

	VkSemaphoreCreateInfo semInfo;
	memset(&semInfo, 0, sizeof(semInfo));
	semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

	VkFenceCreateInfo fenceInfo;
	memset(&fenceInfo, 0, sizeof(fenceInfo));
	fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;

	if (vkAllocateCommandBuffers(ctx->device, &cbInfo, &t->cmdBuf) != VK_SUCCESS ||
		vkCreateSemaphore(ctx->device, &semInfo, NULL, &t->imageAvailableSem) != VK_SUCCESS ||
		vkCreateSemaphore(ctx->device, &semInfo, NULL, &t->renderFinishedSem) != VK_SUCCESS ||
		vkCreateFence(ctx->device, &fenceInfo, NULL, &t->inFlightFence) != VK_SUCCESS ||
		!veilVulkanTargetEnsureInstanceBuffer(ctx, t, 1024) ||
		!veilVulkanTargetRebuildSwapchain(ctx, t, true))
	{
		veilVulkanTargetDestroy(ctx, t);
		return NULL;
	}

	return t;
}

void veilVulkanTargetDestroy(VeilVulkanContext *ctx, void *impl)
{
	VulkanTarget *t = (VulkanTarget *)impl;
	if (t == NULL)
	{
		return;
	}

	veilVulkanTargetWaitIdle(ctx, t);
	vkQueueWaitIdle(ctx->queue);
	veilVulkanTargetDestroyInstanceBuffer(ctx, t);
	veilVulkanTargetDestroySwapchainViews(ctx, t);

	if (t->inFlightFence != VK_NULL_HANDLE)
	{
		vkDestroyFence(ctx->device, t->inFlightFence, NULL);
	}
	if (t->renderFinishedSem != VK_NULL_HANDLE)
	{
		vkDestroySemaphore(ctx->device, t->renderFinishedSem, NULL);
	}
	if (t->imageAvailableSem != VK_NULL_HANDLE)
	{
		vkDestroySemaphore(ctx->device, t->imageAvailableSem, NULL);
	}
	if (t->cmdBuf != VK_NULL_HANDLE)
	{
		vkFreeCommandBuffers(ctx->device, ctx->commandPool, 1, &t->cmdBuf);
	}
	if (t->swapchain != VK_NULL_HANDLE)
	{
		vkDestroySwapchainKHR(ctx->device, t->swapchain, NULL);
	}
	if (t->surface != VK_NULL_HANDLE)
	{
		vkDestroySurfaceKHR(ctx->instance, t->surface, NULL);
	}

	free(t);
}

bool veilVulkanTargetResize(VeilVulkanContext *ctx, void *impl, int width, int height)
{
	(void)ctx;
	VulkanTarget *t = (VulkanTarget *)impl;
	if (t == NULL)
	{
		return false;
	}

	t->width = width;
	t->height = height;
	t->swapchainDirty = true;
	return true;
}

void veilVulkanTargetGetSize(const void *impl, int *outWidth, int *outHeight)
{
	const VulkanTarget *t = (const VulkanTarget *)impl;
	if (t == NULL)
	{
		return;
	}
	int w = (t->swapchain != VK_NULL_HANDLE && !t->swapchainDirty && t->extent.width > 0) ? (int)t->extent.width : t->width;
	int h = (t->swapchain != VK_NULL_HANDLE && !t->swapchainDirty && t->extent.height > 0) ? (int)t->extent.height : t->height;
	if (outWidth != NULL && w > 0)
	{
		*outWidth = w;
	}
	if (outHeight != NULL && h > 0)
	{
		*outHeight = h;
	}
}

bool veilVulkanTargetSubmit(VeilVulkanContext *ctx, void *impl, const VeilCanvas *canvas)
{
	VulkanTarget *t = (VulkanTarget *)impl;
	if (t == NULL || canvas == NULL)
	{
		return false;
	}

	ctx->frameCounter++;
	veilVulkanTargetWaitIdle(ctx, t);
	veilVulkanSyncAtlas(ctx, canvas->font);

	if (!veilVulkanTargetEnsureInstanceBuffer(ctx, t, canvas->cmdCount > 0 ? canvas->cmdCount : 1))
	{
		return false;
	}

	VkDescriptorSet *cmdSets = NULL;
	if (canvas->cmdCount > 0)
	{
		cmdSets = malloc((size_t)canvas->cmdCount * sizeof(VkDescriptorSet));
		if (cmdSets == NULL)
		{
			return false;
		}
	}

	for (int i = 0; i < canvas->cmdCount; i++)
	{
		const VeilDrawCmd *c = &canvas->cmds[i];
		VeilGpuQuad *q = &t->instMapped[i];
		q->rect[0] = c->x;
		q->rect[1] = c->y;
		q->rect[2] = c->w;
		q->rect[3] = c->h;
		q->clip[0] = c->clip.x;
		q->clip[1] = c->clip.y;
		q->clip[2] = c->clip.w;
		q->clip[3] = c->clip.h;
		q->color0[0] = (float)c->color0.r;
		q->color0[1] = (float)c->color0.g;
		q->color0[2] = (float)c->color0.b;
		q->color0[3] = (float)c->color0.a;
		q->color1[0] = (float)c->color1.r;
		q->color1[1] = (float)c->color1.g;
		q->color1[2] = (float)c->color1.b;
		q->color1[3] = (float)c->color1.a;
		q->uv[0] = c->u0;
		q->uv[1] = c->v0;
		q->uv[2] = c->u1;
		q->uv[3] = c->v1;
		q->style[0] = (float)c->kind;
		q->style[1] = c->radius;
		q->style[2] = c->strokeWidth;
		q->style[3] = c->angleRad;

		if (c->kind == VEIL_CMD_IMAGE && c->image != NULL)
		{
			cmdSets[i] = veilVulkanResolveImageDescSet(ctx, c->image);
		}
		else
		{
			cmdSets[i] = ctx->defaultDescSet;
		}
	}

	bool rebuiltThisFrame = false;
	for (int attempt = 0; attempt < 2; attempt++)
	{
		if (t->swapchainDirty || t->swapchain == VK_NULL_HANDLE)
		{
			if (!veilVulkanTargetRebuildSwapchain(ctx, t, false))
			{
				free(cmdSets);
				return false;
			}
			rebuiltThisFrame = true;
		}

		uint32_t imgIdx = 0;
		VkResult acq = vkAcquireNextImageKHR(ctx->device, t->swapchain, 1000000000ULL, t->imageAvailableSem, VK_NULL_HANDLE, &imgIdx);
		if (acq == VK_ERROR_OUT_OF_DATE_KHR)
		{
			if (!veilVulkanTargetRebuildSwapchain(ctx, t, true))
			{
				free(cmdSets);
				return false;
			}
			rebuiltThisFrame = true;
			continue;
		}

		if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR)
		{
			t->swapchainDirty = true;
			free(cmdSets);
			return false;
		}

		vkResetCommandBuffer(t->cmdBuf, 0);
		VkCommandBufferBeginInfo beginInfo;
		memset(&beginInfo, 0, sizeof(beginInfo));
		beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
		beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		vkBeginCommandBuffer(t->cmdBuf, &beginInfo);

		float ca = (float)canvas->clearColor.a;
		VkClearValue clearVal;
		clearVal.color.float32[0] = (float)canvas->clearColor.r * ca;
		clearVal.color.float32[1] = (float)canvas->clearColor.g * ca;
		clearVal.color.float32[2] = (float)canvas->clearColor.b * ca;
		clearVal.color.float32[3] = ca;

		VkRenderPassBeginInfo rpBegin;
		memset(&rpBegin, 0, sizeof(rpBegin));
		rpBegin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
		rpBegin.renderPass = ctx->renderPass;
		rpBegin.framebuffer = t->framebuffers[imgIdx];
		rpBegin.renderArea.extent = t->extent;
		rpBegin.clearValueCount = 1;
		rpBegin.pClearValues = &clearVal;

		vkCmdBeginRenderPass(t->cmdBuf, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);
		vkCmdBindPipeline(t->cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, ctx->pipeline);

		VkViewport vp = { 0.0f, 0.0f, (float)t->extent.width, (float)t->extent.height, 0.0f, 1.0f };
		VkRect2D scissor = { { 0, 0 }, t->extent };
		vkCmdSetViewport(t->cmdBuf, 0, 1, &vp);
		vkCmdSetScissor(t->cmdBuf, 0, 1, &scissor);

		float pushViewport[2] = { (float)t->extent.width, (float)t->extent.height };
		vkCmdPushConstants(t->cmdBuf, ctx->pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(pushViewport), pushViewport);

		if (canvas->cmdCount > 0)
		{
			VkDeviceSize offset = 0;
			vkCmdBindVertexBuffers(t->cmdBuf, 0, 1, &t->instBuffer, &offset);

			int batchStart = 0;
			while (batchStart < canvas->cmdCount)
			{
				VkDescriptorSet set = cmdSets[batchStart];
				int batchEnd = batchStart + 1;
				while (batchEnd < canvas->cmdCount && cmdSets[batchEnd] == set)
				{
					batchEnd++;
				}

				vkCmdBindDescriptorSets(t->cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, ctx->pipelineLayout, 0, 1, &set, 0, NULL);
				vkCmdDraw(t->cmdBuf, 6, (uint32_t)(batchEnd - batchStart), 0, (uint32_t)batchStart);
				batchStart = batchEnd;
			}
		}

		vkCmdEndRenderPass(t->cmdBuf);
		vkEndCommandBuffer(t->cmdBuf);

		vkResetFences(ctx->device, 1, &t->inFlightFence);
		VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		VkSubmitInfo submitInfo;
		memset(&submitInfo, 0, sizeof(submitInfo));
		submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
		submitInfo.waitSemaphoreCount = 1;
		submitInfo.pWaitSemaphores = &t->imageAvailableSem;
		submitInfo.pWaitDstStageMask = &waitStage;
		submitInfo.commandBufferCount = 1;
		submitInfo.pCommandBuffers = &t->cmdBuf;
		submitInfo.signalSemaphoreCount = 1;
		submitInfo.pSignalSemaphores = &t->renderFinishedSem;

		if (vkQueueSubmit(ctx->queue, 1, &submitInfo, t->inFlightFence) != VK_SUCCESS)
		{
			t->swapchainDirty = true;
			free(cmdSets);
			return false;
		}

		t->hasSubmitted = true;

		VkPresentInfoKHR presentInfo;
		memset(&presentInfo, 0, sizeof(presentInfo));
		presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
		presentInfo.waitSemaphoreCount = 1;
		presentInfo.pWaitSemaphores = &t->renderFinishedSem;
		presentInfo.swapchainCount = 1;
		presentInfo.pSwapchains = &t->swapchain;
		presentInfo.pImageIndices = &imgIdx;

		VkResult pres = vkQueuePresentKHR(ctx->queue, &presentInfo);
		if (pres == VK_ERROR_OUT_OF_DATE_KHR)
		{
			if (!veilVulkanTargetRebuildSwapchain(ctx, t, true))
			{
				free(cmdSets);
				return false;
			}
			rebuiltThisFrame = true;
			continue;
		}

		if (rebuiltThisFrame)
		{
			veilVulkanTargetWaitIdle(ctx, t);
		}

		if (pres == VK_SUBOPTIMAL_KHR || acq == VK_SUBOPTIMAL_KHR)
		{
			VkSurfaceCapabilitiesKHR checkCaps;
			if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx->physDevice, t->surface, &checkCaps) == VK_SUCCESS)
			{
				if (checkCaps.currentExtent.width != t->extent.width || checkCaps.currentExtent.height != t->extent.height)
				{
					t->swapchainDirty = true;
				}
			}
		}

		free(cmdSets);
		return pres == VK_SUCCESS || pres == VK_SUBOPTIMAL_KHR;
	}

	free(cmdSets);
	return false;
}
