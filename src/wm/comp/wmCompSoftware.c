#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompSoftwareInternal.h"

#include <X11/Xutil.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>

static bool gSwXError = false;

static int swErrorHandler(Display *dpy, XErrorEvent *ev)
{
	(void)dpy;
	(void)ev;
	gSwXError = true;
	return 0;
}

static void destroyReadShm(CompSwContext *ctx)
{
	if (!ctx->readShmReady)
	{
		return;
	}
	XShmDetach(ctx->display, &ctx->readShmInfo);
	XSync(ctx->display, False);
	if (ctx->readShmImage != NULL)
	{
		XDestroyImage(ctx->readShmImage);
		ctx->readShmImage = NULL;
	}
	if (ctx->readShmInfo.shmaddr != NULL && ctx->readShmInfo.shmaddr != (char *)-1)
	{
		shmdt(ctx->readShmInfo.shmaddr);
		ctx->readShmInfo.shmaddr = NULL;
	}
	ctx->readShmReady = false;
	ctx->readShmW = 0;
	ctx->readShmH = 0;
	ctx->readShmDepth = 0;
}

static bool ensureReadShm(CompSwContext *ctx, int width, int height, int depth)
{
	if (!ctx->hasShm || (depth != 24 && depth != 32))
	{
		return false;
	}
	if (ctx->readShmReady && ctx->readShmDepth == depth &&
		ctx->readShmW >= width && ctx->readShmH >= height)
	{
		return true;
	}

	destroyReadShm(ctx);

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

	memset(&ctx->readShmInfo, 0, sizeof(ctx->readShmInfo));
	ctx->readShmInfo.shmid = -1;
	XImage *img = XShmCreateImage(
		ctx->display,
		vis,
		(unsigned int)depth,
		ZPixmap,
		NULL,
		&ctx->readShmInfo,
		(unsigned int)allocW,
		(unsigned int)allocH
	);
	if (img == NULL || img->bits_per_pixel != 32)
	{
		if (img != NULL)
		{
			XDestroyImage(img);
		}
		return false;
	}

	size_t bytes = (size_t)img->bytes_per_line * (size_t)img->height;
	ctx->readShmInfo.shmid = shmget(IPC_PRIVATE, bytes, IPC_CREAT | 0600);
	if (ctx->readShmInfo.shmid < 0)
	{
		XDestroyImage(img);
		return false;
	}

	ctx->readShmInfo.shmaddr = shmat(ctx->readShmInfo.shmid, NULL, 0);
	if (ctx->readShmInfo.shmaddr == (char *)-1)
	{
		shmctl(ctx->readShmInfo.shmid, IPC_RMID, NULL);
		XDestroyImage(img);
		return false;
	}

	img->data = ctx->readShmInfo.shmaddr;
	ctx->readShmInfo.readOnly = False;

	XSync(ctx->display, False);
	gSwXError = false;
	int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(swErrorHandler);
	Bool ok = XShmAttach(ctx->display, &ctx->readShmInfo);
	XSync(ctx->display, False);
	XSetErrorHandler(prev);
	shmctl(ctx->readShmInfo.shmid, IPC_RMID, NULL);
	ctx->readShmInfo.shmid = -1;

	if (!ok || gSwXError)
	{
		shmdt(ctx->readShmInfo.shmaddr);
		ctx->readShmInfo.shmaddr = NULL;
		XDestroyImage(img);
		return false;
	}

	ctx->readShmImage = img;
	ctx->readShmReady = true;
	ctx->readShmW = allocW;
	ctx->readShmH = allocH;
	ctx->readShmDepth = depth;
	return true;
}

static void destroyOutputSurface(CompSwContext *ctx)
{
	if (ctx->usingShm)
	{
		XShmDetach(ctx->display, &ctx->shmInfo);
		XSync(ctx->display, False);
		if (ctx->outImage != NULL)
		{
			XDestroyImage(ctx->outImage);
			ctx->outImage = NULL;
		}
		if (ctx->shmInfo.shmaddr != NULL && ctx->shmInfo.shmaddr != (char *)-1)
		{
			shmdt(ctx->shmInfo.shmaddr);
			ctx->shmInfo.shmaddr = NULL;
		}
		ctx->usingShm = false;
		ctx->outPixels = NULL;
	}
	else if (ctx->outImage != NULL)
	{
		XDestroyImage(ctx->outImage);
		ctx->outImage = NULL;
		ctx->outPixels = NULL;
	}
}

