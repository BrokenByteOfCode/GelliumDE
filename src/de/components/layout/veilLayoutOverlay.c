#define _POSIX_C_SOURCE 200809L

#include "components/layout/veilLayoutOverlay.h"
#include "state/veilState.h"
#include "renderer/veilRenderer.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"

#include <X11/Xatom.h>
#include <X11/XKBlib.h>
#include <stdio.h>
#include <string.h>

#define OVERLAY_W 300
#define OVERLAY_HEADER_H 46
#define OVERLAY_ROW_H 40
#define OVERLAY_PAD 14

static Window gWindow = None;
static VeilRenderTarget *gTarget = NULL;
static bool gVisible = false;
static bool gMapped = false;
static int gW = OVERLAY_W;
static int gH = OVERLAY_HEADER_H + OVERLAY_PAD;
static int gSelected = 0;
static int gCount = 0;
static char gNames[VEIL_LAYOUT_OVERLAY_MAX][VEIL_LAYOUT_OVERLAY_NAME_MAX];

static int clampInt(int v, int lo, int hi)
{
	if (v < lo)
	{
		return lo;
	}

	if (v > hi)
	{
		return hi;
	}

	return v;
}

static void loadNames(VeilState *state, const int *order, int orderCount)
{
	char rawNames[XkbNumKbdGroups][VEIL_LAYOUT_OVERLAY_NAME_MAX];
	memset(rawNames, 0, sizeof(rawNames));
	int xkbCount = 0;

	if (state != NULL && state->display != NULL)
	{
		XkbDescPtr desc = XkbAllocKeyboard();
		if (desc != NULL)
		{
			if (XkbGetNames(state->display, XkbGroupNamesMask, desc) == Success && desc->names != NULL)
			{
				for (int i = 0; i < XkbNumKbdGroups; i++)
				{
					if (desc->names->groups[i] == None)
					{
						continue;
					}
					char *name = XGetAtomName(state->display, desc->names->groups[i]);
					if (name != NULL)
					{
						snprintf(rawNames[xkbCount], VEIL_LAYOUT_OVERLAY_NAME_MAX, "%s", name);
						XFree(name);
					}
					xkbCount++;
				}
			}
			XkbFreeKeyboard(desc, XkbGroupNamesMask, True);
		}
	}

	if (xkbCount <= 0)
	{
		xkbCount = 1;
	}

	int count = (order != NULL && orderCount > 0) ? orderCount : xkbCount;
	if (count > VEIL_LAYOUT_OVERLAY_MAX)
	{
		count = VEIL_LAYOUT_OVERLAY_MAX;
	}

	gCount = count;
	for (int i = 0; i < count; i++)
	{
		int srcIdx = (order != NULL && orderCount > 0) ? order[i] : i;
		if (srcIdx >= 0 && srcIdx < xkbCount && rawNames[srcIdx][0] != '\0')
		{
			snprintf(gNames[i], VEIL_LAYOUT_OVERLAY_NAME_MAX, "%s", rawNames[srcIdx]);
		}
		else
		{
			snprintf(gNames[i], VEIL_LAYOUT_OVERLAY_NAME_MAX, "Layout %d", srcIdx + 1);
		}
	}
}

static void sizeForCount(int count, int *outW, int *outH)
{
	*outW = OVERLAY_W;
	*outH = OVERLAY_HEADER_H + count * OVERLAY_ROW_H + OVERLAY_PAD;
}

static void ensureWindow(VeilState *state)
{
	int w = 0;
	int h = 0;
	sizeForCount(gCount, &w, &h);

	int mon = state->activeMonitorIndex;
	if (mon < 0 || mon >= state->monitorCount)
	{
		mon = state->cursorMonitorIndex;
	}
	if (mon < 0 || mon >= state->monitorCount)
	{
		mon = state->primaryMonitorIndex;
	}
	if (mon < 0 || mon >= state->monitorCount)
	{
		mon = 0;
	}

	int x = 0;
	int y = 0;
	if (state->monitorCount > 0)
	{
		const VeilMonitor *m = &state->monitors[mon];
		x = m->x + (m->width - w) / 2;
		y = m->y + m->height / 3;
	}

	if (gWindow == None)
	{
		long mask = ExposureMask;
		gWindow = veilX11CreateArgbWindow(
			state,
			x,
			y,
			w,
			h,
			true,
			VEIL_WINTYPE_POPUP,
			"veilLayoutOverlay",
			"Keyboard Layout",
			mask
		);
		gW = w;
		gH = h;
		if (state->renderer != NULL)
		{
			gTarget = veilRenderTargetCreate(state->renderer, gWindow, state->argbVisual, 32, gW, gH);
		}

		return;
	}

	gW = w;
	gH = h;
	XMoveResizeWindow(state->display, gWindow, x, y, (unsigned int)gW, (unsigned int)gH);
	if (gTarget != NULL)
	{
		veilRenderTargetResize(gTarget, gW, gH);
	}
}

