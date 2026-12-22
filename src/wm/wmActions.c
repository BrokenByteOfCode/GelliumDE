#include "wm/comp/wmComp.h"
#include "wm/wmClient.h"
#include "wm/wmEwmh.h"
#include "wm/wmFrame.h"
#include "wm/wmInput.h"
#include "wm/wmLayout.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>

void wmClientSetMaximized(WmState *state, WmClient *client, bool maximized)
{
	if (!client || client->isDock || client->isDesktop)
	{
		return;
	}
	if (client->fullscreen)
	{
		client->fullscreen = false;
	}
	if (maximized == client->maximized)
	{
		return;
	}

	int monIdx = wmClientMonitorIndex(state, client);
	WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);

	if (maximized)
	{
		wmClientSaveFloatingRect(client);
		client->maximized = true;
		client->snappedZone = WM_SNAP_NONE;
		wmCompNotifyGeometryAnimate(state, client->frame != None ? client->frame : client->client);
		wmClientSetRect(state, client, work, false);
	}
	else
	{
		client->maximized = false;
		WmRect target = client->hasSavedRect ? client->savedRect : wmLayoutPlaceNewWindow(work, 820, 560, 0);
		wmCompNotifyGeometryAnimate(state, client->frame != None ? client->frame : client->client);
		wmClientSetRect(state, client, target, true);
	}
	wmEwmhPublishClientState(state, client);
	wmCompNotifyClientChanged(state, client->frame != None ? client->frame : client->client);
	wmClientRestack(state);
}

void wmClientToggleMaximize(WmState *state, WmClient *client)
{
	if (!client)
	{
		return;
	}
	wmClientSetMaximized(state, client, !client->maximized);
}

void wmClientSetFullscreen(WmState *state, WmClient *client, bool fullscreen)
{
	if (!client || client->isDock || client->isDesktop || client->fullscreen == fullscreen)
	{
		return;
	}
	int monIdx = wmClientMonitorIndex(state, client);
	if (fullscreen)
	{
		wmClientSaveFloatingRect(client);
		client->fullscreen = true;
		client->snappedZone = WM_SNAP_NONE;
		wmFrameDestroySurfaces(client);
		WmRect fullRect = {
			state->monitors[monIdx].x,
			state->monitors[monIdx].y,
			state->monitors[monIdx].w,
			state->monitors[monIdx].h
		};
		wmClientSetRect(state, client, fullRect, false);
	}
	else
	{
		client->fullscreen = false;
		WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
		WmRect target = client->maximized
			? work
			: (client->hasSavedRect ? client->savedRect : wmLayoutPlaceNewWindow(work, 820, 560, 0));
		wmClientSetRect(state, client, target, !client->maximized);
	}
	wmEwmhPublishClientState(state, client);
	wmCompNotifyClientChanged(state, client->frame != None ? client->frame : client->client);
	wmClientRestack(state);
}

void wmClientMinimize(WmState *state, WmClient *client)
{
	if (!client || client->isDock || client->isDesktop || client->minimized)
	{
		return;
	}
	wmCompNotifyMinimize(state, client->frame != None ? client->frame : client->client);
	client->minimized = true;
	if (client->frame != None)
	{
		XUnmapWindow(state->display, client->frame);
	}
	else
	{
		client->ignoreUnmap++;
		XUnmapWindow(state->display, client->client);
	}
	wmEwmhSetWmState(state, client->client, IconicState);
	wmEwmhPublishClientState(state, client);
	if (state->activeClient == client->client)
	{
		wmClientFocusTopVisible(state);
	}
}

void wmClientRestore(WmState *state, WmClient *client)
{
	if (!client || client->isDock || client->isDesktop)
	{
		return;
	}
	if (client->minimized)
	{
		client->minimized = false;
		wmCompNotifyRestore(state, client->frame != None ? client->frame : client->client);
		if (client->frame != None)
		{
			XMapWindow(state->display, client->frame);
		}
		else
		{
			XMapWindow(state->display, client->client);
		}
		wmEwmhSetWmState(state, client->client, NormalState);
		wmEwmhPublishClientState(state, client);
		wmEwmhSendConfigureNotify(state, client);
	}
	wmClientFocus(state, client);
}

void wmClientClose(WmState *state, WmClient *client)
{
	if (!client || client->isDock || client->isDesktop)
	{
		return;
	}
	if (client->supportsDelete)
	{
		wmEwmhSendProtocol(state, client->client, state->atoms.wmDeleteWindow);
	}
	else
	{
		XKillClient(state->display, client->client);
	}
}

