#include "wm/wmEwmh.h"
#include "wm/wmFrame.h"
#include "wm/wmLayout.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <string.h>

typedef struct
{
	unsigned long flags;
	unsigned long functions;
	unsigned long decorations;
	long inputMode;
	unsigned long status;
} MotifWmHints;

static bool readCardinals(Display *dpy, Window win, Atom prop, Atom type, unsigned long *out, int maxItems, int *outCount)
{
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long itemCount = 0;
	unsigned long bytesAfter = 0;
	unsigned char *data = NULL;
	if (XGetWindowProperty(dpy, win, prop, 0, maxItems, False, type, &actualType, &actualFormat, &itemCount, &bytesAfter, &data) != Success)
	{
		return false;
	}
	if (!data || itemCount == 0 || actualFormat != 32)
	{
		if (data)
		{
			XFree(data);
		}
		return false;
	}
	int count = (int)itemCount;
	if (count > maxItems)
	{
		count = maxItems;
	}
	const unsigned long *vals = (const unsigned long *)data;
	for (int i = 0; i < count; i++)
	{
		out[i] = vals[i];
	}
	XFree(data);
	if (outCount)
	{
		*outCount = count;
	}
	return true;
}

static bool readTextProperty(Display *dpy, Window win, Atom prop, char *buffer, int bufferSize)
{
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long itemCount = 0;
	unsigned long bytesAfter = 0;
	unsigned char *data = NULL;
	if (XGetWindowProperty(dpy, win, prop, 0, 128, False, AnyPropertyType, &actualType, &actualFormat, &itemCount, &bytesAfter, &data) != Success)
	{
		return false;
	}
	if (!data || itemCount == 0 || actualFormat != 8)
	{
		if (data)
		{
			XFree(data);
		}
		return false;
	}
	int copyLen = (int)itemCount;
	if (copyLen >= bufferSize)
	{
		copyLen = bufferSize - 1;
	}
	memcpy(buffer, data, (size_t)copyLen);
	buffer[copyLen] = '\0';
	XFree(data);
	return copyLen > 0;
}

