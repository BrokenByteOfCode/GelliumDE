#include "wm/wmInputInternal.h"
#include "wm/comp/wmComp.h"
#include "wm/wmClient.h"
#include "wm/wmEwmh.h"
#include "wm/wmFrame.h"
#include "wm/wmLayout.h"
#include "wm/wmSnapPreview.h"
#include "utils/veilAnim.h"

#define WM_DOUBLE_CLICK_SEC 0.35
#define WM_RESIZE_PACE_SEC 0.012
#define WM_SYNC_TIMEOUT_SEC 0.045

static unsigned int cleanMods(unsigned int state)
{
	return state & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);
}

static WmFrameHit nearestEdgeForPoint(const WmClient *client, int rootX, int rootY)
{
	int lx = rootX - client->x;
	int ly = rootY - client->y;
	int w = client->w > 1 ? client->w : 1;
	int h = client->h > 1 ? client->h : 1;

	int col = 1;
	if (lx < w / 3)
	{
		col = 0;
	}
	else if (lx >= (w * 2) / 3)
	{
		col = 2;
	}

	int row = 1;
	if (ly < h / 3)
	{
		row = 0;
	}
	else if (ly >= (h * 2) / 3)
	{
		row = 2;
	}

	if (row == 0 && col == 0)
	{
		return WM_HIT_EDGE_TOPLEFT;
	}
	if (row == 0 && col == 1)
	{
		return WM_HIT_EDGE_TOP;
	}
	if (row == 0 && col == 2)
	{
		return WM_HIT_EDGE_TOPRIGHT;
	}
	if (row == 1 && col == 0)
	{
		return WM_HIT_EDGE_LEFT;
	}
	if (row == 1 && col == 2)
	{
		return WM_HIT_EDGE_RIGHT;
	}
	if (row == 2 && col == 0)
	{
		return WM_HIT_EDGE_BOTTOMLEFT;
	}
	if (row == 2 && col == 1)
	{
		return WM_HIT_EDGE_BOTTOM;
	}
	return WM_HIT_EDGE_BOTTOMRIGHT;
}

