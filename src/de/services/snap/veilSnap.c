#include "services/snap/veilSnap.h"
#include "state/veilState.h"
#include "services/snap/veilSnapPreview.h"
#include "services/x11/veilX11.h"
#include "services/x11/veilX11Internal.h"

#include <X11/Xatom.h>
#include <stdlib.h>
#include <string.h>

typedef struct
{
	int x;
	int y;
	int w;
	int h;
} SnapRect;

typedef struct
{
	Window win;
	SnapRect rect;
	bool valid;
} SavedGeometry;

#define SNAP_SAVED_MAX 32

static SavedGeometry gSavedGeoms[SNAP_SAVED_MAX];
static bool gPrevButton1 = false;
static bool gDraggingWindow = false;
static bool gResizingWindow = false;
static Window gDragWin = None;
static int gDragStartWinX = 0;
static int gDragStartWinY = 0;
static int gDragStartWinW = 0;
static int gDragStartWinH = 0;
static int gDragMonitor = -1;
static VeilSnapZone gActiveZone = VEIL_SNAP_NONE;
static SnapRect gTargetRect;

static void getWorkArea(const VeilState *state, int monitorIndex, SnapRect *out)
{
	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = state->primaryMonitorIndex;
	}

	const VeilMonitor *mon = &state->monitors[monitorIndex];
	int topReserve = 0;
	bool hasBar = (state->config.barPlacement == VEIL_BAR_ALL_MONITORS) ||
		(state->config.barPlacement == VEIL_BAR_PRIMARY_ONLY && monitorIndex == state->primaryMonitorIndex) ||
		(state->config.barPlacement == VEIL_BAR_ACTIVE_ONLY && monitorIndex == state->activeMonitorIndex);
	if (hasBar)
	{
		topReserve = (int)((double)state->config.barHeight * (state->uiScale > 0.1 ? state->uiScale : 1.0) + 0.5);
	}

	int bottomReserve = 0;
	if (state->config.dockVisibility == VEIL_DOCK_VIS_ALWAYS)
	{
		bool hasDock = (state->config.dockPlacement == VEIL_DOCK_ALL_MONITORS) ||
			(state->config.dockPlacement == VEIL_DOCK_PRIMARY_ONLY && monitorIndex == state->primaryMonitorIndex);
		if (hasDock)
		{
			bottomReserve = state->config.dockIconSize + 24;
		}
	}

	out->x = mon->x;
	out->y = mon->y + topReserve;
	out->w = mon->width;
	out->h = mon->height - topReserve - bottomReserve;
	if (out->h < 120)
	{
		out->h = 120;
	}
}

static bool computeZoneRect(const VeilState *state, int monitorIndex, VeilSnapZone zone, SnapRect *out)
{
	SnapRect work;
	getWorkArea(state, monitorIndex, &work);
	int gap = 6;
	int halfW = (work.w - gap * 3) / 2;
	int halfH = (work.h - gap * 3) / 2;

	switch (zone)
	{
		case VEIL_SNAP_LEFT:
			out->x = work.x + gap;
			out->y = work.y + gap;
			out->w = halfW;
			out->h = work.h - gap * 2;
			return true;

		case VEIL_SNAP_RIGHT:
			out->x = work.x + gap * 2 + halfW;
			out->y = work.y + gap;
			out->w = work.w - gap * 3 - halfW;
			out->h = work.h - gap * 2;
			return true;

		case VEIL_SNAP_MAXIMIZE:
			out->x = work.x;
			out->y = work.y;
			out->w = work.w;
			out->h = work.h;
			return true;

		case VEIL_SNAP_TOP_LEFT:
			out->x = work.x + gap;
			out->y = work.y + gap;
			out->w = halfW;
			out->h = halfH;
			return true;

		case VEIL_SNAP_TOP_RIGHT:
			out->x = work.x + gap * 2 + halfW;
			out->y = work.y + gap;
			out->w = work.w - gap * 3 - halfW;
			out->h = halfH;
			return true;

		case VEIL_SNAP_BOTTOM_LEFT:
			out->x = work.x + gap;
			out->y = work.y + gap * 2 + halfH;
			out->w = halfW;
			out->h = work.h - gap * 3 - halfH;
			return true;

		case VEIL_SNAP_BOTTOM_RIGHT:
			out->x = work.x + gap * 2 + halfW;
			out->y = work.y + gap * 2 + halfH;
			out->w = work.w - gap * 3 - halfW;
			out->h = work.h - gap * 3 - halfH;
			return true;

		case VEIL_SNAP_CENTER:
			out->w = (int)((double)work.w * 0.72);
			out->h = (int)((double)work.h * 0.78);
			out->x = work.x + (work.w - out->w) / 2;
			out->y = work.y + (work.h - out->h) / 2;
			return true;

		case VEIL_SNAP_NONE:
		default:
			return false;
	}
}

