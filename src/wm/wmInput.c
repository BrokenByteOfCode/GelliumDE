#include "wm/wmInputInternal.h"
#include "wm/comp/wmComp.h"
#include "wm/wmClient.h"
#include "wm/wmEwmh.h"
#include "wm/wmFrame.h"
#include "wm/wmLayout.h"
#include "wm/wmSnapPreview.h"
#include "utils/veilAnim.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/XKBlib.h>
#include <string.h>

#define WM_SYNC_TIMEOUT_SEC 0.045

static void hideEdgeStrips(WmState *state)
{
	for (int i = 0; i < 8; i++)
	{
		if (state->edgeWins[i] != None)
		{
			XUnmapWindow(state->display, state->edgeWins[i]);
		}
	}
}

void wmInputSyncEdgeStrips(WmState *state)
{
	if (state->dragMode != WM_DRAG_NONE)
	{
		hideEdgeStrips(state);
		return;
	}
	WmClient *c = wmClientFind(state, state->activeClient);
	if (!c || c->isDock || c->isDesktop || c->fullscreen || c->maximized || c->minimized || !wmClientIsVisible(state, c))
	{
		hideEdgeStrips(state);
		return;
	}

	int x = c->x;
	int y = c->y;
	int w = c->w;
	int h = c->h;
	int g = WM_EDGE_GRAB;
	int spanW = w - 8 > 4 ? w - 8 : 4;
	int spanH = h - 8 > 4 ? h - 8 : 4;

	WmRect rects[8] =
	{
		{ x - g, y - g, g + 4, g + 4 },
		{ x + 4, y - g, spanW, g + 2 },
		{ x + w - 2, y - g, g + 2, g + 4 },
		{ x + w - 1, y + 4, g + 1, spanH },
		{ x + w - 4, y + h - 4, g + 4, g + 4 },
		{ x + 4, y + h - 1, spanW, g + 1 },
		{ x - g, y + h - 4, g + 4, g + 4 },
		{ x - g, y + 4, g + 1, spanH }
	};

	for (int i = 0; i < 8; i++)
	{
		if (state->edgeWins[i] == None)
		{
			continue;
		}
		XMoveResizeWindow(
			state->display,
			state->edgeWins[i],
			rects[i].x,
			rects[i].y,
			(unsigned int)(rects[i].w > 1 ? rects[i].w : 1),
			(unsigned int)(rects[i].h > 1 ? rects[i].h : 1)
		);
		XMapRaised(state->display, state->edgeWins[i]);
	}
}

void wmInputInit(WmState *state)
{
	state->dragMode = WM_DRAG_NONE;
	state->dragClient = None;
	state->dragEdge = WM_HIT_NONE;
	state->layoutGestureActive = false;
	state->layoutGestureShown = false;
	state->layoutGestureStartSec = 0.0;
	state->layoutSpaceCode = 0;
	state->layoutSuperCount = 0;
	XkbSetDetectableAutoRepeat(state->display, True, NULL);
	wmSnapPreviewInit(state);

	XSetWindowAttributes attrs;
	memset(&attrs, 0, sizeof(attrs));
	attrs.override_redirect = True;
	attrs.event_mask = ButtonPressMask | ButtonReleaseMask | PointerMotionMask;

	for (int i = 0; i < 8; i++)
	{
		state->edgeWins[i] = XCreateWindow(
			state->display,
			state->root,
			-100,
			-100,
			6,
			6,
			0,
			CopyFromParent,
			InputOnly,
			CopyFromParent,
			CWOverrideRedirect | CWEventMask,
			&attrs
		);
		XDefineCursor(state->display, state->edgeWins[i], state->cursors[WM_HIT_EDGE_TOPLEFT + i]);
	}

	wmInputGrabKeys(state);
}

void wmInputShutdown(WmState *state)
{
	wmInputCancelDrag(state);
	XUngrabKey(state->display, AnyKey, AnyModifier, state->root);
	for (int i = 0; i < 8; i++)
	{
		if (state->edgeWins[i] != None)
		{
			XDestroyWindow(state->display, state->edgeWins[i]);
			state->edgeWins[i] = None;
		}
	}
	wmSnapPreviewShutdown(state);
}

