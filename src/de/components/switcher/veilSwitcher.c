#define _POSIX_C_SOURCE 200809L

#include "components/switcher/veilSwitcher.h"
#include "state/veilState.h"
#include "components/switcher/veilThumb.h"
#include "renderer/veilRenderer.h"
#include "services/apps/veilApps.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define SW_MAX_ITEMS 32
#define SW_CARD_W 220
#define SW_CARD_H 164
#define SW_THUMB_W 202
#define SW_THUMB_H 116
#define SW_CARD_GAP 14
#define SW_PAD_X 20
#define SW_PAD_TOP 18
#define SW_FOOTER_H 34

typedef struct
{
	Window xid;
	char title[256];
	char wmClass[128];
	bool minimized;
	bool active;
	VeilImage *thumb;
	VeilImage *icon;
} SwitcherItem;

static Window gSwitcherWin = None;
static VeilRenderTarget *gSwitcherTarget = NULL;
static int gWinW = 0;
static int gWinH = 0;
static bool gOpen = false;
static bool gHoldAltMode = false;

static SwitcherItem gItems[SW_MAX_ITEMS];
static int gItemCount = 0;
static int gSelected = 0;
static int gMaxVisible = 5;

static VeilSpring gOpenSpring;
static VeilSpring gSelectSpring;
static VeilSpring gScrollSpring;
static VeilCursorKind gLastCursor = VEIL_CURSOR_DEFAULT;

static bool isKeyDown(Display *dpy, KeySym sym)
{
	KeyCode code = XKeysymToKeycode(dpy, sym);
	if (code == 0)
	{
		return false;
	}
	char keys[32];
	XQueryKeymap(dpy, keys);
	return (keys[code / 8] & (1 << (code % 8))) != 0;
}

static bool isAltHeld(Display *dpy)
{
	return isKeyDown(dpy, XK_Alt_L) || isKeyDown(dpy, XK_Alt_R);
}

static void clearItems(void)
{
	for (int i = 0; i < gItemCount; i++)
	{
		if (gItems[i].thumb != NULL)
		{
			veilImageDestroy(gItems[i].thumb);
			gItems[i].thumb = NULL;
		}
	}
	gItemCount = 0;
}

static void appendItemFromClient(VeilState *state, const VeilClientWindow *c)
{
	if (gItemCount >= SW_MAX_ITEMS)
	{
		return;
	}
	SwitcherItem *it = &gItems[gItemCount++];
	memset(it, 0, sizeof(*it));
	it->xid = c->xid;
	snprintf(it->title, sizeof(it->title), "%s", c->title);
	snprintf(it->wmClass, sizeof(it->wmClass), "%s", c->wmClass);
	it->minimized = c->minimized;
	it->active = c->active;
	it->thumb = c->minimized ? NULL : veilThumbCaptureWindow(state, c->xid, SW_THUMB_W, SW_THUMB_H);
	it->icon = c->iconImage;
	if (it->icon == NULL && c->wmClass[0] != '\0')
	{
		int appIdx = veilStateFindAppByClass(state, c->wmClass);
		if (appIdx >= 0)
		{
			it->icon = veilAppsGetIcon(state, appIdx);
		}
	}
}

static void buildWindowItems(VeilState *state, int monitorIndex)
{
	clearItems();

	for (int i = state->clientCount - 1; i >= 0; i--)
	{
		const VeilClientWindow *c = &state->clients[i];
		if (c->active && veilThumbClientPassesSwitcherFilter(state, c, monitorIndex))
		{
			appendItemFromClient(state, c);
			break;
		}
	}

	for (int i = state->clientCount - 1; i >= 0; i--)
	{
		const VeilClientWindow *c = &state->clients[i];
		if (c->active || !veilThumbClientPassesSwitcherFilter(state, c, monitorIndex))
		{
			continue;
		}
		appendItemFromClient(state, c);
	}
}

static void updateScrollTarget(void)
{
	if (gItemCount <= gMaxVisible)
	{
		gScrollSpring.target = 0.0;
		return;
	}
	double maxScroll = (double)(gItemCount - gMaxVisible);
	double target = (double)gSelected - (double)(gMaxVisible - 1) * 0.5;
	if (target < 0.0)
	{
		target = 0.0;
	}
	if (target > maxScroll)
	{
		target = maxScroll;
	}
	gScrollSpring.target = target;
}

