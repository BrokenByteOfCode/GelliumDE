#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompCoreInternal.h"

#include <X11/extensions/shape.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

double wmCompMonotonicSec(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

void wmCompMarkDirtyRect(WmComp *comp, int x, int y, int w, int h)
{
	if (comp == NULL || w <= 0 || h <= 0)
	{
		return;
	}
	int x0 = x < 0 ? 0 : x;
	int y0 = y < 0 ? 0 : y;
	int x1 = x + w > comp->rootW ? comp->rootW : x + w;
	int y1 = y + h > comp->rootH ? comp->rootH : y + h;
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}
	if (!comp->hasDirtyRect)
	{
		comp->dirtyX0 = x0;
		comp->dirtyY0 = y0;
		comp->dirtyX1 = x1;
		comp->dirtyY1 = y1;
		comp->hasDirtyRect = true;
	}
	else
	{
		if (x0 < comp->dirtyX0)
		{
			comp->dirtyX0 = x0;
		}
		if (y0 < comp->dirtyY0)
		{
			comp->dirtyY0 = y0;
		}
		if (x1 > comp->dirtyX1)
		{
			comp->dirtyX1 = x1;
		}
		if (y1 > comp->dirtyY1)
		{
			comp->dirtyY1 = y1;
		}
	}

	int pad = 24;
	bool merged = false;
	for (int i = 0; i < comp->dirtyRectCount; i++)
	{
		WmCompRect *r = &comp->dirtyRects[i];
		if (x0 <= r->x1 + pad && x1 >= r->x0 - pad && y0 <= r->y1 + pad && y1 >= r->y0 - pad)
		{
			if (x0 < r->x0)
			{
				r->x0 = x0;
			}
			if (y0 < r->y0)
			{
				r->y0 = y0;
			}
			if (x1 > r->x1)
			{
				r->x1 = x1;
			}
			if (y1 > r->y1)
			{
				r->y1 = y1;
			}
			merged = true;
			break;
		}
	}

	if (!merged)
	{
		if (comp->dirtyRectCount < WM_COMP_MAX_DIRTY_RECTS)
		{
			comp->dirtyRects[comp->dirtyRectCount++] = (WmCompRect){ x0, y0, x1, y1 };
		}
		else
		{
			WmCompRect *r = &comp->dirtyRects[comp->dirtyRectCount - 1];
			if (x0 < r->x0)
			{
				r->x0 = x0;
			}
			if (y0 < r->y0)
			{
				r->y0 = y0;
			}
			if (x1 > r->x1)
			{
				r->x1 = x1;
			}
			if (y1 > r->y1)
			{
				r->y1 = y1;
			}
		}
	}

	comp->needsRedraw = true;
}

void wmCompMarkFullDirty(WmComp *comp)
{
	if (comp == NULL)
	{
		return;
	}
	comp->dirtyRectCount = 1;
	comp->dirtyRects[0] = (WmCompRect){ 0, 0, comp->rootW, comp->rootH };
	comp->hasDirtyRect = true;
	comp->dirtyX0 = 0;
	comp->dirtyY0 = 0;
	comp->dirtyX1 = comp->rootW;
	comp->dirtyY1 = comp->rootH;
	comp->needsRedraw = true;
}

void wmCompMarkWindowDirty(WmComp *comp, const WmCompWindow *w)
{
	if (comp == NULL || w == NULL || w->w <= 0 || w->h <= 0)
	{
		return;
	}
	int pad = w->rules.hasShadow ? 36 : 4;
	wmCompMarkDirtyRect(comp, w->x - pad, w->y - pad, w->w + pad * 2, w->h + pad * 2);
}

static bool isInternalIgnoredWindow(const WmState *state, const WmComp *comp, Window win)
{
	if (win == None || win == state->root || win == state->checkWin ||
		win == comp->cmOwnerWin || win == comp->overlayWin || win == comp->outputWin)
	{
		return true;
	}
	for (int i = 0; i < 8; i++)
	{
		if (state->edgeWins[i] != None && win == state->edgeWins[i])
		{
			return true;
		}
	}
	return false;
}

int wmCompFindWindowIndex(const WmComp *comp, Window win)
{
	for (int i = 0; i < comp->windowCount; i++)
	{
		if (comp->windows[i].win == win)
		{
			return i;
		}
	}
	return -1;
}