static bool createOutputSurface(CompSwContext *ctx, int width, int height)
{
	destroyOutputSurface(ctx);
	int w = width > 1 ? width : 1;
	int h = height > 1 ? height : 1;
	ctx->width = w;
	ctx->height = h;

	Visual *vis = DefaultVisual(ctx->display, ctx->screen);
	int depth = DefaultDepth(ctx->display, ctx->screen);

	if (ctx->hasShm)
	{
		memset(&ctx->shmInfo, 0, sizeof(ctx->shmInfo));
		ctx->shmInfo.shmid = -1;
		XImage *img = XShmCreateImage(ctx->display, vis, (unsigned int)depth, ZPixmap, NULL, &ctx->shmInfo, (unsigned int)w, (unsigned int)h);
		if (img != NULL && img->bits_per_pixel == 32)
		{
			size_t bytes = (size_t)img->bytes_per_line * (size_t)img->height;
			ctx->shmInfo.shmid = shmget(IPC_PRIVATE, bytes, IPC_CREAT | 0600);
			if (ctx->shmInfo.shmid >= 0)
			{
				ctx->shmInfo.shmaddr = shmat(ctx->shmInfo.shmid, NULL, 0);
				if (ctx->shmInfo.shmaddr != (char *)-1)
				{
					img->data = ctx->shmInfo.shmaddr;
					ctx->shmInfo.readOnly = False;
					XSync(ctx->display, False);
					gSwXError = false;
					int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(swErrorHandler);
					Bool ok = XShmAttach(ctx->display, &ctx->shmInfo);
					XSync(ctx->display, False);
					XSetErrorHandler(prev);
					shmctl(ctx->shmInfo.shmid, IPC_RMID, NULL);
					ctx->shmInfo.shmid = -1;
					if (ok && !gSwXError)
					{
						ctx->outImage = img;
						ctx->outPixels = (uint32_t *)ctx->shmInfo.shmaddr;
						ctx->usingShm = true;
						return true;
					}
					shmdt(ctx->shmInfo.shmaddr);
				}
				else
				{
					shmctl(ctx->shmInfo.shmid, IPC_RMID, NULL);
				}
			}
			XDestroyImage(img);
		}
		else if (img != NULL)
		{
			XDestroyImage(img);
		}
	}

	uint32_t *buf = calloc((size_t)w * (size_t)h, sizeof(uint32_t));
	if (buf == NULL)
	{
		return false;
	}
	ctx->outImage = XCreateImage(ctx->display, vis, (unsigned int)depth, ZPixmap, 0, (char *)buf, (unsigned int)w, (unsigned int)h, 32, w * 4);
	if (ctx->outImage == NULL)
	{
		free(buf);
		return false;
	}
	ctx->outPixels = buf;
	return true;
}

