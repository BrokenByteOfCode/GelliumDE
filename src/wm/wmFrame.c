#include "wm/wmFrame.h"
#include "wm/wmClient.h"
#include "wm/wmEwmh.h"
#include "ui/veilUi.h"

#include <X11/cursorfont.h>
#include <math.h>
#include <string.h>

#define WM_BTN_W 34
#define WM_BTN_GAP 0
#define WM_BTN_MARGIN_R 0
#define WM_TOP_EDGE_GRAB 3

int wmFrameTitleHeight(const WmClient *client)
{
	if (client != NULL && client->hasRibbon)
	{
		return WM_RIBBON_TITLEBAR_H;
	}
	return WM_TITLEBAR_H;
}

void wmFrameExtents(const WmClient *client, int *left, int *right, int *top, int *bottom)
{
	if (!client || !client->decorated || client->fullscreen)
	{
		if (left)
		{
			*left = 0;
		}
		if (right)
		{
			*right = 0;
		}
		if (top)
		{
			*top = 0;
		}
		if (bottom)
		{
			*bottom = 0;
		}
		return;
	}
	if (left)
	{
		*left = WM_BORDER_W;
	}
	if (right)
	{
		*right = WM_BORDER_W;
	}
	if (top)
	{
		*top = wmFrameTitleHeight(client);
	}
	if (bottom)
	{
		*bottom = WM_BORDER_W;
	}
}

void wmFrameCreate(WmState *state, WmClient *client, WmRect rect, int clientDepth)
{
	XSetWindowAttributes frameAttrs;
	memset(&frameAttrs, 0, sizeof(frameAttrs));
	frameAttrs.event_mask =
		SubstructureRedirectMask |
		SubstructureNotifyMask |
		ExposureMask |
		ButtonPressMask |
		ButtonReleaseMask |
		PointerMotionMask |
		EnterWindowMask |
		LeaveWindowMask;

	frameAttrs.background_pixmap = None;
	frameAttrs.bit_gravity = NorthWestGravity;
	frameAttrs.win_gravity = NorthWestGravity;

	unsigned long attrMask = CWBackPixmap | CWBorderPixel | CWBitGravity | CWWinGravity | CWEventMask;
	int depth = DefaultDepth(state->display, state->screen);
	Visual *visual = DefaultVisual(state->display, state->screen);

	if (clientDepth == 32 && state->argbVisual != NULL)
	{
		depth = state->argbDepth;
		visual = state->argbVisual;
		frameAttrs.colormap = state->argbColormap;
		frameAttrs.border_pixel = 0;
		attrMask |= CWColormap;
	}
	else
	{
		frameAttrs.border_pixel = BlackPixel(state->display, state->screen);
	}

	int fw = rect.w > 1 ? rect.w : 1;
	int fh = rect.h > 1 ? rect.h : 1;

	client->frameDepth = depth;
	client->frameVisual = visual;
	client->frame = XCreateWindow(
		state->display,
		state->root,
		rect.x,
		rect.y,
		(unsigned int)fw,
		(unsigned int)fh,
		0,
		depth,
		InputOutput,
		visual,
		attrMask,
		&frameAttrs
	);

	XSetWindowAttributes titleAttrs = frameAttrs;
	titleAttrs.event_mask =
		ExposureMask |
		ButtonPressMask |
		ButtonReleaseMask |
		PointerMotionMask |
		EnterWindowMask |
		LeaveWindowMask;

	client->titleWin = XCreateWindow(
		state->display,
		client->frame,
		0,
		0,
		(unsigned int)fw,
		(unsigned int)wmFrameTitleHeight(client),
		0,
		depth,
		InputOutput,
		visual,
		attrMask,
		&titleAttrs
	);
	XMapWindow(state->display, client->titleWin);
}