static void readFrameExtents(VeilState *state, Window win, int *left, int *right, int *top, int *bottom)
{
	*left = 1;
	*right = 1;
	*top = 30;
	*bottom = 3;

	Atom prop = veilX11InternAtom(state->display, "_NET_FRAME_EXTENTS");
	unsigned long *data = NULL;
	unsigned long count = 0;
	if (veilX11GetCardinals(state->display, win, prop, &data, &count))
	{
		if (count >= 4)
		{
			*left = (int)data[0];
			*right = (int)data[1];
			*top = (int)data[2];
			*bottom = (int)data[3];
		}

		XFree(data);
	}
}

static void sendWindowState(VeilState *state, Window win, bool enable, const char *atomA, const char *atomB)
{
	XEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.xclient.type = ClientMessage;
	ev.xclient.window = win;
	ev.xclient.message_type = veilX11InternAtom(state->display, "_NET_WM_STATE");
	ev.xclient.format = 32;
	ev.xclient.data.l[0] = enable ? 1 : 0;
	ev.xclient.data.l[1] = (long)veilX11InternAtom(state->display, atomA);
	ev.xclient.data.l[2] = atomB != NULL ? (long)veilX11InternAtom(state->display, atomB) : 0;
	ev.xclient.data.l[3] = 2;
	XSendEvent(state->display, state->root, False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
}

static void setWindowMaximized(VeilState *state, Window win, bool maximized)
{
	sendWindowState(state, win, maximized, "_NET_WM_STATE_MAXIMIZED_HORZ", "_NET_WM_STATE_MAXIMIZED_VERT");
}

static void moveResizeClientFrame(VeilState *state, Window win, SnapRect rect)
{
	int fl = 0;
	int fr = 0;
	int ft = 0;
	int fb = 0;
	readFrameExtents(state, win, &fl, &fr, &ft, &fb);

	int clientW = rect.w - fl - fr;
	int clientH = rect.h - ft - fb;
	if (clientW < 120)
	{
		clientW = 120;
	}

	if (clientH < 80)
	{
		clientH = 80;
	}

	setWindowMaximized(state, win, false);

	XEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.xclient.type = ClientMessage;
	ev.xclient.window = win;
	ev.xclient.message_type = veilX11InternAtom(state->display, "_NET_MOVERESIZE_WINDOW");
	ev.xclient.format = 32;
	ev.xclient.data.l[0] = NorthWestGravity | (1L << 8) | (1L << 9) | (1L << 10) | (1L << 11) | (2L << 12);
	ev.xclient.data.l[1] = rect.x;
	ev.xclient.data.l[2] = rect.y;
	ev.xclient.data.l[3] = clientW;
	ev.xclient.data.l[4] = clientH;
	XSendEvent(state->display, state->root, False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
	XFlush(state->display);
}

static int findWindowMonitor(VeilState *state, Window win, int *outX, int *outY, int *outW, int *outH)
{
	XWindowAttributes attrs;
	if (XGetWindowAttributes(state->display, win, &attrs))
	{
		Window child = None;
		int rx = 0;
		int ry = 0;
		XTranslateCoordinates(state->display, win, state->root, 0, 0, &rx, &ry, &child);
		if (outX != NULL)
		{
			*outX = rx;
		}

		if (outY != NULL)
		{
			*outY = ry;
		}

		if (outW != NULL)
		{
			*outW = attrs.width;
		}

		if (outH != NULL)
		{
			*outH = attrs.height;
		}

		return veilStateMonitorAtPoint(state, rx + attrs.width / 2, ry + attrs.height / 2);
	}

	return state->cursorMonitorIndex;
}

static void savePreMaxRect(Window win, SnapRect rect)
{
	int freeSlot = 0;
	for (int i = 0; i < SNAP_SAVED_MAX; i++)
	{
		if (gSavedGeoms[i].valid && gSavedGeoms[i].win == win)
		{
			gSavedGeoms[i].rect = rect;
			return;
		}

		if (!gSavedGeoms[i].valid)
		{
			freeSlot = i;
		}
	}

	gSavedGeoms[freeSlot].win = win;
	gSavedGeoms[freeSlot].rect = rect;
	gSavedGeoms[freeSlot].valid = true;
}

static bool popPreMaxRect(Window win, SnapRect *out)
{
	for (int i = 0; i < SNAP_SAVED_MAX; i++)
	{
		if (gSavedGeoms[i].valid && gSavedGeoms[i].win == win)
		{
			*out = gSavedGeoms[i].rect;
			gSavedGeoms[i].valid = false;
			return true;
		}
	}

	return false;
}

static void applySnapToWindow(VeilState *state, Window win, int monitorIndex, VeilSnapZone zone)
{
	if (win == None || zone == VEIL_SNAP_NONE)
	{
		return;
	}

	SnapRect rect;
	if (!computeZoneRect(state, monitorIndex, zone, &rect))
	{
		return;
	}

	if (zone == VEIL_SNAP_MAXIMIZE)
	{
		int wx = 0;
		int wy = 0;
		int ww = 0;
		int wh = 0;
		findWindowMonitor(state, win, &wx, &wy, &ww, &wh);
		int fl = 0;
		int fr = 0;
		int ft = 0;
		int fb = 0;
		readFrameExtents(state, win, &fl, &fr, &ft, &fb);
		SnapRect cur = { wx - fl, wy - ft, ww + fl + fr, wh + ft + fb };
		if (abs(cur.w - rect.w) > 20 || abs(cur.h - rect.h) > 20)
		{
			savePreMaxRect(win, cur);
		}
	}

	moveResizeClientFrame(state, win, rect);
}

void veilSnapToggleMaxActive(VeilState *state)
{
	veilX11RefreshWindows(state);
	if (state->activeWindow == None)
	{
		return;
	}

	int wx = 0;
	int wy = 0;
	int ww = 0;
	int wh = 0;
	int mon = findWindowMonitor(state, state->activeWindow, &wx, &wy, &ww, &wh);
	int fl = 0;
	int fr = 0;
	int ft = 0;
	int fb = 0;
	readFrameExtents(state, state->activeWindow, &fl, &fr, &ft, &fb);

	SnapRect work;
	getWorkArea(state, mon, &work);
	int curW = ww + fl + fr;
	int curH = wh + ft + fb;

	if (abs(curW - work.w) <= 24 && abs(curH - work.h) <= 24)
	{
		SnapRect prev;
		if (popPreMaxRect(state->activeWindow, &prev))
		{
			moveResizeClientFrame(state, state->activeWindow, prev);
		}
		else
		{
			applySnapToWindow(state, state->activeWindow, mon, VEIL_SNAP_CENTER);
		}

		return;
	}

	applySnapToWindow(state, state->activeWindow, mon, VEIL_SNAP_MAXIMIZE);
}

void veilSnapApplyActive(VeilState *state, VeilSnapZone zone)
{
	veilX11RefreshWindows(state);
	if (state->activeWindow == None)
	{
		return;
	}

	int mon = findWindowMonitor(state, state->activeWindow, NULL, NULL, NULL, NULL);
	applySnapToWindow(state, state->activeWindow, mon, zone);
}

void veilSnapDownActive(VeilState *state)
{
	veilX11RefreshWindows(state);
	if (state->activeWindow == None)
	{
		return;
	}

	SnapRect prev;
	if (popPreMaxRect(state->activeWindow, &prev))
	{
		moveResizeClientFrame(state, state->activeWindow, prev);
		return;
	}

	Atom wmState = veilX11InternAtom(state->display, "_NET_WM_STATE");
	Atom maxH = veilX11InternAtom(state->display, "_NET_WM_STATE_MAXIMIZED_HORZ");
	Atom maxV = veilX11InternAtom(state->display, "_NET_WM_STATE_MAXIMIZED_VERT");
	bool isMax = veilX11HasAtomInProperty(state->display, state->activeWindow, wmState, maxH) ||
		veilX11HasAtomInProperty(state->display, state->activeWindow, wmState, maxV);

	if (isMax)
	{
		setWindowMaximized(state, state->activeWindow, false);
		XFlush(state->display);
	}
	else
	{
		veilX11MinimizeWindow(state, state->activeWindow);
	}
}

void veilSnapMoveMonitorActive(VeilState *state, int direction)
{
	veilX11RefreshWindows(state);
	if (state->activeWindow == None || state->monitorCount <= 1)
	{
		return;
	}

	int wx = 0;
	int wy = 0;
	int ww = 0;
	int wh = 0;
	int curMon = findWindowMonitor(state, state->activeWindow, &wx, &wy, &ww, &wh);
	int nextMon = (curMon + direction + state->monitorCount) % state->monitorCount;

	Atom wmState = veilX11InternAtom(state->display, "_NET_WM_STATE");
	Atom fsAtom = veilX11InternAtom(state->display, "_NET_WM_STATE_FULLSCREEN");
	Atom maxH = veilX11InternAtom(state->display, "_NET_WM_STATE_MAXIMIZED_HORZ");
	Atom maxV = veilX11InternAtom(state->display, "_NET_WM_STATE_MAXIMIZED_VERT");
	if (veilX11HasAtomInProperty(state->display, state->activeWindow, wmState, fsAtom))
	{
		const VeilMonitor *dstMon = &state->monitors[nextMon];
		sendWindowState(state, state->activeWindow, false, "_NET_WM_STATE_FULLSCREEN", NULL);
		XMoveResizeWindow(state->display, state->activeWindow, dstMon->x, dstMon->y, (unsigned int)dstMon->width, (unsigned int)dstMon->height);
		XSync(state->display, False);
		sendWindowState(state, state->activeWindow, true, "_NET_WM_STATE_FULLSCREEN", NULL);
		XFlush(state->display);
		return;
	}

	int fl = 0;
	int fr = 0;
	int ft = 0;
	int fb = 0;
	readFrameExtents(state, state->activeWindow, &fl, &fr, &ft, &fb);

	SnapRect srcWork;
	SnapRect dstWork;
	getWorkArea(state, curMon, &srcWork);
	getWorkArea(state, nextMon, &dstWork);

	int frameW = ww + fl + fr;
	int frameH = wh + ft + fb;
	bool isMax = veilX11HasAtomInProperty(state->display, state->activeWindow, wmState, maxH) ||
		veilX11HasAtomInProperty(state->display, state->activeWindow, wmState, maxV) ||
		(abs(frameW - srcWork.w) <= 28 && abs(frameH - srcWork.h) <= 28);
	if (isMax)
	{
		moveResizeClientFrame(state, state->activeWindow, dstWork);
		return;
	}

	double relX = srcWork.w > 0 ? (double)((wx - fl) - srcWork.x) / (double)srcWork.w : 0.1;
	double relY = srcWork.h > 0 ? (double)((wy - ft) - srcWork.y) / (double)srcWork.h : 0.1;
	frameW = frameW > dstWork.w ? dstWork.w : frameW;
	frameH = frameH > dstWork.h ? dstWork.h : frameH;

	SnapRect target = {
		dstWork.x + (int)(relX * (double)dstWork.w),
		dstWork.y + (int)(relY * (double)dstWork.h),
		frameW,
		frameH
	};

	if (target.x < dstWork.x)
	{
		target.x = dstWork.x;
	}

	if (target.y < dstWork.y)
	{
		target.y = dstWork.y;
	}

	if (target.x + target.w > dstWork.x + dstWork.w)
	{
		target.x = dstWork.x + dstWork.w - target.w;
	}

	if (target.y + target.h > dstWork.y + dstWork.h)
	{
		target.y = dstWork.y + dstWork.h - target.h;
	}

	moveResizeClientFrame(state, state->activeWindow, target);
}

void veilSnapNudgeActive(VeilState *state, int dx, int dy)
{
	veilX11RefreshWindows(state);
	if (state->activeWindow == None)
	{
		return;
	}

	int wx = 0;
	int wy = 0;
	int ww = 0;
	int wh = 0;
	findWindowMonitor(state, state->activeWindow, &wx, &wy, &ww, &wh);

	int fl = 0;
	int fr = 0;
	int ft = 0;
	int fb = 0;
	readFrameExtents(state, state->activeWindow, &fl, &fr, &ft, &fb);

	SnapRect target;
	target.x = (wx - fl) + dx;
	target.y = (wy - ft) + dy;
	target.w = ww + fl + fr;
	target.h = wh + ft + fb;
	moveResizeClientFrame(state, state->activeWindow, target);
}

static VeilSnapZone detectHotSpot(const VeilState *state, int monIdx, int px, int py)
{
	if (monIdx < 0 || monIdx >= state->monitorCount)
	{
		return VEIL_SNAP_NONE;
	}

	const VeilMonitor *mon = &state->monitors[monIdx];
	int topEdgeY = mon->y + (int)((double)state->config.barHeight * (state->uiScale > 0.1 ? state->uiScale : 1.0) + 0.5);
	int cornerPad = 42;
	int edgePad = 14;

	bool nearLeft = px <= mon->x + edgePad;
	bool nearRight = px >= mon->x + mon->width - 1 - edgePad;
	bool nearTop = py <= topEdgeY + edgePad;
	bool nearBottom = py >= mon->y + mon->height - 1 - edgePad;

	bool inCornerLeft = px <= mon->x + cornerPad;
	bool inCornerRight = px >= mon->x + mon->width - 1 - cornerPad;
	bool inCornerTop = py <= topEdgeY + cornerPad;
	bool inCornerBottom = py >= mon->y + mon->height - 1 - cornerPad;

	if ((nearLeft && inCornerTop) || (nearTop && inCornerLeft))
	{
		return VEIL_SNAP_TOP_LEFT;
	}

	if ((nearRight && inCornerTop) || (nearTop && inCornerRight))
	{
		return VEIL_SNAP_TOP_RIGHT;
	}

	if ((nearLeft && inCornerBottom) || (nearBottom && inCornerLeft))
	{
		return VEIL_SNAP_BOTTOM_LEFT;
	}

	if ((nearRight && inCornerBottom) || (nearBottom && inCornerRight))
	{
		return VEIL_SNAP_BOTTOM_RIGHT;
	}

	if (nearTop)
	{
		return VEIL_SNAP_MAXIMIZE;
	}

	if (nearLeft)
	{
		return VEIL_SNAP_LEFT;
	}

	if (nearRight)
	{
		return VEIL_SNAP_RIGHT;
	}

	return VEIL_SNAP_NONE;
}

void veilSnapInit(VeilState *state)
{
	(void)state;
	memset(gSavedGeoms, 0, sizeof(gSavedGeoms));
	veilSnapPreviewInit();
	gPrevButton1 = false;
	gDraggingWindow = false;
	gResizingWindow = false;
	gDragWin = None;
	gActiveZone = VEIL_SNAP_NONE;
}

bool veilSnapUpdateDrag(VeilState *state, double dt)
{
	Window rootRet = None;
	Window childRet = None;
	int rx = 0;
	int ry = 0;
	int wx = 0;
	int wy = 0;
	unsigned int mask = 0;

	if (!XQueryPointer(state->display, state->root, &rootRet, &childRet, &rx, &ry, &wx, &wy, &mask))
	{
		return false;
	}

	bool btn1 = (mask & Button1Mask) != 0;

	if (btn1 && !gPrevButton1)
	{
		gDraggingWindow = false;
		gResizingWindow = false;
		gDragWin = state->activeWindow;
		gActiveZone = VEIL_SNAP_NONE;
		if (gDragWin != None)
		{
			findWindowMonitor(state, gDragWin, &gDragStartWinX, &gDragStartWinY, &gDragStartWinW, &gDragStartWinH);
		}
	}
	else if (btn1 && gDragWin != None)
	{
		int curX = 0;
		int curY = 0;
		int curW = 0;
		int curH = 0;
		findWindowMonitor(state, gDragWin, &curX, &curY, &curW, &curH);
		if (curW != gDragStartWinW || curH != gDragStartWinH)
		{
			gResizingWindow = true;
			gDraggingWindow = false;
			gActiveZone = VEIL_SNAP_NONE;
		}
		else if (!gResizingWindow && !gDraggingWindow && (abs(curX - gDragStartWinX) > 6 || abs(curY - gDragStartWinY) > 6))
		{
			gDraggingWindow = true;
		}

		if (gDraggingWindow)
		{
			int monIdx = veilStateMonitorAtPoint(state, rx, ry);
			VeilSnapZone zone = detectHotSpot(state, monIdx, rx, ry);
			if (zone != gActiveZone || monIdx != gDragMonitor)
			{
				gActiveZone = zone;
				gDragMonitor = monIdx;
				if (zone != VEIL_SNAP_NONE)
				{
					computeZoneRect(state, monIdx, zone, &gTargetRect);
					veilSnapPreviewShow(state, gTargetRect.x, gTargetRect.y, gTargetRect.w, gTargetRect.h);
					state->needsRedraw = true;
				}
			}
		}
	}
	else if (!btn1 && gPrevButton1)
	{
		if (gDraggingWindow && gDragWin != None && gActiveZone != VEIL_SNAP_NONE)
		{
			applySnapToWindow(state, gDragWin, gDragMonitor, gActiveZone);
		}

		gDraggingWindow = false;
		gResizingWindow = false;
		gDragWin = None;
		gActiveZone = VEIL_SNAP_NONE;
	}

	gPrevButton1 = btn1;
	return veilSnapPreviewStep(state, dt, gDraggingWindow && gActiveZone != VEIL_SNAP_NONE);
}

void veilSnapRenderPreview(VeilState *state)
{
	veilSnapPreviewRender(state);
}

void veilSnapDestroy(VeilState *state)
{
	veilSnapPreviewDestroy(state);
}
