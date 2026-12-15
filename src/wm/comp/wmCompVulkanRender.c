#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompVulkanInternal.h"

#include <math.h>
#include <string.h>
#include <time.h>

static double vkNowMs(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec * 1e-6;
}

static void setViewportAndScissor(VkCommandBuffer cmd, int w, int h, VkRect2D scissor)
{
	VkViewport vp;
	vp.x = 0.0f;
	vp.y = 0.0f;
	vp.width = (float)w;
	vp.height = (float)h;
	vp.minDepth = 0.0f;
	vp.maxDepth = 1.0f;
	vkCmdSetViewport(cmd, 0, 1, &vp);
	vkCmdSetScissor(cmd, 0, 1, &scissor);
}

static VkRect2D clampScissor(float x, float y, float w, float h, int maxW, int maxH)
{
	int x0 = (int)floorf(x);
	int y0 = (int)floorf(y);
	int x1 = (int)ceilf(x + w);
	int y1 = (int)ceilf(y + h);
	if (x0 < 0)
	{
		x0 = 0;
	}
	if (y0 < 0)
	{
		y0 = 0;
	}
	if (x1 > maxW)
	{
		x1 = maxW;
	}
	if (y1 > maxH)
	{
		y1 = maxH;
	}
	VkRect2D r;
	r.offset.x = x0;
	r.offset.y = y0;
	r.extent.width = (uint32_t)(x1 > x0 ? x1 - x0 : 0);
	r.extent.height = (uint32_t)(y1 > y0 ? y1 - y0 : 0);
	return r;
}

static void beginScenePass(CompVkContext *ctx, VkCommandBuffer cmd, bool clear)
{
	VkClearValue clearVal;
	clearVal.color.float32[0] = 0.06f;
	clearVal.color.float32[1] = 0.08f;
	clearVal.color.float32[2] = 0.11f;
	clearVal.color.float32[3] = 1.0f;

	VkRenderPassBeginInfo rp;
	memset(&rp, 0, sizeof(rp));
	rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	rp.renderPass = clear ? ctx->passClear : ctx->passLoad;
	rp.framebuffer = clear ? ctx->scene.fbClear : ctx->scene.fbLoad;
	rp.renderArea.extent.width = (uint32_t)ctx->scene.width;
	rp.renderArea.extent.height = (uint32_t)ctx->scene.height;
	rp.clearValueCount = clear ? 1u : 0u;
	rp.pClearValues = clear ? &clearVal : NULL;

	vkCmdBeginRenderPass(cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);

	VkRect2D full;
	full.offset.x = 0;
	full.offset.y = 0;
	full.extent.width = (uint32_t)ctx->scene.width;
	full.extent.height = (uint32_t)ctx->scene.height;
	setViewportAndScissor(cmd, ctx->scene.width, ctx->scene.height, full);
}

static void runBlurPass(
	CompVkContext *ctx,
	VkCommandBuffer cmd,
	VkPipeline pipe,
	const CompVkOffscreen *src,
	const CompVkOffscreen *dst,
	VkRect2D scissor,
	float offsetScale
)
{
	VkRenderPassBeginInfo rp;
	memset(&rp, 0, sizeof(rp));
	rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	rp.renderPass = ctx->passBlur;
	rp.framebuffer = dst->fbClear;
	rp.renderArea.extent.width = (uint32_t)dst->width;
	rp.renderArea.extent.height = (uint32_t)dst->height;

	vkCmdBeginRenderPass(cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);
	setViewportAndScissor(cmd, dst->width, dst->height, scissor);
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ctx->pipeLayout, 0, 1, &src->descSet, 0, NULL);

	CompVkPush push;
	memset(&push, 0, sizeof(push));
	push.dstRect[0] = 0.0f;
	push.dstRect[1] = 0.0f;
	push.dstRect[2] = (float)dst->width;
	push.dstRect[3] = (float)dst->height;
	push.uvRect[0] = 0.0f;
	push.uvRect[1] = 0.0f;
	push.uvRect[2] = 1.0f;
	push.uvRect[3] = 1.0f;
	push.viewport[0] = (float)dst->width;
	push.viewport[1] = (float)dst->height;
	push.viewport[2] = 0.0f;
	push.viewport[3] = 1.0f;
	push.params[0] = 0.0f;
	push.params[1] = 0.0f;
	push.params[2] = offsetScale / (float)src->width;
	push.params[3] = offsetScale / (float)src->height;
	vkCmdPushConstants(cmd, ctx->pipeLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
	vkCmdDraw(cmd, 6, 1, 0, 0);
	vkCmdEndRenderPass(cmd);
}