void wmEwmhInit(WmState *state)
{
	Display *dpy = state->display;
	WmAtoms *a = &state->atoms;

	a->wmProtocols = XInternAtom(dpy, "WM_PROTOCOLS", False);
	a->gelliumThemeSerial = XInternAtom(dpy, "_GELLIUM_THEME_SERIAL", False);
	a->wmDeleteWindow = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
	a->wmTakeFocus = XInternAtom(dpy, "WM_TAKE_FOCUS", False);
	a->wmState = XInternAtom(dpy, "WM_STATE", False);
	a->wmChangeState = XInternAtom(dpy, "WM_CHANGE_STATE", False);
	a->utf8String = XInternAtom(dpy, "UTF8_STRING", False);
	a->motifHints = XInternAtom(dpy, "_MOTIF_WM_HINTS", False);

	a->netSupported = XInternAtom(dpy, "_NET_SUPPORTED", False);
	a->netSupportingWmCheck = XInternAtom(dpy, "_NET_SUPPORTING_WM_CHECK", False);
	a->netWmName = XInternAtom(dpy, "_NET_WM_NAME", False);
	a->netClientList = XInternAtom(dpy, "_NET_CLIENT_LIST", False);
	a->netClientListStacking = XInternAtom(dpy, "_NET_CLIENT_LIST_STACKING", False);
	a->netActiveWindow = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
	a->netNumberOfDesktops = XInternAtom(dpy, "_NET_NUMBER_OF_DESKTOPS", False);
	a->netCurrentDesktop = XInternAtom(dpy, "_NET_CURRENT_DESKTOP", False);
	a->netDesktopNames = XInternAtom(dpy, "_NET_DESKTOP_NAMES", False);
	a->netWorkarea = XInternAtom(dpy, "_NET_WORKAREA", False);
	a->netWmDesktop = XInternAtom(dpy, "_NET_WM_DESKTOP", False);
	a->netWmState = XInternAtom(dpy, "_NET_WM_STATE", False);
	a->netWmStateHidden = XInternAtom(dpy, "_NET_WM_STATE_HIDDEN", False);
	a->netWmStateMaximizedHorz = XInternAtom(dpy, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
	a->netWmStateMaximizedVert = XInternAtom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT", False);
	a->netWmStateFullscreen = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
	a->netWmStateAbove = XInternAtom(dpy, "_NET_WM_STATE_ABOVE", False);
	a->netWmStateSticky = XInternAtom(dpy, "_NET_WM_STATE_STICKY", False);
	a->netWmStateSkipTaskbar = XInternAtom(dpy, "_NET_WM_STATE_SKIP_TASKBAR", False);
	a->netWmStateSkipPager = XInternAtom(dpy, "_NET_WM_STATE_SKIP_PAGER", False);
	a->netWmWindowType = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
	a->netWmWindowTypeDock = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DOCK", False);
	a->netWmWindowTypeDesktop = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
	a->netWmWindowTypeDialog = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DIALOG", False);
	a->netWmWindowTypeSplash = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_SPLASH", False);
	a->netWmWindowTypeNotification = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_NOTIFICATION", False);
	a->netWmWindowTypePopupMenu = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_POPUP_MENU", False);
	a->netWmWindowTypeUtility = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_UTILITY", False);
	a->netWmStrut = XInternAtom(dpy, "_NET_WM_STRUT", False);
	a->netWmStrutPartial = XInternAtom(dpy, "_NET_WM_STRUT_PARTIAL", False);
	a->netFrameExtents = XInternAtom(dpy, "_NET_FRAME_EXTENTS", False);
	a->netCloseWindow = XInternAtom(dpy, "_NET_CLOSE_WINDOW", False);
	a->netMoveresizeWindow = XInternAtom(dpy, "_NET_MOVERESIZE_WINDOW", False);
	a->netWmMoveresize = XInternAtom(dpy, "_NET_WM_MOVERESIZE", False);
	a->netWmSyncRequest = XInternAtom(dpy, "_NET_WM_SYNC_REQUEST", False);
	a->netWmSyncRequestCounter = XInternAtom(dpy, "_NET_WM_SYNC_REQUEST_COUNTER", False);
	a->gelliumSavedRect = XInternAtom(dpy, "_GELLIUM_SAVED_RECT", False);
	a->gelliumRibbonSupported = XInternAtom(dpy, "_GELLIUM_RIBBON_SUPPORTED", False);
	a->gelliumRibbonStrip = XInternAtom(dpy, "_GELLIUM_RIBBON_STRIP", False);
	a->gelliumRibbonEvent = XInternAtom(dpy, "_GELLIUM_RIBBON_EVENT", False);

	XSetWindowAttributes attrs;
	memset(&attrs, 0, sizeof(attrs));
	attrs.override_redirect = True;
	state->checkWin = XCreateWindow(dpy, state->root, -10, -10, 1, 1, 0, CopyFromParent, InputOnly, CopyFromParent, CWOverrideRedirect, &attrs);

	const char *wmName = "GelliumWM";
	XChangeProperty(dpy, state->checkWin, a->netSupportingWmCheck, XA_WINDOW, 32, PropModeReplace, (const unsigned char *)&state->checkWin, 1);
	XChangeProperty(dpy, state->checkWin, a->netWmName, a->utf8String, 8, PropModeReplace, (const unsigned char *)wmName, (int)strlen(wmName));
	XChangeProperty(dpy, state->root, a->netSupportingWmCheck, XA_WINDOW, 32, PropModeReplace, (const unsigned char *)&state->checkWin, 1);

	Atom supported[] =
	{
		a->netSupported,
		a->netSupportingWmCheck,
		a->netWmName,
		a->netClientList,
		a->netClientListStacking,
		a->netActiveWindow,
		a->netNumberOfDesktops,
		a->netCurrentDesktop,
		a->netDesktopNames,
		a->netWorkarea,
		a->netWmDesktop,
		a->netWmState,
		a->netWmStateHidden,
		a->netWmStateMaximizedHorz,
		a->netWmStateMaximizedVert,
		a->netWmStateFullscreen,
		a->netWmStateAbove,
		a->netWmStateSticky,
		a->netWmStateSkipTaskbar,
		a->netWmStateSkipPager,
		a->netWmWindowType,
		a->netWmWindowTypeDock,
		a->netWmWindowTypeDesktop,
		a->netWmWindowTypeDialog,
		a->netWmWindowTypeSplash,
		a->netWmWindowTypeNotification,
		a->netWmWindowTypePopupMenu,
		a->netWmWindowTypeUtility,
		a->netWmStrut,
		a->netWmStrutPartial,
		a->netFrameExtents,
		a->netCloseWindow,
		a->netMoveresizeWindow,
		a->netWmMoveresize,
		a->netWmSyncRequest,
		a->gelliumRibbonSupported
	};
	XChangeProperty(dpy, state->root, a->netSupported, XA_ATOM, 32, PropModeReplace, (const unsigned char *)supported, (int)(sizeof(supported) / sizeof(supported[0])));

	unsigned long numDesktops = 1;
	XChangeProperty(dpy, state->root, a->netNumberOfDesktops, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&numDesktops, 1);

	const char desktopNames[] = "1\0";
	XChangeProperty(dpy, state->root, a->netDesktopNames, a->utf8String, 8, PropModeReplace, (const unsigned char *)desktopNames, (int)sizeof(desktopNames) - 1);

	wmEwmhPublishCurrentDesktop(state);
	wmEwmhPublishWorkarea(state);
	wmEwmhPublishClientList(state);
}

void wmEwmhShutdown(WmState *state, bool preserveActiveWindow)
{
	Display *dpy = state->display;
	XDeleteProperty(dpy, state->root, state->atoms.netSupportingWmCheck);
	if (!preserveActiveWindow)
	{
		XDeleteProperty(dpy, state->root, state->atoms.netActiveWindow);
	}
	XDeleteProperty(dpy, state->root, state->atoms.netClientList);
	XDeleteProperty(dpy, state->root, state->atoms.netClientListStacking);
	if (state->checkWin != None)
	{
		XDestroyWindow(dpy, state->checkWin);
		state->checkWin = None;
	}
}

void wmEwmhPublishClientList(WmState *state)
{
	Window list[WM_MAX_CLIENTS];
	int count = 0;
	for (int i = 0; i < state->clientCount; i++)
	{
		const WmClient *c = &state->clients[i];
		if (c->isDock || c->isDesktop)
		{
			continue;
		}
		list[count++] = c->client;
	}
	XChangeProperty(state->display, state->root, state->atoms.netClientList, XA_WINDOW, 32, PropModeReplace, (const unsigned char *)list, count);
	XChangeProperty(state->display, state->root, state->atoms.netClientListStacking, XA_WINDOW, 32, PropModeReplace, (const unsigned char *)list, count);
}

void wmEwmhPublishActiveWindow(WmState *state)
{
	Window active = state->activeClient;
	XChangeProperty(state->display, state->root, state->atoms.netActiveWindow, XA_WINDOW, 32, PropModeReplace, (const unsigned char *)&active, 1);
}

void wmEwmhPublishCurrentDesktop(WmState *state)
{
	unsigned long desktop = 0;
	XChangeProperty(state->display, state->root, state->atoms.netCurrentDesktop, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&desktop, 1);
}

WmRect wmEwmhWorkAreaForMonitor(const WmState *state, int monitorIndex)
{
	WmStrut struts[WM_MAX_CLIENTS];
	int strutCount = 0;
	for (int i = 0; i < state->clientCount; i++)
	{
		if (state->clients[i].hasStrut)
		{
			struts[strutCount++] = state->clients[i].strut;
		}
	}
	return wmLayoutComputeWorkArea(
		state->monitors,
		state->monitorCount,
		monitorIndex,
		state->rootW,
		state->rootH,
		struts,
		strutCount
	);
}

void wmEwmhPublishWorkarea(WmState *state)
{
	WmRect work = wmEwmhWorkAreaForMonitor(state, state->primaryMonitor);
	unsigned long values[4];
	values[0] = (unsigned long)(work.x > 0 ? work.x : 0);
	values[1] = (unsigned long)(work.y > 0 ? work.y : 0);
	values[2] = (unsigned long)(work.w > 0 ? work.w : 1);
	values[3] = (unsigned long)(work.h > 0 ? work.h : 1);
	XChangeProperty(state->display, state->root, state->atoms.netWorkarea, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)values, 4);
}