void veilLayoutOverlayInit(VeilState *state)
{
	(void)state;
	gWindow = None;
	gTarget = NULL;
	gVisible = false;
	gMapped = false;
	gSelected = 0;
	gCount = 0;
	memset(gNames, 0, sizeof(gNames));
}

void veilLayoutOverlayDestroy(VeilState *state)
{
	if (gTarget != NULL)
	{
		veilRenderTargetDestroy(gTarget);
		gTarget = NULL;
	}

	if (gWindow != None && state != NULL && state->display != NULL)
	{
		XDestroyWindow(state->display, gWindow);
		gWindow = None;
	}

	gVisible = false;
	gMapped = false;
	gCount = 0;
}

bool veilLayoutOverlayIsVisible(void)
{
	return gVisible && gMapped;
}

void veilLayoutOverlayShowOrder(VeilState *state, const int *order, int count, int selected)
{
	if (state == NULL || state->display == NULL)
	{
		return;
	}

	loadNames(state, order, count);
	gSelected = clampInt(selected, 0, gCount - 1);
	ensureWindow(state);

	XMapRaised(state->display, gWindow);
	XFlush(state->display);
	gMapped = true;
	gVisible = true;
	veilLayoutOverlayRender(state);
}

void veilLayoutOverlayShow(VeilState *state, int selected)
{
	veilLayoutOverlayShowOrder(state, NULL, 0, selected);
}

void veilLayoutOverlaySetSelected(VeilState *state, int selected)
{
	if (gCount <= 0)
	{
		return;
	}

	gSelected = clampInt(selected, 0, gCount - 1);
	if (gVisible)
	{
		veilLayoutOverlayRender(state);
	}
}

void veilLayoutOverlayHide(VeilState *state)
{
	gVisible = false;
	if (gMapped && gWindow != None && state != NULL && state->display != NULL)
	{
		XUnmapWindow(state->display, gWindow);
		XFlush(state->display);
	}

	gMapped = false;
}

bool veilLayoutOverlayUpdate(VeilState *state, double dt)
{
	(void)state;
	(void)dt;
	return false;
}

void veilLayoutOverlayRender(VeilState *state)
{
	if (!gVisible || !gMapped || gTarget == NULL)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(gTarget);
	if (c == NULL)
	{
		return;
	}

	const VeilTokens *t = &state->tokens;
	double w = (double)gW;
	double h = (double)gH;

	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });
	veilDrawGlassPanel(c, t, 0.0, 0.0, w, h, 16.0, t->panelSurface);
	veilDrawText(c, t->fontFamily, 14.0, true, t->textPrimary, OVERLAY_PAD, 28.0, "Input Layout");
	veilUiDrawDivider(c, t, OVERLAY_PAD, OVERLAY_HEADER_H - 6.0, w - 2.0 * OVERLAY_PAD);

	for (int i = 0; i < gCount; i++)
	{
		double ry = OVERLAY_HEADER_H + (double)i * OVERLAY_ROW_H;
		bool sel = (i == gSelected);
		double rowW = w - 2.0 * OVERLAY_PAD;

		if (sel)
		{
			veilCanvasFillStrokeRect(
				c,
				OVERLAY_PAD,
				ry + 4.0,
				rowW,
				OVERLAY_ROW_H - 8.0,
				t->radiusSmall,
				t->accent,
				1.4,
				t->accent
			);
		}

		VeilColor fg = sel ? t->accentText : t->textPrimary;
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 14.0, sel, fg, OVERLAY_PAD + 14.0, ry + OVERLAY_ROW_H * 0.5 + 5.0, rowW - 28.0, gNames[i]);

		if (sel)
		{
			veilDrawIcon(c, VEIL_ICON_CHECK, OVERLAY_PAD + rowW - 18.0, ry + OVERLAY_ROW_H * 0.5, 12.0, t->accentText);
		}
	}

	veilRenderTargetEnd(gTarget, c);
}

bool veilLayoutOverlayHandleEvent(VeilState *state, const XEvent *ev)
{
	if (!gVisible || !gMapped || gWindow == None || ev == NULL)
	{
		return false;
	}

	if (ev->type == Expose && ev->xexpose.window == gWindow)
	{
		veilLayoutOverlayRender(state);
		return true;
	}

	return false;
}