void wmClientSnap(WmState *state, WmClient *client, WmSnapZone zone)
{
	if (!client || client->isDock || client->isDesktop || zone == WM_SNAP_NONE)
	{
		return;
	}
	if (zone == WM_SNAP_MAXIMIZE)
	{
		wmClientSetMaximized(state, client, true);
		return;
	}
	if (client->fullscreen)
	{
		client->fullscreen = false;
	}
	wmClientSaveFloatingRect(client);
	client->maximized = false;
	client->snappedZone = zone;

	int monIdx = wmClientMonitorIndex(state, client);
	WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
	WmRect target;
	if (wmLayoutComputeSnapRect(work, zone, state->config.snapRoundedCorners ? state->config.snapGap : 0, &target))
	{
		wmCompNotifyGeometryAnimate(state, client->frame != None ? client->frame : client->client);
		wmClientSetRect(state, client, target, true);
		wmEwmhPublishClientState(state, client);
		wmCompNotifyClientChanged(state, client->frame != None ? client->frame : client->client);
		wmClientRestack(state);
	}
}

void wmClientUnsnap(WmState *state, WmClient *client)
{
	if (!client || client->isDock || client->isDesktop || client->snappedZone == WM_SNAP_NONE)
	{
		return;
	}
	client->snappedZone = WM_SNAP_NONE;
	int monIdx = wmClientMonitorIndex(state, client);
	WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
	WmRect target = client->hasSavedRect ? client->savedRect : wmLayoutPlaceNewWindow(work, 820, 560, 0);
	wmCompNotifyGeometryAnimate(state, client->frame != None ? client->frame : client->client);
	wmClientSetRect(state, client, target, true);
	wmEwmhPublishClientState(state, client);
	wmCompNotifyClientChanged(state, client->frame != None ? client->frame : client->client);
	wmClientRestack(state);
}

void wmClientMoveToMonitor(WmState *state, WmClient *client, int delta)
{
	if (!client || client->isDock || client->isDesktop || state->monitorCount < 2)
	{
		return;
	}
	int srcMon = wmClientMonitorIndex(state, client);
	int dstMon = (srcMon + delta) % state->monitorCount;
	if (dstMon < 0)
	{
		dstMon += state->monitorCount;
	}
	if (dstMon == srcMon)
	{
		return;
	}

	WmRect srcWork = wmEwmhWorkAreaForMonitor(state, srcMon);
	WmRect dstWork = wmEwmhWorkAreaForMonitor(state, dstMon);
	WmRect dstFull = {
		state->monitors[dstMon].x,
		state->monitors[dstMon].y,
		state->monitors[dstMon].w,
		state->monitors[dstMon].h
	};

	WmRect cur = { client->x, client->y, client->w, client->h };
	WmRect next = wmLayoutComputeMoveAcrossMonitors(cur, srcWork, dstWork, client->maximized, client->fullscreen, dstFull);

	if ((client->maximized || client->fullscreen) && client->hasSavedRect)
	{
		client->savedRect = wmLayoutComputeMoveAcrossMonitors(client->savedRect, srcWork, dstWork, false, false, dstFull);
	}

	wmClientSetRect(state, client, next, !client->fullscreen && !client->maximized);
	wmClientRestack(state);
}

void wmClientNudge(WmState *state, WmClient *client, int dx, int dy)
{
	if (!client || client->isDock || client->isDesktop || client->fullscreen)
	{
		return;
	}
	if (client->maximized)
	{
		wmClientSetMaximized(state, client, false);
	}
	WmRect next = { client->x + dx, client->y + dy, client->w, client->h };
	wmClientSetRect(state, client, next, false);
}

void wmClientCycleFocus(WmState *state, int direction)
{
	WmClient *visible[WM_MAX_CLIENTS];
	int count = 0;
	int activePos = -1;
	for (int i = 0; i < state->clientCount; i++)
	{
		WmClient *c = &state->clients[i];
		if (c->isDock || c->isDesktop || !wmClientIsVisible(state, c))
		{
			continue;
		}
		if (c->client == state->activeClient)
		{
			activePos = count;
		}
		visible[count++] = c;
	}
	if (count == 0)
	{
		return;
	}
	int nextPos = activePos < 0 ? count - 1 : (activePos + (direction >= 0 ? -1 : 1) + count) % count;
	wmClientFocus(state, visible[nextPos]);
}

