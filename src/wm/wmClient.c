#include "wm/wmClient.h"
#include "wm/comp/wmComp.h"
#include "wm/wmEwmh.h"
#include "wm/wmFrame.h"
#include "wm/wmInput.h"
#include "wm/wmLayout.h"

#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <string.h>

static int findClientIndex(const WmState *state, Window clientWin)
{
	for (int i = 0; i < state->clientCount; i++)
	{
		if (state->clients[i].client == clientWin)
		{
			return i;
		}
	}
	return -1;
}

WmClient *wmClientFind(WmState *state, Window clientWin)
{
	int idx = findClientIndex(state, clientWin);
	return idx >= 0 ? &state->clients[idx] : NULL;
}

WmClient *wmClientFindByFrame(WmState *state, Window frameWin)
{
	for (int i = 0; i < state->clientCount; i++)
	{
		if ((state->clients[i].frame != None && state->clients[i].frame == frameWin) ||
			(state->clients[i].titleWin != None && state->clients[i].titleWin == frameWin))
		{
			return &state->clients[i];
		}
	}
	return NULL;
}

WmClient *wmClientFindAny(WmState *state, Window anyWin)
{
	for (int i = 0; i < state->clientCount; i++)
	{
		if (state->clients[i].client == anyWin ||
			(state->clients[i].frame != None && state->clients[i].frame == anyWin) ||
			(state->clients[i].titleWin != None && state->clients[i].titleWin == anyWin))
		{
			return &state->clients[i];
		}
	}
	return NULL;
}

bool wmClientIsVisible(const WmState *state, const WmClient *client)
{
	(void)state;
	return client != NULL && !client->minimized;
}

int wmClientMonitorIndex(const WmState *state, const WmClient *client)
{
	int cx = client->x + client->w / 2;
	int cy = client->y + client->h / 2;
	return wmLayoutMonitorAtPoint(state->monitors, state->monitorCount, state->primaryMonitor, cx, cy);
}

void wmClientSaveFloatingRect(WmClient *client)
{
	if (!client->maximized && !client->fullscreen && client->snappedZone == WM_SNAP_NONE)
	{
		client->savedRect.x = client->x;
		client->savedRect.y = client->y;
		client->savedRect.w = client->w;
		client->savedRect.h = client->h;
		client->hasSavedRect = true;
	}
}

void wmClientSetRect(WmState *state, WmClient *client, WmRect rect, bool clampHints)
{
	if (!client)
	{
		return;
	}
	int left = 0;
	int right = 0;
	int top = 0;
	int bottom = 0;
	wmFrameExtents(client, &left, &right, &top, &bottom);

	if (clampHints && !client->fullscreen)
	{
		rect = wmLayoutClampClientSize(
			rect,
			left,
			right,
			top,
			bottom,
			client->minW,
			client->minH,
			client->maxW,
			client->maxH,
			client->baseW,
			client->baseH,
			client->incW,
			client->incH
		);
	}

	if (rect.w < left + right + 1)
	{
		rect.w = left + right + 1;
	}
	if (rect.h < top + bottom + 1)
	{
		rect.h = top + bottom + 1;
	}

	int prevW = client->w;
	int prevH = client->h;

	if (!client->fullscreen && !client->isDock && !client->isDesktop && state->monitorCount > 0)
	{
		int monIdx = wmLayoutMonitorAtPoint(
			state->monitors,
			state->monitorCount,
			state->primaryMonitor,
			rect.x + rect.w / 2,
			rect.y + rect.h / 2
		);
		WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
		rect = wmLayoutClampTopStrut(rect, state->monitors, state->monitorCount, monIdx, work, false, top + bottom + 1);
	}

	client->x = rect.x;
	client->y = rect.y;
	client->w = rect.w;
	client->h = rect.h;

	int cw = rect.w - left - right;
	int ch = rect.h - top - bottom;
	if (cw < 1)
	{
		cw = 1;
	}
	if (ch < 1)
	{
		ch = 1;
	}

	if (client->frame != None)
	{
		bool needsResize = (client->titleTarget == NULL) || (client->w != prevW) || (client->h != prevH);
		if (!needsResize && !client->fullscreen)
		{
			XMoveWindow(state->display, client->frame, client->x, client->y);
		}
		else if (client->decorated && !client->fullscreen)
		{
			int barH = wmFrameTitleHeight(client);
			bool titleSizeChanged = (client->titleTarget == NULL) || (client->w != prevW) || (client->frameH != barH);
			XMoveResizeWindow(state->display, client->frame, client->x, client->y, (unsigned int)client->w, (unsigned int)client->h);
			XMoveResizeWindow(state->display, client->client, left, top, (unsigned int)cw, (unsigned int)ch);
			if (client->titleWin != None && titleSizeChanged)
			{
				XMoveResizeWindow(state->display, client->titleWin, 0, 0, (unsigned int)client->w, (unsigned int)barH);
				XMapWindow(state->display, client->titleWin);
				wmFrameRender(state, client);
			}
		}
		else
		{
			if (client->titleWin != None)
			{
				XUnmapWindow(state->display, client->titleWin);
			}
			XMoveResizeWindow(state->display, client->frame, client->x, client->y, (unsigned int)client->w, (unsigned int)client->h);
			XMoveResizeWindow(state->display, client->client, left, top, (unsigned int)cw, (unsigned int)ch);
		}
	}
	else
	{
		XMoveResizeWindow(state->display, client->client, client->x, client->y, (unsigned int)cw, (unsigned int)ch);
	}

	wmEwmhSendConfigureNotify(state, client);
	if (client->client == state->activeClient)
	{
		wmInputSyncEdgeStrips(state);
	}
}