void wmInputHandleButtonPress(WmState *state, const XButtonEvent *ev)
{
	for (int i = 0; i < 8; i++)
	{
		if (state->edgeWins[i] != None && ev->window == state->edgeWins[i])
		{
			XAllowEvents(state->display, AsyncPointer, ev->time);
			WmClient *active = wmClientFind(state, state->activeClient);
			if (active && ev->button == Button1)
			{
				wmInputStartResize(state, active, (WmFrameHit)(WM_HIT_EDGE_TOPLEFT + i), ev->x_root, ev->y_root);
			}
			return;
		}
	}

	unsigned int mods = cleanMods(ev->state);

	WmClient *byClient = wmClientFind(state, ev->window);
	if (byClient && !byClient->isDock && !byClient->isDesktop)
	{
		if ((mods & (Mod1Mask | Mod4Mask)) && ev->button == Button1)
		{
			XAllowEvents(state->display, AsyncPointer, ev->time);
			wmInputStartMove(state, byClient, ev->x_root, ev->y_root);
			return;
		}
		if ((mods & (Mod1Mask | Mod4Mask)) && ev->button == Button3)
		{
			XAllowEvents(state->display, AsyncPointer, ev->time);
			WmFrameHit edge = nearestEdgeForPoint(byClient, ev->x_root, ev->y_root);
			wmInputStartResize(state, byClient, edge, ev->x_root, ev->y_root);
			return;
		}
		wmClientFocus(state, byClient);
		XAllowEvents(state->display, ReplayPointer, ev->time);
		return;
	}

	XAllowEvents(state->display, AsyncPointer, ev->time);

	WmClient *byFrame = wmClientFindByFrame(state, ev->window);
	if (!byFrame)
	{
		return;
	}

	wmClientFocus(state, byFrame);
	byFrame = wmClientFind(state, state->activeClient);
	if (!byFrame)
	{
		return;
	}

	if ((mods & (Mod1Mask | Mod4Mask)) && ev->button == Button1)
	{
		wmInputStartMove(state, byFrame, ev->x_root, ev->y_root);
		return;
	}
	if ((mods & (Mod1Mask | Mod4Mask)) && ev->button == Button3)
	{
		WmFrameHit edge = nearestEdgeForPoint(byFrame, ev->x_root, ev->y_root);
		wmInputStartResize(state, byFrame, edge, ev->x_root, ev->y_root);
		return;
	}

	if (ev->button != Button1)
	{
		return;
	}

	WmFrameHit hit = wmFrameHitTest(byFrame, ev->x, ev->y);
	if (hit == WM_HIT_BTN_CLOSE)
	{
		wmClientClose(state, byFrame);
		return;
	}
	if (hit == WM_HIT_BTN_MAX)
	{
		wmClientToggleMaximize(state, byFrame);
		return;
	}
	if (hit == WM_HIT_BTN_MIN)
	{
		wmClientMinimize(state, byFrame);
		return;
	}
	if (hit >= WM_HIT_EDGE_TOPLEFT && hit <= WM_HIT_EDGE_LEFT)
	{
		wmInputStartResize(state, byFrame, hit, ev->x_root, ev->y_root);
		return;
	}
	if (hit == WM_HIT_RIBBON_ITEM && byFrame->hasRibbon)
	{
		int rIdx = -1;
		int rAct = -1;
		double rightReserve = 3.0 * 34.0 + 4.0;
		VeilUiRibbonHitKind rHit = veilUiRibbonHitTestStrip(
			&byFrame->ribbon,
			(double)byFrame->w,
			(double)wmFrameTitleHeight(byFrame),
			rightReserve,
			(double)ev->x,
			(double)ev->y,
			&rIdx,
			&rAct
		);
		if (rHit == VEIL_RIBBON_HIT_QUICK && rAct > 0)
		{
			wmEwmhSendRibbonEvent(state, byFrame->client, VEIL_RIBBON_EV_QUICK, (long)rAct);
		}
		else if (rHit == VEIL_RIBBON_HIT_TAB && rIdx >= 0)
		{
			if (rIdx == byFrame->ribbon.activeTab && !byFrame->ribbon.collapsed)
			{
				veilUiRibbonSetCollapsed(&byFrame->ribbon, true, state->config.reducedMotion);
				wmEwmhSendRibbonEvent(state, byFrame->client, VEIL_RIBBON_EV_COLLAPSE, 1);
			}
			else
			{
				veilUiRibbonSetActiveTab(&byFrame->ribbon, rIdx, state->config.reducedMotion);
				wmEwmhSendRibbonEvent(state, byFrame->client, VEIL_RIBBON_EV_TAB, (long)rIdx);
			}
			veilUiRibbonSyncStripAnimTargets(
				&byFrame->ribbon,
				(double)byFrame->w,
				(double)wmFrameTitleHeight(byFrame),
				rightReserve,
				state->config.reducedMotion
			);
			wmFrameRender(state, byFrame);
		}
		else if (rHit == VEIL_RIBBON_HIT_COLLAPSE)
		{
			veilUiRibbonSetCollapsed(&byFrame->ribbon, !byFrame->ribbon.collapsed, state->config.reducedMotion);
			wmEwmhSendRibbonEvent(state, byFrame->client, VEIL_RIBBON_EV_COLLAPSE, byFrame->ribbon.collapsed ? 1L : 0L);
			veilUiRibbonSyncStripAnimTargets(
				&byFrame->ribbon,
				(double)byFrame->w,
				(double)wmFrameTitleHeight(byFrame),
				rightReserve,
				state->config.reducedMotion
			);
			wmFrameRender(state, byFrame);
		}
		return;
	}
	if (hit == WM_HIT_TITLEBAR)
	{
		double now = veilAnimNowSec();
		if (now - byFrame->lastTitleClickSec <= WM_DOUBLE_CLICK_SEC)
		{
			byFrame->lastTitleClickSec = 0.0;
			wmClientToggleMaximize(state, byFrame);
			return;
		}
		byFrame->lastTitleClickSec = now;
		wmInputStartMove(state, byFrame, ev->x_root, ev->y_root);
	}
}

