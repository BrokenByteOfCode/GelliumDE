#include "veilLocator.h"
#include "renderer/veilRenderer.h"
#include "services/apps/veilApps.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"
#include "ui/x11/veilUiInputX11.h"
#include "utils/veilAnim.h"
#include "utils/veilExec.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/shape.h>
#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct
{
	Window win;
	VeilRenderTarget *target;
	Window dragWin;
	VeilRenderTarget *dragTarget;
	int dragWinSize;
	bool dragWinMapped;
	int monitorIndex;
	int width;
	int height;
	bool open;
	bool hoveredClose;
	bool hoveredPinBtn;
	int hoveredIndex;
	int selectedIndex;
	int pressedIndex;
	bool pressedPinBtn;
	double pressStartX;
	double pressStartY;
	double dragCurX;
	double dragCurY;
	bool dragActive;
	bool dragInDockZone;
	int filteredIndices[VEIL_MAX_APPS];
	int filteredCount;
	VeilInput searchInput;
	VeilSmoothScroll scroll;
	VeilSpring fadeSpring;
	VeilSpring openSpring;
	VeilSpring hoverSprings[VEIL_MAX_APPS];
	VeilCursorKind lastCursor;
} LocatorState;

static LocatorState gLoc;

static void refreshFilter(const VeilState *state)
{
	if (gLoc.searchInput.text[0] == '\0')
	{
		gLoc.filteredCount = state->appCount < VEIL_MAX_APPS ? state->appCount : VEIL_MAX_APPS;
		for (int i = 0; i < gLoc.filteredCount; i++)
		{
			gLoc.filteredIndices[i] = i;
		}
	}
	else
	{
		gLoc.filteredCount = veilAppsSearch(state, gLoc.searchInput.text, gLoc.filteredIndices, VEIL_MAX_APPS);
	}
	if (gLoc.selectedIndex >= gLoc.filteredCount)
	{
		gLoc.selectedIndex = gLoc.filteredCount > 0 ? 0 : -1;
	}
	if (gLoc.selectedIndex < 0 && gLoc.filteredCount > 0)
	{
		gLoc.selectedIndex = 0;
	}
	gLoc.hoveredIndex = -1;
	veilScrollReset(&gLoc.scroll, 0.0);
}

static void computeGridMetrics(int winW, int winH, int *colsOut, double *gridXOut, double *gridYOut, double *gridWOut, double *gridHOut, double *cellWOut, double *cellHOut, double *iconSzOut, VeilRect *searchOut, VeilRect *closeOut)
{
	bool mobile = winW < 600;
	bool tablet = winW >= 600 && winW < 960;
	int cols = mobile ? 4 : (tablet ? 5 : (winW >= 1360 ? 7 : 6));
	double padX = mobile ? 14.0 : (tablet ? 28.0 : 56.0);
	double topBarY = mobile ? 18.0 : 28.0;
	double maxAreaW = mobile ? (double)winW - padX * 2.0 : fmin(1120.0, (double)winW - padX * 2.0);
	double areaX = ((double)winW - maxAreaW) * 0.5;
	double closeSz = 36.0;
	double searchW = mobile ? (maxAreaW - closeSz - 10.0) : fmin(420.0, maxAreaW - closeSz - 16.0);
	double searchX = mobile ? areaX : ((double)winW - searchW) * 0.5;

	*searchOut = (VeilRect){ searchX, topBarY, searchW, 38.0 };
	*closeOut = (VeilRect){ areaX + maxAreaW - closeSz, topBarY + 1.0, closeSz, closeSz };

	double gridY = topBarY + 58.0;
	double gridH = (double)winH - gridY - (mobile ? 18.0 : 32.0);
	if (gridH < 120.0)
	{
		gridH = 120.0;
	}
	*colsOut = cols;
	*gridXOut = areaX;
	*gridYOut = gridY;
	*gridWOut = maxAreaW;
	*gridHOut = gridH;
	*cellWOut = maxAreaW / (double)cols;
	*cellHOut = mobile ? 86.0 : (tablet ? 96.0 : 106.0);
	*iconSzOut = mobile ? 44.0 : (tablet ? 48.0 : 52.0);
}