void wmCompReleaseWindowPixmap(WmComp *comp, WmCompWindow *w)
{
	if (w->texHandle != NULL && comp->backend != NULL)
	{
		comp->backend->destroyTex(comp, w->texHandle);
		w->texHandle = NULL;
	}
	if (w->pixmap != None)
	{
		XFreePixmap(comp->display, w->pixmap);
		w->pixmap = None;
	}
	w->pixmapDirty = true;
}

void wmCompReleaseWindowResources(WmComp *comp, WmCompWindow *w)
{
	wmCompReleaseWindowPixmap(comp, w);
	if (w->damage != None)
	{
		XDamageDestroy(comp->display, w->damage);
		w->damage = None;
	}
}

void wmCompAddWindow(WmState *state, WmComp *comp, Window win, bool initialScan)
{
	if (isInternalIgnoredWindow(state, comp, win) || wmCompFindWindowIndex(comp, win) >= 0)
	{
		return;
	}
	if (comp->windowCount >= WM_COMP_MAX_WINDOWS)
	{
		return;
	}

	XWindowAttributes attrs;
	if (!XGetWindowAttributes(comp->display, win, &attrs))
	{
		return;
	}

	WmCompWindow *w = &comp->windows[comp->windowCount++];
	memset(w, 0, sizeof(*w));
	w->win = win;
	w->x = attrs.x;
	w->y = attrs.y;
	w->w = attrs.width;
	w->h = attrs.height;
	w->borderW = attrs.border_width;
	w->depth = attrs.depth;
	w->overrideRedirect = attrs.override_redirect != 0;
	w->isInputOnly = (attrs.class == InputOnly);
	w->mapped = (attrs.map_state == IsViewable);
	w->pixmapDirty = true;
	w->damaged = true;

	if (!w->isInputOnly)
	{
		if (w->overrideRedirect)
		{
			XSelectInput(comp->display, win, PropertyChangeMask);
		}
		w->damage = XDamageCreate(comp->display, win, XDamageReportBoundingBox);
		wmCompClassifyWindowRules(state, comp, w);
		if (!initialScan && w->mapped && w->rules.allowAnimations)
		{
			WmCompAnimKind openKind = w->rules.isDrawerAnim ? WM_COMP_ANIM_DRAWER_OPEN : WM_COMP_ANIM_OPEN;
			wmCompAnimStart(&w->anim, openKind, wmCompMonotonicSec(), comp->reducedMotion);
		}
	}

	wmCompMarkWindowDirty(comp, w);
}

void wmCompRemoveWindowAt(WmComp *comp, int idx, bool spawnCloseGhost)
{
	if (idx < 0 || idx >= comp->windowCount)
	{
		return;
	}

	WmCompWindow *w = &comp->windows[idx];
	if (spawnCloseGhost && w->mapped && !w->isInputOnly)
	{
		wmCompGhostSpawn(comp, w, idx, WM_COMP_ANIM_CLOSE, wmCompMonotonicSec());
	}

	if (comp->unredirectedWin == w->win)
	{
		comp->unredirectedWin = None;
	}

	wmCompMarkWindowDirty(comp, w);
	wmCompReleaseWindowResources(comp, w);
	for (int i = idx; i < comp->windowCount - 1; i++)
	{
		comp->windows[i] = comp->windows[i + 1];
	}
	comp->windowCount--;
	comp->needsRedraw = true;
}

void wmCompRestackWindow(WmComp *comp, Window win, Window aboveWin)
{
	int curIdx = wmCompFindWindowIndex(comp, win);
	if (curIdx < 0)
	{
		return;
	}

	WmCompWindow moved = comp->windows[curIdx];
	for (int i = curIdx; i < comp->windowCount - 1; i++)
	{
		comp->windows[i] = comp->windows[i + 1];
	}
	comp->windowCount--;

	int insertIdx = 0;
	if (aboveWin != None)
	{
		int aboveIdx = wmCompFindWindowIndex(comp, aboveWin);
		insertIdx = aboveIdx >= 0 ? aboveIdx + 1 : comp->windowCount;
	}

	if (insertIdx < 0)
	{
		insertIdx = 0;
	}
	if (insertIdx > comp->windowCount)
	{
		insertIdx = comp->windowCount;
	}

	for (int i = comp->windowCount; i > insertIdx; i--)
	{
		comp->windows[i] = comp->windows[i - 1];
	}
	comp->windows[insertIdx] = moved;
	comp->windowCount++;
	wmCompMarkWindowDirty(comp, &comp->windows[insertIdx]);
}