void wmClientRestack(WmState *state)
{
	Window order[WM_MAX_CLIENTS + 48];
	int count = wmCompCollectTopOverrideRedirects(state, order, 24);
	int managedStart = count;

	for (int i = state->clientCount - 1; i >= 0; i--)
	{
		const WmClient *c = &state->clients[i];
		if (!wmClientIsVisible(state, c) || c->isDock || c->isDesktop || !c->fullscreen)
		{
			continue;
		}
		if (c->client == state->activeClient)
		{
			order[count++] = c->frame != None ? c->frame : c->client;
		}
	}

	for (int i = state->clientCount - 1; i >= 0; i--)
	{
		const WmClient *c = &state->clients[i];
		if (c->isDock)
		{
			order[count++] = c->client;
		}
	}
	count += wmCompCollectDockOverrideRedirects(state, order + count, 16);

	if (state->previewWin != None && state->snapPreview.mapped)
	{
		order[count++] = state->previewWin;
	}

	for (int i = state->clientCount - 1; i >= 0; i--)
	{
		const WmClient *c = &state->clients[i];
		if (!wmClientIsVisible(state, c) || c->isDock || c->isDesktop)
		{
			continue;
		}
		if (c->above && !(c->fullscreen && c->client == state->activeClient))
		{
			order[count++] = c->frame != None ? c->frame : c->client;
		}
	}

	for (int i = state->clientCount - 1; i >= 0; i--)
	{
		const WmClient *c = &state->clients[i];
		if (!wmClientIsVisible(state, c) || c->isDock || c->isDesktop || c->above)
		{
			continue;
		}
		if (c->fullscreen && c->client == state->activeClient)
		{
			continue;
		}
		if (c->isTransient)
		{
			order[count++] = c->frame != None ? c->frame : c->client;
		}
	}

	for (int i = state->clientCount - 1; i >= 0; i--)
	{
		const WmClient *c = &state->clients[i];
		if (!wmClientIsVisible(state, c) || c->isDock || c->isDesktop || c->above || c->isTransient)
		{
			continue;
		}
		if (c->fullscreen && c->client == state->activeClient)
		{
			continue;
		}
		order[count++] = c->frame != None ? c->frame : c->client;
	}

	for (int i = state->clientCount - 1; i >= 0; i--)
	{
		const WmClient *c = &state->clients[i];
		if (c->isDesktop)
		{
			order[count++] = c->client;
		}
	}

	if (count > 1)
	{
		XRaiseWindow(state->display, order[0]);
		XRestackWindows(state->display, order, count);
		wmCompSyncStackOrder(state, order + managedStart, count - managedStart);
	}
	else if (count == 1)
	{
		XRaiseWindow(state->display, order[0]);
		if (count > managedStart)
		{
			wmCompSyncStackOrder(state, order + managedStart, count - managedStart);
		}
	}
	wmInputSyncEdgeStrips(state);
}

static void raiseClientInOrder(WmState *state, int idx)
{
	if (idx < 0 || idx >= state->clientCount - 1)
	{
		return;
	}
	WmClient moving = state->clients[idx];
	for (int i = idx; i < state->clientCount - 1; i++)
	{
		state->clients[i] = state->clients[i + 1];
	}
	state->clients[state->clientCount - 1] = moving;
}