void wmEwmhPublishClientState(WmState *state, const WmClient *client)
{
	Atom atoms[8];
	int count = 0;
	if (client->minimized)
	{
		atoms[count++] = state->atoms.netWmStateHidden;
	}
	if (client->maximized)
	{
		atoms[count++] = state->atoms.netWmStateMaximizedHorz;
		atoms[count++] = state->atoms.netWmStateMaximizedVert;
	}
	else if (client->snappedZone == WM_SNAP_LEFT || client->snappedZone == WM_SNAP_RIGHT)
	{
		atoms[count++] = state->atoms.netWmStateMaximizedVert;
	}
	if (client->fullscreen)
	{
		atoms[count++] = state->atoms.netWmStateFullscreen;
	}
	if (client->above)
	{
		atoms[count++] = state->atoms.netWmStateAbove;
	}
	if (client->sticky)
	{
		atoms[count++] = state->atoms.netWmStateSticky;
	}
	if (client->skipTaskbar)
	{
		atoms[count++] = state->atoms.netWmStateSkipTaskbar;
	}
	XChangeProperty(state->display, client->client, state->atoms.netWmState, XA_ATOM, 32, PropModeReplace, (const unsigned char *)atoms, count);
	if (client->frame != None)
	{
		XChangeProperty(state->display, client->frame, state->atoms.netWmState, XA_ATOM, 32, PropModeReplace, (const unsigned char *)atoms, count);
	}

	Atom snappedAtom = XInternAtom(state->display, "_GELLIUM_WM_SNAPPED", False);
	unsigned long snappedVal = (client->snappedZone != WM_SNAP_NONE) ? 1UL : 0UL;
	XChangeProperty(state->display, client->client, snappedAtom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&snappedVal, 1);

	unsigned long desktop = client->sticky ? 0xFFFFFFFFUL : 0UL;
	XChangeProperty(state->display, client->client, state->atoms.netWmDesktop, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&desktop, 1);

	int left = 0;
	int right = 0;
	int top = 0;
	int bottom = 0;
	wmFrameExtents(client, &left, &right, &top, &bottom);
	unsigned long extents[4] =
	{
		(unsigned long)left,
		(unsigned long)right,
		(unsigned long)top,
		(unsigned long)bottom
	};
	XChangeProperty(state->display, client->client, state->atoms.netFrameExtents, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)extents, 4);
}

