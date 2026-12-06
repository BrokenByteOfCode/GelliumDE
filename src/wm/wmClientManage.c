#include "wm/wmClient.h"
#include "wm/wmEwmh.h"
#include "wm/wmFrame.h"
#include "wm/wmInput.h"
#include "wm/wmLayout.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <string.h>

static bool readRestartSavedRect(WmState *state, Window client, WmRect *rect)
{
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long itemCount = 0;
	unsigned long bytesAfter = 0;
	unsigned char *property = NULL;
	int result = XGetWindowProperty(
		state->display,
		client,
		state->atoms.gelliumSavedRect,
		0,
		4,
		True,
		XA_CARDINAL,
		&actualType,
		&actualFormat,
		&itemCount,
		&bytesAfter,
		&property
	);
	if (result != Success || actualType != XA_CARDINAL || actualFormat != 32 || itemCount != 4 || bytesAfter != 0 || !property)
	{
		if (property)
		{
			XFree(property);
		}
		return false;
	}

	unsigned long *values = (unsigned long *)property;
	rect->x = (int32_t)values[0];
	rect->y = (int32_t)values[1];
	rect->w = (int32_t)values[2];
	rect->h = (int32_t)values[3];
	XFree(property);
	return rect->w > 0 && rect->h > 0;
}

static void writeRestartSavedRect(WmState *state, const WmClient *client)
{
	if (!client->hasSavedRect || (!client->maximized && !client->fullscreen))
	{
		XDeleteProperty(state->display, client->client, state->atoms.gelliumSavedRect);
		return;
	}

	unsigned long values[4] = {
		(unsigned long)(int32_t)client->savedRect.x,
		(unsigned long)(int32_t)client->savedRect.y,
		(unsigned long)(int32_t)client->savedRect.w,
		(unsigned long)(int32_t)client->savedRect.h
	};
	XChangeProperty(
		state->display,
		client->client,
		state->atoms.gelliumSavedRect,
		XA_CARDINAL,
		32,
		PropModeReplace,
		(const unsigned char *)values,
		4
	);
}

static int pointerMonitorIndex(const WmState *state)
{
	Window rootRet = None;
	Window childRet = None;
	int rx = 0;
	int ry = 0;
	int wx = 0;
	int wy = 0;
	unsigned int mask = 0;
	if (XQueryPointer(state->display, state->root, &rootRet, &childRet, &rx, &ry, &wx, &wy, &mask))
	{
		return wmLayoutMonitorAtPoint(state->monitors, state->monitorCount, state->primaryMonitor, rx, ry);
	}
	return state->primaryMonitor;
}

