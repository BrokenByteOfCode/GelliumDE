#include "components/boot/veilBoot.h"
#include "state/veilState.h"
#include "components/bar/veilBar.h"
#include "components/dock/veilDock.h"
#include "renderer/veilRenderer.h"
#include "services/wallpaper/veilWallpaper.h"
#include "services/x11/veilX11.h"
#include "ui/veilUiLogo.h"
#include "utils/veilAnim.h"

#include <X11/Xatom.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BOOT_FADE_IN_SEC 0.55
#define BOOT_MORPH_END_SEC 2.85
#define BOOT_TAIL_START_SEC 2.70
#define BOOT_TAIL_END_SEC 3.30
#define BOOT_FILL_END_SEC 3.95
#define BOOT_INNER_POP_START_SEC 4.10
#define BOOT_OUTER_POP_START_SEC 4.40
#define BOOT_POP_DUR_SEC 0.32
#define BOOT_WALLPAPER_START_SEC 4.88
#define BOOT_WALLPAPER_DUR_SEC 0.96
#define BOOT_TOTAL_END_SEC (BOOT_WALLPAPER_START_SEC + BOOT_WALLPAPER_DUR_SEC)

typedef struct
{
	Window win;
	int monitorIndex;
	int width;
	int height;
	VeilRenderTarget *target;
	unsigned long lastOpacityCard;
} BootInstance;

static BootInstance gBootWins[VEIL_MAX_MONITORS];
static int gBootCount = 0;
static bool gBootActive = false;
static double gBootElapsed = 0.0;
static double gBootLogoAlpha = 0.0;
static VeilImage *gBloomImage = NULL;
static FILE *gBootLogFile = NULL;

void veilBootLog(const char *fmt, ...)
{
	if (gBootLogFile == NULL)
	{
		const char *rt = getenv("XDG_RUNTIME_DIR");
		char path[256];
		if (rt != NULL && rt[0] == '/')
		{
			snprintf(path, sizeof(path), "%.200s/gellium-boot-anim.log", rt);
		}
		else
		{
			snprintf(path, sizeof(path), "/tmp/gellium-boot-anim.log");
		}
		gBootLogFile = fopen(path, "a");
		if (gBootLogFile == NULL)
		{
			return;
		}
	}

	fprintf(gBootLogFile, "[t=%.3f] ", veilAnimNowSec());
	va_list ap;
	va_start(ap, fmt);
	vfprintf(gBootLogFile, fmt, ap);
	va_end(ap);
	fputc('\n', gBootLogFile);
	fflush(gBootLogFile);
}

static bool hasBootShownFlag(Display *dpy, Window root)
{
	if (dpy == NULL || root == None)
	{
		return false;
	}

	Atom atom = XInternAtom(dpy, "_GELLIUM_BOOT_SHOWN", False);
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long nitems = 0;
	unsigned long bytesAfter = 0;
	unsigned char *prop = NULL;
	bool shown = false;

	if (XGetWindowProperty(dpy, root, atom, 0, 1, False, XA_CARDINAL, &actualType, &actualFormat, &nitems, &bytesAfter, &prop) == Success && prop != NULL)
	{
		if (actualType == XA_CARDINAL && actualFormat == 32 && nitems == 1 && *(unsigned long *)prop != 0)
		{
			shown = true;
		}
		XFree(prop);
	}

	return shown;
}

static void markBootShownFlag(Display *dpy, Window root)
{
	if (dpy == NULL || root == None)
	{
		return;
	}

	Atom atom = XInternAtom(dpy, "_GELLIUM_BOOT_SHOWN", False);
	unsigned long val = 1;
	XChangeProperty(dpy, root, atom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&val, 1);
	XFlush(dpy);
}

static void setBootOpacity(Display *dpy, BootInstance *inst, double opacity)
{
	if (dpy == NULL || inst->win == None)
	{
		return;
	}

	double clamped = veilClamp(opacity, 0.0, 1.0);
	unsigned long card = (unsigned long)(clamped * (double)0xFFFFFFFFUL + 0.5);
	if (card == inst->lastOpacityCard)
	{
		return;
	}
	inst->lastOpacityCard = card;

	Atom atom = XInternAtom(dpy, "_NET_WM_WINDOW_OPACITY", False);
	XChangeProperty(dpy, inst->win, atom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&card, 1);
}