void wmEwmhSetWmState(WmState *state, Window win, long icccmState)
{
	unsigned long data[2] = { (unsigned long)icccmState, None };
	XChangeProperty(state->display, win, state->atoms.wmState, state->atoms.wmState, 32, PropModeReplace, (const unsigned char *)data, 2);
}

long wmEwmhGetWmState(WmState *state, Window win)
{
	unsigned long data[2] = { 0, 0 };
	int count = 0;
	if (!readCardinals(state->display, win, state->atoms.wmState, state->atoms.wmState, data, 2, &count) || count < 1)
	{
		return WithdrawnState;
	}
	return (long)data[0];
}

void wmEwmhReadTitle(WmState *state, WmClient *client)
{
	if (readTextProperty(state->display, client->client, state->atoms.netWmName, client->title, (int)sizeof(client->title)))
	{
		return;
	}
	if (readTextProperty(state->display, client->client, XA_WM_NAME, client->title, (int)sizeof(client->title)))
	{
		return;
	}
	XClassHint hint;
	memset(&hint, 0, sizeof(hint));
	if (XGetClassHint(state->display, client->client, &hint))
	{
		if (hint.res_class && hint.res_class[0] != '\0')
		{
			snprintf(client->title, sizeof(client->title), "%s", hint.res_class);
		}
		else if (hint.res_name && hint.res_name[0] != '\0')
		{
			snprintf(client->title, sizeof(client->title), "%s", hint.res_name);
		}
		if (hint.res_name)
		{
			XFree(hint.res_name);
		}
		if (hint.res_class)
		{
			XFree(hint.res_class);
		}
		if (client->title[0] != '\0')
		{
			return;
		}
	}
	snprintf(client->title, sizeof(client->title), "Window");
}