void wmCompRaiseWindowToTop(WmComp *comp, Window win)
{
	int curIdx = wmCompFindWindowIndex(comp, win);
	if (curIdx < 0)
	{
		return;
	}
	if (curIdx < comp->windowCount - 1)
	{
		WmCompWindow moved = comp->windows[curIdx];
		for (int i = curIdx; i < comp->windowCount - 1; i++)
		{
			comp->windows[i] = comp->windows[i + 1];
		}
		comp->windows[comp->windowCount - 1] = moved;
	}
	wmCompMarkWindowDirty(comp, &comp->windows[comp->windowCount - 1]);
}

void wmCompSyncStackOrder(WmState *state, const Window *order, int count)
{
	if (state == NULL || state->comp == NULL || order == NULL || count <= 0)
	{
		return;
	}
	WmComp *comp = state->comp;

	WmCompWindow extracted[WM_MAX_CLIENTS + 32];
	int extCount = 0;
	for (int i = count - 1; i >= 0; i--)
	{
		int idx = wmCompFindWindowIndex(comp, order[i]);
		if (idx < 0)
		{
			continue;
		}
		extracted[extCount++] = comp->windows[idx];
		for (int j = idx; j < comp->windowCount - 1; j++)
		{
			comp->windows[j] = comp->windows[j + 1];
		}
		comp->windowCount--;
	}

	int insertBase = comp->windowCount;
	while (insertBase > 0 && comp->windows[insertBase - 1].overrideRedirect && !comp->windows[insertBase - 1].rules.isDesktop)
	{
		insertBase--;
	}

	for (int i = 0; i < extCount && comp->windowCount < WM_COMP_MAX_WINDOWS; i++)
	{
		for (int j = comp->windowCount; j > insertBase + i; j--)
		{
			comp->windows[j] = comp->windows[j - 1];
		}
		comp->windows[insertBase + i] = extracted[i];
		comp->windowCount++;
	}

	WmCompWindow topOverlays[64];
	int topCount = 0;
	int writeIdx = 0;
	for (int i = 0; i < comp->windowCount; i++)
	{
		const WmCompWindow *w = &comp->windows[i];
		if (w->overrideRedirect && w->mapped && !w->isInputOnly &&
			!w->isDock && !w->isLocator && !w->rules.isDesktop && topCount < 64)
		{
			topOverlays[topCount++] = *w;
		}
		else
		{
			comp->windows[writeIdx++] = *w;
		}
	}
	for (int i = 0; i < topCount; i++)
	{
		comp->windows[writeIdx++] = topOverlays[i];
	}

	wmCompMarkFullDirty(comp);
}

int wmCompCollectTopOverrideRedirects(const WmState *state, Window *out, int maxOut)
{
	if (state == NULL || state->comp == NULL || out == NULL || maxOut <= 0)
	{
		return 0;
	}
	const WmComp *comp = state->comp;
	int n = 0;
	for (int i = comp->windowCount - 1; i >= 0 && n < maxOut; i--)
	{
		const WmCompWindow *w = &comp->windows[i];
		if (w->overrideRedirect && w->mapped && !w->isInputOnly && !w->isDock && !w->isLocator &&
			w->win != comp->overlayWin && w->win != comp->outputWin && w->win != state->previewWin)
		{
			out[n++] = w->win;
		}
	}
	return n;
}

int wmCompCollectDockOverrideRedirects(const WmState *state, Window *out, int maxOut)
{
	if (state == NULL || state->comp == NULL || out == NULL || maxOut <= 0)
	{
		return 0;
	}
	const WmComp *comp = state->comp;
	int n = 0;
	for (int i = comp->windowCount - 1; i >= 0 && n < maxOut; i--)
	{
		const WmCompWindow *w = &comp->windows[i];
		if (w->overrideRedirect && w->mapped && !w->isInputOnly && w->isDock)
		{
			out[n++] = w->win;
		}
	}
	for (int i = comp->windowCount - 1; i >= 0 && n < maxOut; i--)
	{
		const WmCompWindow *w = &comp->windows[i];
		if (w->overrideRedirect && w->mapped && !w->isInputOnly && w->isLocator)
		{
			out[n++] = w->win;
		}
	}
	return n;
}