static void ensureVisible(int index)
{
	if (index < 0 || index >= gLoc.filteredCount)
	{
		return;
	}
	int cols = 4;
	double gx, gy, gw, gh, cw, ch, isz;
	VeilRect sr, cr;
	computeGridMetrics(gLoc.width, gLoc.height, &cols, &gx, &gy, &gw, &gh, &cw, &ch, &isz, &sr, &cr);
	int rows = (gLoc.filteredCount + cols - 1) / cols;
	double totalH = (double)rows * ch;
	veilScrollSetBounds(&gLoc.scroll, totalH > gh ? (totalH - gh) : 0.0);
	int row = index / cols;
	double top = (double)row * ch;
	double bot = top + ch;
	if (top < gLoc.scroll.target)
	{
		gLoc.scroll.target = top;
	}
	else if (bot > gLoc.scroll.target + gh)
	{
		gLoc.scroll.target = bot - gh;
	}
}

static void setWindowOpacity(Display *dpy, Window win, double opacity)
{
	if (dpy == NULL || win == None)
	{
		return;
	}
	double clamped = veilClamp(opacity, 0.0, 1.0);
	unsigned long card = (unsigned long)(clamped * (double)0xFFFFFFFFUL + 0.5);
	Atom atom = XInternAtom(dpy, "_NET_WM_WINDOW_OPACITY", False);
	XChangeProperty(dpy, win, atom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&card, 1);
}

static void hideDragWindow(VeilState *state)
{
	if (gLoc.dragWinMapped && gLoc.dragWin != None && state != NULL && state->display != NULL)
	{
		XUnmapWindow(state->display, gLoc.dragWin);
		XFlush(state->display);
	}
	gLoc.dragWinMapped = false;
}

static void renderDragWindow(VeilState *state, int rootX, int rootY)
{
	if (state == NULL || state->display == NULL || state->renderer == NULL || !gLoc.dragActive || gLoc.pressedIndex < 0 || gLoc.pressedIndex >= gLoc.filteredCount)
	{
		return;
	}
	double s = state->uiScale > 0.1 ? state->uiScale : 1.0;
	double logicalBox = 88.0;
	int physSz = (int)llround(logicalBox * s);
	if (physSz < 32)
	{
		physSz = 32;
	}
	if (gLoc.dragWin != None && gLoc.dragWinSize != physSz)
	{
		hideDragWindow(state);
		if (gLoc.dragTarget != NULL)
		{
			veilRenderTargetDestroy(gLoc.dragTarget);
			gLoc.dragTarget = NULL;
		}
		XDestroyWindow(state->display, gLoc.dragWin);
		gLoc.dragWin = None;
		gLoc.dragWinSize = 0;
	}
	int wx = rootX - physSz / 2;
	int wy = rootY - physSz / 2;
	if (gLoc.dragWin == None)
	{
		gLoc.dragWin = veilX11CreateArgbWindow(state, wx, wy, physSz, physSz, true, VEIL_WINTYPE_POPUP, "veilLocatorDrag", "Locator Drag", ExposureMask);
		if (gLoc.dragWin == None)
		{
			return;
		}
		XserverRegion empty = XFixesCreateRegion(state->display, NULL, 0);
		XFixesSetWindowShapeRegion(state->display, gLoc.dragWin, ShapeInput, 0, 0, empty);
		XFixesDestroyRegion(state->display, empty);
		gLoc.dragTarget = veilRenderTargetCreate(state->renderer, gLoc.dragWin, state->argbVisual, 32, physSz, physSz);
		gLoc.dragWinSize = physSz;
	}
	else
	{
		XMoveWindow(state->display, gLoc.dragWin, wx, wy);
	}
	if (!gLoc.dragWinMapped)
	{
		XMapRaised(state->display, gLoc.dragWin);
		gLoc.dragWinMapped = true;
	}
	else
	{
		XRaiseWindow(state->display, gLoc.dragWin);
	}
	if (gLoc.dragTarget == NULL)
	{
		return;
	}
	VeilCanvas *c = veilRenderTargetBegin(gLoc.dragTarget);
	if (c == NULL)
	{
		return;
	}
	veilCanvasSetScale(c, s);
	const VeilTokens *t = &state->tokens;
	veilCanvasClear(c, veilColorAlpha(t->panelSurface, 0.0));
	int appIdx = gLoc.filteredIndices[gLoc.pressedIndex];
	const VeilAppEntry *app = &state->apps[appIdx];
	double dsz = 56.0;
	double dx = (logicalBox - dsz) * 0.5;
	double dy = (logicalBox - dsz) * 0.5;
	VeilImage *img = veilAppsGetIcon(state, appIdx);
	veilCanvasSetAlpha(c, gLoc.dragInDockZone ? 1.0 : 0.88);
	if (img != NULL)
	{
		veilCanvasImage(c, img, dx, dy, dsz, dsz, t->radiusSmall, 1.0);
	}
	else
	{
		char chBuf[2] = { app->name[0] != '\0' ? app->name[0] : '?', '\0' };
		veilCanvasFillStrokeRect(c, dx, dy, dsz, dsz, t->radiusMedium, t->controlSurface, 1.0, t->accent);
		double mw = veilDrawMeasureTextPlain(c, t->fontFamily, 18.0, true, chBuf);
		veilDrawTextPlain(c, t->fontFamily, 18.0, true, t->textPrimary, dx + (dsz - mw) * 0.5, dy + dsz * 0.5 + 6.0, chBuf);
	}
	if (gLoc.dragInDockZone && !veilStateIsAppPinned(state, app->id))
	{
		double bx = dx + dsz - 4.0;
		double by = dy + 4.0;
		veilCanvasFillCircle(c, bx, by, 10.0, t->accent);
		veilDrawIcon(c, VEIL_ICON_PLUS, bx, by, 9.0, t->accentText);
	}
	veilCanvasSetAlpha(c, 1.0);
	veilRenderTargetEnd(gLoc.dragTarget, c);
}