static void ensureWindow(VeilState *state, int monitorIndex)
{
	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = state->cursorMonitorIndex;
	}
	const VeilMonitor *mon = &state->monitors[monitorIndex];

	int maxByWidth = (mon->width - 80 - SW_PAD_X * 2 + SW_CARD_GAP) / (SW_CARD_W + SW_CARD_GAP);
	if (maxByWidth < 1)
	{
		maxByWidth = 1;
	}
	if (maxByWidth > 5)
	{
		maxByWidth = 5;
	}
	gMaxVisible = maxByWidth;

	int visibleCount = gItemCount < gMaxVisible ? gItemCount : gMaxVisible;
	if (visibleCount < 1)
	{
		visibleCount = 1;
	}

	int w = SW_PAD_X * 2 + visibleCount * SW_CARD_W + (visibleCount - 1) * SW_CARD_GAP;
	int h = SW_PAD_TOP + SW_CARD_H + SW_FOOTER_H + 10;
	int x = mon->x + (mon->width - w) / 2;
	int y = mon->y + (mon->height - h) / 2;

	if (gSwitcherWin == None)
	{
		long mask = ExposureMask | KeyPressMask | KeyReleaseMask | ButtonPressMask | PointerMotionMask | FocusChangeMask;
		gSwitcherWin = veilX11CreateArgbWindow(state, x, y, w, h, true, VEIL_WINTYPE_POPUP, "veilSwitcher", "Gellium Switcher", mask);
	}
	else
	{
		XMoveResizeWindow(state->display, gSwitcherWin, x, y, (unsigned int)w, (unsigned int)h);
	}

	if (gSwitcherTarget == NULL && state->renderer != NULL)
	{
		gSwitcherTarget = veilRenderTargetCreate(state->renderer, gSwitcherWin, state->argbVisual, 32, w, h);
		gWinW = w;
		gWinH = h;
	}
	else if (gSwitcherTarget != NULL && (gWinW != w || gWinH != h))
	{
		veilRenderTargetResize(gSwitcherTarget, w, h);
		gWinW = w;
		gWinH = h;
	}
}

void veilSwitcherInit(VeilState *state)
{
	(void)state;
	gSwitcherWin = None;
	gSwitcherTarget = NULL;
	gWinW = 0;
	gWinH = 0;
	gOpen = false;
	gHoldAltMode = false;
	gItemCount = 0;
	gSelected = 0;
	veilSpringInit(&gOpenSpring, 0.0, 340.0, 28.0);
	veilSpringInit(&gSelectSpring, 0.0, 420.0, 34.0);
	veilSpringInit(&gScrollSpring, 0.0, 320.0, 30.0);
}

void veilSwitcherDestroy(VeilState *state)
{
	veilSwitcherClose(state, false);
	clearItems();
	if (gSwitcherTarget != NULL)
	{
		veilRenderTargetDestroy(gSwitcherTarget);
		gSwitcherTarget = NULL;
	}
	if (gSwitcherWin != None && state->display != NULL)
	{
		XDestroyWindow(state->display, gSwitcherWin);
		gSwitcherWin = None;
	}
}

bool veilSwitcherIsOpen(void)
{
	return gOpen;
}

void veilSwitcherClose(VeilState *state, bool commitSelection)
{
	if (!gOpen)
	{
		return;
	}

	Window targetWin = None;
	if (commitSelection && gSelected >= 0 && gSelected < gItemCount)
	{
		targetWin = gItems[gSelected].xid;
	}

	gOpen = false;
	gHoldAltMode = false;
	if (gSwitcherWin != None && state->display != NULL)
	{
		XUngrabKeyboard(state->display, CurrentTime);
		XUnmapWindow(state->display, gSwitcherWin);
		XFlush(state->display);
	}

	clearItems();

	if (targetWin != None)
	{
		veilX11ActivateWindow(state, targetWin);
	}
}

static void stepSelection(int direction)
{
	if (gItemCount <= 0)
	{
		return;
	}
	gSelected = (gSelected + direction) % gItemCount;
	if (gSelected < 0)
	{
		gSelected += gItemCount;
	}
	gSelectSpring.target = (double)gSelected;
	updateScrollTarget();
}