static void runDualKawaseForRect(CompVkContext *ctx, VkCommandBuffer cmd, float x, float y, float w, float h)
{
	float pad = 64.0f;
	VkRect2D halfSc = clampScissor(
		(x - pad) * 0.5f,
		(y - pad) * 0.5f,
		(w + pad * 2.0f) * 0.5f,
		(h + pad * 2.0f) * 0.5f,
		ctx->blurHalf.width,
		ctx->blurHalf.height
	);
	VkRect2D qtrSc = clampScissor(
		(x - pad) * 0.25f,
		(y - pad) * 0.25f,
		(w + pad * 2.0f) * 0.25f,
		(h + pad * 2.0f) * 0.25f,
		ctx->blurQuarter.width,
		ctx->blurQuarter.height
	);
	VkRect2D eighthSc = clampScissor(
		(x - pad) * 0.125f,
		(y - pad) * 0.125f,
		(w + pad * 2.0f) * 0.125f,
		(h + pad * 2.0f) * 0.125f,
		ctx->blurEighth.width,
		ctx->blurEighth.height
	);

	runBlurPass(ctx, cmd, ctx->pipeBlurDown, &ctx->scene, &ctx->blurHalf, halfSc, 1.8f);
	runBlurPass(ctx, cmd, ctx->pipeBlurDown, &ctx->blurHalf, &ctx->blurQuarter, qtrSc, 2.2f);
	runBlurPass(ctx, cmd, ctx->pipeBlurDown, &ctx->blurQuarter, &ctx->blurEighth, eighthSc, 2.4f);
	runBlurPass(ctx, cmd, ctx->pipeBlurUp, &ctx->blurEighth, &ctx->blurQuarter, qtrSc, 2.2f);
	runBlurPass(ctx, cmd, ctx->pipeBlurUp, &ctx->blurQuarter, &ctx->blurHalf, halfSc, 1.8f);
}

static void drawShadowItem(CompVkContext *ctx, VkCommandBuffer cmd, const WmCompDrawItem *item)
{
	float pad = item->shadowRadius * 1.4f;
	float bx = item->x + item->shadowOffsetX;
	float by = item->y + item->shadowOffsetY;

	CompVkPush push;
	memset(&push, 0, sizeof(push));
	push.dstRect[0] = bx - pad;
	push.dstRect[1] = by - pad;
	push.dstRect[2] = item->w + pad * 2.0f;
	push.dstRect[3] = item->h + pad * 2.0f;
	push.uvRect[0] = bx;
	push.uvRect[1] = by;
	push.uvRect[2] = item->w;
	push.uvRect[3] = item->h;
	push.viewport[0] = (float)ctx->scene.width;
	push.viewport[1] = (float)ctx->scene.height;
	push.viewport[2] = item->cornerRadius;
	push.viewport[3] = item->opacity;
	push.params[0] = item->shadowRadius;
	push.params[1] = item->shadowOpacity;
	push.params[2] = 0.0f;
	push.params[3] = 0.0f;

	VkRect2D shadowSc = clampScissor(
		item->shadowClipX,
		item->shadowClipY,
		item->shadowClipW,
		item->shadowClipH,
		ctx->scene.width,
		ctx->scene.height
	);
	vkCmdSetScissor(cmd, 0, 1, &shadowSc);
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ctx->pipeShadow);
	vkCmdPushConstants(cmd, ctx->pipeLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
	vkCmdDraw(cmd, 6, 1, 0, 0);

	VkRect2D full;
	full.offset.x = 0;
	full.offset.y = 0;
	full.extent.width = (uint32_t)ctx->scene.width;
	full.extent.height = (uint32_t)ctx->scene.height;
	vkCmdSetScissor(cmd, 0, 1, &full);
}

static void drawQuadTextured(
	CompVkContext *ctx,
	VkCommandBuffer cmd,
	VkDescriptorSet descSet,
	float x,
	float y,
	float w,
	float h,
	float u0,
	float v0,
	float u1,
	float v1,
	float radius,
	float opacity,
	bool hasAlpha,
	float borderWidth,
	float borderR,
	float borderG,
	float borderB,
	float borderA
)
{
	CompVkPush push;
	push.dstRect[0] = x;
	push.dstRect[1] = y;
	push.dstRect[2] = w;
	push.dstRect[3] = h;
	push.uvRect[0] = u0;
	push.uvRect[1] = v0;
	push.uvRect[2] = u1;
	push.uvRect[3] = v1;
	push.viewport[0] = (float)ctx->scene.width;
	push.viewport[1] = (float)ctx->scene.height;
	push.viewport[2] = radius;
	push.viewport[3] = opacity;
	push.params[0] = hasAlpha ? 1.0f : 0.0f;
	push.params[1] = borderWidth;
	push.params[2] = 0.0f;
	push.params[3] = 0.0f;
	push.borderColor[0] = borderR;
	push.borderColor[1] = borderG;
	push.borderColor[2] = borderB;
	push.borderColor[3] = borderA;

	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ctx->pipeWindow);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ctx->pipeLayout, 0, 1, &descSet, 0, NULL);
	vkCmdPushConstants(cmd, ctx->pipeLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
	vkCmdDraw(cmd, 6, 1, 0, 0);
}

