#include "services/wallpaper/veilWallpaperInternal.h"
#include "state/veilState.h"
#include "renderer/veilImage.h"
#include "renderer/veilRenderer.h"
#include "services/x11/veilX11.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WALLPAPER_FADE_SEC 0.36

typedef struct
{
	Window win;
	VeilRenderTarget *target;
	int width;
	int height;
	unsigned long lastOpacityCard;
} WallpaperFadeWin;

static Pixmap gRootPixmap = None;
static VeilImage *gMonitorImages[VEIL_MAX_MONITORS];
static VeilImage *gFadeImages[VEIL_MAX_MONITORS];
static WallpaperFadeWin gFadeWins[VEIL_MAX_MONITORS];
static int gFadeCount = 0;
static bool gFadeActive = false;
static bool gFadeFirstFrame = false;
static bool gCrossfadeEnabled = true;
static double gFadeElapsed = 0.0;
static VeilWallpaperPreset gAppliedPreset = VEIL_WALLPAPER_DUSK;
static VeilWallpaperFit gAppliedFit = 0;
static char gAppliedPath[512] = "";
static VeilColor gAppliedAccent;
static int gAppliedRootW = 0;
static int gAppliedRootH = 0;
static int gAppliedMonitors = 0;
static bool gHasApplied = false;

static double clamp01(double v)
{
	if (v < 0.0)
	{
		return 0.0;
	}
	if (v > 1.0)
	{
		return 1.0;
	}
	return v;
}

static void cacheMonitorImage(int monitorIndex, const VeilImage *rootImg, int mx, int my, int mw, int mh)
{
	if (monitorIndex < 0 || monitorIndex >= VEIL_MAX_MONITORS || rootImg == NULL || mw <= 0 || mh <= 0)
	{
		return;
	}

	if (gMonitorImages[monitorIndex] != NULL)
	{
		veilImageDestroy(gMonitorImages[monitorIndex]);
		gMonitorImages[monitorIndex] = NULL;
	}

	VeilImage *cached = veilImageCreate(mw, mh);
	if (cached == NULL)
	{
		return;
	}

	for (int y = 0; y < mh; y++)
	{
		int sy = my + y;
		if (sy < 0)
		{
			sy = 0;
		}
		if (sy >= rootImg->height)
		{
			sy = rootImg->height - 1;
		}
		const uint32_t *srcRow = rootImg->pixels + (size_t)sy * (size_t)rootImg->width;
		uint32_t *dstRow = cached->pixels + (size_t)y * (size_t)mw;
		int sx0 = mx < 0 ? 0 : mx;
		int copyW = mw;
		if (sx0 + copyW > rootImg->width)
		{
			copyW = rootImg->width - sx0;
		}
		if (copyW > 0)
		{
			memcpy(dstRow, srcRow + sx0, (size_t)copyW * sizeof(uint32_t));
		}
	}

	gMonitorImages[monitorIndex] = cached;
}

static void uploadImageToPixmap(Display *dpy, int screen, Pixmap pix, const VeilImage *img)
{
	Visual *vis = DefaultVisual(dpy, screen);
	int depth = DefaultDepth(dpy, screen);
	size_t bytes = (size_t)img->width * (size_t)img->height * 4;
	char *buf = malloc(bytes);
	if (buf == NULL)
	{
		return;
	}

	XImage *ximg = XCreateImage(
		dpy,
		vis,
		(unsigned int)depth,
		ZPixmap,
		0,
		buf,
		(unsigned int)img->width,
		(unsigned int)img->height,
		32,
		0
	);

	if (ximg == NULL)
	{
		free(buf);
		return;
	}

	bool fastPath = (ximg->bits_per_pixel == 32 &&
		ximg->red_mask == 0xFF0000UL &&
		ximg->green_mask == 0x00FF00UL &&
		ximg->blue_mask == 0x0000FFUL &&
		ximg->bytes_per_line == img->width * 4);

	if (fastPath)
	{
		memcpy(ximg->data, img->pixels, bytes);
	}
	else
	{
		for (int y = 0; y < img->height; y++)
		{
			const uint32_t *srcRow = img->pixels + (size_t)y * (size_t)img->width;
			for (int x = 0; x < img->width; x++)
			{
				XPutPixel(ximg, x, y, (unsigned long)(srcRow[x] & 0x00FFFFFFu));
			}
		}
	}

	GC gc = XCreateGC(dpy, pix, 0, NULL);
	XPutImage(dpy, pix, gc, ximg, 0, 0, 0, 0, (unsigned int)img->width, (unsigned int)img->height);
	XFreeGC(dpy, gc);
	XDestroyImage(ximg);
}

