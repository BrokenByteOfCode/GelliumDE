#include "components/bar/veilBarInternal.h"
#include "state/veilState.h"
#include "components/boot/veilBoot.h"
#include "components/osd/veilOsd.h"
#include "ipc/veilIpcCommands.h"
#include "renderer/veilRenderer.h"
#include "services/system/veilSystem.h"
#include "services/tray/veilTray.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"

#include <X11/Xatom.h>
#include <math.h>
#include <string.h>

static BarInstance gBars[VEIL_MAX_MONITORS];
static int gBarCount = 0;
static int gLastActiveMon = -1;
static VeilBarCallbacks gBarCallbacks;

static void destroyBarInstance(VeilState *state, BarInstance *bar)
{
	if (bar->target != NULL)
	{
		veilRenderTargetDestroy(bar->target);
		bar->target = NULL;
	}

	if (bar->win != None && state->display != NULL)
	{
		XDestroyWindow(state->display, bar->win);
		bar->win = None;
	}
}

void veilBarInit(VeilState *state, VeilBarCallbacks callbacks)
{
	(void)state;
	gBarCallbacks = callbacks;
	memset(gBars, 0, sizeof(gBars));
	gBarCount = 0;
}

void veilBarDestroy(VeilState *state)
{
	for (int i = 0; i < gBarCount; i++)
	{
		destroyBarInstance(state, &gBars[i]);
	}

	gBarCount = 0;
}

static bool shouldShowOnMonitor(const VeilState *state, int monitorIndex)
{
	if (state->config.barPlacement == VEIL_BAR_ALL_MONITORS)
	{
		return true;
	}

	if (state->config.barPlacement == VEIL_BAR_PRIMARY_ONLY)
	{
		return monitorIndex == state->primaryMonitorIndex;
	}

	return monitorIndex == state->activeMonitorIndex;
}

static double computeBarDockTarget(const VeilState *state, int monitorIndex, int barWidth, int barHeight)
{
	if (state == NULL || monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		return 0.0;
	}
	if (barWidth < 600)
	{
		return 1.0;
	}
	const VeilMonitor *mon = &state->monitors[monitorIndex];
	if (veilIpcIsLocatorOpen((VeilState *)state) && veilIpcLocatorMonitor((VeilState *)state) == monitorIndex)
	{
		return 1.0;
	}
	double s = (state->uiScale > 0.1) ? state->uiScale : 1.0;
	double dockBottom = (double)mon->y + (double)barHeight * s;
	double reactBand = ((double)BAR_FLOAT_MARGIN_Y + 52.0) * s;
	double best = 0.0;

	for (int i = 0; i < state->clientCount; i++)
	{
		const VeilClientWindow *c = &state->clients[i];
		if (!c->viewable || c->minimized)
		{
			continue;
		}
		if (c->x + c->width <= mon->x + 4 || c->x >= mon->x + mon->width - 4)
		{
			continue;
		}
		int winTopPx = c->y - c->frameTop;
		if (c->y + c->height <= mon->y || winTopPx >= mon->y + mon->height)
		{
			continue;
		}
		if (c->fullscreen || c->maximized || c->snapped)
		{
			return 1.0;
		}
		double dist = (double)winTopPx - dockBottom;
		if (dist <= 0.0)
		{
			return 1.0;
		}
		if (dist < reactBand)
		{
			double u = 1.0 - dist / reactBand;
			double ratio = u * u * (3.0 - 2.0 * u);
			if (ratio > best)
			{
				best = ratio;
			}
		}
	}
	return best;
}