void veilLocatorInit(VeilState *state)
{
	memset(&gLoc, 0, sizeof(gLoc));
	gLoc.monitorIndex = -1;
	gLoc.hoveredIndex = -1;
	gLoc.selectedIndex = -1;
	gLoc.pressedIndex = -1;
	gLoc.dragActive = false;
	gLoc.lastCursor = VEIL_CURSOR_DEFAULT;
	veilScrollInit(&gLoc.scroll, 0.22);
	veilSpringInit(&gLoc.fadeSpring, 0.0, 520.0, 42.0);
	veilSpringInit(&gLoc.openSpring, 0.0, 340.0, 26.0);
	for (int i = 0; i < VEIL_MAX_APPS; i++)
	{
		veilSpringInit(&gLoc.hoverSprings[i], 0.0, 420.0, 28.0);
	}
	veilInputInit(&gLoc.searchInput, VEIL_INPUT_STYLE_FIELD, "Search applications");
	gLoc.searchInput.fontSize = 13.5;
	gLoc.searchInput.maxLength = 96;
	if (state != NULL && state->renderer != NULL)
	{
		veilInputSetFont(&gLoc.searchInput, veilRendererGetFont(state->renderer), state->tokens.fontFamily);
	}
}

void veilLocatorClose(VeilState *state)
{
	if (!gLoc.open)
	{
		return;
	}
	gLoc.open = false;
	gLoc.hoveredIndex = -1;
	gLoc.hoveredClose = false;
	if (gLoc.dragInDockZone)
	{
		gLoc.dragInDockZone = false;
		veilIpcSend("dock-drop-hover 0");
	}
	gLoc.pressedIndex = -1;
	gLoc.dragActive = false;
	hideDragWindow(state);
	veilInputSetFocus(&gLoc.searchInput, false, veilAnimNowSec(), state != NULL ? state->config.reducedMotion : true);
	if (gLoc.win != None && state != NULL && state->display != NULL)
	{
		XUnmapWindow(state->display, gLoc.win);
		XFlush(state->display);
	}
}

