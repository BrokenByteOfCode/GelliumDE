#include "components/notify/veilNotify.h"
#include "state/veilState.h"
#include "renderer/veilRenderer.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#include <string.h>
#include <strings.h>

#define NOTIF_W 340
#define NOTIF_CARD_H 82
#define NOTIF_GAP 10
#define NOTIF_MAX_H 460

static Window gNotifyWin = None;
static VeilRenderTarget *gNotifyTarget = NULL;
static bool gMapped = false;
static int gLastX = -1;
static int gLastY = -1;
static int gLastH = -1;

void veilNotifyInit(VeilState *state)
{
	(void)state;
	gNotifyWin = None;
	gNotifyTarget = NULL;
	gMapped = false;
	gLastX = -1;
	gLastY = -1;
	gLastH = -1;
}

static void ensureNotifyWindow(VeilState *state)
{
	int monIdx = state->primaryMonitorIndex;
	if (monIdx < 0 || monIdx >= state->monitorCount)
	{
		monIdx = 0;
	}

	const VeilMonitor *mon = &state->monitors[monIdx];
	int x = mon->x + mon->width - NOTIF_W - 14;
	int y = mon->y + state->config.barHeight + 12;
	if (state->config.notifyPosition == VEIL_NOTIFY_TOP_LEFT)
	{
		x = mon->x + 14;
		y = mon->y + state->config.barHeight + 12;
	}
	else if (state->config.notifyPosition == VEIL_NOTIFY_BOTTOM_RIGHT)
	{
		x = mon->x + mon->width - NOTIF_W - 14;
		y = mon->y + mon->height - NOTIF_MAX_H - 14;
	}
	else if (state->config.notifyPosition == VEIL_NOTIFY_BOTTOM_LEFT)
	{
		x = mon->x + 14;
		y = mon->y + mon->height - NOTIF_MAX_H - 14;
	}

	if (gNotifyWin == None)
	{
		long mask = ExposureMask | ButtonPressMask;
		gNotifyWin = veilX11CreateArgbWindow(
			state,
			x,
			y,
			NOTIF_W,
			NOTIF_MAX_H,
			true,
			VEIL_WINTYPE_NOTIFICATION,
			"veilNotify",
			"Gellium Notifications",
			mask
		);
		if (state->renderer != NULL)
		{
			gNotifyTarget = veilRenderTargetCreate(state->renderer, gNotifyWin, state->argbVisual, 32, NOTIF_W, NOTIF_MAX_H);
		}
		gLastH = NOTIF_MAX_H;
	}
	else if (x != gLastX || y != gLastY)
	{
		XMoveWindow(state->display, gNotifyWin, x, y);
	}

	gLastX = x;
	gLastY = y;
}

bool veilNotifyUpdate(VeilState *state, double dt)
{
	if (state->notificationCount == 0)
	{
		if (gMapped && gNotifyWin != None)
		{
			XUnmapWindow(state->display, gNotifyWin);
			gMapped = false;
			XFlush(state->display);
		}

		return false;
	}

	bool animating = false;
	double now = veilAnimNowSec();
	double rate = state->config.reducedMotion ? 100.0 : 5.5;

	int writeIdx = 0;
	for (int i = 0; i < state->notificationCount; i++)
	{
		VeilNotification n = state->notifications[i];
		if (!n.closing && now >= n.expiresAt)
		{
			n.closing = true;
		}

		if (n.closing)
		{
			if (state->config.reducedMotion)
			{
				state->needsRedraw = true;
				continue;
			}

			n.progress -= dt * rate;
			if (n.progress <= 0.0)
			{
				state->needsRedraw = true;
				continue;
			}

			animating = true;
		}
		else if (n.progress < 1.0)
		{
			if (state->config.reducedMotion)
			{
				n.progress = 1.0;
			}
			else
			{
				n.progress += dt * rate;
				if (n.progress >= 1.0)
				{
					n.progress = 1.0;
				}
				else
				{
					animating = true;
				}
			}
		}

		state->notifications[writeIdx++] = n;
	}

	state->notificationCount = writeIdx;
	if (state->notificationCount == 0 && gMapped && gNotifyWin != None)
	{
		XUnmapWindow(state->display, gNotifyWin);
		gMapped = false;
		XFlush(state->display);
	}

	return animating;
}