void wmInputStartMove(WmState *state, WmClient *client, int rootX, int rootY)
{
	if (!client || client->isDock || client->isDesktop)
	{
		return;
	}
	wmClientFocus(state, client);
	client = wmClientFind(state, state->activeClient);
	if (!client)
	{
		return;
	}

	if (client->fullscreen)
	{
		wmClientSetFullscreen(state, client, false);
	}
	if (client->maximized)
	{
		double frac = client->w > 0 ? (double)(rootX - client->x) / (double)client->w : 0.5;
		if (frac < 0.15)
		{
			frac = 0.15;
		}
		if (frac > 0.85)
		{
			frac = 0.85;
		}
		wmClientSetMaximized(state, client, false);
		int titleH = wmFrameTitleHeight(client);
		WmRect unmax = { rootX - (int)(client->w * frac), rootY - titleH / 2, client->w, client->h };
		wmClientSetRect(state, client, unmax, false);
	}
	else if (client->snappedZone != WM_SNAP_NONE)
	{
		double frac = client->w > 0 ? (double)(rootX - client->x) / (double)client->w : 0.5;
		if (frac < 0.15)
		{
			frac = 0.15;
		}
		if (frac > 0.85)
		{
			frac = 0.85;
		}
		int offY = rootY - client->y;
		client->snappedZone = WM_SNAP_NONE;
		if (client->hasSavedRect && client->savedRect.w > 0 && client->savedRect.h > 0)
		{
			int titleH = wmFrameTitleHeight(client);
			int maxOffY = client->savedRect.h > 40 ? client->savedRect.h - 24 : titleH / 2;
			if (offY < 0)
			{
				offY = titleH / 2;
			}
			if (offY > maxOffY)
			{
				offY = maxOffY;
			}
			WmRect restored = {
				rootX - (int)(client->savedRect.w * frac),
				rootY - offY,
				client->savedRect.w,
				client->savedRect.h
			};
			wmClientSetRect(state, client, restored, true);
		}
		wmCompNotifyClientChanged(state, client->frame != None ? client->frame : client->client);
	}

	state->dragMode = WM_DRAG_MOVE;
	hideEdgeStrips(state);
	state->dragClient = client->client;
	state->dragEdge = WM_HIT_TITLEBAR;
	state->dragStartPtrX = rootX;
	state->dragStartPtrY = rootY;
	state->dragStartRect = (WmRect){ client->x, client->y, client->w, client->h };
	state->lastResizeTickSec = 0.0;
	state->dragPreviewZone = WM_SNAP_NONE;
	state->dragPreviewMon = -1;

	int grabStatus = XGrabPointer(
		state->display,
		state->root,
		False,
		PointerMotionMask | ButtonReleaseMask,
		GrabModeAsync,
		GrabModeAsync,
		None,
		state->cursors[WM_HIT_TITLEBAR],
		CurrentTime
	);
	if (grabStatus != GrabSuccess)
	{
		state->dragMode = WM_DRAG_NONE;
		state->dragClient = None;
		state->dragEdge = WM_HIT_NONE;
		wmInputSyncEdgeStrips(state);
	}
}

void wmInputStartResize(WmState *state, WmClient *client, WmFrameHit edge, int rootX, int rootY)
{
	if (!client || client->isDock || client->isDesktop)
	{
		return;
	}
	wmClientFocus(state, client);
	client = wmClientFind(state, state->activeClient);
	if (!client)
	{
		return;
	}
	if (client->fullscreen)
	{
		wmClientSetFullscreen(state, client, false);
	}
	if (client->maximized)
	{
		client->maximized = false;
		wmEwmhPublishClientState(state, client);
	}
	if (client->snappedZone != WM_SNAP_NONE)
	{
		client->snappedZone = WM_SNAP_NONE;
		wmCompNotifyClientChanged(state, client->frame != None ? client->frame : client->client);
	}

	state->dragMode = WM_DRAG_RESIZE;
	hideEdgeStrips(state);
	state->dragClient = client->client;
	state->dragEdge = edge;
	state->dragStartPtrX = rootX;
	state->dragStartPtrY = rootY;
	state->dragStartRect = (WmRect){ client->x, client->y, client->w, client->h };
	state->lastResizeTickSec = 0.0;

	int cursorIdx = (int)edge;
	if (cursorIdx < 0 || cursorIdx >= 13)
	{
		cursorIdx = 0;
	}
	int grabStatus = XGrabPointer(
		state->display,
		state->root,
		False,
		PointerMotionMask | ButtonReleaseMask,
		GrabModeAsync,
		GrabModeAsync,
		None,
		state->cursors[cursorIdx],
		CurrentTime
	);
	if (grabStatus != GrabSuccess)
	{
		state->dragMode = WM_DRAG_NONE;
		state->dragClient = None;
		state->dragEdge = WM_HIT_NONE;
		wmInputSyncEdgeStrips(state);
	}
}