void veilLocatorToggle(VeilState *state, int monitorIndex)
{
	if (state == NULL || state->display == NULL || state->monitorCount <= 0)
	{
		return;
	}
	if (gLoc.open)
	{
		veilLocatorClose(state);
		return;
	}
	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = state->primaryMonitorIndex >= 0 && state->primaryMonitorIndex < state->monitorCount ? state->primaryMonitorIndex : 0;
	}
	const VeilMonitor *mon = &state->monitors[monitorIndex];

	double s = state->uiScale > 0.1 ? state->uiScale : 1.0;
	int topBarH = (int)llround((double)(state->config.barHeight > 0 ? state->config.barHeight : 32) * s);
	int targetY = mon->y + topBarH;
	int physW = mon->width;
	int physH = mon->height - topBarH;
	if (physH < 200)
	{
		targetY = mon->y;
		physH = mon->height;
	}
	int logicalW = (int)llround((double)physW / s);
	int logicalH = (int)llround((double)physH / s);

	if (gLoc.win != None && (gLoc.width != logicalW || gLoc.height != logicalH))
	{
		veilLocatorDestroy(state);
		veilLocatorInit(state);
	}

	gLoc.monitorIndex = monitorIndex;
	gLoc.width = logicalW;
	gLoc.height = logicalH;

	if (gLoc.win == None)
	{
		long mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | LeaveWindowMask | KeyPressMask;
		gLoc.win = veilX11CreateArgbWindow(state, mon->x, targetY, physW, physH, true, VEIL_WINTYPE_DOCK, "veilLocator", "Locator", mask);
		if (gLoc.win == None)
		{
			return;
		}
		gLoc.target = veilRenderTargetCreate(state->renderer, gLoc.win, state->argbVisual, 32, physW, physH);
		Atom blurAtom = XInternAtom(state->display, "_GELLIUM_BLUR_RECT", False);
		unsigned long vals[5] = { 0, 0, (unsigned long)physW, (unsigned long)physH, 0 };
		XChangeProperty(state->display, gLoc.win, blurAtom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)vals, 5);
	}
	else
	{
		XMoveWindow(state->display, gLoc.win, mon->x, targetY);
	}

	veilInputSetPlaceholder(&gLoc.searchInput, corbanI18nGetCurrent("Search applications"));
	veilInputSetText(&gLoc.searchInput, "");
	veilInputSetFocus(&gLoc.searchInput, true, veilAnimNowSec(), state->config.reducedMotion);
	refreshFilter(state);

	gLoc.open = true;
	gLoc.fadeSpring.value = state->config.reducedMotion ? 1.0 : 0.0;
	gLoc.fadeSpring.velocity = 0.0;
	gLoc.fadeSpring.target = 1.0;
	gLoc.openSpring.value = state->config.reducedMotion ? 1.0 : 0.0;
	gLoc.openSpring.velocity = 0.0;
	gLoc.openSpring.target = 1.0;
	for (int i = 0; i < VEIL_MAX_APPS; i++)
	{
		gLoc.hoverSprings[i].value = 0.0;
		gLoc.hoverSprings[i].velocity = 0.0;
		gLoc.hoverSprings[i].target = 0.0;
	}
	setWindowOpacity(state->display, gLoc.win, gLoc.fadeSpring.value);
	XMapRaised(state->display, gLoc.win);
	XSetInputFocus(state->display, gLoc.win, RevertToPointerRoot, CurrentTime);
	veilLocatorRender(state);
}

bool veilLocatorIsOpen(void)
{
	return gLoc.open;
}

bool veilLocatorUpdate(VeilState *state, double dt)
{
	if (!gLoc.open || state == NULL)
	{
		return false;
	}
	bool reduced = state->config.reducedMotion;
	double nowSec = veilAnimNowSec();
	bool active = veilScrollUpdate(&gLoc.scroll, dt, reduced);
	active |= veilInputUpdate(&gLoc.searchInput, dt, reduced, nowSec);
	if (veilSpringStep(&gLoc.fadeSpring, dt, reduced))
	{
		setWindowOpacity(state->display, gLoc.win, gLoc.fadeSpring.value);
		XFlush(state->display);
		active = true;
	}
	active |= veilSpringStep(&gLoc.openSpring, dt, reduced);
	for (int i = 0; i < gLoc.filteredCount; i++)
	{
		gLoc.hoverSprings[i].target = (i == gLoc.hoveredIndex || i == gLoc.selectedIndex) ? 1.0 : 0.0;
		active |= veilSpringStep(&gLoc.hoverSprings[i], dt, reduced);
	}
	return active;
}