void veilNotifyRender(VeilState *state)
{
	if (state->notificationCount == 0)
	{
		return;
	}

	ensureNotifyWindow(state);

	int totalH = state->notificationCount * (NOTIF_CARD_H + NOTIF_GAP);
	if (totalH > NOTIF_MAX_H)
	{
		totalH = NOTIF_MAX_H;
	}

	if (totalH != gLastH)
	{
		XResizeWindow(state->display, gNotifyWin, NOTIF_W, (unsigned int)totalH);
		if (gNotifyTarget != NULL)
		{
			veilRenderTargetResize(gNotifyTarget, NOTIF_W, totalH);
		}
		gLastH = totalH;
	}

	if (!gMapped)
	{
		XMapRaised(state->display, gNotifyWin);
		gMapped = true;
	}

	if (gNotifyTarget == NULL)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(gNotifyTarget);
	if (c == NULL)
	{
		return;
	}

	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });

	const VeilTokens *t = &state->tokens;

	for (int i = 0; i < state->notificationCount; i++)
	{
		const VeilNotification *n = &state->notifications[i];
		double eased = veilEaseOutCubic(n->progress);
		double offsetX = state->config.reducedMotion ? 0.0 : (1.0 - eased) * 40.0;
		double y = (double)i * (double)(NOTIF_CARD_H + NOTIF_GAP);

		if (y + NOTIF_CARD_H > NOTIF_MAX_H)
		{
			break;
		}

		veilCanvasSetAlpha(c, eased);
		veilDrawGlassPanel(c, t, offsetX + 1.0, y + 1.0, NOTIF_W - 2.0, NOTIF_CARD_H - 2.0, t->radiusMedium, t->panelSurface);
		veilCanvasFillCircle(c, offsetX + 19.0, y + 18.0, 3.2, t->accent);
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.0, true, t->textSecondary, offsetX + 27.0, y + 22.0, NOTIF_W - 63.0, n->appName);
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 13.5, true, t->textPrimary, offsetX + 16.0, y + 43.0, NOTIF_W - 36.0, n->summary);
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, false, t->textSecondary, offsetX + 16.0, y + 63.0, NOTIF_W - 36.0, n->body);
		veilDrawIcon(c, VEIL_ICON_CLOSE, offsetX + NOTIF_W - 20.0, y + 18.0, 10.0, t->textSecondary);
	}

	veilCanvasSetAlpha(c, 1.0);
	veilRenderTargetEnd(gNotifyTarget, c);
}

bool veilNotifyHandleEvent(VeilState *state, const XEvent *ev)
{
	if (!gMapped || gNotifyWin == None || ev->xany.window != gNotifyWin)
	{
		return false;
	}

	if (ev->type == Expose && ev->xexpose.count == 0)
	{
		veilNotifyRender(state);
		return true;
	}

	if (ev->type == ButtonPress)
	{
		int idx = ev->xbutton.y / (NOTIF_CARD_H + NOTIF_GAP);
		if (idx >= 0 && idx < state->notificationCount)
		{
			bool closeBtn = (ev->xbutton.x >= NOTIF_W - 36);
			if (!closeBtn && state->notifications[idx].appName[0] != '\0')
			{
				for (int c = 0; c < state->clientCount; c++)
				{
					if (strcasecmp(state->clients[c].wmClass, state->notifications[idx].appName) == 0 ||
						strcasecmp(state->clients[c].title, state->notifications[idx].appName) == 0)
					{
						veilX11ActivateWindow(state, state->clients[c].xid);
						break;
					}
				}
			}
			state->notifications[idx].closing = true;
			state->needsRedraw = true;
		}

		return true;
	}

	return true;
}

void veilNotifyDestroy(VeilState *state)
{
	if (gNotifyTarget != NULL)
	{
		veilRenderTargetDestroy(gNotifyTarget);
		gNotifyTarget = NULL;
	}

	if (gNotifyWin != None && state->display != NULL)
	{
		XDestroyWindow(state->display, gNotifyWin);
		gNotifyWin = None;
	}

	gMapped = false;
	gLastH = -1;
}
