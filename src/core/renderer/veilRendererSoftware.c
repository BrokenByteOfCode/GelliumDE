#define _POSIX_C_SOURCE 200809L

#include "renderer/veilRendererInternal.h"
#include "renderer/veilSoftwareInternal.h"

#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>

struct VeilSoftwareContext
{
	Display *display;
	int screen;
	bool hasShm;
};

typedef struct
{
	Window window;
	Visual *visual;
	int depth;
	int width;
	int height;
	int capW;
	int capH;
	GC gc;
	bool usingShm;
	XShmSegmentInfo shmInfo;
	XImage *image;
	unsigned char *fallbackPixels;
} SoftwareTarget;

static bool gShmAttachFailed = false;

static int shmErrorHandler(Display *dpy, XErrorEvent *ev)
{
	(void)dpy;
	(void)ev;
	gShmAttachFailed = true;
	return 0;
}

static int alignUp(int val, int step)
{
	int clamped = val > 1 ? val : 1;
	return ((clamped + step - 1) / step) * step;
}

static void freeTargetBuffers(VeilSoftwareContext *ctx, SoftwareTarget *t)
{
	if (t->usingShm)
	{
		if (t->image != NULL)
		{
			XShmDetach(ctx->display, &t->shmInfo);
			XDestroyImage(t->image);
			t->image = NULL;
		}
		if (t->shmInfo.shmaddr != NULL && t->shmInfo.shmaddr != (char *)-1)
		{
			shmdt(t->shmInfo.shmaddr);
			t->shmInfo.shmaddr = NULL;
		}
		t->usingShm = false;
	}
	else if (t->image != NULL)
	{
		t->image->data = NULL;
		XDestroyImage(t->image);
		t->image = NULL;
	}

	if (t->fallbackPixels != NULL)
	{
		free(t->fallbackPixels);
		t->fallbackPixels = NULL;
	}

	t->capW = 0;
	t->capH = 0;
}

static bool allocateShmBuffer(VeilSoftwareContext *ctx, SoftwareTarget *t, int capW, int capH)
{
	memset(&t->shmInfo, 0, sizeof(t->shmInfo));
	XImage *img = XShmCreateImage(ctx->display, t->visual, (unsigned int)t->depth, ZPixmap, NULL, &t->shmInfo, (unsigned int)capW, (unsigned int)capH);
	if (img == NULL)
	{
		return false;
	}

	size_t byteSize = (size_t)img->bytes_per_line * (size_t)img->height;
	t->shmInfo.shmid = shmget(IPC_PRIVATE, byteSize, IPC_CREAT | 0600);
	if (t->shmInfo.shmid < 0)
	{
		XDestroyImage(img);
		return false;
	}

	t->shmInfo.shmaddr = (char *)shmat(t->shmInfo.shmid, NULL, 0);
	if (t->shmInfo.shmaddr == (char *)-1)
	{
		shmctl(t->shmInfo.shmid, IPC_RMID, NULL);
		XDestroyImage(img);
		t->shmInfo.shmaddr = NULL;
		return false;
	}

	img->data = t->shmInfo.shmaddr;
	t->shmInfo.readOnly = False;

	gShmAttachFailed = false;
	int (*prevHandler)(Display *, XErrorEvent *) = XSetErrorHandler(shmErrorHandler);
	Status attached = XShmAttach(ctx->display, &t->shmInfo);
	XSync(ctx->display, False);
	XSetErrorHandler(prevHandler);
	shmctl(t->shmInfo.shmid, IPC_RMID, NULL);

	if (!attached || gShmAttachFailed)
	{
		shmdt(t->shmInfo.shmaddr);
		t->shmInfo.shmaddr = NULL;
		img->data = NULL;
		XDestroyImage(img);
		ctx->hasShm = false;
		return false;
	}

	t->image = img;
	t->usingShm = true;
	t->capW = capW;
	t->capH = capH;
	return true;
}

static bool allocateFallbackBuffer(VeilSoftwareContext *ctx, SoftwareTarget *t, int capW, int capH)
{
	size_t stride = (size_t)capW * 4;
	unsigned char *pixels = calloc(stride, (size_t)capH);
	if (pixels == NULL)
	{
		return false;
	}

	XImage *img = XCreateImage(
		ctx->display,
		t->visual,
		(unsigned int)t->depth,
		ZPixmap,
		0,
		(char *)pixels,
		(unsigned int)capW,
		(unsigned int)capH,
		32,
		(int)stride
	);
	if (img == NULL)
	{
		free(pixels);
		return false;
	}

	t->fallbackPixels = pixels;
	t->image = img;
	t->usingShm = false;
	t->capW = capW;
	t->capH = capH;
	return true;
}

