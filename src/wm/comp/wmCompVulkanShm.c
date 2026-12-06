#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompVulkanInternal.h"

#include <X11/Xutil.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>

static bool gCompShmFailed = false;

static int compShmErrorHandler(Display *dpy, XErrorEvent *ev)
{
	(void)dpy;
	(void)ev;
	gCompShmFailed = true;
	return 0;
}

static void destroyShmScratch(CompVkContext *ctx)
{
	if (!ctx->shmScratchReady)
	{
		return;
	}
	XShmDetach(ctx->display, &ctx->shmInfo);
	XSync(ctx->display, False);
	if (ctx->shmImage != NULL)
	{
		XDestroyImage(ctx->shmImage);
		ctx->shmImage = NULL;
	}
	if (ctx->shmInfo.shmaddr != NULL && ctx->shmInfo.shmaddr != (char *)-1)
	{
		shmdt(ctx->shmInfo.shmaddr);
		ctx->shmInfo.shmaddr = NULL;
	}
	if (ctx->shmInfo.shmid >= 0)
	{
		shmctl(ctx->shmInfo.shmid, IPC_RMID, NULL);
		ctx->shmInfo.shmid = -1;
	}
	ctx->shmScratchReady = false;
	ctx->shmScratchW = 0;
	ctx->shmScratchH = 0;
	ctx->shmScratchDepth = 0;
}

void compVkTexShutdownScratch(CompVkContext *ctx)
{
	destroyShmScratch(ctx);
}

static bool ensureShmScratch(CompVkContext *ctx, int width, int height, int depth)
{
	if (!ctx->hasShm || (depth != 24 && depth != 32))
	{
		return false;
	}

	if (ctx->shmScratchReady && ctx->shmScratchDepth == depth &&
		ctx->shmScratchW >= width && ctx->shmScratchH >= height)
	{
		return true;
	}

	destroyShmScratch(ctx);

	Visual *vis = DefaultVisual(ctx->display, ctx->screen);
	if (depth == 32)
	{
		XVisualInfo vinfo;
		if (!XMatchVisualInfo(ctx->display, ctx->screen, 32, TrueColor, &vinfo))
		{
			return false;
		}
		vis = vinfo.visual;
	}

	int allocW = width > 256 ? width : 256;
	int allocH = height > 256 ? height : 256;
	if (allocW < ctx->width)
	{
		allocW = ctx->width;
	}
	if (allocH < ctx->height)
	{
		allocH = ctx->height;
	}

	memset(&ctx->shmInfo, 0, sizeof(ctx->shmInfo));
	ctx->shmInfo.shmid = -1;
	ctx->shmImage = XShmCreateImage(
		ctx->display,
		vis,
		(unsigned int)depth,
		ZPixmap,
		NULL,
		&ctx->shmInfo,
		(unsigned int)allocW,
		(unsigned int)allocH
	);
	if (ctx->shmImage == NULL)
	{
		return false;
	}

	size_t bytes = (size_t)ctx->shmImage->bytes_per_line * (size_t)ctx->shmImage->height;
	ctx->shmInfo.shmid = shmget(IPC_PRIVATE, bytes, IPC_CREAT | 0600);
	if (ctx->shmInfo.shmid < 0)
	{
		XDestroyImage(ctx->shmImage);
		ctx->shmImage = NULL;
		return false;
	}

	ctx->shmInfo.shmaddr = shmat(ctx->shmInfo.shmid, NULL, 0);
	if (ctx->shmInfo.shmaddr == (char *)-1)
	{
		shmctl(ctx->shmInfo.shmid, IPC_RMID, NULL);
		XDestroyImage(ctx->shmImage);
		ctx->shmImage = NULL;
		return false;
	}

	ctx->shmImage->data = ctx->shmInfo.shmaddr;
	ctx->shmInfo.readOnly = False;

	gCompShmFailed = false;
	int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(compShmErrorHandler);
	Bool ok = XShmAttach(ctx->display, &ctx->shmInfo);
	XSync(ctx->display, False);
	XSetErrorHandler(prev);
	shmctl(ctx->shmInfo.shmid, IPC_RMID, NULL);
	ctx->shmInfo.shmid = -1;

	if (!ok || gCompShmFailed)
	{
		shmdt(ctx->shmInfo.shmaddr);
		ctx->shmInfo.shmaddr = NULL;
		XDestroyImage(ctx->shmImage);
		ctx->shmImage = NULL;
		return false;
	}

	ctx->shmScratchReady = true;
	ctx->shmScratchW = allocW;
	ctx->shmScratchH = allocH;
	ctx->shmScratchDepth = depth;
	return true;
}

bool compVkCopyPixmapRectToStaging(CompVkContext *ctx, CompVkTexture *tex, Pixmap pixmap, int rx, int ry, int rw, int rh)
{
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
	if (rx + rw > tex->width)
	{
		rw = tex->width - rx;
	}
	if (ry + rh > tex->height)
	{
		rh = tex->height - ry;
	}
	if (rw <= 0 || rh <= 0)
	{
		return false;
	}

	XImage *img = NULL;
	bool borrowedShm = false;

	if (ensureShmScratch(ctx, rw, rh, tex->depth))
	{
		int prevW = ctx->shmImage->width;
		int prevH = ctx->shmImage->height;
		int prevBpl = ctx->shmImage->bytes_per_line;
		ctx->shmImage->width = rw;
		ctx->shmImage->height = rh;
		ctx->shmImage->bytes_per_line = rw * 4;
		gCompShmFailed = false;
		int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(compShmErrorHandler);
		Bool ok = XShmGetImage(ctx->display, pixmap, ctx->shmImage, rx, ry, AllPlanes);
		XSync(ctx->display, False);
		XSetErrorHandler(prev);
		ctx->shmImage->width = prevW;
		ctx->shmImage->height = prevH;
		ctx->shmImage->bytes_per_line = prevBpl;
		if (ok && !gCompShmFailed)
		{
			img = ctx->shmImage;
			borrowedShm = true;
		}
	}

	if (img == NULL)
	{
		img = XGetImage(ctx->display, pixmap, rx, ry, (unsigned int)rw, (unsigned int)rh, AllPlanes, ZPixmap);
		if (img == NULL)
		{
			return false;
		}
	}

	size_t srcStride = borrowedShm ? ((size_t)rw * 4u) : (size_t)img->bytes_per_line;
	uint32_t *dst = (uint32_t *)tex->stagingPtr;
	if (img->bits_per_pixel == 32)
	{
		for (int y = 0; y < rh; y++)
		{
			const uint32_t *srcRow = (const uint32_t *)(img->data + (size_t)y * srcStride);
			uint32_t *dstRow = dst + (size_t)(ry + y) * (size_t)tex->width + rx;
			if (tex->depth == 32)
			{
				memcpy(dstRow, srcRow, (size_t)rw * 4u);
			}
			else
			{
				for (int x = 0; x < rw; x++)
				{
					dstRow[x] = srcRow[x] | 0xFF000000u;
				}
			}
		}
	}
	else
	{
		for (int y = 0; y < rh; y++)
		{
			uint32_t *dstRow = dst + (size_t)(ry + y) * (size_t)tex->width + rx;
			for (int x = 0; x < rw; x++)
			{
				unsigned long px = XGetPixel(img, x, y);
				dstRow[x] = (uint32_t)(px & 0x00FFFFFFu) | 0xFF000000u;
			}
		}
	}

	if (!borrowedShm)
	{
		XDestroyImage(img);
	}
	return true;
}