void wmClientRerenderAll(WmState *state)
{
	for (int i = 0; i < state->clientCount; i++)
	{
		WmClient *c = &state->clients[i];
		if (c->frame != None && c->decorated && !c->fullscreen && !c->minimized)
		{
			wmFrameRender(state, c);
		}
	}
}

void wmClientReclampMonitors(WmState *state)
{
	for (int i = 0; i < state->clientCount; i++)
	{
		WmClient *c = &state->clients[i];
		if (c->isDock || c->isDesktop)
		{
			continue;
		}
		int monIdx = wmClientMonitorIndex(state, c);
		if (c->fullscreen)
		{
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
			WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
			wmClientSetRect(state, c, work, false);
		}
	}
}

void wmClientHandleConfigureRequest(WmState *state, const XConfigureRequestEvent *ev)
{
	WmClient *c = wmClientFind(state, ev->window);
	if (!c)
	{
		XWindowChanges wc;
		wc.x = ev->x;
		wc.y = ev->y;
		wc.width = ev->width;
		wc.height = ev->height;
		wc.border_width = ev->border_width;
		wc.sibling = ev->above;
		wc.stack_mode = ev->detail;
		XConfigureWindow(state->display, ev->window, (unsigned int)ev->value_mask, &wc);
		return;
	}

	if (c->isDock || c->isDesktop)
	{
		XWindowChanges wc;
		wc.x = ev->x;
		wc.y = ev->y;
		wc.width = ev->width;
		wc.height = ev->height;
		wc.border_width = 0;
		unsigned int mask = (unsigned int)(ev->value_mask & (CWX | CWY | CWWidth | CWHeight));
		XConfigureWindow(state->display, ev->window, mask, &wc);
		if (ev->value_mask & CWX)
		{
			c->x = ev->x;
		}
		if (ev->value_mask & CWY)
		{
			c->y = ev->y;
		}
		if (ev->value_mask & CWWidth)
		{
			c->w = ev->width;
		}
		if (ev->value_mask & CWHeight)
		{
			c->h = ev->height;
		}
		wmClientRestack(state);
		return;
	}
	if ((ev->value_mask & CWStackMode) && ev->detail == Above)
	{
		wmClientRaise(state, ev->window);
		c = wmClientFind(state, ev->window);
	}

	if (c->fullscreen || c->maximized)
	{
		wmEwmhSendConfigureNotify(state, c);
		return;
	}

	int left = 0;
	int right = 0;
	int top = 0;
	int bottom = 0;
	wmFrameExtents(c, &left, &right, &top, &bottom);

	WmRect next = { c->x, c->y, c->w, c->h };
	if (ev->value_mask & CWX)
	{
		next.x = ev->x - left;
	}
	if (ev->value_mask & CWY)
	{
		next.y = ev->y - top;
	}
	if (ev->value_mask & CWWidth)
	{
		next.w = ev->width + left + right;
	}
	if (ev->value_mask & CWHeight)
	{
		next.h = ev->height + top + bottom;
	}
	wmClientSetRect(state, c, next, true);
}

static bool applyStateAction(long action, bool current)
{
	if (action == 0)
	{
		return false;
	}
	if (action == 1)
	{
		return true;
	}
	if (action == 2)
	{
		return !current;
	}
	return current;
}