void wmClientManage(WmState *state, Window win, bool isStartupScan)
{
	if (win == None || win == state->root || win == state->checkWin || win == state->previewWin)
	{
		return;
	}
	for (int i = 0; i < 8; i++)
	{
		if (win == state->edgeWins[i])
		{
			return;
		}
	}
	if (wmClientFindAny(state, win) != NULL || state->clientCount >= WM_MAX_CLIENTS)
	{
		return;
	}

	XWindowAttributes attrs;
	if (!XGetWindowAttributes(state->display, win, &attrs))
	{
		return;
	}
	if (attrs.override_redirect || attrs.class == InputOnly)
	{
		return;
	}
	long prevWmState = WithdrawnState;
	if (isStartupScan)
	{
		prevWmState = wmEwmhGetWmState(state, win);
		if (attrs.map_state != IsViewable && prevWmState != NormalState && prevWmState != IconicState)
		{
			return;
		}
	}

	WmClient *c = &state->clients[state->clientCount++];
	memset(c, 0, sizeof(*c));
	c->client = win;
	c->frame = None;
	c->titleWin = None;
	c->inputGroup = -1;

	WmRect restartSavedRect = { 0, 0, 0, 0 };
	bool hasRestartSavedRect = readRestartSavedRect(state, win, &restartSavedRect);
	wmEwmhReadClientProperties(state, c);
	if (isStartupScan && prevWmState == IconicState)
	{
		c->minimized = true;
	}

	if (!c->isDock && !c->isDesktop && !c->isTransient && !c->fullscreen)
	{
		int monIdx = pointerMonitorIndex(state);
		if (monIdx >= 0 && monIdx < state->monitorCount && state->monitors[monIdx].w < 600)
		{
			c->decorated = false;
			c->maximized = true;
		}
	}

	if (c->isDock || c->isDesktop)
	{
		c->x = attrs.x;
		c->y = attrs.y;
		c->w = attrs.width;
		c->h = attrs.height;
		XSelectInput(state->display, win, PropertyChangeMask | StructureNotifyMask);
		if (!isStartupScan)
		{
			XMapWindow(state->display, win);
		}
		wmEwmhSetWmState(state, win, NormalState);
		wmEwmhPublishClientState(state, c);
		wmEwmhPublishWorkarea(state);
		wmClientReclampMonitors(state);
		wmClientRestack(state);
		return;
	}

	int left = 0;
	int right = 0;
	int top = 0;
	int bottom = 0;
	wmFrameExtents(c, &left, &right, &top, &bottom);

	int cw = attrs.width > 1 ? attrs.width : 640;
	int ch = attrs.height > 1 ? attrs.height : 420;
	int fw = cw + left + right;
	int fh = ch + top + bottom;

	XSizeHints sizeHints;
	long supplied = 0;
	bool hasUserPos = false;
	if (XGetWMNormalHints(state->display, win, &sizeHints, &supplied))
	{
		if ((sizeHints.flags & USPosition) || (sizeHints.flags & PPosition))
		{
			hasUserPos = true;
		}
	}

	WmRect initialRect;
	if (isStartupScan)
	{
		initialRect.x = attrs.x - left;
		initialRect.y = attrs.y - top;
		initialRect.w = fw;
		initialRect.h = fh;
		int monIdx = wmLayoutMonitorAtPoint(state->monitors, state->monitorCount, state->primaryMonitor, initialRect.x + fw / 2, initialRect.y + fh / 2);
		WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
		if (!c->fullscreen && initialRect.y < work.y)
		{
			initialRect.y = work.y;
		}
	}
	else if (hasUserPos)
	{
		int ptrMon = pointerMonitorIndex(state);
		int posMon = wmLayoutMonitorAtPoint(state->monitors, state->monitorCount, state->primaryMonitor, (attrs.x - left) + fw / 2, (attrs.y - top) + fh / 2);
		if (posMon != ptrMon)
		{
			WmRect work = wmEwmhWorkAreaForMonitor(state, ptrMon);
			initialRect = wmLayoutPlaceNewWindow(work, fw, fh, state->clientCount - 1);
		}
		else
		{
			initialRect.x = attrs.x - left;
			initialRect.y = attrs.y - top;
			initialRect.w = fw;
			initialRect.h = fh;
			WmRect work = wmEwmhWorkAreaForMonitor(state, posMon);
			if (!c->fullscreen && initialRect.y < work.y)
			{
				initialRect.y = work.y;
			}
		}
	}
	else if (c->isTransient && wmClientFind(state, c->transientFor))
	{
		WmClient *parent = wmClientFind(state, c->transientFor);
		initialRect.w = fw;
		initialRect.h = fh;
		initialRect.x = parent->x + (parent->w - fw) / 2;
		initialRect.y = parent->y + (parent->h - fh) / 2;
		int monIdx = wmClientMonitorIndex(state, parent);
		WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
		if (initialRect.x < work.x)
		{
			initialRect.x = work.x;
		}
		if (initialRect.y < work.y)
		{
			initialRect.y = work.y;
		}
	}
	else
	{
		int monIdx = pointerMonitorIndex(state);
		WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
		initialRect = wmLayoutPlaceNewWindow(work, fw, fh, state->clientCount - 1);
	}

	XSetWindowBorderWidth(state->display, win, 0);
	if (c->decorated)
	{
		wmFrameCreate(state, c, initialRect, attrs.depth);
		XAddToSaveSet(state->display, win);
		XReparentWindow(state->display, win, c->frame, left, top);
	}
	XSelectInput(state->display, win, PropertyChangeMask | StructureNotifyMask | FocusChangeMask);
	XGrabButton(state->display, AnyButton, AnyModifier, win, True, ButtonPressMask, GrabModeSync, GrabModeAsync, None, None);

	c->x = initialRect.x;
	c->y = initialRect.y;
	c->w = initialRect.w;
	c->h = initialRect.h;

	if (c->fullscreen)
	{
		c->savedRect = initialRect;
		c->hasSavedRect = true;
		int monIdx = wmClientMonitorIndex(state, c);
		WmRect fullRect = {
			state->monitors[monIdx].x,
			state->monitors[monIdx].y,
			state->monitors[monIdx].w,
			state->monitors[monIdx].h
		};
		wmClientSetRect(state, c, fullRect, false);
	}
	else if (c->maximized)
	{
		c->savedRect = initialRect;
		c->hasSavedRect = true;
		int monIdx = wmClientMonitorIndex(state, c);
		WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
		wmClientSetRect(state, c, work, false);
	}
	else
	{
		wmClientSetRect(state, c, initialRect, true);
	}
	if (hasRestartSavedRect && (c->maximized || c->fullscreen))
	{
		c->savedRect = restartSavedRect;
		c->hasSavedRect = true;
	}

	if (wmClientIsVisible(state, c))
	{
		XMapWindow(state->display, win);
		if (c->frame != None)
		{
			XMapWindow(state->display, c->frame);
			wmFrameRender(state, c);
		}
		wmEwmhSetWmState(state, win, NormalState);
		wmEwmhPublishClientState(state, c);
		wmEwmhPublishClientList(state);
		wmClientFocus(state, c);
	}
	else
	{
		if (c->frame != None)
		{
			XMapWindow(state->display, win);
		}
		wmEwmhSetWmState(state, win, c->minimized ? IconicState : NormalState);
		wmEwmhPublishClientState(state, c);
		wmEwmhPublishClientList(state);
	}
}