static void destroyFadeOverlay(Display *dpy)
{
	for (int i = 0; i < gFadeCount; i++)
	{
		if (gFadeWins[i].target != NULL)
		{
			veilRenderTargetDestroy(gFadeWins[i].target);
			gFadeWins[i].target = NULL;
		}
		if (gFadeWins[i].win != None && dpy != NULL)
		{
			XDestroyWindow(dpy, gFadeWins[i].win);
			gFadeWins[i].win = None;
		}
	}
	for (int i = 0; i < VEIL_MAX_MONITORS; i++)
	{
		if (gFadeImages[i] != NULL)
		{
			veilImageDestroy(gFadeImages[i]);
			gFadeImages[i] = NULL;
		}
	}
	gFadeCount = 0;
	gFadeActive = false;
	gFadeElapsed = 0.0;
}

static void setFadeWindowOpacity(Display *dpy, WallpaperFadeWin *fw, double opacity)
{
	if (dpy == NULL || fw->win == None)
	{
		return;
	}

	double clamped = clamp01(opacity);
	unsigned long card = (unsigned long)(clamped * (double)0xFFFFFFFFUL + 0.5);
	if (card == fw->lastOpacityCard)
	{
		return;
	}
	fw->lastOpacityCard = card;

	Atom atom = XInternAtom(dpy, "_NET_WM_WINDOW_OPACITY", False);
	XChangeProperty(dpy, fw->win, atom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&card, 1);
}

void veilWallpaperSetCrossfadeEnabled(bool enabled)
{
	gCrossfadeEnabled = enabled;
}

static void beginCrossfade(VeilState *state)
{
	if (state->display == NULL || state->renderer == NULL || state->config.reducedMotion || gRootPixmap == None || !gCrossfadeEnabled)
	{
		return;
	}

	bool hasAny = false;
	for (int i = 0; i < state->monitorCount && i < VEIL_MAX_MONITORS; i++)
	{
		if (gMonitorImages[i] != NULL)
		{
			hasAny = true;
			break;
		}
	}
	if (!hasAny)
	{
		return;
	}

	destroyFadeOverlay(state->display);

	for (int i = 0; i < state->monitorCount && gFadeCount < VEIL_MAX_MONITORS; i++)
	{
		if (gMonitorImages[i] == NULL)
		{
			continue;
		}

		const VeilMonitor *mon = &state->monitors[i];
		gFadeImages[i] = gMonitorImages[i];
		gMonitorImages[i] = NULL;

		WallpaperFadeWin *fw = &gFadeWins[gFadeCount];
		memset(fw, 0, sizeof(*fw));
		fw->width = mon->width;
		fw->height = mon->height;
		fw->lastOpacityCard = 0;
		fw->win = veilX11CreateArgbWindow(
			state,
			mon->x,
			mon->y,
			mon->width,
			mon->height,
			true,
			VEIL_WINTYPE_NORMAL,
			"veilWallpaperFade",
			"Gellium Wallpaper",
			ExposureMask
		);
		if (fw->win == None)
		{
			continue;
		}

		Atom typeAtom = XInternAtom(state->display, "_NET_WM_WINDOW_TYPE", False);
		Atom desktopAtom = XInternAtom(state->display, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
		XChangeProperty(state->display, fw->win, typeAtom, XA_ATOM, 32, PropModeReplace, (const unsigned char *)&desktopAtom, 1);

		setFadeWindowOpacity(state->display, fw, 1.0);
		fw->target = veilRenderTargetCreate(state->renderer, fw->win, state->argbVisual, 32, mon->width, mon->height);
		if (fw->target != NULL)
		{
			VeilCanvas *c = veilRenderTargetBegin(fw->target);
			if (c != NULL)
			{
				veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 1.0 });
				veilCanvasImage(c, gFadeImages[i], 0.0, 0.0, (double)mon->width, (double)mon->height, 0.0, 1.0);
				veilRenderTargetEnd(fw->target, c);
			}
		}

		XLowerWindow(state->display, fw->win);
		XMapWindow(state->display, fw->win);
		XLowerWindow(state->display, fw->win);
		gFadeCount++;
	}

	if (gFadeCount > 0)
	{
		gFadeActive = true;
		gFadeFirstFrame = true;
		gFadeElapsed = 0.0;
		XSync(state->display, False);
	}
}