static bool readPixmapRectIntoBuffer(
	CompSwContext *ctx,
	Pixmap pixmap,
	int texW,
	int texH,
	int depth,
	int rx,
	int ry,
	int rw,
	int rh,
	uint32_t *dst,
	bool *rectOpaqueOut
)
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
	if (rx + rw > texW)
	{
		rw = texW - rx;
	}
	if (ry + rh > texH)
	{
		rh = texH - ry;
	}
	if (rw <= 0 || rh <= 0)
	{
		return false;
	}

	XImage *img = NULL;
	bool borrowedShm = false;

	if (ensureReadShm(ctx, rw, rh, depth))
	{
		int prevW = ctx->readShmImage->width;
		int prevH = ctx->readShmImage->height;
		int prevBpl = ctx->readShmImage->bytes_per_line;
		ctx->readShmImage->width = rw;
		ctx->readShmImage->height = rh;
		ctx->readShmImage->bytes_per_line = rw * 4;
		gSwXError = false;
		int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(swErrorHandler);
		Bool ok = XShmGetImage(ctx->display, pixmap, ctx->readShmImage, rx, ry, AllPlanes);
		XSync(ctx->display, False);
		XSetErrorHandler(prev);
		ctx->readShmImage->width = prevW;
		ctx->readShmImage->height = prevH;
		ctx->readShmImage->bytes_per_line = prevBpl;
		if (ok && !gSwXError)
		{
			img = ctx->readShmImage;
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
	uint32_t alphaMaskAnd = 0xFF000000u;
	if (img->bits_per_pixel == 32)
	{
		for (int y = 0; y < rh; y++)
		{
			const uint32_t *srcRow = (const uint32_t *)(img->data + (size_t)y * srcStride);
			uint32_t *dstRow = dst + (size_t)(ry + y) * (size_t)texW + rx;
			if (depth == 32)
			{
				memcpy(dstRow, srcRow, (size_t)rw * 4u);
				if (alphaMaskAnd == 0xFF000000u)
				{
					int x = 0;
					for (; x + 3 < rw; x += 4)
					{
						alphaMaskAnd &= srcRow[x] & srcRow[x + 1] & srcRow[x + 2] & srcRow[x + 3];
					}
					for (; x < rw; x++)
					{
						alphaMaskAnd &= srcRow[x];
					}
				}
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
			uint32_t *dstRow = dst + (size_t)(ry + y) * (size_t)texW + rx;
			for (int x = 0; x < rw; x++)
			{
				dstRow[x] = (uint32_t)(XGetPixel(img, x, y) & 0x00FFFFFFu) | 0xFF000000u;
			}
		}
	}

	if (rectOpaqueOut != NULL)
	{
		*rectOpaqueOut = (depth != 32) || (alphaMaskAnd == 0xFF000000u);
	}

	if (!borrowedShm)
	{
		XDestroyImage(img);
	}
	return true;
}

static bool compSwInit(WmComp *comp, Display *dpy, int screen, Window outputWin, int width, int height)
{
	CompSwContext *ctx = calloc(1, sizeof(CompSwContext));
	if (ctx == NULL)
	{
		return false;
	}
	ctx->display = dpy;
	ctx->screen = screen;
	ctx->outputWin = outputWin;
	ctx->hasShm = XShmQueryExtension(dpy) != 0;
	ctx->gc = XCreateGC(dpy, outputWin, 0, NULL);
	if (!createOutputSurface(ctx, width, height))
	{
		XFreeGC(dpy, ctx->gc);
		free(ctx);
		return false;
	}
	comp->backendData = ctx;
	return true;
}

static void compSwShutdown(WmComp *comp)
{
	if (comp == NULL || comp->backendData == NULL)
	{
		return;
	}
	CompSwContext *ctx = (CompSwContext *)comp->backendData;
	comp->backendData = NULL;
	destroyReadShm(ctx);
	destroyOutputSurface(ctx);
	if (ctx->gc != NULL)
	{
		XFreeGC(ctx->display, ctx->gc);
	}
	free(ctx);
}

static void compSwResize(WmComp *comp, int width, int height)
{
	if (comp == NULL || comp->backendData == NULL)
	{
		return;
	}
	CompSwContext *ctx = (CompSwContext *)comp->backendData;
	createOutputSurface(ctx, width, height);
}

static void *compSwCreateTex(WmComp *comp, Pixmap pixmap, int width, int height, int depth)
{
	if (comp == NULL || comp->backendData == NULL || pixmap == None || width <= 0 || height <= 0)
	{
		return NULL;
	}
	CompSwContext *ctx = (CompSwContext *)comp->backendData;
	CompSwTex *tex = calloc(1, sizeof(CompSwTex));
	if (tex == NULL)
	{
		return NULL;
	}
	tex->pixels = malloc((size_t)width * (size_t)height * sizeof(uint32_t));
	if (tex->pixels == NULL)
	{
		free(tex);
		return NULL;
	}
	tex->width = width;
	tex->height = height;
	tex->depth = depth;
	bool fullOpaque = false;
	if (!readPixmapRectIntoBuffer(ctx, pixmap, width, height, depth, 0, 0, width, height, tex->pixels, &fullOpaque))
	{
		free(tex->pixels);
		free(tex);
		return NULL;
	}
	tex->isFullyOpaque = fullOpaque;
	return tex;
}

static void compSwUpdateTexRegion(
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
	CompSwContext *ctx = (CompSwContext *)comp->backendData;
	CompSwTex *tex = (CompSwTex *)texHandle;
	if (tex->width != width || tex->height != height || tex->depth != depth)
	{
		return;
	}
	bool rectOpaque = false;
	if (readPixmapRectIntoBuffer(ctx, pixmap, width, height, depth, rx, ry, rw, rh, tex->pixels, &rectOpaque))
	{
		if (rx <= 0 && ry <= 0 && rw >= width && rh >= height)
		{
			tex->isFullyOpaque = rectOpaque;
		}
		else if (!rectOpaque)
		{
			tex->isFullyOpaque = false;
		}
	}
}

static void compSwUpdateTex(WmComp *comp, void *texHandle, Pixmap pixmap, int width, int height, int depth)
{
	compSwUpdateTexRegion(comp, texHandle, pixmap, width, height, depth, 0, 0, width, height);
}

static void compSwDestroyTex(WmComp *comp, void *texHandle)
{
	(void)comp;
	if (texHandle == NULL)
	{
		return;
	}
	CompSwTex *tex = (CompSwTex *)texHandle;
	free(tex->pixels);
	free(tex);
}

const WmCompBackend kWmCompSoftwareBackend = {
	"Software",
	compSwInit,
	compSwShutdown,
	compSwResize,
	compSwCreateTex,
	compSwUpdateTex,
	compSwUpdateTexRegion,
	compSwDestroyTex,
	compSwRenderFrame
};