void wmFrameInitCursors(WmState *state)
{
	Display *dpy = state->display;
	state->cursors[WM_HIT_NONE] = XCreateFontCursor(dpy, XC_left_ptr);
	state->cursors[WM_HIT_TITLEBAR] = XCreateFontCursor(dpy, XC_left_ptr);
	state->cursors[WM_HIT_BTN_MIN] = XCreateFontCursor(dpy, XC_hand2);
	state->cursors[WM_HIT_BTN_MAX] = XCreateFontCursor(dpy, XC_hand2);
	state->cursors[WM_HIT_BTN_CLOSE] = XCreateFontCursor(dpy, XC_hand2);
	state->cursors[WM_HIT_EDGE_TOPLEFT] = XCreateFontCursor(dpy, XC_top_left_corner);
	state->cursors[WM_HIT_EDGE_TOP] = XCreateFontCursor(dpy, XC_top_side);
	state->cursors[WM_HIT_EDGE_TOPRIGHT] = XCreateFontCursor(dpy, XC_top_right_corner);
	state->cursors[WM_HIT_EDGE_RIGHT] = XCreateFontCursor(dpy, XC_right_side);
	state->cursors[WM_HIT_EDGE_BOTTOMRIGHT] = XCreateFontCursor(dpy, XC_bottom_right_corner);
	state->cursors[WM_HIT_EDGE_BOTTOM] = XCreateFontCursor(dpy, XC_bottom_side);
	state->cursors[WM_HIT_EDGE_BOTTOMLEFT] = XCreateFontCursor(dpy, XC_bottom_left_corner);
	state->cursors[WM_HIT_EDGE_LEFT] = XCreateFontCursor(dpy, XC_left_side);
	state->cursors[WM_HIT_RIBBON_ITEM] = XCreateFontCursor(dpy, XC_hand2);
}

void wmFrameFreeCursors(WmState *state)
{
	for (int i = 0; i < WM_HIT_COUNT; i++)
	{
		if (state->cursors[i] != None)
		{
			XFreeCursor(state->display, state->cursors[i]);
			state->cursors[i] = None;
		}
	}
}

static void buttonRects(int frameW, int titleH, WmRect *btnMin, WmRect *btnMax, WmRect *btnClose)
{
	int by = 0;
	int bh = titleH > 1 ? titleH - 1 : 1;
	int closeX = frameW - WM_BTN_MARGIN_R - WM_BTN_W;
	int maxX = closeX - WM_BTN_GAP - WM_BTN_W;
	int minX = maxX - WM_BTN_GAP - WM_BTN_W;

	btnClose->x = closeX;
	btnClose->y = by;
	btnClose->w = WM_BTN_W;
	btnClose->h = bh;

	btnMax->x = maxX;
	btnMax->y = by;
	btnMax->w = WM_BTN_W;
	btnMax->h = bh;

	btnMin->x = minX;
	btnMin->y = by;
	btnMin->w = WM_BTN_W;
	btnMin->h = bh;
}