static void drawOverlayQuad(CompVkContext *ctx, VkCommandBuffer cmd, const WmCompDrawItem *it)
{
	CompVkPush push;
	push.dstRect[0] = it->x;
	push.dstRect[1] = it->y;
	push.dstRect[2] = it->w;
	push.dstRect[3] = it->h;
	push.uvRect[0] = it->fillR;
	push.uvRect[1] = it->fillG;
	push.uvRect[2] = it->fillB;
	push.uvRect[3] = it->fillA;
	push.viewport[0] = (float)ctx->scene.width;
	push.viewport[1] = (float)ctx->scene.height;
	push.viewport[2] = it->cornerRadius;
	push.viewport[3] = it->opacity;
	push.params[0] = 2.0f;
	push.params[1] = it->borderWidth;
	push.params[2] = 0.0f;
	push.params[3] = 0.0f;
	push.borderColor[0] = it->borderR;
	push.borderColor[1] = it->borderG;
	push.borderColor[2] = it->borderB;
	push.borderColor[3] = it->borderA;

	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ctx->pipeWindow);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ctx->pipeLayout, 0, 1, &ctx->blurHalf.descSet, 0, NULL);
	vkCmdPushConstants(cmd, ctx->pipeLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
	vkCmdDraw(cmd, 6, 1, 0, 0);
}