bool veilSwitcherTrigger(VeilState *state, int monitorIndex, int direction, bool holdAltMode, char *summaryOut, int summarySize)
{
	int step = direction >= 0 ? 1 : -1;

	if (gOpen)
	{
		stepSelection(step);
		state->needsRedraw = true;
		if (summaryOut && summarySize > 0 && gSelected >= 0 && gSelected < gItemCount)
		{
			snprintf(summaryOut, (size_t)summarySize, corbanI18nGetCurrent("Switcher: %s (%d/%d)"), gItems[gSelected].title, gSelected + 1, gItemCount);
		}
		return true;
	}

	veilX11RefreshWindows(state);
	int filterMon = monitorIndex;
	if (state->activeMonitorIndex >= 0 && state->activeMonitorIndex < state->monitorCount && state->activeWindow != None)
	{
		filterMon = state->activeMonitorIndex;
	}
	buildWindowItems(state, filterMon);
	if (gItemCount == 0)
	{
		if (summaryOut && summarySize > 0)
		{
			snprintf(summaryOut, (size_t)summarySize, "%s", corbanI18nGetCurrent("Switcher: no open windows"));
		}
		return false;
	}

	gSelected = gItemCount > 1 ? (step > 0 ? 1 : gItemCount - 1) : 0;

	if (holdAltMode && !isAltHeld(state->display))
	{
		Window target = gItems[gSelected].xid;
		if (summaryOut && summarySize > 0)
		{
			snprintf(summaryOut, (size_t)summarySize, corbanI18nGetCurrent("Switched to %s"), gItems[gSelected].title);
		}
		clearItems();
		veilX11ActivateWindow(state, target);
		return true;
	}

	gHoldAltMode = holdAltMode;
	gOpen = true;
	ensureWindow(state, monitorIndex);

	veilSpringInit(&gOpenSpring, state->config.reducedMotion ? 1.0 : 0.0, 340.0, 28.0);
	gOpenSpring.target = 1.0;
	veilSpringInit(&gSelectSpring, (double)gSelected, 420.0, 34.0);
	gSelectSpring.target = (double)gSelected;
	veilSpringInit(&gScrollSpring, 0.0, 320.0, 30.0);
	updateScrollTarget();
	if (state->config.reducedMotion)
	{
		gScrollSpring.value = gScrollSpring.target;
	}

	XMapRaised(state->display, gSwitcherWin);
	for (int attempt = 0; attempt < 10; attempt++)
	{
		int rc = XGrabKeyboard(state->display, gSwitcherWin, True, GrabModeAsync, GrabModeAsync, CurrentTime);
		if (rc == GrabSuccess)
		{
			break;
		}
		struct timespec ts = { 0, 10000000L };
		nanosleep(&ts, NULL);
	}
	XFlush(state->display);

	state->needsRedraw = true;
	if (summaryOut && summarySize > 0)
	{
		snprintf(summaryOut, (size_t)summarySize, corbanI18nGetCurrent("Switcher: %s (%d/%d)"), gItems[gSelected].title, gSelected + 1, gItemCount);
	}
	return true;
}

bool veilSwitcherUpdate(VeilState *state, double dt)
{
	if (!gOpen)
	{
		return false;
	}

	if (gHoldAltMode && !isAltHeld(state->display))
	{
		veilSwitcherClose(state, true);
		return false;
	}

	bool reduced = state->config.reducedMotion;
	bool a = veilSpringStep(&gOpenSpring, dt, reduced);
	bool b = veilSpringStep(&gSelectSpring, dt, reduced);
	bool c = veilSpringStep(&gScrollSpring, dt, reduced);
	return a || b || c;
}

static int cardIndexAtPoint(int px, int py)
{
	if (py < SW_PAD_TOP || py > SW_PAD_TOP + SW_CARD_H)
	{
		return -1;
	}
	double stride = (double)(SW_CARD_W + SW_CARD_GAP);
	double relX = (double)(px - SW_PAD_X) + gScrollSpring.value * stride;
	if (relX < 0.0)
	{
		return -1;
	}
	int idx = (int)(relX / stride);
	double inCardX = relX - (double)idx * stride;
	if (idx >= 0 && idx < gItemCount && inCardX <= (double)SW_CARD_W)
	{
		return idx;
	}
	return -1;
}