static void disarmSyncAlarm(WmState *state)
{
	if (state->syncAlarm != None && state->display != NULL)
	{
		XSyncDestroyAlarm(state->display, state->syncAlarm);
		state->syncAlarm = None;
	}
	state->syncPending = false;
	state->hasPendingResize = false;
}

void wmInputCommitResizeRect(WmState *state, WmClient *c, WmRect rect)
{
	if (rect.x == c->x && rect.y == c->y && rect.w == c->w && rect.h == c->h)
	{
		return;
	}

	if (state->hasSync && c->supportsSync && c->syncCounter != None)
	{
		c->syncValueLo++;
		if (c->syncValueLo == 0)
		{
			c->syncValueHi++;
		}
		if (c->syncValueLo == 0 && c->syncValueHi == 0)
		{
			c->syncValueLo = 1;
		}

		XSyncValue targetVal;
		XSyncIntsToValue(&targetVal, c->syncValueLo, c->syncValueHi);
		XSyncValue zeroDelta;
		XSyncIntToValue(&zeroDelta, 0);

		XSyncAlarmAttributes alarmAttrs;
		memset(&alarmAttrs, 0, sizeof(alarmAttrs));
		alarmAttrs.trigger.counter = c->syncCounter;
		alarmAttrs.trigger.value_type = XSyncAbsolute;
		alarmAttrs.trigger.wait_value = targetVal;
		alarmAttrs.trigger.test_type = XSyncPositiveComparison;
		alarmAttrs.delta = zeroDelta;
		alarmAttrs.events = True;

		unsigned long mask = XSyncCACounter | XSyncCAValueType | XSyncCAValue | XSyncCATestType | XSyncCADelta | XSyncCAEvents;
		if (state->syncAlarm == None)
		{
			state->syncAlarm = XSyncCreateAlarm(state->display, mask, &alarmAttrs);
		}
		else
		{
			XSyncChangeAlarm(state->display, state->syncAlarm, mask, &alarmAttrs);
		}

		XClientMessageEvent cm;
		memset(&cm, 0, sizeof(cm));
		cm.type = ClientMessage;
		cm.window = c->client;
		cm.message_type = state->atoms.wmProtocols;
		cm.format = 32;
		cm.data.l[0] = (long)state->atoms.netWmSyncRequest;
		cm.data.l[1] = CurrentTime;
		cm.data.l[2] = (long)c->syncValueLo;
		cm.data.l[3] = (long)c->syncValueHi;
		XSendEvent(state->display, c->client, False, NoEventMask, (XEvent *)&cm);

		wmClientSetRect(state, c, rect, true);
		XFlush(state->display);
		state->syncPending = true;
		state->syncSentSec = veilAnimNowSec();
		state->hasPendingResize = false;
		return;
	}

	wmClientSetRect(state, c, rect, true);
}

void wmInputHandleSyncAlarm(WmState *state)
{
	if (state->dragMode != WM_DRAG_RESIZE)
	{
		disarmSyncAlarm(state);
		return;
	}

	state->syncPending = false;
	if (state->hasPendingResize)
	{
		WmRect pending = state->pendingResizeRect;
		state->hasPendingResize = false;
		WmClient *c = wmClientFind(state, state->dragClient);
		if (c != NULL)
		{
			wmInputCommitResizeRect(state, c, pending);
		}
	}
}

void wmInputPumpSyncResize(WmState *state)
{
	if (state->dragMode != WM_DRAG_RESIZE || !state->syncPending)
	{
		return;
	}

	double now = veilAnimNowSec();
	if (now - state->syncSentSec >= WM_SYNC_TIMEOUT_SEC)
	{
		wmInputHandleSyncAlarm(state);
	}
}

void wmInputCancelDrag(WmState *state)
{
	if (state->dragMode == WM_DRAG_NONE)
	{
		return;
	}
	XUngrabPointer(state->display, CurrentTime);
	disarmSyncAlarm(state);
	if (state->snapPreview.active)
	{
		wmSnapPreviewHide(state, false);
	}
	state->dragMode = WM_DRAG_NONE;
	state->dragClient = None;
	state->dragEdge = WM_HIT_NONE;
	wmInputSyncEdgeStrips(state);
}