void veilLocatorRender(VeilState *state)
{
	if (!gLoc.open || gLoc.target == NULL || state == NULL)
	{
		return;
	}
	VeilCanvas *c = veilRenderTargetBegin(gLoc.target);
	if (c == NULL)
	{
		return;
	}

	double s = state->uiScale > 0.1 ? state->uiScale : 1.0;
	veilCanvasSetScale(c, s);
	const VeilTokens *t = &state->tokens;
	int cols = 4;
	double gx, gy, gw, gh, cw, ch, isz;
	VeilRect searchRect, closeRect;
	computeGridMetrics(gLoc.width, gLoc.height, &cols, &gx, &gy, &gw, &gh, &cw, &ch, &isz, &searchRect, &closeRect);

	double openP = veilClamp(gLoc.openSpring.value, 0.0, 1.0);
	double topSlide = (1.0 - openP) * -14.0;
	double gridSlide = (1.0 - openP) * 22.0;

	veilCanvasClear(c, veilColorAlpha(t->panelSurface, 0.82 * openP));
	VeilRect animSearch = { searchRect.x, searchRect.y + topSlide, searchRect.w, searchRect.h };
	VeilRect animClose = { closeRect.x, closeRect.y + topSlide, closeRect.w, closeRect.h };
	veilInputRender(c, t, &gLoc.searchInput, animSearch);
	veilUiDrawIconButton(c, t, animClose, VEIL_ICON_CLOSE, 14.0, gLoc.hoveredClose, true, false);

	int rows = gLoc.filteredCount > 0 ? ((gLoc.filteredCount + cols - 1) / cols) : 0;
	double totalH = (double)rows * ch;
	veilScrollSetBounds(&gLoc.scroll, totalH > gh ? (totalH - gh) : 0.0);

	veilCanvasPushClip(c, gx - 4.0, gy, gw + 8.0, gh);
	if (gLoc.filteredCount == 0)
	{
		const char *emptyMsg = corbanI18nGetCurrent("No matching applications found");
		double ew = veilDrawMeasureTextPlain(c, t->fontFamily, 14.0, false, emptyMsg);
		veilDrawTextPlain(c, t->fontFamily, 14.0, false, t->textSecondary, gx + (gw - ew) * 0.5, gy + 48.0, emptyMsg);
	}
	else
	{
		int firstRow = (int)floor(gLoc.scroll.position / ch);
		if (firstRow < 0)
		{
			firstRow = 0;
		}
		int lastRow = (int)ceil((gLoc.scroll.position + gh) / ch);
		if (lastRow > rows)
		{
			lastRow = rows;
		}
		for (int r = firstRow; r < lastRow; r++)
		{
			for (int col = 0; col < cols; col++)
			{
				int idx = r * cols + col;
				if (idx >= gLoc.filteredCount)
				{
					break;
				}
				int appIdx = gLoc.filteredIndices[idx];
				const VeilAppEntry *app = &state->apps[appIdx];
				double hp = veilClamp(gLoc.hoverSprings[idx].value, 0.0, 1.0);
				double tx = gx + (double)col * cw + 4.0;
				double ty = gy + (double)r * ch - gLoc.scroll.position + 4.0 + gridSlide - hp * 3.0;
				double tw = cw - 8.0;
				double th = ch - 8.0;
				bool sel = (idx == gLoc.selectedIndex);
				bool hov = (idx == gLoc.hoveredIndex);
				bool pinned = veilStateIsAppPinned(state, app->id);
				if (hp > 0.02 || sel || hov)
				{
					double a = sel ? 0.22 : (0.14 * hp);
					VeilColor bg = veilColorAlpha(sel ? t->accent : t->textPrimary, a);
					VeilColor bd = sel ? t->accent : veilColorAlpha(t->border, hp);
					veilCanvasFillStrokeRect(c, tx, ty, tw, th, t->radiusMedium, bg, sel ? 1.4 : 1.0, bd);
				}

				if (hov || pinned)
				{
					VeilRect pinBtn = { tx + tw - 24.0, ty + 6.0, 18.0, 18.0 };
					if (hov)
					{
						bool pinHov = gLoc.hoveredPinBtn;
						VeilColor pBg = pinned ? (pinHov ? t->danger : t->accent) : (pinHov ? t->accent : t->controlSurface);
						VeilColor pFg = (pinned || pinHov) ? t->accentText : t->textPrimary;
						veilCanvasFillRect(c, pinBtn.x, pinBtn.y, pinBtn.w, pinBtn.h, 9.0, pBg);
						veilDrawIcon(c, pinned ? (pinHov ? VEIL_ICON_CLOSE : VEIL_ICON_CHECK) : VEIL_ICON_PLUS, pinBtn.x + 9.0, pinBtn.y + 9.0, 8.0, pFg);
					}
					else if (pinned)
					{
						veilCanvasFillRect(c, pinBtn.x, pinBtn.y, pinBtn.w, pinBtn.h, 9.0, veilColorAlpha(t->accent, 0.85));
						veilDrawIcon(c, VEIL_ICON_CHECK, pinBtn.x + 9.0, pinBtn.y + 9.0, 8.0, t->accentText);
					}
				}

				double ix = tx + (tw - isz) * 0.5;
				double iy = ty + 10.0;
				VeilImage *img = veilAppsGetIcon(state, appIdx);
				if (img != NULL)
				{
					veilCanvasImage(c, img, ix, iy, isz, isz, t->radiusSmall, 1.0);
				}
				else
				{
					char chBuf[2] = { app->name[0] != '\0' ? app->name[0] : '?', '\0' };
					veilCanvasFillStrokeRect(c, ix, iy, isz, isz, t->radiusMedium, t->controlSurface, 1.0, t->border);
					double mw = veilDrawMeasureTextPlain(c, t->fontFamily, 18.0, true, chBuf);
					veilDrawTextPlain(c, t->fontFamily, 18.0, true, t->textPrimary, ix + (isz - mw) * 0.5, iy + isz * 0.5 + 6.0, chBuf);
				}

				double nw = veilDrawMeasureTextPlain(c, t->fontFamily, 11.5, sel, app->name);
				double maxLabelW = tw - 10.0;
				double nx = nw < maxLabelW ? (tx + (tw - nw) * 0.5) : (tx + 5.0);
				veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, sel, t->textPrimary, nx, iy + isz + 18.0, maxLabelW, app->name);
			}
		}
	}
	veilCanvasPopClip(c);

	if (totalH > gh)
	{
		veilUiDrawScrollbar(c, t, gx + gw + 2.0, gy, gh, (int)gh, (int)ceil(totalH), gLoc.scroll.position);
	}

	veilRenderTargetEnd(gLoc.target, c);
}