static void finishDrag(WmState *state, int rootX, int rootY)
{
	if (state->dragMode == WM_DRAG_NONE)
	{
		return;
	}

	WmDragMode mode = state->dragMode;
	Window win = state->dragClient;
	WmFrameHit edge = state->dragEdge;
	WmRect startRect = state->dragStartRect;
	int startX = state->dragStartPtrX;
	int startY = state->dragStartPtrY;
	WmSnapZone snapZone = state->dragPreviewZone;
	int snapMon = state->dragPreviewMon;

	if (mode == WM_DRAG_RESIZE)
	{
		WmClient *c = wmClientFind(state, win);
		if (c)
		{
			int left = 0;
			int right = 0;
			int top = 0;
			int bottom = 0;
			wmFrameExtents(c, &left, &right, &top, &bottom);
			int minFW = (c->minW > 140 ? c->minW : 140) + left + right;
			int minFH = (c->minH > 90 ? c->minH : 90) + top + bottom;
			int dx = rootX - startX;
			int dy = rootY - startY;
			WmRect finalRect = wmLayoutResizeFromEdge(startRect, edge, dx, dy, minFW, minFH);
			if (edge == WM_HIT_EDGE_TOP || edge == WM_HIT_EDGE_TOPLEFT || edge == WM_HIT_EDGE_TOPRIGHT)
			{
				int monIdx = wmLayoutMonitorAtPoint(state->monitors, state->monitorCount, state->primaryMonitor, finalRect.x + finalRect.w / 2, finalRect.y + finalRect.h / 2);
				WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
				finalRect = wmLayoutClampTopStrut(finalRect, state->monitors, state->monitorCount, monIdx, work, true, minFH);
			}
			wmInputCommitResizeRect(state, c, finalRect);
		}
	}

	bool didSnap = (mode == WM_DRAG_MOVE && snapZone != WM_SNAP_NONE && snapMon >= 0 && snapMon < state->monitorCount);
	if (didSnap)
	{
		wmSnapPreviewHide(state, true);
	}
	wmInputCancelDrag(state);

	if (didSnap)
	{
		WmClient *c = wmClientFind(state, win);
		if (c)
		{
			WmRect work = wmEwmhWorkAreaForMonitor(state, snapMon);
			if (snapZone == WM_SNAP_MAXIMIZE)
			{
				c->savedRect = state->dragStartRect;
				c->hasSavedRect = true;
				c->maximized = true;
				c->snappedZone = WM_SNAP_NONE;
				wmCompNotifyGeometryAnimate(state, c->frame != None ? c->frame : c->client);
				wmClientSetRect(state, c, work, false);
				wmEwmhPublishClientState(state, c);
				wmClientRestack(state);
			}
			else
			{
				WmRect target;
				if (wmLayoutComputeSnapRect(work, snapZone, state->config.snapRoundedCorners ? state->config.snapGap : 0, &target))
				{
					c->savedRect = state->dragStartRect;
					c->hasSavedRect = true;
					c->maximized = false;
					c->snappedZone = snapZone;
					wmCompNotifyGeometryAnimate(state, c->frame != None ? c->frame : c->client);
					wmClientSetRect(state, c, target, true);
					wmEwmhPublishClientState(state, c);
					wmCompNotifyClientChanged(state, c->frame != None ? c->frame : c->client);
					wmClientRestack(state);
				}
			}
		}
	}
}

void wmInputHandleButtonRelease(WmState *state, const XButtonEvent *ev)
{
	finishDrag(state, ev->x_root, ev->y_root);
}