static double smoothStep(double t)
{
	double c = veilClamp(t, 0.0, 1.0);
	return c * c * (3.0 - 2.0 * c);
}

static void evalPopOut(double t, double *scaleOut, double *alphaOut)
{
	double u = veilClamp(t, 0.0, 1.0);
	double s = 1.70158;
	double scale = 1.0 - (u * u * ((s + 1.0) * u - s));
	if (scale < 0.0)
	{
		scale = 0.0;
	}
	double alpha = u < 0.55 ? 1.0 : (1.0 - smoothStep((u - 0.55) / 0.45));
	*scaleOut = scale;
	*alphaOut = alpha;
}

static void buildBloomImage(VeilColor accent)
{
	if (gBloomImage != NULL)
	{
		veilImageDestroy(gBloomImage);
		gBloomImage = NULL;
	}

	const int sz = 192;
	gBloomImage = veilImageCreate(sz, sz);
	if (gBloomImage == NULL)
	{
		return;
	}

	double half = (double)sz * 0.5;
	for (int y = 0; y < sz; y++)
	{
		double dy = ((double)y + 0.5 - half) / half;
		uint32_t *row = gBloomImage->pixels + (size_t)y * (size_t)sz;
		for (int x = 0; x < sz; x++)
		{
			double dx = ((double)x + 0.5 - half) / half;
			double d2 = dx * dx + dy * dy;
			if (d2 >= 1.0)
			{
				row[x] = 0;
				continue;
			}
			double d = sqrt(d2);
			double edge = d > 0.7 ? (1.0 - smoothStep((d - 0.7) / 0.3)) : 1.0;
			double a = exp(-d2 * 4.2) * edge * 0.42;
			uint32_t ai = (uint32_t)(veilClamp(a, 0.0, 1.0) * 255.0 + 0.5);
			uint32_t ri = (uint32_t)(veilClamp(accent.r * a, 0.0, 1.0) * 255.0 + 0.5);
			uint32_t gi = (uint32_t)(veilClamp(accent.g * a, 0.0, 1.0) * 255.0 + 0.5);
			uint32_t bi = (uint32_t)(veilClamp(accent.b * a, 0.0, 1.0) * 255.0 + 0.5);
			row[x] = (ai << 24) | (ri << 16) | (gi << 8) | bi;
		}
	}
}

static void renderWallpaperReveal(const VeilState *state, BootInstance *inst, VeilCanvas *c, double t)
{
	double w = (double)inst->width;
	double h = (double)inst->height;
	double eased = veilEaseOutCubic(t);

	if (!state->config.reducedMotion && gBloomImage != NULL && t < 0.72)
	{
		double bloomIn = smoothStep(t / 0.36);
		double bloomOut = t > 0.36 ? (1.0 - smoothStep((t - 0.36) / 0.36)) : 1.0;
		double bloomAlpha = bloomIn * bloomOut;
		if (bloomAlpha > 0.005)
		{
			double size = fmax(w, h) * (0.48 + 0.68 * eased);
			veilCanvasImage(c, gBloomImage, (w - size) * 0.5, (h - size) * 0.5, size, size, 0.0, bloomAlpha);
		}
	}

	const VeilImage *wp = veilWallpaperGetMonitorImage(inst->monitorIndex);
	if (wp != NULL)
	{
		double wpAlpha = state->config.reducedMotion ? smoothStep(t) : smoothStep((t - 0.10) / 0.90);
		double scale = state->config.reducedMotion ? 1.0 : (1.03 - 0.03 * eased);
		double dw = w * scale;
		double dh = h * scale;
		double dx = (w - dw) * 0.5;
		double dy = (h - dh) * 0.5;
		if (wpAlpha > 0.005)
		{
			veilCanvasImage(c, wp, dx, dy, dw, dh, 0.0, wpAlpha);
		}
	}
}