void veilSwitcherRender(VeilState *state)
{
	if (!gOpen || gSwitcherWin == None || gSwitcherTarget == NULL)
	{
		return;
	}

	const VeilTokens *t = &state->tokens;
	double alpha = veilClamp(gOpenSpring.value, 0.0, 1.0);
	double slideY = (1.0 - alpha) * 10.0;
	double stride = (double)(SW_CARD_W + SW_CARD_GAP);

	VeilCanvas *c = veilRenderTargetBegin(gSwitcherTarget);
	if (c == NULL)
	{
		return;
	}

	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });
	veilCanvasSetOffset(c, 0.0, slideY);

	VeilColor panelFill = t->panelSurface;
	panelFill.a *= alpha;
	veilDrawGlassPanel(c, t, 1.0, 1.0, (double)gWinW - 2.0, (double)gWinH - 2.0, t->radiusLarge, panelFill);

	veilCanvasPushClip(c, SW_PAD_X - 4.0, SW_PAD_TOP - 4.0, (double)(gWinW - SW_PAD_X * 2 + 8), SW_CARD_H + 8.0);

	double hlX = (double)SW_PAD_X + (gSelectSpring.value - gScrollSpring.value) * stride;
	double hlY = (double)SW_PAD_TOP;
	veilCanvasFillStrokeRect(
		c,
		hlX,
		hlY,
		SW_CARD_W,
		SW_CARD_H,
		13.0,
		veilColorAlpha(t->controlSurface, alpha),
		2.0,
		veilColorAlpha(t->accent, 0.92 * alpha)
	);

	for (int i = 0; i < gItemCount; i++)
	{
		double cx = (double)SW_PAD_X + ((double)i - gScrollSpring.value) * stride;
		if (cx + SW_CARD_W < 0.0 || cx > (double)gWinW)
		{
			continue;
		}
		double cy = (double)SW_PAD_TOP;
		const SwitcherItem *it = &gItems[i];
		bool isSel = (i == gSelected);

		if (!isSel)
		{
			veilCanvasFillStrokeRect(
				c,
				cx,
				cy,
				SW_CARD_W,
				SW_CARD_H,
				13.0,
				veilColorAlpha(t->cardSurface, 0.72 * alpha),
				1.0,
				veilColorAlpha(t->hairline, 0.7 * alpha)
			);
		}

		double tx = cx + (SW_CARD_W - SW_THUMB_W) * 0.5;
		double ty = cy + 9.0;
		VeilColor well = t->barSurface;
		well.a = 0.88 * alpha;
		veilCanvasFillRect(c, tx, ty, SW_THUMB_W, SW_THUMB_H, 9.0, well);

		if (it->thumb != NULL)
		{
			veilCanvasImage(c, it->thumb, tx, ty, SW_THUMB_W, SW_THUMB_H, 9.0, alpha);
		}
		else
		{
			double iconSz = 42.0;
			double ix = tx + (SW_THUMB_W - iconSz) * 0.5;
			double iy = ty + (SW_THUMB_H - iconSz) * 0.5 - (it->minimized ? 8.0 : 0.0);
			if (it->icon != NULL)
			{
				veilDrawImageScaled(c, it->icon, ix, iy, iconSz);
			}
			else
			{
				veilDrawFallbackAppIcon(c, t, it->title, ix, iy, iconSz);
			}
			if (it->minimized)
			{
				const char *badge = "Minimized";
				double bw = veilDrawMeasureText(c, t->fontFamily, 11.0, false, badge);
				veilDrawText(c, t->fontFamily, 11.0, false, t->textSecondary, tx + (SW_THUMB_W - bw) * 0.5, ty + SW_THUMB_H - 14.0, badge);
			}
		}

		veilCanvasStrokeRect(c, tx + 0.5, ty + 0.5, SW_THUMB_W - 1.0, SW_THUMB_H - 1.0, 9.0, 1.0, veilColorAlpha(t->hairline, 0.8 * alpha));

		double rowY = ty + SW_THUMB_H + 10.0;
		double iconX = tx + 2.0;
		if (it->icon != NULL)
		{
			veilDrawImageScaled(c, it->icon, iconX, rowY, 18.0);
		}
		else
		{
			veilDrawFallbackAppIcon(c, t, it->title, iconX, rowY, 18.0);
		}

		VeilColor labelCol = isSel ? t->textPrimary : t->textSecondary;
		labelCol.a *= alpha;
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, isSel, labelCol, iconX + 24.0, rowY + 13.0, SW_THUMB_W - 26.0, it->title);
	}

	veilCanvasPopClip(c);

	if (gSelected >= 0 && gSelected < gItemCount)
	{
		const SwitcherItem *sel = &gItems[gSelected];
		char footer[300];
		if (sel->minimized)
		{
			snprintf(footer, sizeof(footer), corbanI18nGetCurrent("%s  •  Minimized  (%d/%d)"), sel->title, gSelected + 1, gItemCount);
		}
		else
		{
			snprintf(footer, sizeof(footer), "%s  (%d/%d)", sel->title, gSelected + 1, gItemCount);
		}
		double fw = veilDrawMeasureText(c, t->fontFamily, 12.5, true, footer);
		double maxFw = (double)(gWinW - SW_PAD_X * 2);
		double fx = fw < maxFw ? ((double)gWinW - fw) * 0.5 : (double)SW_PAD_X;
		VeilColor footCol = t->textPrimary;
		footCol.a *= alpha;
		veilDrawTextEllipsized(c, t->fontFamily, 12.5, true, footCol, fx, (double)gWinH - 15.0, maxFw, footer);
	}

	veilCanvasSetOffset(c, 0.0, 0.0);
	veilRenderTargetEnd(gSwitcherTarget, c);
}