void wmInputHandleMotionNotify(WmState *state, const XMotionEvent *ev)
{
	if (state->dragMode != WM_DRAG_NONE)
	{
		if (state->dragMode == WM_DRAG_MOVE && (ev->state & Button1Mask) == 0)
		{
			finishDrag(state, ev->x_root, ev->y_root);
			return;
		}
		if (state->dragMode == WM_DRAG_RESIZE && (ev->state & (Button1Mask | Button3Mask)) == 0)
		{
			finishDrag(state, ev->x_root, ev->y_root);
			return;
		}

		WmClient *c = wmClientFind(state, state->dragClient);
		if (!c)
		{
			wmInputCancelDrag(state);
			return;
		}
		int dx = ev->x_root - state->dragStartPtrX;
		int dy = ev->y_root - state->dragStartPtrY;

		if (state->dragMode == WM_DRAG_MOVE)
		{
			WmRect next = {
				state->dragStartRect.x + dx,
				state->dragStartRect.y + dy,
				state->dragStartRect.w,
				state->dragStartRect.h
			};
			wmClientSetRect(state, c, next, false);

			int monIdx = wmLayoutMonitorAtPoint(state->monitors, state->monitorCount, state->primaryMonitor, ev->x_root, ev->y_root);
			WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
			WmSnapZone zone = wmLayoutDetectHotSpot(&state->monitors[monIdx], work, ev->x_root, ev->y_root);
			if (zone != WM_SNAP_NONE)
			{
				if (zone != state->dragPreviewZone || monIdx != state->dragPreviewMon)
				{
					wmSnapPreviewShow(state, zone, monIdx, work, next);
				}
			}
			else if (state->dragPreviewZone != WM_SNAP_NONE)
			{
				wmSnapPreviewHide(state, false);
			}
		}
		else if (state->dragMode == WM_DRAG_RESIZE)
		{
			int left = 0;
			int right = 0;
			int top = 0;
			int bottom = 0;
			wmFrameExtents(c, &left, &right, &top, &bottom);
			int minFW = (c->minW > 140 ? c->minW : 140) + left + right;
			int minFH = (c->minH > 90 ? c->minH : 90) + top + bottom;
			WmRect next = wmLayoutResizeFromEdge(state->dragStartRect, state->dragEdge, dx, dy, minFW, minFH);
			if (state->dragEdge == WM_HIT_EDGE_TOP || state->dragEdge == WM_HIT_EDGE_TOPLEFT || state->dragEdge == WM_HIT_EDGE_TOPRIGHT)
			{
				int monIdx = wmLayoutMonitorAtPoint(state->monitors, state->monitorCount, state->primaryMonitor, next.x + next.w / 2, next.y + next.h / 2);
				WmRect work = wmEwmhWorkAreaForMonitor(state, monIdx);
				next = wmLayoutClampTopStrut(next, state->monitors, state->monitorCount, monIdx, work, true, minFH);
			}

			if (state->hasSync && c->supportsSync && c->syncCounter != None)
			{
				if (state->syncPending)
				{
					double now = veilAnimNowSec();
					if (now - state->syncSentSec < WM_SYNC_TIMEOUT_SEC)
					{
						state->pendingResizeRect = next;
						state->hasPendingResize = true;
						return;
					}
					state->syncPending = false;
				}
				wmInputCommitResizeRect(state, c, next);
			}
			else
			{
				double now = veilAnimNowSec();
				if (state->lastResizeTickSec > 0.0 && (now - state->lastResizeTickSec) < WM_RESIZE_PACE_SEC)
				{
					return;
				}
				state->lastResizeTickSec = now;
				wmClientSetRect(state, c, next, true);
			}
		}
		return;
	}

	XAllowEvents(state->display, AsyncPointer, ev->time);

	WmClient *byFrame = wmClientFindByFrame(state, ev->window);
	if (!byFrame)
	{
		return;
	}
	WmFrameHit hit = wmFrameHitTest(byFrame, ev->x, ev->y);
	wmFrameApplyCursor(state, byFrame, hit);
	bool ribbonHoverChanged = false;
	if (byFrame->hasRibbon)
	{
		double rightReserve = 3.0 * 34.0 + 4.0;
		ribbonHoverChanged = veilUiRibbonUpdateStripHover(
			&byFrame->ribbon,
			(double)byFrame->w,
			(double)wmFrameTitleHeight(byFrame),
			rightReserve,
			(double)ev->x,
			(double)ev->y
		);
	}
	if (hit != byFrame->hoveredHit || ribbonHoverChanged)
	{
		byFrame->hoveredHit = hit;
		wmFrameRender(state, byFrame);
	}
}

void wmInputHandleLeaveNotify(WmState *state, const XCrossingEvent *ev)
{
	XAllowEvents(state->display, AsyncPointer, ev->time);

	WmClient *byFrame = wmClientFindByFrame(state, ev->window);
	if (!byFrame || state->dragMode != WM_DRAG_NONE)
	{
		return;
	}
	bool ribbonCleared = false;
	if (byFrame->hasRibbon && byFrame->ribbon.hoveredKind != VEIL_RIBBON_HIT_NONE)
	{
		byFrame->ribbon.hoveredKind = VEIL_RIBBON_HIT_NONE;
		byFrame->ribbon.hoveredIndex = -1;
		ribbonCleared = true;
	}
	if (byFrame->hoveredHit != WM_HIT_NONE || ribbonCleared)
	{
		byFrame->hoveredHit = WM_HIT_NONE;
		wmFrameRender(state, byFrame);
	}
}