void wmClientHandleClientMessage(WmState *state, const XClientMessageEvent *ev)
{
	const WmAtoms *a = &state->atoms;

	if (ev->message_type == a->netCurrentDesktop)
	{
		return;
	}

	WmClient *c = wmClientFind(state, ev->window);
	if (!c)
	{
		return;
	}

	if (ev->message_type == a->netActiveWindow)
	{
		wmClientRestore(state, c);
		return;
	}
	if (ev->message_type == a->netCloseWindow)
	{
		wmClientClose(state, c);
		return;
	}
	if (ev->message_type == a->netWmDesktop)
	{
		unsigned long target = (unsigned long)ev->data.l[0];
		c->sticky = (target == 0xFFFFFFFFUL);
		wmEwmhPublishClientState(state, c);
		return;
	}
	if (ev->message_type == a->wmChangeState)
	{
		if (ev->data.l[0] == IconicState)
		{
			wmClientMinimize(state, c);
		}
		return;
	}
	if (ev->message_type == a->netWmState)
	{
		long action = ev->data.l[0];
		Atom p1 = (Atom)ev->data.l[1];
		Atom p2 = (Atom)ev->data.l[2];

		if (p1 == a->netWmStateFullscreen || p2 == a->netWmStateFullscreen)
		{
			wmClientSetFullscreen(state, c, applyStateAction(action, c->fullscreen));
		}
		if (p1 == a->netWmStateMaximizedHorz || p1 == a->netWmStateMaximizedVert || p2 == a->netWmStateMaximizedHorz || p2 == a->netWmStateMaximizedVert)
		{
			wmClientSetMaximized(state, c, applyStateAction(action, c->maximized));
		}
		if (p1 == a->netWmStateHidden || p2 == a->netWmStateHidden)
		{
			if (applyStateAction(action, c->minimized))
			{
				wmClientMinimize(state, c);
			}
			else
			{
				wmClientRestore(state, c);
			}
		}
		if (p1 == a->netWmStateAbove || p2 == a->netWmStateAbove)
		{
			c->above = applyStateAction(action, c->above);
			wmEwmhPublishClientState(state, c);
			wmClientRestack(state);
		}
		if (p1 == a->netWmStateSticky || p2 == a->netWmStateSticky)
		{
			c->sticky = applyStateAction(action, c->sticky);
			wmEwmhPublishClientState(state, c);
		}
		return;
	}
	if (ev->message_type == a->netMoveresizeWindow)
	{
		long flags = ev->data.l[0];
		if (c->fullscreen)
		{
			wmClientSetFullscreen(state, c, false);
		}
		if (c->maximized)
		{
			c->maximized = false;
			wmEwmhPublishClientState(state, c);
		}
		WmRect next = { c->x, c->y, c->w, c->h };
		int left = 0;
		int right = 0;
		int top = 0;
		int bottom = 0;
		wmFrameExtents(c, &left, &right, &top, &bottom);
		if (flags & (1L << 8))
		{
			next.x = (int)ev->data.l[1];
		}
		if (flags & (1L << 9))
		{
			next.y = (int)ev->data.l[2];
		}
		if (flags & (1L << 10))
		{
			next.w = (int)ev->data.l[3] + left + right;
		}
		if (flags & (1L << 11))
		{
			next.h = (int)ev->data.l[4] + top + bottom;
		}
		wmClientSetRect(state, c, next, true);
		return;
	}
	if (ev->message_type == a->netWmMoveresize)
	{
		int rx = (int)ev->data.l[0];
		int ry = (int)ev->data.l[1];
		long dir = ev->data.l[2];
		if (dir == 11)
		{
			wmInputCancelDrag(state);
		}
		else if (dir == 8)
		{
			wmInputStartMove(state, c, rx, ry);
		}
		else if (dir >= 0 && dir <= 7)
		{
			WmFrameHit map[8] =
			{
				WM_HIT_EDGE_TOPLEFT,
				WM_HIT_EDGE_TOP,
				WM_HIT_EDGE_TOPRIGHT,
				WM_HIT_EDGE_RIGHT,
				WM_HIT_EDGE_BOTTOMRIGHT,
				WM_HIT_EDGE_BOTTOM,
				WM_HIT_EDGE_BOTTOMLEFT,
				WM_HIT_EDGE_LEFT
			};
			wmInputStartResize(state, c, map[dir], rx, ry);
		}
	}
}

void wmClientHandlePropertyNotify(WmState *state, const XPropertyEvent *ev)
{
	WmClient *c = wmClientFind(state, ev->window);
	if (!c)
	{
		return;
	}
	if (ev->atom == state->atoms.netWmName || ev->atom == XA_WM_NAME)
	{
		wmEwmhReadTitle(state, c);
		wmFrameRender(state, c);
	}
	else if (ev->atom == XA_WM_NORMAL_HINTS)
	{
		wmEwmhReadSizeHints(state, c);
	}
	else if (ev->atom == state->atoms.motifHints || ev->atom == state->atoms.netWmWindowType)
	{
		wmClientSyncDecoration(state, c);
	}
	else if (ev->atom == state->atoms.gelliumRibbonStrip)
	{
		bool heightChanged = wmEwmhReadRibbon(state, c);
		if (heightChanged && c->decorated && !c->fullscreen && c->frame != None)
		{
			wmClientSetRect(state, c, (WmRect){ c->x, c->y, c->w, c->h }, false);
			wmEwmhPublishClientState(state, c);
		}
		wmFrameRender(state, c);
	}
	else if (ev->atom == state->atoms.netWmStrutPartial || ev->atom == state->atoms.netWmStrut)
	{
		if (wmEwmhReadStrut(state, c))
		{
			wmEwmhPublishWorkarea(state);
			wmClientReclampMonitors(state);
		}
	}
}