static void renderBootInstance(const VeilState *state, BootInstance *inst)
{
	if (inst->target == NULL)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(inst->target);
	if (c == NULL)
	{
		return;
	}

	VeilColor oledBlack = { 0.0, 0.0, 0.0, 1.0 };
	veilCanvasClear(c, oledBlack);
	veilCanvasFillRect(c, 0.0, 0.0, (double)inst->width, (double)inst->height, 0.0, oledBlack);

	if (gBootElapsed >= BOOT_WALLPAPER_START_SEC)
	{
		double t = veilClamp((gBootElapsed - BOOT_WALLPAPER_START_SEC) / BOOT_WALLPAPER_DUR_SEC, 0.0, 1.0);
		renderWallpaperReveal(state, inst, c, t);
	}
	else if (inst->monitorIndex == state->primaryMonitorIndex)
	{
		double baseSize = fmin(144.0, fmax(96.0, (double)inst->height * 0.13));
		double introT = state->config.reducedMotion ? 1.0 : veilEaseOutCubic(gBootElapsed / BOOT_FADE_IN_SEC);
		double logoSize = baseSize * (0.86 + 0.14 * introT);

		VeilLogoAnimParams params = { 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 };
		if (!state->config.reducedMotion)
		{
			if (gBootElapsed < BOOT_MORPH_END_SEC)
			{
				params.timeSec = (gBootElapsed / BOOT_MORPH_END_SEC) * 6.0;
			}

			if (gBootElapsed < BOOT_TAIL_START_SEC)
			{
				params.tailProgress = 0.0;
			}
			else if (gBootElapsed < BOOT_TAIL_END_SEC)
			{
				params.tailProgress = smoothStep((gBootElapsed - BOOT_TAIL_START_SEC) / (BOOT_TAIL_END_SEC - BOOT_TAIL_START_SEC));
			}

			if (gBootElapsed < BOOT_TAIL_END_SEC)
			{
				params.fillProgress = 0.0;
			}
			else if (gBootElapsed < BOOT_FILL_END_SEC)
			{
				params.fillProgress = veilEaseOutCubic((gBootElapsed - BOOT_TAIL_END_SEC) / (BOOT_FILL_END_SEC - BOOT_TAIL_END_SEC));
			}

			if (gBootElapsed >= BOOT_INNER_POP_START_SEC)
			{
				evalPopOut((gBootElapsed - BOOT_INNER_POP_START_SEC) / BOOT_POP_DUR_SEC, &params.innerScale, &params.innerAlpha);
			}

			if (gBootElapsed >= BOOT_OUTER_POP_START_SEC)
			{
				evalPopOut((gBootElapsed - BOOT_OUTER_POP_START_SEC) / BOOT_POP_DUR_SEC, &params.outerScale, &params.outerAlpha);
			}
		}

		VeilColor logoColor = { gBootLogoAlpha, gBootLogoAlpha, gBootLogoAlpha, 1.0 };
		veilUiDrawLogoAnimated(c, (double)inst->width * 0.5, (double)inst->height * 0.5, logoSize, params, logoColor);
	}

	veilRenderTargetEnd(inst->target, c);
}

void veilBootInit(VeilState *state)
{
	(void)state;
	memset(gBootWins, 0, sizeof(gBootWins));
	if (gBloomImage != NULL)
	{
		veilImageDestroy(gBloomImage);
		gBloomImage = NULL;
	}

	gBootCount = 0;
	gBootActive = false;
	gBootElapsed = 0.0;
	gBootLogoAlpha = 0.0;
	veilWallpaperSetCrossfadeEnabled(true);
}

void veilBootDestroy(VeilState *state)
{
	for (int i = 0; i < gBootCount; i++)
	{
		if (gBootWins[i].target != NULL)
		{
			veilRenderTargetDestroy(gBootWins[i].target);
			gBootWins[i].target = NULL;
		}
		if (gBootWins[i].win != None && state != NULL && state->display != NULL)
		{
			XDestroyWindow(state->display, gBootWins[i].win);
			gBootWins[i].win = None;
		}
	}

	if (state != NULL && state->display != NULL && gBootCount > 0)
	{
		XFlush(state->display);
	}

	if (gBloomImage != NULL)
	{
		veilImageDestroy(gBloomImage);
		gBloomImage = NULL;
	}

	gBootCount = 0;
	gBootActive = false;
	gBootElapsed = 0.0;
	gBootLogoAlpha = 0.0;
	veilWallpaperSetCrossfadeEnabled(true);
}