void veilBarRebuild(VeilState *state)
{
	veilBarDestroy(state);

	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	int h = state->config.barHeight;
	int winH = h + BAR_FLOAT_MARGIN_Y;
	int physH = (int)((double)h * s + 0.5);
	int physWinH = (int)((double)winH * s + 0.5);
	for (int i = 0; i < state->monitorCount; i++)
	{
		if (!shouldShowOnMonitor(state, i))
		{
			continue;
		}

		const VeilMonitor *mon = &state->monitors[i];
		BarInstance *bar = &gBars[gBarCount];
		memset(bar, 0, sizeof(*bar));
		bar->monitorIndex = i;
		bar->targetX = mon->x;
		bar->targetY = mon->y;
		bar->width = (int)((double)mon->width / s + 0.5);
		bar->height = h;
		bar->hoveredHit = -1;
		bar->revealElapsed = 0.65;
		bar->revealing = false;
		bar->lastMoveY = mon->y;
		bar->lastOpacityCard = 0xFFFFFFFFUL;
		double initDock = computeBarDockTarget(state, i, bar->width, bar->height);
		veilSpringInit(&bar->dockSpring, initDock, 260.0, 18.0);

		long mask = ExposureMask | ButtonPressMask | PointerMotionMask | LeaveWindowMask | StructureNotifyMask;
		bar->win = veilX11CreateArgbWindow(
			state,
			mon->x,
			mon->y,
			mon->width,
			physWinH,
			false,
			VEIL_WINTYPE_DOCK,
			"veilBar",
			"Gellium Bar",
			mask
		);

		veilX11SetStrutTop(state, bar->win, mon, physH);
		XMapWindow(state->display, bar->win);
		XMoveResizeWindow(state->display, bar->win, mon->x, mon->y, (unsigned int)mon->width, (unsigned int)physWinH);

		if (state->renderer != NULL)
		{
			bar->target = veilRenderTargetCreate(state->renderer, bar->win, state->argbVisual, 32, mon->width, physWinH);
		}
		gBarCount++;
	}

	gLastActiveMon = state->activeMonitorIndex;
	Window trayHost = None;
	int trayHostWidth = 0;
	for (int i = 0; i < gBarCount; i++)
	{
		if (gBars[i].monitorIndex == state->primaryMonitorIndex)
		{
			trayHost = gBars[i].win;
			trayHostWidth = (int)((double)gBars[i].width * s + 0.5);
			break;
		}
	}

	if (trayHost == None && gBarCount > 0)
	{
		trayHost = gBars[0].win;
		trayHostWidth = (int)((double)gBars[0].width * s + 0.5);
	}

	if (trayHost != None)
	{
		veilTrayAttachToBar(state, trayHost, trayHostWidth - (int)(196.0 * s + 0.5), physH);
	}

	XSync(state->display, False);
}

void veilBarResizeOrUpdate(VeilState *state)
{
	if (state == NULL || state->display == NULL)
	{
		return;
	}

	int expectedCount = 0;
	for (int i = 0; i < state->monitorCount; i++)
	{
		if (shouldShowOnMonitor(state, i))
		{
			expectedCount++;
		}
	}

	if (expectedCount != gBarCount || gBarCount == 0)
	{
		veilBarRebuild(state);
		return;
	}

	double s = (state->uiScale > 0.1) ? state->uiScale : 1.0;
	int h = state->config.barHeight;
	int winH = h + BAR_FLOAT_MARGIN_Y;
	int physH = (int)((double)h * s + 0.5);
	int physWinH = (int)((double)winH * s + 0.5);

	for (int i = 0; i < gBarCount; i++)
	{
		BarInstance *bar = &gBars[i];
		if (bar->monitorIndex < 0 || bar->monitorIndex >= state->monitorCount || bar->win == None)
		{
			veilBarRebuild(state);
			return;
		}
		const VeilMonitor *mon = &state->monitors[bar->monitorIndex];
		bar->targetX = mon->x;
		bar->targetY = mon->y;
		bar->width = (int)((double)mon->width / s + 0.5);
		bar->height = h;
		bar->hasBlurProp = false;
		XMoveResizeWindow(state->display, bar->win, mon->x, mon->y, (unsigned int)mon->width, (unsigned int)physWinH);
		if (bar->target != NULL)
		{
			veilRenderTargetResize(bar->target, mon->width, physWinH);
		}
		else if (state->renderer != NULL)
		{
			bar->target = veilRenderTargetCreate(state->renderer, bar->win, state->argbVisual, 32, mon->width, physWinH);
		}
		veilX11SetStrutTop(state, bar->win, mon, physH);
		veilBarRenderInstance(state, bar, gBarCount);
	}
	XFlush(state->display);
}

static void setBarWindowOpacity(Display *dpy, BarInstance *bar, double opacity)
{
	if (dpy == NULL || bar->win == None)
	{
		return;
	}

	double clamped = veilClamp(opacity, 0.0, 1.0);
	unsigned long card = (unsigned long)(clamped * (double)0xFFFFFFFFUL + 0.5);
	if (card == bar->lastOpacityCard)
	{
		return;
	}
	bar->lastOpacityCard = card;

	Atom atom = XInternAtom(dpy, "_NET_WM_WINDOW_OPACITY", False);
	XChangeProperty(dpy, bar->win, atom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&card, 1);
}