void wmClientRaise(WmState *state, Window clientWin)
{
	WmClient *client = wmClientFind(state, clientWin);
	if (client == NULL || client->isDock || client->isDesktop)
	{
		return;
	}

	raiseClientInOrder(state, findClientIndex(state, clientWin));
	wmClientRestack(state);
	wmEwmhPublishClientList(state);
}

void wmClientUpdateButtonGrabs(WmState *state, Window win, bool isActive)
{
	if (state == NULL || state->display == NULL || win == None)
	{
		return;
	}
	XUngrabButton(state->display, AnyButton, AnyModifier, win);
	if (!isActive)
	{
		XGrabButton(state->display, AnyButton, AnyModifier, win, True, ButtonPressMask, GrabModeSync, GrabModeAsync, None, None);
		return;
	}
	static const unsigned int kLockMasks[] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask };
	static const unsigned int kModMasks[] = { Mod1Mask, Mod4Mask };
	for (int m = 0; m < 2; m++)
	{
		for (int l = 0; l < 4; l++)
		{
			unsigned int mod = kModMasks[m] | kLockMasks[l];
			XGrabButton(state->display, Button1, mod, win, True, ButtonPressMask, GrabModeAsync, GrabModeAsync, None, None);
			XGrabButton(state->display, Button3, mod, win, True, ButtonPressMask, GrabModeAsync, GrabModeAsync, None, None);
		}
	}
}

void wmClientFocus(WmState *state, WmClient *client)
{
	Window prevActive = state->activeClient;
	if (!client || client->isDock || client->isDesktop || client->minimized)
	{
		state->activeClient = None;
		XSetInputFocus(state->display, state->checkWin, RevertToPointerRoot, CurrentTime);
		wmEwmhPublishActiveWindow(state);
		if (prevActive != None)
		{
			wmClientUpdateButtonGrabs(state, prevActive, false);
			WmClient *prev = wmClientFind(state, prevActive);
			if (prev)
			{
				wmFrameRender(state, prev);
			}
		}
		return;
	}

	Window targetWin = client->client;
	int idx = findClientIndex(state, targetWin);
	bool alreadyTop = (idx >= 0 && idx == state->clientCount - 1);
	if (prevActive == targetWin && alreadyTop)
	{
		wmClientUpdateButtonGrabs(state, targetWin, true);
		return;
	}

	if (prevActive != None && prevActive != targetWin)
	{
		wmClientUpdateButtonGrabs(state, prevActive, false);
	}

	if (idx >= 0)
	{
		raiseClientInOrder(state, idx);
		client = wmClientFind(state, targetWin);
	}

	state->activeClient = targetWin;
	wmClientUpdateButtonGrabs(state, targetWin, true);
	XSetInputFocus(state->display, targetWin, RevertToPointerRoot, CurrentTime);
	if (client && client->supportsTakeFocus)
	{
		wmEwmhSendProtocol(state, targetWin, state->atoms.wmTakeFocus);
	}

	wmClientRestack(state);
	wmEwmhPublishClientList(state);
	wmEwmhPublishActiveWindow(state);

	if (prevActive != None && prevActive != targetWin)
	{
		WmClient *prev = wmClientFind(state, prevActive);
		if (prev)
		{
			if (state->config.keyboardPerWindow)
			{
				XkbStateRec xkbState;
				if (XkbGetState(state->display, XkbUseCoreKbd, &xkbState) == Success)
				{
					prev->inputGroup = (int)xkbState.group;
				}
			}
			wmFrameRender(state, prev);
		}
	}
	if (client)
	{
		if (state->config.keyboardPerWindow)
		{
			int targetGroup = client->inputGroup >= 0 ? client->inputGroup : 0;
			XkbLockGroup(state->display, XkbUseCoreKbd, (unsigned int)targetGroup);
		}
		wmFrameRender(state, client);
	}
}

void wmClientFocusTopVisible(WmState *state)
{
	for (int i = state->clientCount - 1; i >= 0; i--)
	{
		WmClient *c = &state->clients[i];
		if (!c->isDock && !c->isDesktop && wmClientIsVisible(state, c))
		{
			wmClientFocus(state, c);
			return;
		}
	}
	wmClientFocus(state, NULL);
}