bool veilBootStart(VeilState *state, bool force)
{
	if (state == NULL || state->display == NULL || state->monitorCount <= 0)
	{
		return false;
	}

	if (!force && hasBootShownFlag(state->display, state->root))
	{
		veilBootLog("bootStart: skipped (already shown on root, force=0)");
		return false;
	}

	veilBootLog("bootStart: starting force=%d monitors=%d reducedMotion=%d", force ? 1 : 0, state->monitorCount, state->config.reducedMotion ? 1 : 0);
	veilBootDestroy(state);
	markBootShownFlag(state->display, state->root);
	veilWallpaperSetCrossfadeEnabled(false);
	buildBloomImage(state->tokens.accent);

	for (int i = 0; i < state->monitorCount && gBootCount < VEIL_MAX_MONITORS; i++)
	{
		const VeilMonitor *mon = &state->monitors[i];
		BootInstance *inst = &gBootWins[gBootCount];
		memset(inst, 0, sizeof(*inst));
		inst->monitorIndex = i;
		inst->width = mon->width;
		inst->height = mon->height;
		inst->lastOpacityCard = 0;

		inst->win = veilX11CreateArgbWindow(
			state,
			mon->x,
			mon->y,
			mon->width,
			mon->height,
			true,
			VEIL_WINTYPE_POPUP,
			"veilBoot",
			"Gellium Boot",
			ExposureMask
		);

		if (inst->win == None)
		{
			continue;
		}

		setBootOpacity(state->display, inst, 1.0);
		if (state->renderer != NULL)
		{
			inst->target = veilRenderTargetCreate(state->renderer, inst->win, state->argbVisual, 32, mon->width, mon->height);
		}
		XMapRaised(state->display, inst->win);
		gBootCount++;
	}

	if (gBootCount == 0)
	{
		return false;
	}

	veilBarHideForBoot(state);
	veilDockHideForBoot(state);

	gBootActive = true;
	gBootElapsed = 0.0;
	gBootLogoAlpha = state->config.reducedMotion ? 1.0 : 0.0;

	veilBootRender(state);
	XFlush(state->display);
	return true;
}

void veilBootRaise(VeilState *state)
{
	if (!gBootActive || state == NULL || state->display == NULL)
	{
		return;
	}

	for (int i = 0; i < gBootCount; i++)
	{
		if (gBootWins[i].win != None)
		{
			XRaiseWindow(state->display, gBootWins[i].win);
		}
	}
	XFlush(state->display);
}

bool veilBootUpdate(VeilState *state, double dt)
{
	if (!gBootActive || state == NULL || state->display == NULL)
	{
		return false;
	}

	gBootElapsed += dt;

	if (gBootElapsed >= BOOT_TOTAL_END_SEC)
	{
		veilBootLog("bootUpdate: finished at elapsed=%.3f, triggering bar+dock entrance", gBootElapsed);
		veilBootDestroy(state);
		veilBarPlayEntrance(state);
		veilDockPlayEntrance(state);
		return false;
	}

	if (state->config.reducedMotion)
	{
		gBootLogoAlpha = 1.0;
	}
	else if (gBootElapsed < BOOT_FADE_IN_SEC)
	{
		gBootLogoAlpha = veilEaseOutCubic(gBootElapsed / BOOT_FADE_IN_SEC);
	}
	else
	{
		gBootLogoAlpha = 1.0;
	}

	for (int i = 0; i < gBootCount; i++)
	{
		setBootOpacity(state->display, &gBootWins[i], 1.0);
	}

	veilBootRender(state);
	XFlush(state->display);
	return true;
}

void veilBootRender(VeilState *state)
{
	if (!gBootActive || state == NULL)
	{
		return;
	}

	for (int i = 0; i < gBootCount; i++)
	{
		renderBootInstance(state, &gBootWins[i]);
	}
}

bool veilBootHandleEvent(VeilState *state, const XEvent *ev)
{
	if (!gBootActive || state == NULL || ev == NULL)
	{
		return false;
	}

	if (ev->type == Expose)
	{
		for (int i = 0; i < gBootCount; i++)
		{
			if (gBootWins[i].win == ev->xexpose.window)
			{
				renderBootInstance(state, &gBootWins[i]);
				return true;
			}
		}
	}

	return false;
}

bool veilBootIsActive(void)
{
	return gBootActive;
}