static void applyBarRevealPose(Display *dpy, BarInstance *bar, double progress)
{
	double v = veilClamp(progress, 0.0, 1.0);
	int y = bar->targetY - (int)llround((1.0 - v) * (double)(bar->height + BAR_FLOAT_MARGIN_Y));
	if (y != bar->lastMoveY && bar->win != None && dpy != NULL)
	{
		bar->lastMoveY = y;
		XMoveWindow(dpy, bar->win, bar->targetX, y);
	}
	setBarWindowOpacity(dpy, bar, veilClamp(v * 2.2, 0.0, 1.0));
}

#define BAR_ENTRANCE_SEC 0.65

static double easeOutQuart(double t)
{
	double inv = 1.0 - veilClamp(t, 0.0, 1.0);
	return 1.0 - inv * inv * inv * inv;
}

void veilBarHideForBoot(VeilState *state)
{
	if (state == NULL || state->display == NULL)
	{
		return;
	}

	veilBootLog("barHideForBoot: count=%d reducedMotion=%d", gBarCount, state->config.reducedMotion ? 1 : 0);
	for (int i = 0; i < gBarCount; i++)
	{
		BarInstance *bar = &gBars[i];
		bar->revealElapsed = 0.0;
		bar->revealing = false;
		if (!state->config.reducedMotion)
		{
			applyBarRevealPose(state->display, bar, 0.0);
		}
	}
	XFlush(state->display);
}

void veilBarPlayEntrance(VeilState *state)
{
	if (state == NULL || state->display == NULL)
	{
		return;
	}

	veilBootLog("barPlayEntrance: count=%d reducedMotion=%d", gBarCount, state->config.reducedMotion ? 1 : 0);
	for (int i = 0; i < gBarCount; i++)
	{
		BarInstance *bar = &gBars[i];
		if (state->config.reducedMotion)
		{
			bar->revealElapsed = BAR_ENTRANCE_SEC;
			bar->revealing = false;
			applyBarRevealPose(state->display, bar, 1.0);
		}
		else
		{
			bar->revealElapsed = 0.0;
			bar->revealing = true;
			applyBarRevealPose(state->display, bar, 0.0);
		}
	}
	XFlush(state->display);
}

bool veilBarUpdate(VeilState *state, double dt)
{
	if (state == NULL || state->display == NULL)
	{
		return false;
	}

	bool animating = false;
	bool needFlush = false;
	for (int i = 0; i < gBarCount; i++)
	{
		BarInstance *bar = &gBars[i];
		bar->dockSpring.target = computeBarDockTarget(state, bar->monitorIndex, bar->width, bar->height);
		if (veilSpringStep(&bar->dockSpring, dt, state->config.reducedMotion))
		{
			veilBarRenderInstance(state, bar, gBarCount);
			animating = true;
			needFlush = true;
		}

		if (!bar->revealing)
		{
			continue;
		}

		if (state->config.reducedMotion)
		{
			bar->revealElapsed = BAR_ENTRANCE_SEC;
			bar->revealing = false;
			applyBarRevealPose(state->display, bar, 1.0);
			needFlush = true;
			continue;
		}

		bar->revealElapsed += dt;
		double t = veilClamp(bar->revealElapsed / BAR_ENTRANCE_SEC, 0.0, 1.0);
		double progress = easeOutQuart(t);
		applyBarRevealPose(state->display, bar, progress);
		if (i == 0 && (bar->revealElapsed <= dt + 1e-6 || t >= 1.0))
		{
			veilBootLog("barUpdate: i=0 dt=%.4f elapsed=%.4f t=%.3f progress=%.3f y=%d", dt, bar->revealElapsed, t, progress, bar->lastMoveY);
		}
		if (t < 1.0)
		{
			animating = true;
		}
		else
		{
			bar->revealing = false;
			applyBarRevealPose(state->display, bar, 1.0);
		}
		needFlush = true;
	}

	if (needFlush)
	{
		XFlush(state->display);
	}
	return animating;
}

void veilBarRenderAll(VeilState *state)
{
	for (int i = 0; i < gBarCount; i++)
	{
		veilBarRenderInstance(state, &gBars[i], gBarCount);
	}

	XFlush(state->display);
}

void veilBarCheckActiveMonitor(VeilState *state)
{
	if (state->config.barPlacement == VEIL_BAR_ACTIVE_ONLY && state->activeMonitorIndex != gLastActiveMon)
	{
		veilBarRebuild(state);
		veilBarRenderAll(state);
	}
}

static int findBarByWindow(Window win)
{
	for (int i = 0; i < gBarCount; i++)
	{
		if (gBars[i].win == win)
		{
			return i;
		}
	}

	return -1;
}