static bool initOverlayAndBackend(WmState *state, WmComp *comp)
{
	comp->overlayWin = XCompositeGetOverlayWindow(comp->display, comp->root);
	if (comp->overlayWin == None)
	{
		return false;
	}

	XserverRegion empty = XFixesCreateRegion(comp->display, NULL, 0);
	XFixesSetWindowShapeRegion(comp->display, comp->overlayWin, ShapeBounding, 0, 0, None);
	XFixesSetWindowShapeRegion(comp->display, comp->overlayWin, ShapeInput, 0, 0, empty);

	XSetWindowAttributes attrs;
	memset(&attrs, 0, sizeof(attrs));
	attrs.background_pixmap = None;
	attrs.override_redirect = True;
	attrs.bit_gravity = NorthWestGravity;
	attrs.win_gravity = NorthWestGravity;
	attrs.event_mask = ExposureMask;

	comp->outputWin = XCreateWindow(
		comp->display,
		comp->overlayWin,
		0,
		0,
		(unsigned int)(comp->rootW > 1 ? comp->rootW : 1),
		(unsigned int)(comp->rootH > 1 ? comp->rootH : 1),
		0,
		DefaultDepth(comp->display, comp->screen),
		InputOutput,
		DefaultVisual(comp->display, comp->screen),
		CWBackPixmap | CWOverrideRedirect | CWBitGravity | CWWinGravity | CWEventMask,
		&attrs
	);

	XFixesSetWindowShapeRegion(comp->display, comp->outputWin, ShapeInput, 0, 0, empty);
	XFixesDestroyRegion(comp->display, empty);

	XMapWindow(comp->display, comp->overlayWin);
	XMapWindow(comp->display, comp->outputWin);
	comp->overlayMapped = true;
	XSync(comp->display, False);

	if (state->config.renderMode == VEIL_RENDER_AUTO)
	{
		if (kWmCompGlxBackend.init(comp, comp->display, comp->screen, comp->outputWin, comp->rootW, comp->rootH))
		{
			comp->backend = &kWmCompGlxBackend;
			return true;
		}
		if (kWmCompVulkanBackend.init(comp, comp->display, comp->screen, comp->outputWin, comp->rootW, comp->rootH))
		{
			comp->backend = &kWmCompVulkanBackend;
			return true;
		}
	}
	else if (state->config.renderMode == VEIL_RENDER_VULKAN)
	{
		if (kWmCompVulkanBackend.init(comp, comp->display, comp->screen, comp->outputWin, comp->rootW, comp->rootH))
		{
			comp->backend = &kWmCompVulkanBackend;
			return true;
		}
		if (kWmCompGlxBackend.init(comp, comp->display, comp->screen, comp->outputWin, comp->rootW, comp->rootH))
		{
			comp->backend = &kWmCompGlxBackend;
			return true;
		}
	}

	if (kWmCompSoftwareBackend.init(comp, comp->display, comp->screen, comp->outputWin, comp->rootW, comp->rootH))
	{
		comp->backend = &kWmCompSoftwareBackend;
		return true;
	}

	return false;
}