bool veilSwitcherHandleEvent(VeilState *state, const XEvent *ev)
{
	if (!gOpen || ev->xany.window != gSwitcherWin)
	{
		return false;
	}

	if (ev->type == Expose && ev->xexpose.count == 0)
	{
		state->needsRedraw = true;
		return true;
	}

	if (ev->type == KeyPress)
	{
		KeySym sym = XLookupKeysym((XKeyEvent *)&ev->xkey, 0);
		if (sym == XK_Escape)
		{
			veilSwitcherClose(state, false);
			return true;
		}
		if (sym == XK_Return || sym == XK_KP_Enter || sym == XK_space)
		{
			veilSwitcherClose(state, true);
			return true;
		}
		if (sym == XK_Tab || sym == XK_ISO_Left_Tab)
		{
			int dir = ((ev->xkey.state & ShiftMask) || sym == XK_ISO_Left_Tab) ? -1 : 1;
			stepSelection(dir);
			state->needsRedraw = true;
			return true;
		}
		if (sym == XK_Right || sym == XK_l || sym == XK_L)
		{
			stepSelection(1);
			state->needsRedraw = true;
			return true;
		}
		if (sym == XK_Left || sym == XK_h || sym == XK_H)
		{
			stepSelection(-1);
			state->needsRedraw = true;
			return true;
		}
		return true;
	}

	if (ev->type == KeyRelease)
	{
		KeySym sym = XLookupKeysym((XKeyEvent *)&ev->xkey, 0);
		if (gHoldAltMode && (sym == XK_Alt_L || sym == XK_Alt_R || sym == XK_Meta_L || sym == XK_Meta_R))
		{
			veilSwitcherClose(state, true);
			return true;
		}
		return true;
	}

	if (ev->type == MotionNotify)
	{
		int idx = cardIndexAtPoint(ev->xmotion.x, ev->xmotion.y);
		VeilCursorKind cur = idx >= 0 ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT;
		if (cur != gLastCursor)
		{
			gLastCursor = cur;
			veilX11SetWindowCursor(state, gSwitcherWin, cur);
		}
		if (idx >= 0 && idx != gSelected)
		{
			gSelected = idx;
			gSelectSpring.target = (double)idx;
			updateScrollTarget();
			state->needsRedraw = true;
		}
		return true;
	}

	if (ev->type == ButtonPress)
	{
		int idx = cardIndexAtPoint(ev->xbutton.x, ev->xbutton.y);
		if (idx >= 0)
		{
			gSelected = idx;
			veilSwitcherClose(state, true);
		}
		else
		{
			veilSwitcherClose(state, false);
		}
		return true;
	}

	return true;
}