static void commitRenderedWallpaper(VeilState *state, VeilImage *rootImg, const VeilWallpaperJob *job)
{
	if (state == NULL || state->display == NULL || rootImg == NULL || job == NULL)
	{
		if (rootImg != NULL)
		{
			veilImageDestroy(rootImg);
		}
		return;
	}

	beginCrossfade(state);

	for (int i = 0; i < job->monitorCount && i < VEIL_MAX_MONITORS; i++)
	{
		const VeilMonitor *mon = &job->monitors[i];
		cacheMonitorImage(i, rootImg, mon->x, mon->y, mon->width, mon->height);
	}

	Pixmap newPixmap = XCreatePixmap(
		state->display,
		state->root,
		(unsigned int)job->rootWidth,
		(unsigned int)job->rootHeight,
		(unsigned int)DefaultDepth(state->display, state->screen)
	);

	if (newPixmap == None)
	{
		veilImageDestroy(rootImg);
		return;
	}

	uploadImageToPixmap(state->display, state->screen, newPixmap, rootImg);
	veilImageDestroy(rootImg);

	Atom xrootpmap = XInternAtom(state->display, "_XROOTPMAP_ID", False);
	Atom esetroot = XInternAtom(state->display, "ESETROOT_PMAP_ID", False);
	XChangeProperty(state->display, state->root, xrootpmap, XA_PIXMAP, 32, PropModeReplace, (const unsigned char *)&newPixmap, 1);
	XChangeProperty(state->display, state->root, esetroot, XA_PIXMAP, 32, PropModeReplace, (const unsigned char *)&newPixmap, 1);
	XSetWindowBackgroundPixmap(state->display, state->root, newPixmap);
	XClearWindow(state->display, state->root);
	XFlush(state->display);

	if (gRootPixmap != None)
	{
		XFreePixmap(state->display, gRootPixmap);
	}

	gRootPixmap = newPixmap;
	gAppliedPreset = job->preset;
	gAppliedFit = job->fit;
	snprintf(gAppliedPath, sizeof(gAppliedPath), "%s", job->path);
	gAppliedAccent = job->accent;
	gAppliedRootW = job->rootWidth;
	gAppliedRootH = job->rootHeight;
	gAppliedMonitors = job->monitorCount;
	gHasApplied = true;
}