bool wmCompInit(WmState *state)
{
	if (state == NULL || state->display == NULL || state->comp != NULL)
	{
		return false;
	}

	Display *dpy = state->display;
	int compEv = 0;
	int compErr = 0;
	int dmgEv = 0;
	int dmgErr = 0;
	int fixEv = 0;
	int fixErr = 0;

	if (!XCompositeQueryExtension(dpy, &compEv, &compErr) ||
		!XDamageQueryExtension(dpy, &dmgEv, &dmgErr) ||
		!XFixesQueryExtension(dpy, &fixEv, &fixErr))
	{
		fprintf(stderr, "gellium-wm: missing XComposite/XDamage/XFixes; native compositor disabled\n");
		return false;
	}

	char selName[64];
	snprintf(selName, sizeof(selName), "_NET_WM_CM_S%d", state->screen);
	Atom cmSel = XInternAtom(dpy, selName, False);
	if (XGetSelectionOwner(dpy, cmSel) != None)
	{
		fprintf(stderr, "gellium-wm: another compositor already owns %s; native compositor disabled\n", selName);
		return false;
	}

	WmComp *comp = calloc(1, sizeof(WmComp));
	if (comp == NULL)
	{
		return false;
	}

	comp->display = dpy;
	comp->screen = state->screen;
	comp->root = state->root;
	comp->rootW = state->rootW > 1 ? state->rootW : DisplayWidth(dpy, state->screen);
	comp->rootH = state->rootH > 1 ? state->rootH : DisplayHeight(dpy, state->screen);
	comp->compositeEventBase = compEv;
	comp->compositeErrorBase = compErr;
	comp->damageEventBase = dmgEv;
	comp->damageErrorBase = dmgErr;
	comp->fixesEventBase = fixEv;
	comp->fixesErrorBase = fixErr;
	comp->atomCmSelection = cmSel;
	comp->atomOpacity = XInternAtom(dpy, "_NET_WM_WINDOW_OPACITY", False);
	comp->atomRootPmap = XInternAtom(dpy, "_XROOTPMAP_ID", False);
	comp->atomEsetrootPmap = XInternAtom(dpy, "ESETROOT_PMAP_ID", False);
	comp->atomGtkFrameExtents = XInternAtom(dpy, "_GTK_FRAME_EXTENTS", False);
	comp->atomWindowTypeTooltip = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_TOOLTIP", False);
	comp->atomWindowTypeDropdown = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DROPDOWN_MENU", False);
	comp->atomWindowTypeCombo = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_COMBO", False);
	comp->atomWindowTypeMenu = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_MENU", False);
	comp->atomWindowTypeDnd = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DND", False);
	comp->atomCompPerf = XInternAtom(dpy, "_GELLIUM_COMP_PERF", False);
	comp->atomBlurRect = XInternAtom(dpy, "_GELLIUM_BLUR_RECT", False);
	comp->reducedMotion = state->config.reducedMotion;
	comp->requestedRenderMode = state->config.renderMode;
	comp->wallpaperDirty = true;
	wmCompMarkFullDirty(comp);

	comp->cmOwnerWin = XCreateSimpleWindow(dpy, comp->root, -16, -16, 1, 1, 0, 0, 0);
	XSetSelectionOwner(dpy, comp->atomCmSelection, comp->cmOwnerWin, CurrentTime);
	if (XGetSelectionOwner(dpy, comp->atomCmSelection) != comp->cmOwnerWin)
	{
		XDestroyWindow(dpy, comp->cmOwnerWin);
		free(comp);
		return false;
	}

	XCompositeRedirectSubwindows(dpy, comp->root, CompositeRedirectManual);

	if (!initOverlayAndBackend(state, comp))
	{
		XCompositeUnredirectSubwindows(dpy, comp->root, CompositeRedirectManual);
		if (comp->outputWin != None)
		{
			XDestroyWindow(dpy, comp->outputWin);
		}
		if (comp->overlayWin != None)
		{
			XCompositeReleaseOverlayWindow(dpy, comp->root);
		}
		XSetSelectionOwner(dpy, comp->atomCmSelection, None, CurrentTime);
		XDestroyWindow(dpy, comp->cmOwnerWin);
		free(comp);
		return false;
	}

	state->comp = comp;

	Window rootRet = None;
	Window parentRet = None;
	Window *children = NULL;
	unsigned int count = 0;
	if (XQueryTree(dpy, comp->root, &rootRet, &parentRet, &children, &count))
	{
		for (unsigned int i = 0; i < count; i++)
		{
			wmCompAddWindow(state, comp, children[i], true);
		}
		if (children != NULL)
		{
			XFree(children);
		}
	}

	XFlush(dpy);
	fprintf(stderr, "gellium-wm: native compositor active (%s)\n", comp->backend->name);
	return true;
}