static int findHitAt(const BarInstance *bar, double px, double py)
{
	for (int i = 0; i < bar->hitCount; i++)
	{
		const BarHitBox *hb = &bar->hits[i];
		if (px >= hb->x && px <= hb->x + hb->w && py >= hb->y && py <= hb->y + hb->h)
		{
			return i;
		}
	}

	return -1;
}

bool veilBarHandleEvent(VeilState *state, const XEvent *ev)
{
	int barIdx = findBarByWindow(ev->xany.window);
	if (barIdx < 0)
	{
		return false;
	}

	BarInstance *bar = &gBars[barIdx];

	if (ev->type == ConfigureNotify)
	{
		if (ev->xconfigure.x != bar->targetX || ev->xconfigure.y != bar->targetY)
		{
			XMoveWindow(state->display, bar->win, bar->targetX, bar->targetY);
		}

		return true;
	}

	if (ev->type == Expose && ev->xexpose.count == 0)
	{
		veilBarRenderInstance(state, bar, gBarCount);
		return true;
	}

	if (ev->type == MotionNotify)
	{
		double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
		int hit = findHitAt(bar, (double)ev->xmotion.x / s, (double)ev->xmotion.y / s);
		if (hit != bar->hoveredHit)
		{
			bar->hoveredHit = hit;
			veilX11SetWindowCursor(state, bar->win, hit >= 0 ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT);
			veilBarRenderInstance(state, bar, gBarCount);
			XFlush(state->display);
		}

		return true;
	}

	if (ev->type == LeaveNotify)
	{
		if (bar->hoveredHit != -1)
		{
			bar->hoveredHit = -1;
			veilX11SetWindowCursor(state, bar->win, VEIL_CURSOR_DEFAULT);
			veilBarRenderInstance(state, bar, gBarCount);
			XFlush(state->display);
		}

		return true;
	}

	if (ev->type == ButtonPress)
	{
		double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
		int hitIdx = findHitAt(bar, (double)ev->xbutton.x / s, (double)ev->xbutton.y / s);
		if (hitIdx < 0)
		{
			return true;
		}

		const BarHitBox *hb = &bar->hits[hitIdx];
		unsigned int btn = ev->xbutton.button;

		if (hb->kind == BAR_HIT_VOLUME)
		{
			if (btn == Button1)
			{
				veilOsdToggleOnMonitor(state, bar->monitorIndex);
			}
			else if (btn == Button2)
			{
				veilSystemToggleMute(state);
				veilOsdShowVolumeOnMonitor(state, bar->monitorIndex);
			}
			else if (btn == Button4)
			{
				veilSystemAdjustVolume(state, 5);
				veilOsdShowVolumeOnMonitor(state, bar->monitorIndex);
			}
			else if (btn == Button5)
			{
				veilSystemAdjustVolume(state, -5);
				veilOsdShowVolumeOnMonitor(state, bar->monitorIndex);
			}
		}
		else if (btn == Button1)
		{
			if (hb->kind == BAR_HIT_LOGO && gBarCallbacks.onToggleControl != NULL)
			{
				gBarCallbacks.onToggleControl(state, bar->monitorIndex);
			}
			else if (hb->kind == BAR_HIT_SEARCH)
			{
				if (bar->width < 600 && gBarCallbacks.onToggleLocator != NULL)
				{
					gBarCallbacks.onToggleLocator(state, bar->monitorIndex);
				}
				else if (gBarCallbacks.onToggleLauncher != NULL)
				{
					gBarCallbacks.onToggleLauncher(state, bar->monitorIndex);
				}
			}
			else if (hb->kind == BAR_HIT_KEYBOARD)
			{
				veilSystemCycleKeyboardLayout(state);
				state->needsRedraw = true;
			}
			else if ((hb->kind == BAR_HIT_NETWORK || hb->kind == BAR_HIT_CONTROL || hb->kind == BAR_HIT_NOTIFY) && gBarCallbacks.onToggleControl != NULL)
			{
				gBarCallbacks.onToggleControl(state, bar->monitorIndex);
			}
			else if (hb->kind == BAR_HIT_APP && hb->windowId != None)
			{
				if (bar->width < 600 && hb->windowId == state->activeWindow)
				{
					veilX11MinimizeWindow(state, hb->windowId);
				}
				else
				{
					veilX11ActivateWindow(state, hb->windowId);
				}
			}
		}
		else if ((btn == Button2 || btn == Button3) && hb->kind == BAR_HIT_APP && hb->windowId != None)
		{
			veilX11CloseWindow(state, hb->windowId);
		}

		return true;
	}

	return true;
}