bool wmEwmhReadStrut(WmState *state, WmClient *client)
{
	unsigned long vals[12];
	int count = 0;
	WmStrut next;
	memset(&next, 0, sizeof(next));
	bool hasStrut = false;

	if (readCardinals(state->display, client->client, state->atoms.netWmStrutPartial, XA_CARDINAL, vals, 12, &count) && count >= 12)
	{
		next.left = (int)vals[0];
		next.right = (int)vals[1];
		next.top = (int)vals[2];
		next.bottom = (int)vals[3];
		next.leftStartY = (int)vals[4];
		next.leftEndY = (int)vals[5];
		next.rightStartY = (int)vals[6];
		next.rightEndY = (int)vals[7];
		next.topStartX = (int)vals[8];
		next.topEndX = (int)vals[9];
		next.bottomStartX = (int)vals[10];
		next.bottomEndX = (int)vals[11];
		hasStrut = (next.left > 0 || next.right > 0 || next.top > 0 || next.bottom > 0);
	}
	else if (readCardinals(state->display, client->client, state->atoms.netWmStrut, XA_CARDINAL, vals, 4, &count) && count >= 4)
	{
		next.left = (int)vals[0];
		next.right = (int)vals[1];
		next.top = (int)vals[2];
		next.bottom = (int)vals[3];
		next.leftStartY = 0;
		next.leftEndY = state->rootH - 1;
		next.rightStartY = 0;
		next.rightEndY = state->rootH - 1;
		next.topStartX = 0;
		next.topEndX = state->rootW - 1;
		next.bottomStartX = 0;
		next.bottomEndX = state->rootW - 1;
		hasStrut = (next.left > 0 || next.right > 0 || next.top > 0 || next.bottom > 0);
	}

	bool changed = (hasStrut != client->hasStrut) || (memcmp(&next, &client->strut, sizeof(WmStrut)) != 0);
	client->hasStrut = hasStrut;
	client->strut = next;
	return changed;
}

void wmEwmhReadSizeHints(WmState *state, WmClient *client)
{
	client->minW = 0;
	client->minH = 0;
	client->maxW = 0;
	client->maxH = 0;
	client->baseW = 0;
	client->baseH = 0;
	client->incW = 0;
	client->incH = 0;

	XSizeHints hints;
	long supplied = 0;
	if (!XGetWMNormalHints(state->display, client->client, &hints, &supplied))
	{
		return;
	}
	if (hints.flags & PMinSize)
	{
		client->minW = hints.min_width;
		client->minH = hints.min_height;
	}
	if (hints.flags & PMaxSize)
	{
		client->maxW = hints.max_width;
		client->maxH = hints.max_height;
	}
	if (hints.flags & PBaseSize)
	{
		client->baseW = hints.base_width;
		client->baseH = hints.base_height;
	}
	if (hints.flags & PResizeInc)
	{
		client->incW = hints.width_inc;
		client->incH = hints.height_inc;
	}
}