void compVkRenderFrame(
	WmComp *comp,
	const WmCompDrawItem *items,
	int itemCount,
	void *wallpaperTex,
	int wallW,
	int wallH
)
{
	if (comp == NULL || comp->backendData == NULL)
	{
		return;
	}
	CompVkContext *ctx = (CompVkContext *)comp->backendData;
	if (ctx->scene.fbClear == VK_NULL_HANDLE || ctx->scene.fbLoad == VK_NULL_HANDLE ||
		ctx->blurHalf.descSet == VK_NULL_HANDLE || ctx->blurQuarter.descSet == VK_NULL_HANDLE ||
		ctx->blurEighth.descSet == VK_NULL_HANDLE)
	{
		vkDeviceWaitIdle(ctx->device);
		if (!compVkRebuildOffscreens(ctx, ctx->width, ctx->height))
		{
			return;
		}
	}
	if (ctx->swapDirty && !compVkRebuildSwapchain(ctx))
	{
		return;
	}

	double tWaitStart = vkNowMs();
	if (ctx->inFlightPending)
	{
		VkResult waitRes = vkWaitForFences(ctx->device, 1, &ctx->inFlightFence, VK_TRUE, 2000000000ULL);
		if (waitRes != VK_SUCCESS)
		{
			ctx->swapDirty = true;
			return;
		}
		ctx->inFlightPending = false;
	}

	uint32_t imgIdx = 0;
	VkResult acq = vkAcquireNextImageKHR(ctx->device, ctx->swapchain, 2000000000ULL, ctx->imageAvailSem, VK_NULL_HANDLE, &imgIdx);
	if (acq == VK_ERROR_OUT_OF_DATE_KHR)
	{
		if (!compVkRebuildSwapchain(ctx))
		{
			return;
		}
		acq = vkAcquireNextImageKHR(ctx->device, ctx->swapchain, 2000000000ULL, ctx->imageAvailSem, VK_NULL_HANDLE, &imgIdx);
	}
	if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR)
	{
		ctx->swapDirty = true;
		return;
	}
	double tDrawStart = vkNowMs();
	comp->perf.lastWaitMs = tDrawStart - tWaitStart;
	comp->perf.lastBlurPasses = 0;

	vkResetCommandBuffer(ctx->cmdBuf, 0);

	VkCommandBufferBeginInfo beginInfo;
	memset(&beginInfo, 0, sizeof(beginInfo));
	beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	if (vkBeginCommandBuffer(ctx->cmdBuf, &beginInfo) != VK_SUCCESS)
	{
		ctx->swapDirty = true;
		return;
	}

	VkImageMemoryBarrier extBarriers[WM_COMP_MAX_WINDOWS + WM_COMP_MAX_GHOSTS + 1];
	uint32_t extBarrierCount = 0;

	if (wallpaperTex != NULL)
	{
		CompVkTexture *wt = (CompVkTexture *)wallpaperTex;
		if (wt->isDmaBuf && wt->needsAcquireBarrier)
		{
			VkImageMemoryBarrier *b = &extBarriers[extBarrierCount++];
			memset(b, 0, sizeof(*b));
			b->sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			b->oldLayout = VK_IMAGE_LAYOUT_GENERAL;
			b->newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			b->srcQueueFamilyIndex = VK_QUEUE_FAMILY_EXTERNAL;
			b->dstQueueFamilyIndex = ctx->queueFamily;
			b->image = wt->image;
			b->subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			b->subresourceRange.levelCount = 1;
			b->subresourceRange.layerCount = 1;
			b->dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
			wt->needsAcquireBarrier = false;
		}
	}

	for (int i = 0; i < itemCount && extBarrierCount < (uint32_t)(WM_COMP_MAX_WINDOWS + WM_COMP_MAX_GHOSTS + 1); i++)
	{
		CompVkTexture *tex = (CompVkTexture *)items[i].texHandle;
		if (tex != NULL && tex->isDmaBuf && tex->needsAcquireBarrier)
		{
			VkImageMemoryBarrier *b = &extBarriers[extBarrierCount++];
			memset(b, 0, sizeof(*b));
			b->sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			b->oldLayout = VK_IMAGE_LAYOUT_GENERAL;
			b->newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			b->srcQueueFamilyIndex = VK_QUEUE_FAMILY_EXTERNAL;
			b->dstQueueFamilyIndex = ctx->queueFamily;
			b->image = tex->image;
			b->subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			b->subresourceRange.levelCount = 1;
			b->subresourceRange.layerCount = 1;
			b->dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
			tex->needsAcquireBarrier = false;
		}
	}

	if (extBarrierCount > 0)
	{
		vkCmdPipelineBarrier(
			ctx->cmdBuf,
			VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			0,
			0,
			NULL,
			0,
			NULL,
			extBarrierCount,
			extBarriers
		);
	}

	beginScenePass(ctx, ctx->cmdBuf, true);

	if (wallpaperTex != NULL && wallW > 0 && wallH > 0)
	{
		const CompVkTexture *wt = (const CompVkTexture *)wallpaperTex;
		drawQuadTextured(
			ctx,
			ctx->cmdBuf,
			wt->descSet,
			0.0f,
			0.0f,
			(float)ctx->scene.width,
			(float)ctx->scene.height,
			0.0f,
			0.0f,
			1.0f,
			1.0f,
			0.0f,
			1.0f,
			false,
			0.0f,
			0.0f,
			0.0f,
			0.0f,
			0.0f
		);
	}

	for (int i = 0; i < itemCount; i++)
	{
		const WmCompDrawItem *it = &items[i];
		if (it->w <= 0.5f || it->h <= 0.5f || it->opacity <= 0.004f)
		{
			continue;
		}
		if (it->isOverlay)
		{
			drawOverlayQuad(ctx, ctx->cmdBuf, it);
			continue;
		}
		const CompVkTexture *tex = (const CompVkTexture *)it->texHandle;
		if (tex == NULL || tex->descSet == VK_NULL_HANDLE)
		{
			continue;
		}

		if (it->blurBackground && it->opacity > 0.01f && it->blurW > 0.5f && it->blurH > 0.5f)
		{
			comp->perf.lastBlurPasses++;
			vkCmdEndRenderPass(ctx->cmdBuf);
			runDualKawaseForRect(ctx, ctx->cmdBuf, it->blurX, it->blurY, it->blurW, it->blurH);
			beginScenePass(ctx, ctx->cmdBuf, false);

			if (it->hasShadow)
			{
				drawShadowItem(ctx, ctx->cmdBuf, it);
			}

			float invW = 1.0f / (float)ctx->scene.width;
			float invH = 1.0f / (float)ctx->scene.height;
			drawQuadTextured(
				ctx,
				ctx->cmdBuf,
				ctx->blurHalf.descSet,
				it->blurX,
				it->blurY,
				it->blurW,
				it->blurH,
				it->blurX * invW,
				it->blurY * invH,
				(it->blurX + it->blurW) * invW,
				(it->blurY + it->blurH) * invH,
				it->blurRadius,
				it->opacity,
				false,
				0.0f,
				0.0f,
				0.0f,
				0.0f,
				0.0f
			);
		}
		else if (it->hasShadow)
		{
			drawShadowItem(ctx, ctx->cmdBuf, it);
		}

		drawQuadTextured(
			ctx,
			ctx->cmdBuf,
			tex->descSet,
			it->x,
			it->y,
			it->w,
			it->h,
			0.0f,
			0.0f,
			1.0f,
			1.0f,
			it->cornerRadius,
			it->opacity,
			it->hasAlpha,
			it->borderWidth,
			it->borderR,
			it->borderG,
			it->borderB,
			it->borderA
		);
	}

	vkCmdEndRenderPass(ctx->cmdBuf);

	compVkTransitionImage(
		ctx->cmdBuf,
		ctx->scene.image,
		VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
		VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
		VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
		VK_ACCESS_TRANSFER_READ_BIT,
		VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
		VK_PIPELINE_STAGE_TRANSFER_BIT
	);

	compVkTransitionImage(
		ctx->cmdBuf,
		ctx->swapImages[imgIdx],
		VK_IMAGE_LAYOUT_UNDEFINED,
		VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
		0,
		VK_ACCESS_TRANSFER_WRITE_BIT,
		VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
		VK_PIPELINE_STAGE_TRANSFER_BIT
	);

	if ((uint32_t)ctx->scene.width == ctx->swapExtent.width && (uint32_t)ctx->scene.height == ctx->swapExtent.height)
	{
		VkImageCopy copy;
		memset(&copy, 0, sizeof(copy));
		copy.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		copy.srcSubresource.layerCount = 1;
		copy.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		copy.dstSubresource.layerCount = 1;
		copy.extent.width = ctx->swapExtent.width;
		copy.extent.height = ctx->swapExtent.height;
		copy.extent.depth = 1;
		vkCmdCopyImage(
			ctx->cmdBuf,
			ctx->scene.image,
			VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
			ctx->swapImages[imgIdx],
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			1,
			&copy
		);
	}
	else
	{
		VkImageBlit blit;
		memset(&blit, 0, sizeof(blit));
		blit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		blit.srcSubresource.layerCount = 1;
		blit.srcOffsets[1].x = ctx->scene.width;
		blit.srcOffsets[1].y = ctx->scene.height;
		blit.srcOffsets[1].z = 1;
		blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		blit.dstSubresource.layerCount = 1;
		blit.dstOffsets[1].x = (int32_t)ctx->swapExtent.width;
		blit.dstOffsets[1].y = (int32_t)ctx->swapExtent.height;
		blit.dstOffsets[1].z = 1;
		vkCmdBlitImage(
			ctx->cmdBuf,
			ctx->scene.image,
			VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
			ctx->swapImages[imgIdx],
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			1,
			&blit,
			VK_FILTER_LINEAR
		);
	}

	compVkTransitionImage(
		ctx->cmdBuf,
		ctx->swapImages[imgIdx],
		VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
		VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
		VK_ACCESS_TRANSFER_WRITE_BIT,
		0,
		VK_PIPELINE_STAGE_TRANSFER_BIT,
		VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT
	);

	if (vkEndCommandBuffer(ctx->cmdBuf) != VK_SUCCESS)
	{
		ctx->swapDirty = true;
		return;
	}

	vkResetFences(ctx->device, 1, &ctx->inFlightFence);

	VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
	VkSubmitInfo submit;
	memset(&submit, 0, sizeof(submit));
	submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit.waitSemaphoreCount = 1;
	submit.pWaitSemaphores = &ctx->imageAvailSem;
	submit.pWaitDstStageMask = &waitStage;
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &ctx->cmdBuf;
	submit.signalSemaphoreCount = 1;
	submit.pSignalSemaphores = &ctx->renderDoneSem;

	if (vkQueueSubmit(ctx->queue, 1, &submit, ctx->inFlightFence) != VK_SUCCESS)
	{
		ctx->swapDirty = true;
		return;
	}
	ctx->inFlightPending = true;
	double tPresStart = vkNowMs();
	comp->perf.lastDrawMs = tPresStart - tDrawStart;

	VkPresentInfoKHR present;
	memset(&present, 0, sizeof(present));
	present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	present.waitSemaphoreCount = 1;
	present.pWaitSemaphores = &ctx->renderDoneSem;
	present.swapchainCount = 1;
	present.pSwapchains = &ctx->swapchain;
	present.pImageIndices = &imgIdx;

	VkResult presRes = vkQueuePresentKHR(ctx->queue, &present);
	comp->perf.lastPresentMs = vkNowMs() - tPresStart;
	if (presRes == VK_ERROR_OUT_OF_DATE_KHR || presRes == VK_SUBOPTIMAL_KHR)
	{
		ctx->swapDirty = true;
	}
}