void veilWallpaperApply(VeilState *state)
{
	if (state->display == NULL || state->rootWidth <= 0 || state->rootHeight <= 0)
	{
		return;
	}

	VeilColor targetAccent = veilTokensAccentColor(state->config.accentId);
	if (gHasApplied && gRootPixmap != None &&
		state->config.wallpaperPreset == gAppliedPreset &&
		state->config.wallpaperFit == gAppliedFit &&
		state->rootWidth == gAppliedRootW &&
		state->rootHeight == gAppliedRootH &&
		state->monitorCount == gAppliedMonitors &&
		strcmp(state->config.wallpaperPath, gAppliedPath) == 0)
	{
		if (state->config.wallpaperPreset == VEIL_WALLPAPER_CUSTOM ||
			(fabs(targetAccent.r - gAppliedAccent.r) < 0.001 &&
			 fabs(targetAccent.g - gAppliedAccent.g) < 0.001 &&
			 fabs(targetAccent.b - gAppliedAccent.b) < 0.001))
		{
			return;
		}
	}

	VeilWallpaperJob job;
	memset(&job, 0, sizeof(job));
	job.preset = state->config.wallpaperPreset;
	job.fit = state->config.wallpaperFit;
	snprintf(job.path, sizeof(job.path), "%s", state->config.wallpaperPath);
	job.accent = targetAccent;
	job.rootWidth = state->rootWidth;
	job.rootHeight = state->rootHeight;
	job.monitorCount = state->monitorCount < VEIL_MAX_MONITORS ? state->monitorCount : VEIL_MAX_MONITORS;
	for (int i = 0; i < job.monitorCount; i++)
	{
		job.monitors[i] = state->monitors[i];
	}

	if (!gHasApplied || gRootPixmap == None)
	{
		VeilImage *rootImg = veilWallpaperBuildRootImage(&job);
		if (rootImg != NULL)
		{
			commitRenderedWallpaper(state, rootImg, &job);
		}
		return;
	}

	veilWallpaperWorkerSubmit(&job);
}

bool veilWallpaperUpdate(VeilState *state, double dt)
{
	if (state == NULL || state->display == NULL)
	{
		return false;
	}

	VeilImage *readyImg = NULL;
	VeilWallpaperJob readyJob;
	if (veilWallpaperWorkerTakeReady(&readyImg, &readyJob))
	{
		commitRenderedWallpaper(state, readyImg, &readyJob);
		return gFadeActive;
	}

	if (!gFadeActive)
	{
		return false;
	}

	if (gFadeFirstFrame)
	{
		gFadeFirstFrame = false;
		return true;
	}

	gFadeElapsed += dt;
	if (gFadeElapsed >= WALLPAPER_FADE_SEC)
	{
		destroyFadeOverlay(state->display);
		XFlush(state->display);
		return false;
	}

	double t = clamp01(gFadeElapsed / WALLPAPER_FADE_SEC);
	double inv = 1.0 - t;
	double opacity = inv * inv * inv;
	for (int i = 0; i < gFadeCount; i++)
	{
		setFadeWindowOpacity(state->display, &gFadeWins[i], opacity);
	}
	XFlush(state->display);
	return true;
}

const VeilImage *veilWallpaperGetMonitorImage(int monitorIndex)
{
	if (monitorIndex < 0 || monitorIndex >= VEIL_MAX_MONITORS)
	{
		return NULL;
	}
	return gMonitorImages[monitorIndex];
}

void veilWallpaperShutdown(VeilState *state)
{
	veilWallpaperWorkerShutdown();
	destroyFadeOverlay(state != NULL ? state->display : NULL);

	for (int i = 0; i < VEIL_MAX_MONITORS; i++)
	{
		if (gMonitorImages[i] != NULL)
		{
			veilImageDestroy(gMonitorImages[i]);
			gMonitorImages[i] = NULL;
		}
	}

	if (gRootPixmap != None && state->display != NULL)
	{
		Atom xrootpmap = XInternAtom(state->display, "_XROOTPMAP_ID", False);
		Atom esetroot = XInternAtom(state->display, "ESETROOT_PMAP_ID", False);
		XDeleteProperty(state->display, state->root, xrootpmap);
		XDeleteProperty(state->display, state->root, esetroot);
		XFreePixmap(state->display, gRootPixmap);
		gRootPixmap = None;
	}
}