void wmEwmhReadClientProperties(WmState *state, WmClient *client)
{
	wmEwmhReadTitle(state, client);
	wmEwmhReadSizeHints(state, client);
	wmEwmhReadStrut(state, client);

	client->decorated = true;
	client->isDock = false;
	client->isDesktop = false;

	unsigned long types[8];
	int typeCount = 0;
	if (readCardinals(state->display, client->client, state->atoms.netWmWindowType, XA_ATOM, types, 8, &typeCount))
	{
		for (int i = 0; i < typeCount; i++)
		{
			Atom t = (Atom)types[i];
			if (t == state->atoms.netWmWindowTypeDock)
			{
				client->isDock = true;
				client->decorated = false;
				client->sticky = true;
				client->skipTaskbar = true;
			}
			else if (t == state->atoms.netWmWindowTypeDesktop)
			{
				client->isDesktop = true;
				client->decorated = false;
				client->sticky = true;
				client->skipTaskbar = true;
			}
			else if (t == state->atoms.netWmWindowTypeSplash || t == state->atoms.netWmWindowTypeNotification || t == state->atoms.netWmWindowTypePopupMenu)
			{
				client->decorated = false;
				client->skipTaskbar = true;
			}
		}
	}

	Atom actualType = None;
	int actualFormat = 0;
	unsigned long itemCount = 0;
	unsigned long bytesAfter = 0;
	unsigned char *motifData = NULL;
	if (XGetWindowProperty(state->display, client->client, state->atoms.motifHints, 0, 5, False, AnyPropertyType, &actualType, &actualFormat, &itemCount, &bytesAfter, &motifData) == Success)
	{
		if (motifData && itemCount >= 3 && actualFormat == 32)
		{
			const MotifWmHints *mh = (const MotifWmHints *)motifData;
			if ((mh->flags & 2UL) != 0 && mh->decorations == 0)
			{
				client->decorated = false;
			}
		}
		if (motifData)
		{
			XFree(motifData);
		}
	}

	unsigned long states[12];
	int stateCount = 0;
	if (readCardinals(state->display, client->client, state->atoms.netWmState, XA_ATOM, states, 12, &stateCount))
	{
		bool maxH = false;
		bool maxV = false;
		for (int i = 0; i < stateCount; i++)
		{
			Atom s = (Atom)states[i];
			if (s == state->atoms.netWmStateFullscreen)
			{
				client->fullscreen = true;
			}
			else if (s == state->atoms.netWmStateMaximizedHorz)
			{
				maxH = true;
			}
			else if (s == state->atoms.netWmStateMaximizedVert)
			{
				maxV = true;
			}
			else if (s == state->atoms.netWmStateAbove)
			{
				client->above = true;
			}
			else if (s == state->atoms.netWmStateSticky)
			{
				client->sticky = true;
			}
			else if (s == state->atoms.netWmStateHidden)
			{
				client->minimized = true;
			}
			else if (s == state->atoms.netWmStateSkipTaskbar)
			{
				client->skipTaskbar = true;
			}
		}
		if (maxH && maxV)
		{
			client->maximized = true;
		}
	}

	Window transientFor = None;
	if (XGetTransientForHint(state->display, client->client, &transientFor) && transientFor != None)
	{
		client->isTransient = true;
		client->transientFor = transientFor;
	}

	Atom *protocols = NULL;
	int protoCount = 0;
	client->supportsDelete = false;
	client->supportsTakeFocus = false;
	client->supportsSync = false;
	if (XGetWMProtocols(state->display, client->client, &protocols, &protoCount))
	{
		for (int i = 0; i < protoCount; i++)
		{
			if (protocols[i] == state->atoms.wmDeleteWindow)
			{
				client->supportsDelete = true;
			}
			else if (protocols[i] == state->atoms.wmTakeFocus)
			{
				client->supportsTakeFocus = true;
			}
			else if (protocols[i] == state->atoms.netWmSyncRequest)
			{
				client->supportsSync = true;
			}
		}
		if (protocols)
		{
			XFree(protocols);
		}
	}

	unsigned long syncVals[2] = { 0, 0 };
	int syncCount = 0;
	if (client->supportsSync &&
		readCardinals(state->display, client->client, state->atoms.netWmSyncRequestCounter, XA_CARDINAL, syncVals, 2, &syncCount) &&
		syncCount >= 1)
	{
		client->syncCounter = (XSyncCounter)syncVals[0];
	}
	else
	{
		client->syncCounter = None;
	}

	if (!client->isDock && !client->isDesktop && !client->isTransient && !client->fullscreen)
	{
		int monIdx = (client->w > 0 && client->h > 0)
			? wmLayoutMonitorAtPoint(state->monitors, state->monitorCount, state->primaryMonitor, client->x + client->w / 2, client->y + client->h / 2)
			: state->primaryMonitor;
		if (monIdx >= 0 && monIdx < state->monitorCount && state->monitors[monIdx].w < 600)
		{
			client->decorated = false;
			client->maximized = true;
		}
	}
	wmEwmhReadRibbon(state, client);
}

void wmEwmhSendConfigureNotify(WmState *state, const WmClient *client)
{
	int left = 0;
	int right = 0;
	int top = 0;
	int bottom = 0;
	wmFrameExtents(client, &left, &right, &top, &bottom);

	int cw = client->w - left - right;
	int ch = client->h - top - bottom;
	if (cw < 1)
	{
		cw = 1;
	}
	if (ch < 1)
	{
		ch = 1;
	}

	XConfigureEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.type = ConfigureNotify;
	ev.display = state->display;
	ev.event = client->client;
	ev.window = client->client;
	ev.x = client->x + left;
	ev.y = client->y + top;
	ev.width = cw;
	ev.height = ch;
	ev.border_width = 0;
	ev.above = None;
	ev.override_redirect = False;
	XSendEvent(state->display, client->client, False, StructureNotifyMask, (XEvent *)&ev);
}