void wmCompShutdown(WmState *state)
{
	if (state == NULL || state->comp == NULL)
	{
		return;
	}

	WmComp *comp = state->comp;
	state->comp = NULL;

	wmCompGhostClearAll(comp);

	for (int i = 0; i < comp->windowCount; i++)
	{
		wmCompReleaseWindowResources(comp, &comp->windows[i]);
	}
	comp->windowCount = 0;

	if (comp->wallpaperTex != NULL && comp->backend != NULL)
	{
		comp->backend->destroyTex(comp, comp->wallpaperTex);
		comp->wallpaperTex = NULL;
	}

	if (comp->backend != NULL)
	{
		comp->backend->shutdown(comp);
		comp->backend = NULL;
	}

	if (comp->unredirectedWin != None)
	{
		XCompositeRedirectWindow(comp->display, comp->unredirectedWin, CompositeRedirectManual);
		comp->unredirectedWin = None;
	}

	if (comp->outputWin != None)
	{
		XDestroyWindow(comp->display, comp->outputWin);
		comp->outputWin = None;
	}
	if (comp->overlayWin != None)
	{
		XCompositeReleaseOverlayWindow(comp->display, comp->root);
		comp->overlayWin = None;
	}

	XCompositeUnredirectSubwindows(comp->display, comp->root, CompositeRedirectManual);

	if (comp->cmOwnerWin != None)
	{
		XSetSelectionOwner(comp->display, comp->atomCmSelection, None, CurrentTime);
		XDestroyWindow(comp->display, comp->cmOwnerWin);
		comp->cmOwnerWin = None;
	}

	XSync(comp->display, False);
	free(comp);
}

void wmCompReloadConfig(WmState *state)
{
	if (state == NULL || state->comp == NULL)
	{
		return;
	}

	WmComp *comp = state->comp;
	comp->reducedMotion = state->config.reducedMotion;

	if (state->config.renderMode != comp->requestedRenderMode)
	{
		wmCompShutdown(state);
		wmCompInit(state);
		return;
	}

	for (int i = 0; i < comp->windowCount; i++)
	{
		if (!comp->windows[i].isInputOnly)
		{
			wmCompClassifyWindowRules(state, comp, &comp->windows[i]);
		}
	}
	comp->needsRedraw = true;
}

void wmCompHandleResizeScreen(WmState *state)
{
	if (state == NULL || state->comp == NULL)
	{
		return;
	}

	WmComp *comp = state->comp;
	int newW = state->rootW > 1 ? state->rootW : DisplayWidth(comp->display, comp->screen);
	int newH = state->rootH > 1 ? state->rootH : DisplayHeight(comp->display, comp->screen);
	bool sizeChanged = (newW != comp->rootW || newH != comp->rootH);

	if (comp->unredirectedWin != None)
	{
		XCompositeRedirectWindow(comp->display, comp->unredirectedWin, CompositeRedirectManual);
		int prevIdx = wmCompFindWindowIndex(comp, comp->unredirectedWin);
		if (prevIdx >= 0)
		{
			comp->windows[prevIdx].pixmapDirty = true;
			comp->windows[prevIdx].damaged = true;
		}
		comp->unredirectedWin = None;
		if (comp->overlayWin != None)
		{
			XFixesSetWindowShapeRegion(comp->display, comp->overlayWin, ShapeBounding, 0, 0, None);
		}
		if (comp->outputWin != None)
		{
			XFixesSetWindowShapeRegion(comp->display, comp->outputWin, ShapeBounding, 0, 0, None);
		}
		if (!comp->overlayMapped && comp->overlayWin != None && comp->outputWin != None)
		{
			XMapWindow(comp->display, comp->overlayWin);
			XMapWindow(comp->display, comp->outputWin);
			comp->overlayMapped = true;
		}
	}

	if (sizeChanged)
	{
		comp->rootW = newW;
		comp->rootH = newH;
		if (comp->outputWin != None)
		{
			XMoveResizeWindow(comp->display, comp->outputWin, 0, 0, (unsigned int)newW, (unsigned int)newH);
		}
		XSync(comp->display, False);
		if (comp->backend != NULL)
		{
			comp->backend->resize(comp, newW, newH);
		}
		XSync(comp->display, False);
	}

	comp->wallpaperDirty = true;
	wmCompMarkFullDirty(comp);
}

const char *wmCompBackendName(const WmState *state)
{
	if (state == NULL || state->comp == NULL || state->comp->backend == NULL)
	{
		return "none";
	}
	return state->comp->backend->name;
}