static int hitTestApp(double mx, double my)
{
	int cols = 4;
	double gx, gy, gw, gh, cw, ch, isz;
	VeilRect sr, cr;
	computeGridMetrics(gLoc.width, gLoc.height, &cols, &gx, &gy, &gw, &gh, &cw, &ch, &isz, &sr, &cr);
	if (mx < gx || mx >= gx + gw || my < gy || my >= gy + gh)
	{
		return -1;
	}
	int col = (int)floor((mx - gx) / cw);
	int row = (int)floor((my - gy + gLoc.scroll.position) / ch);
	int idx = row * cols + col;
	return (idx >= 0 && idx < gLoc.filteredCount) ? idx : -1;
}

Window veilLocatorWindow(void)
{
	return gLoc.win;
}

bool veilLocatorHandleEvent(VeilState *state, const XEvent *ev)
{
	double nowSec = veilAnimNowSec();
	bool pasteChanged = false;
	if (veilInputX11HandleSelectionEvent(state->display, ev, gLoc.open ? &gLoc.searchInput : NULL, nowSec, &pasteChanged))
	{
		if (pasteChanged && gLoc.open)
		{
			refreshFilter(state);
			veilLocatorRender(state);
		}
		return true;
	}
	if (!gLoc.open || !veilX11EventMatchesWindow(ev, gLoc.win))
	{
		return false;
	}

	int cols = 4;
	double gx, gy, gw, gh, cw, ch, isz;
	VeilRect searchRect, closeRect;
	computeGridMetrics(gLoc.width, gLoc.height, &cols, &gx, &gy, &gw, &gh, &cw, &ch, &isz, &searchRect, &closeRect);

	if (ev->type == Expose && ev->xexpose.count == 0)
	{
		veilLocatorRender(state);
		return true;
	}
	if (ev->type == KeyPress)
	{
		XKeyEvent kev = ev->xkey;
		KeySym sym = XLookupKeysym(&kev, 0);
		if (sym == XK_Escape)
		{
			if (gLoc.searchInput.text[0] != '\0')
			{
				veilInputSetText(&gLoc.searchInput, "");
				refreshFilter(state);
				veilLocatorRender(state);
			}
			else
			{
				veilLocatorClose(state);
			}
			return true;
		}
		if (sym == XK_Return || sym == XK_KP_Enter)
		{
			if (gLoc.selectedIndex >= 0 && gLoc.selectedIndex < gLoc.filteredCount)
			{
				int appIdx = gLoc.filteredIndices[gLoc.selectedIndex];
				veilLocatorClose(state);
				veilAppsLaunch(&state->apps[appIdx]);
			}
			return true;
		}
		if (sym == XK_Left || sym == XK_Right || sym == XK_Up || sym == XK_Down)
		{
			if (gLoc.filteredCount > 0)
			{
				int idx = gLoc.selectedIndex < 0 ? 0 : gLoc.selectedIndex;
				if (sym == XK_Left && idx > 0)
				{
					idx--;
				}
				else if (sym == XK_Right && idx + 1 < gLoc.filteredCount)
				{
					idx++;
				}
				else if (sym == XK_Up && idx - cols >= 0)
				{
					idx -= cols;
				}
				else if (sym == XK_Down && idx + cols < gLoc.filteredCount)
				{
					idx += cols;
				}
				gLoc.selectedIndex = idx;
				gLoc.hoveredIndex = -1;
				ensureVisible(idx);
				veilLocatorRender(state);
			}
			return true;
		}
		char prev[sizeof(gLoc.searchInput.text)];
		snprintf(prev, sizeof(prev), "%s", gLoc.searchInput.text);
		veilInputX11HandleKeyEvent(state->display, gLoc.win, &gLoc.searchInput, &kev, nowSec);
		if (strcmp(prev, gLoc.searchInput.text) != 0)
		{
			refreshFilter(state);
		}
		veilLocatorRender(state);
		return true;
	}
	if (ev->type == MotionNotify)
	{
		double s = state->uiScale > 0.1 ? state->uiScale : 1.0;
		double mx = (double)ev->xmotion.x / s;
		double my = (double)ev->xmotion.y / s;

		if (gLoc.pressedIndex >= 0 && !gLoc.pressedPinBtn)
		{
			gLoc.dragCurX = mx;
			gLoc.dragCurY = my;
			if (!gLoc.dragActive && hypot(mx - gLoc.pressStartX, my - gLoc.pressStartY) > 8.0)
			{
				gLoc.dragActive = true;
			}
			if (gLoc.dragActive)
			{
				bool prevDockZone = gLoc.dragInDockZone;
				int appIdx = gLoc.filteredIndices[gLoc.pressedIndex];
				bool canPin = (state->apps[appIdx].id[0] != '\0' && !veilStateIsAppPinned(state, state->apps[appIdx].id));
				gLoc.dragInDockZone = canPin && (my >= (double)gLoc.height - 120.0);
				if (gLoc.dragInDockZone != prevDockZone)
				{
					veilIpcSend(gLoc.dragInDockZone ? "dock-drop-hover 1" : "dock-drop-hover 0");
				}
				renderDragWindow(state, ev->xmotion.x_root, ev->xmotion.y_root);
				return true;
			}
		}
		bool prevClose = gLoc.hoveredClose;
		bool prevPin = gLoc.hoveredPinBtn;
		int prevHov = gLoc.hoveredIndex;
		int prevSel = gLoc.selectedIndex;
		gLoc.hoveredClose = veilUiRectContains(closeRect, mx, my);
		gLoc.hoveredIndex = hitTestApp(mx, my);
		gLoc.hoveredPinBtn = false;
		if (gLoc.hoveredIndex >= 0)
		{
			int r = gLoc.hoveredIndex / cols;
			int col = gLoc.hoveredIndex % cols;
			double tx = gx + (double)col * cw + 4.0;
			double ty = gy + (double)r * ch - gLoc.scroll.position + 4.0;
			double tw = cw - 8.0;
			VeilRect pinBtn = { tx + tw - 24.0, ty + 6.0, 18.0, 18.0 };
			gLoc.hoveredPinBtn = veilUiRectContains(pinBtn, mx, my);
		}
		if (gLoc.hoveredIndex >= 0 && gLoc.hoveredIndex != prevHov)
		{
			gLoc.selectedIndex = gLoc.hoveredIndex;
		}
		bool changed = veilInputMouseMove(&gLoc.searchInput, searchRect, mx, my);
		VeilCursorKind next = veilUiRectContains(searchRect, mx, my) ? VEIL_CURSOR_TEXT : ((gLoc.hoveredClose || gLoc.hoveredIndex >= 0) ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT);
		if (next != gLoc.lastCursor)
		{
			gLoc.lastCursor = next;
			veilX11SetWindowCursor(state, gLoc.win, next);
		}
		if (changed || prevClose != gLoc.hoveredClose || prevPin != gLoc.hoveredPinBtn || prevHov != gLoc.hoveredIndex || prevSel != gLoc.selectedIndex)
		{
			veilLocatorRender(state);
		}
		return true;
	}
	if (ev->type == ButtonPress)
	{
		if (ev->xbutton.button == Button4 || ev->xbutton.button == Button5)
		{
			int dir = ev->xbutton.button == Button4 ? -1 : 1;
			if (veilScrollWheel(&gLoc.scroll, dir, ch * 0.65, nowSec) && state->config.reducedMotion)
			{
				veilScrollUpdate(&gLoc.scroll, 0.0, true);
				veilLocatorRender(state);
			}
			return true;
		}
		double s = state->uiScale > 0.1 ? state->uiScale : 1.0;
		double mx = (double)ev->xbutton.x / s;
		double my = (double)ev->xbutton.y / s;

		if (ev->xbutton.button == Button3)
		{
			int hit = hitTestApp(mx, my);
			if (hit >= 0 && hit < gLoc.filteredCount)
			{
				int appIdx = gLoc.filteredIndices[hit];
				if (state->apps[appIdx].id[0] != '\0')
				{
					veilStateTogglePin(state, state->apps[appIdx].id);
					veilIpcSend("sync-config");
					veilLocatorRender(state);
				}
			}
			return true;
		}

		if (ev->xbutton.button != Button1)
		{
			return true;
		}
		if (veilUiRectContains(closeRect, mx, my))
		{
			veilLocatorClose(state);
			return true;
		}
		bool cleared = false;
		if (veilInputMouseDown(&gLoc.searchInput, searchRect, mx, my, (ev->xbutton.state & ShiftMask) != 0, nowSec, state->config.reducedMotion, &cleared))
		{
			if (cleared)
			{
				refreshFilter(state);
			}
			veilLocatorRender(state);
			return true;
		}
		int hit = hitTestApp(mx, my);
		if (hit >= 0 && hit < gLoc.filteredCount)
		{
			int r = hit / cols;
			int col = hit % cols;
			double tx = gx + (double)col * cw + 4.0;
			double ty = gy + (double)r * ch - gLoc.scroll.position + 4.0;
			double tw = cw - 8.0;
			VeilRect pinBtn = { tx + tw - 24.0, ty + 6.0, 18.0, 18.0 };
			gLoc.pressedIndex = hit;
			gLoc.pressedPinBtn = veilUiRectContains(pinBtn, mx, my);
			gLoc.pressStartX = mx;
			gLoc.pressStartY = my;
			gLoc.dragCurX = mx;
			gLoc.dragCurY = my;
			gLoc.dragActive = false;
			gLoc.dragInDockZone = false;
			return true;
		}
		gLoc.pressedIndex = -1;
		gLoc.pressedPinBtn = false;
		gLoc.dragActive = false;
		return true;
	}
	if (ev->type == ButtonRelease && ev->xbutton.button == Button1)
	{
		veilInputMouseUp(&gLoc.searchInput);
		double s = state->uiScale > 0.1 ? state->uiScale : 1.0;
		double mx = (double)ev->xbutton.x / s;
		double my = (double)ev->xbutton.y / s;

		if (gLoc.pressedIndex >= 0 && gLoc.pressedIndex < gLoc.filteredCount)
		{
			int pIdx = gLoc.pressedIndex;
			bool wasDrag = gLoc.dragActive;
			bool inDock = gLoc.dragInDockZone;
			bool wasPinBtn = gLoc.pressedPinBtn;
			int appIdx = gLoc.filteredIndices[pIdx];

			gLoc.pressedIndex = -1;
			gLoc.pressedPinBtn = false;
			gLoc.dragActive = false;
			gLoc.dragInDockZone = false;
			hideDragWindow(state);

			if (wasDrag)
			{
				if (inDock)
				{
					veilIpcSend("dock-drop-hover 0");
				}
				if (inDock && state->apps[appIdx].id[0] != '\0' && !veilStateIsAppPinned(state, state->apps[appIdx].id))
				{
					veilStateTogglePin(state, state->apps[appIdx].id);
					veilIpcSend("sync-config");
				}
				veilLocatorRender(state);
				return true;
			}

			int releaseHit = hitTestApp(mx, my);
			if (releaseHit == pIdx)
			{
				if (wasPinBtn && state->apps[appIdx].id[0] != '\0')
				{
					veilStateTogglePin(state, state->apps[appIdx].id);
					veilIpcSend("sync-config");
					veilLocatorRender(state);
					return true;
				}
				veilLocatorClose(state);
				veilAppsLaunch(&state->apps[appIdx]);
				return true;
			}
			veilLocatorRender(state);
		}
		return true;
	}
	return true;
}

void veilLocatorDestroy(VeilState *state)
{
	veilLocatorClose(state);
	if (gLoc.dragTarget != NULL)
	{
		veilRenderTargetDestroy(gLoc.dragTarget);
		gLoc.dragTarget = NULL;
	}
	if (gLoc.dragWin != None && state != NULL && state->display != NULL)
	{
		XDestroyWindow(state->display, gLoc.dragWin);
		gLoc.dragWin = None;
	}
	if (gLoc.target != NULL)
	{
		veilRenderTargetDestroy(gLoc.target);
		gLoc.target = NULL;
	}
	if (gLoc.win != None && state != NULL && state->display != NULL)
	{
		veilInputX11ForgetWindow(gLoc.win);
		XDestroyWindow(state->display, gLoc.win);
		gLoc.win = None;
	}
}