static bool ensureCapacity(VeilSoftwareContext *ctx, SoftwareTarget *t, int w, int h)
{
	t->width = w;
	t->height = h;
	if (t->image != NULL && w <= t->capW && h <= t->capH)
	{
		return true;
	}

	freeTargetBuffers(ctx, t);
	int capW = alignUp(w, 256);
	int capH = h <= 64 ? alignUp(h, 32) : alignUp(h, 128);

	if (ctx->hasShm && allocateShmBuffer(ctx, t, capW, capH))
	{
		return true;
	}

	return allocateFallbackBuffer(ctx, t, capW, capH);
}

VeilSoftwareContext *veilSoftwareContextCreate(Display *display, int screen)
{
	VeilSoftwareContext *ctx = calloc(1, sizeof(VeilSoftwareContext));
	if (ctx == NULL)
	{
		return NULL;
	}

	ctx->display = display;
	ctx->screen = screen;
	ctx->hasShm = XShmQueryExtension(display) != 0;
	return ctx;
}

void veilSoftwareContextDestroy(VeilSoftwareContext *ctx)
{
	free(ctx);
}

const char *veilSoftwareContextName(const VeilSoftwareContext *ctx)
{
	return (ctx != NULL && ctx->hasShm) ? "MIT-SHM" : "X11 Image";
}

void *veilSoftwareTargetCreate(VeilSoftwareContext *ctx, Window window, Visual *visual, int depth, int width, int height)
{
	if (ctx == NULL || window == None || visual == NULL)
	{
		return NULL;
	}

	SoftwareTarget *t = calloc(1, sizeof(SoftwareTarget));
	if (t == NULL)
	{
		return NULL;
	}

	t->window = window;
	t->visual = visual;
	t->depth = depth;
	t->gc = XCreateGC(ctx->display, window, 0, NULL);
	if (t->gc == NULL)
	{
		free(t);
		return NULL;
	}

	if (!ensureCapacity(ctx, t, width, height))
	{
		XFreeGC(ctx->display, t->gc);
		free(t);
		return NULL;
	}

	return t;
}

void veilSoftwareTargetDestroy(VeilSoftwareContext *ctx, void *impl)
{
	SoftwareTarget *t = (SoftwareTarget *)impl;
	if (t == NULL)
	{
		return;
	}

	freeTargetBuffers(ctx, t);
	if (t->gc != NULL)
	{
		XFreeGC(ctx->display, t->gc);
	}
	free(t);
}

bool veilSoftwareTargetResize(VeilSoftwareContext *ctx, void *impl, int width, int height)
{
	SoftwareTarget *t = (SoftwareTarget *)impl;
	if (t == NULL)
	{
		return false;
	}

	return ensureCapacity(ctx, t, width, height);
}

bool veilSoftwareTargetSubmit(VeilSoftwareContext *ctx, void *impl, const VeilCanvas *canvas)
{
	SoftwareTarget *t = (SoftwareTarget *)impl;
	if (t == NULL || t->image == NULL || t->image->data == NULL || canvas == NULL)
	{
		return false;
	}

	int w = t->width;
	int h = t->height;
	int stridePx = t->image->bytes_per_line / 4;
	uint32_t *pixels = (uint32_t *)t->image->data;

	float ca = (float)canvas->clearColor.a;
	uint32_t clearPx = veilSoftwarePackPremul((float)canvas->clearColor.r * ca, (float)canvas->clearColor.g * ca, (float)canvas->clearColor.b * ca, ca);
	for (int y = 0; y < h; y++)
	{
		uint32_t *row = pixels + y * stridePx;
		for (int x = 0; x < w; x++)
		{
			row[x] = clearPx;
		}
	}

	int atlasSize = VEIL_FONT_ATLAS_SIZE;
	uint64_t atlasVer = 0;
	const uint8_t *atlasData = veilFontAtlasData(canvas->font, &atlasSize, &atlasVer);

	for (int i = 0; i < canvas->cmdCount; i++)
	{
		const VeilDrawCmd *cmd = &canvas->cmds[i];
		switch (cmd->kind)
		{
			case VEIL_CMD_RECT:
				veilSoftwareRasterRect(pixels, stridePx, w, h, cmd);
				break;
			case VEIL_CMD_CIRCLE:
				veilSoftwareRasterCircle(pixels, stridePx, w, h, cmd);
				break;
			case VEIL_CMD_LINE:
				veilSoftwareRasterLine(pixels, stridePx, w, h, cmd);
				break;
			case VEIL_CMD_GLYPH:
				veilSoftwareRasterGlyph(pixels, stridePx, w, h, cmd, atlasData, atlasSize);
				break;
			case VEIL_CMD_IMAGE:
				veilSoftwareRasterImage(pixels, stridePx, w, h, cmd);
				break;
		}
	}

	if (t->usingShm)
	{
		XShmPutImage(ctx->display, t->window, t->gc, t->image, 0, 0, 0, 0, (unsigned int)w, (unsigned int)h, False);
		XSync(ctx->display, False);
	}
	else
	{
		XPutImage(ctx->display, t->window, t->gc, t->image, 0, 0, 0, 0, (unsigned int)w, (unsigned int)h);
		XFlush(ctx->display);
	}

	return true;
}