void wmClientUnmanage(WmState *state, Window win, bool destroyed)
{
	int idx = -1;
	for (int i = 0; i < state->clientCount; i++)
	{
		if (state->clients[i].client == win)
		{
			idx = i;
			break;
		}
	}
	if (idx < 0)
	{
		return;
	}
	WmClient copy = state->clients[idx];
	if (state->dragClient == win)
	{
		wmInputCancelDrag(state);
	}

	wmFrameDestroySurfaces(&copy);

	if (copy.frame != None)
	{
		XSelectInput(state->display, copy.frame, NoEventMask);
		if (!destroyed)
		{
			int left = 0;
			int top = 0;
			wmFrameExtents(&copy, &left, NULL, &top, NULL);
			XGrabServer(state->display);
			XUngrabButton(state->display, AnyButton, AnyModifier, copy.client);
			XReparentWindow(state->display, copy.client, state->root, copy.x + left, copy.y + top);
			XRemoveFromSaveSet(state->display, copy.client);
			wmEwmhSetWmState(state, copy.client, WithdrawnState);
			XUngrabServer(state->display);
		}
		XDestroyWindow(state->display, copy.frame);
	}
	else if (!destroyed && !copy.isDock && !copy.isDesktop)
	{
		XUngrabButton(state->display, AnyButton, AnyModifier, copy.client);
		wmEwmhSetWmState(state, copy.client, WithdrawnState);
	}

	for (int i = idx; i < state->clientCount - 1; i++)
	{
		state->clients[i] = state->clients[i + 1];
	}
	state->clientCount--;

	if (copy.hasStrut)
	{
		wmEwmhPublishWorkarea(state);
	}

	wmEwmhPublishClientList(state);
	if (state->activeClient == win)
	{
		state->activeClient = None;
		wmClientFocusTopVisible(state);
	}
}

void wmClientUnmanageAll(WmState *state, bool isRestart)
{
	XGrabServer(state->display);
	while (state->clientCount > 0)
	{
		WmClient copy = state->clients[state->clientCount - 1];
		state->clientCount--;
		wmFrameDestroySurfaces(&copy);

		if (copy.isDock || copy.isDesktop)
		{
			continue;
		}

		bool visible = wmClientIsVisible(state, &copy);
		int left = 0;
		int top = 0;
		wmFrameExtents(&copy, &left, NULL, &top, NULL);

		XSelectInput(state->display, copy.client, NoEventMask);
		XUngrabButton(state->display, AnyButton, AnyModifier, copy.client);
		if (copy.frame != None)
		{
			XSelectInput(state->display, copy.frame, NoEventMask);
			XReparentWindow(state->display, copy.client, state->root, copy.x + left, copy.y + top);
			XRemoveFromSaveSet(state->display, copy.client);
			XDestroyWindow(state->display, copy.frame);
		}

		if (isRestart)
		{
			writeRestartSavedRect(state, &copy);
			if (visible)
			{
				XMapWindow(state->display, copy.client);
			}
			else
			{
				XUnmapWindow(state->display, copy.client);
			}
			wmEwmhSetWmState(state, copy.client, copy.minimized ? IconicState : NormalState);
		}
		else
		{
			XMapWindow(state->display, copy.client);
			wmEwmhSetWmState(state, copy.client, WithdrawnState);
		}
	}
	XUngrabServer(state->display);
}