static bool pointInRect(WmRect r, int x, int y)
{
	return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

WmFrameHit wmFrameHitTest(const WmClient *client, int localX, int localY)
{
	if (!client || !client->decorated || client->fullscreen)
	{
		return WM_HIT_NONE;
	}
	int w = client->w;
	int h = client->h;
	if (localX < 0 || localY < 0 || localX >= w || localY >= h)
	{
		return WM_HIT_NONE;
	}

	bool onLeft = localX < WM_EDGE_GRAB;
	bool onRight = localX >= w - WM_EDGE_GRAB;
	bool onBottom = localY >= h - WM_EDGE_GRAB;
	bool onTop = localY < WM_TOP_EDGE_GRAB;
	bool nearLeft = localX < WM_CORNER_GRAB;
	bool nearRight = localX >= w - WM_CORNER_GRAB;
	bool nearTop = localY < WM_CORNER_GRAB;
	bool nearBottom = localY >= h - WM_CORNER_GRAB;

	if ((onTop && nearLeft) || (onLeft && nearTop))
	{
		return WM_HIT_EDGE_TOPLEFT;
	}
	if ((onTop && nearRight) || (onRight && nearTop))
	{
		return WM_HIT_EDGE_TOPRIGHT;
	}
	if ((onBottom && nearLeft) || (onLeft && nearBottom))
	{
		return WM_HIT_EDGE_BOTTOMLEFT;
	}
	if ((onBottom && nearRight) || (onRight && nearBottom))
	{
		return WM_HIT_EDGE_BOTTOMRIGHT;
	}
	if (onTop)
	{
		return WM_HIT_EDGE_TOP;
	}
	if (onBottom)
	{
		return WM_HIT_EDGE_BOTTOM;
	}
	if (onLeft)
	{
		return WM_HIT_EDGE_LEFT;
	}
	if (onRight)
	{
		return WM_HIT_EDGE_RIGHT;
	}

	int titleH = wmFrameTitleHeight(client);
	if (localY < titleH)
	{
		WmRect btnMin;
		WmRect btnMax;
		WmRect btnClose;
		buttonRects(w, titleH, &btnMin, &btnMax, &btnClose);
		if (pointInRect(btnClose, localX, localY))
		{
			return WM_HIT_BTN_CLOSE;
		}
		if (pointInRect(btnMax, localX, localY))
		{
			return WM_HIT_BTN_MAX;
		}
		if (pointInRect(btnMin, localX, localY))
		{
			return WM_HIT_BTN_MIN;
		}
		if (client->hasRibbon)
		{
			double rightReserve = (double)(w - btnMin.x) + 4.0;
			VeilUiRibbonHitKind rHit = veilUiRibbonHitTestStrip(
				&client->ribbon,
				(double)w,
				(double)titleH,
				rightReserve,
				(double)localX,
				(double)localY,
				NULL,
				NULL
			);
			if (rHit == VEIL_RIBBON_HIT_QUICK || rHit == VEIL_RIBBON_HIT_TAB || rHit == VEIL_RIBBON_HIT_COLLAPSE)
			{
				return WM_HIT_RIBBON_ITEM;
			}
		}
		return WM_HIT_TITLEBAR;
	}

	return WM_HIT_NONE;
}

void wmFrameApplyCursor(WmState *state, const WmClient *client, WmFrameHit hit)
{
	if (!client || client->frame == None)
	{
		return;
	}
	int idx = (int)hit;
	if (idx < 0 || idx >= WM_HIT_COUNT)
	{
		idx = 0;
	}
	XDefineCursor(state->display, client->frame, state->cursors[idx]);
	if (client->titleWin != None)
	{
		XDefineCursor(state->display, client->titleWin, state->cursors[idx]);
	}
}

void wmFrameEnsureSurfaces(WmState *state, WmClient *client)
{
	if (!client || client->titleWin == None || !client->decorated || client->fullscreen || state->renderer == NULL)
	{
		return;
	}
	int w = client->w > 1 ? client->w : 1;
	int barH = wmFrameTitleHeight(client);
	int titleH = client->h < barH ? client->h : barH;
	if (titleH < 1)
	{
		titleH = 1;
	}
	if (client->titleTarget != NULL && client->frameW == w && client->frameH == titleH)
	{
		return;
	}
	Visual *visual = client->frameVisual ? client->frameVisual : DefaultVisual(state->display, state->screen);
	int depth = client->frameDepth > 0 ? client->frameDepth : DefaultDepth(state->display, state->screen);
	if (client->titleTarget == NULL)
	{
		client->titleTarget = veilRenderTargetCreate(state->renderer, client->titleWin, visual, depth, w, titleH);
	}
	else
	{
		veilRenderTargetResize(client->titleTarget, w, titleH);
	}
	client->frameW = w;
	client->frameH = titleH;
}

void wmFrameDestroySurfaces(WmClient *client)
{
	if (!client)
	{
		return;
	}
	if (client->titleTarget != NULL)
	{
		veilRenderTargetDestroy(client->titleTarget);
		client->titleTarget = NULL;
	}
	client->frameW = 0;
	client->frameH = 0;
}

static void drawControlButton(
	VeilCanvas *c,
	const VeilTokens *tokens,
	WmRect rect,
	WmFrameHit kind,
	bool hovered,
	bool active,
	bool maximized
)
{
	if (hovered)
	{
		VeilColor bg = (kind == WM_HIT_BTN_CLOSE) ? tokens->danger : tokens->titleButtonHover;
		veilCanvasFillRect(c, (double)rect.x, (double)rect.y, (double)rect.w, (double)rect.h, 0.0, bg);
	}

	VeilColor iconColor;
	if (hovered && kind == WM_HIT_BTN_CLOSE)
	{
		iconColor = tokens->accentText;
	}
	else if (active || hovered)
	{
		iconColor = tokens->textPrimary;
	}
	else
	{
		iconColor = tokens->textSecondary;
	}

	double cx = (double)rect.x + (double)rect.w * 0.5;
	double cy = (double)rect.y + (double)rect.h * 0.5;

	if (kind == WM_HIT_BTN_MIN)
	{
		veilCanvasFillRect(c, floor(cx - 5.0), floor(cy + 3.0), 10.0, 2.0, 0.5, iconColor);
	}
	else if (kind == WM_HIT_BTN_MAX)
	{
		if (maximized)
		{
			veilCanvasStrokeRect(c, floor(cx - 5.0), floor(cy - 2.0), 8.0, 8.0, 1.0, 1.3, iconColor);
			veilCanvasFillRect(c, floor(cx - 5.0), floor(cy - 2.0), 8.0, 2.0, 0.0, iconColor);
			veilCanvasLine(c, floor(cx - 2.0) + 0.5, floor(cy - 2.0), floor(cx - 2.0) + 0.5, floor(cy - 4.0), 1.3, iconColor);
			veilCanvasLine(c, floor(cx - 2.0) + 0.5, floor(cy - 4.0), floor(cx + 5.0), floor(cy - 4.0), 1.3, iconColor);
			veilCanvasLine(c, floor(cx + 5.0), floor(cy - 4.0), floor(cx + 5.0), floor(cy + 3.0), 1.3, iconColor);
			veilCanvasLine(c, floor(cx + 5.0), floor(cy + 3.0), floor(cx + 3.0), floor(cy + 3.0), 1.3, iconColor);
		}
		else
		{
			veilCanvasStrokeRect(c, floor(cx - 5.0), floor(cy - 5.0), 10.0, 10.0, 1.0, 1.3, iconColor);
			veilCanvasFillRect(c, floor(cx - 5.0), floor(cy - 5.0), 10.0, 2.5, 0.0, iconColor);
		}
	}
	else if (kind == WM_HIT_BTN_CLOSE)
	{
		veilCanvasLine(c, cx - 4.2, cy - 4.2, cx + 4.2, cy + 4.2, 1.8, iconColor);
		veilCanvasLine(c, cx + 4.2, cy - 4.2, cx - 4.2, cy + 4.2, 1.8, iconColor);
	}
}

void wmFrameRender(WmState *state, WmClient *client)
{
	if (!client || client->titleWin == None || !client->decorated || client->fullscreen || client->minimized)
	{
		return;
	}
	wmFrameEnsureSurfaces(state, client);
	if (client->titleTarget == NULL)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(client->titleTarget);
	if (c == NULL)
	{
		return;
	}

	const VeilTokens *t = &state->tokens;
	bool active = (client->client == state->activeClient);
	int w = client->frameW;
	int titleH = client->frameH;

	VeilColor titleBg = active ? t->titleActiveSurface : t->titleInactiveSurface;
	VeilColor hairlineColor = active ? t->titleActiveBorder : t->titleInactiveBorder;

	veilCanvasClear(c, titleBg);

	if (active)
	{
		veilCanvasFillRect(c, 0.0, 0.0, (double)w, 1.0, 0.0, veilColorAlpha(t->hairline, 0.55));
	}

	WmRect btnMin;
	WmRect btnMax;
	WmRect btnClose;
	buttonRects(w, titleH, &btnMin, &btnMax, &btnClose);

	if (client->hasRibbon)
	{
		double borderH = client->ribbon.collapsed ? (active ? 2.0 : 1.0) : 1.0;
		VeilColor bottomCol = client->ribbon.collapsed ? hairlineColor : t->border;
		veilCanvasFillRect(c, 0.0, (double)titleH - borderH, (double)w, borderH, 0.0, bottomCol);
		double rightReserve = (double)(w - btnMin.x) + 4.0;
		veilUiRibbonRenderStrip(c, t, &client->ribbon, (double)w, (double)titleH, rightReserve, active, false, client->title);
	}
	else
	{
		int rightPad = w - btnMin.x + 12;
		int leftPad = 14;
		int maxTitleW = w - leftPad - rightPad;
		if (maxTitleW > 24 && client->title[0] != '\0')
		{
			VeilColor textColor = active ? t->textPrimary : t->textSecondary;
			double textW = veilDrawMeasureText(c, t->fontFamily, 12.5, active, client->title);
			double drawX = ((double)w - textW) * 0.5;
			if (drawX < (double)leftPad)
			{
				drawX = (double)leftPad;
			}
			if (drawX + textW > (double)(w - rightPad))
			{
				drawX = (double)leftPad;
			}
			double textY = (double)titleH * 0.5 + 4.5;
			veilDrawTextEllipsized(c, t->fontFamily, 12.5, active, textColor, drawX, textY, (double)maxTitleW, client->title);
		}
		double borderH = active ? 2.0 : 1.0;
		veilCanvasFillRect(c, 0.0, (double)titleH - borderH, (double)w, borderH, 0.0, hairlineColor);
	}

	drawControlButton(c, t, btnMin, WM_HIT_BTN_MIN, client->hoveredHit == WM_HIT_BTN_MIN, active, client->maximized);
	drawControlButton(c, t, btnMax, WM_HIT_BTN_MAX, client->hoveredHit == WM_HIT_BTN_MAX, active, client->maximized);
	drawControlButton(c, t, btnClose, WM_HIT_BTN_CLOSE, client->hoveredHit == WM_HIT_BTN_CLOSE, active, client->maximized);

	veilRenderTargetEnd(client->titleTarget, c);
}

void wmClientSyncDecoration(WmState *state, WmClient *client)
{
	if (!client || client->isDock || client->isDesktop)
	{
		return;
	}

	bool prevDecorated = client->decorated;
	wmEwmhReadClientProperties(state, client);
	if (client->decorated == prevDecorated)
	{
		return;
	}

	if (!client->decorated && client->frame != None)
	{
		wmFrameDestroySurfaces(client);
		XSelectInput(state->display, client->frame, NoEventMask);
		client->ignoreUnmap++;
		XGrabServer(state->display);
		XReparentWindow(state->display, client->client, state->root, client->x, client->y);
		XRemoveFromSaveSet(state->display, client->client);
		XDestroyWindow(state->display, client->frame);
		client->frame = None;
		client->titleWin = None;
		client->frameVisual = NULL;
		client->frameDepth = 0;
		if (!client->minimized && wmClientIsVisible(state, client))
		{
			XMapWindow(state->display, client->client);
		}
		XUngrabServer(state->display);
		wmClientSetRect(state, client, (WmRect){ client->x, client->y, client->w, client->h }, false);
		wmEwmhPublishClientState(state, client);
		wmClientRestack(state);
	}
	else if (client->decorated && client->frame == None)
	{
		XWindowAttributes attrs;
		int depth = 24;
		if (XGetWindowAttributes(state->display, client->client, &attrs))
		{
			depth = attrs.depth;
		}
		int left = 0;
		int right = 0;
		int top = 0;
		int bottom = 0;
		wmFrameExtents(client, &left, &right, &top, &bottom);
		WmRect frameRect = { client->x, client->y, client->w + left + right, client->h + top + bottom };
		if (client->maximized)
		{
			int monIdx = wmClientMonitorIndex(state, client);
			frameRect = wmEwmhWorkAreaForMonitor(state, monIdx);
		}
		else if (client->fullscreen)
		{
			int monIdx = wmClientMonitorIndex(state, client);
			frameRect = (WmRect){
				state->monitors[monIdx].x,
				state->monitors[monIdx].y,
				state->monitors[monIdx].w,
				state->monitors[monIdx].h
			};
		}
		wmFrameCreate(state, client, frameRect, depth);
		XAddToSaveSet(state->display, client->client);
		client->ignoreUnmap++;
		XReparentWindow(state->display, client->client, client->frame, left, top);
		wmClientSetRect(state, client, frameRect, false);
		if (!client->minimized && wmClientIsVisible(state, client))
		{
			XMapWindow(state->display, client->client);
			XMapWindow(state->display, client->frame);
			wmFrameRender(state, client);
		}
		wmEwmhPublishClientState(state, client);
		wmClientRestack(state);
	}
}