void wmEwmhSendProtocol(WmState *state, Window win, Atom protocol)
{
	XClientMessageEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.type = ClientMessage;
	ev.window = win;
	ev.message_type = state->atoms.wmProtocols;
	ev.format = 32;
	ev.data.l[0] = (long)protocol;
	ev.data.l[1] = CurrentTime;
	XSendEvent(state->display, win, False, NoEventMask, (XEvent *)&ev);
}

bool wmEwmhReadRibbon(WmState *state, WmClient *client)
{
	if (!state || !client || client->client == None)
	{
		return false;
	}
	bool prevHasRibbon = client->hasRibbon;
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long itemCount = 0;
	unsigned long bytesAfter = 0;
	unsigned char *data = NULL;
	bool ok = false;

	if (XGetWindowProperty(
			state->display,
			client->client,
			state->atoms.gelliumRibbonStrip,
			0,
			1024,
			False,
			AnyPropertyType,
			&actualType,
			&actualFormat,
			&itemCount,
			&bytesAfter,
			&data
		) == Success && data != NULL)
	{
		if (actualFormat == 8 && itemCount > 0)
		{
			VeilUiRibbon parsed;
			if (veilUiRibbonDeserializeStrip(&parsed, (const char *)data, (size_t)itemCount))
			{
				if (prevHasRibbon)
				{
					int prevTab = client->ribbon.activeTab;
					bool prevCollapsed = client->ribbon.collapsed;
					parsed.hoveredKind = client->ribbon.hoveredKind;
					parsed.hoveredIndex = client->ribbon.hoveredIndex;
					parsed.expandAnim = client->ribbon.expandAnim;
					parsed.tabIndicatorX = client->ribbon.tabIndicatorX;
					parsed.tabIndicatorW = client->ribbon.tabIndicatorW;
					parsed.tabIndicatorInit = client->ribbon.tabIndicatorInit;
					parsed.tabContentAnim = client->ribbon.tabContentAnim;
					parsed.tabSwitchDir = client->ribbon.tabSwitchDir;
					if (parsed.hoveredKind == VEIL_RIBBON_HIT_QUICK &&
						(parsed.hoveredIndex < 0 || parsed.hoveredIndex >= parsed.quickCount))
					{
						parsed.hoveredKind = VEIL_RIBBON_HIT_NONE;
						parsed.hoveredIndex = -1;
					}
					if (parsed.hoveredKind == VEIL_RIBBON_HIT_TAB &&
						(parsed.hoveredIndex < 0 || parsed.hoveredIndex >= parsed.tabCount))
					{
						parsed.hoveredKind = VEIL_RIBBON_HIT_NONE;
						parsed.hoveredIndex = -1;
					}
					client->ribbon = parsed;
					if (parsed.activeTab != prevTab)
					{
						veilUiRibbonSetActiveTab(&client->ribbon, parsed.activeTab, state->config.reducedMotion);
					}
					if (parsed.collapsed != prevCollapsed)
					{
						veilUiRibbonSetCollapsed(&client->ribbon, parsed.collapsed, state->config.reducedMotion);
					}
				}
				else
				{
					client->ribbon = parsed;
				}
				veilUiRibbonSyncStripAnimTargets(
					&client->ribbon,
					(double)client->w,
					(double)wmFrameTitleHeight(client),
					3.0 * 34.0 + 4.0,
					state->config.reducedMotion
				);
				ok = true;
			}
		}
		XFree(data);
	}

	client->hasRibbon = ok;
	return prevHasRibbon != client->hasRibbon;
}

void wmEwmhSendRibbonEvent(WmState *state, Window win, long kind, long value)
{
	if (!state || win == None)
	{
		return;
	}
	XClientMessageEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.type = ClientMessage;
	ev.window = win;
	ev.message_type = state->atoms.gelliumRibbonEvent;
	ev.format = 32;
	ev.data.l[0] = kind;
	ev.data.l[1] = value;
	XSendEvent(state->display, win, False, NoEventMask, (XEvent *)&ev);
}
