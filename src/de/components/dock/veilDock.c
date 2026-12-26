#include "components/dock/veilDockInternal.h"
#include "state/veilState.h"
#include "components/dock/veilDockMenu.h"
#include "components/boot/veilBoot.h"
#include "ipc/veilIpcCommands.h"
#include "services/apps/veilApps.h"
#include "services/x11/veilX11.h"

#include <X11/keysym.h>
#include <math.h>
#include <string.h>

DockInstance gDocks[VEIL_MAX_MONITORS];
int gDockCount = 0;
static int gFollowMonitor = -1;
static int gPendingFollowMonitor = -1;
static double gPendingFollowSince = 0.0;
static bool gDockDirty = false;
static bool gDockBootHidden = false;
static bool gDockEntranceActive = false;
static double gDockEntranceElapsed = 0.0;

static void destroyDockInstance(VeilState *state, DockInstance *dock)
{
	if (dock->target != NULL)
	{
		veilRenderTargetDestroy(dock->target);
		dock->target = NULL;
	}

	if (dock->win != None && state->display != NULL)
	{
		XDestroyWindow(state->display, dock->win);
		dock->win = None;
	}
}

void veilDockInit(VeilState *state)
{
	(void)state;
	memset(gDocks, 0, sizeof(gDocks));
	gDockCount = 0;
	gFollowMonitor = -1;
}

void veilDockDestroy(VeilState *state)
{
	veilDockMenuDestroy(state);
	for (int i = 0; i < gDockCount; i++)
	{
		destroyDockInstance(state, &gDocks[i]);
	}

	gDockCount = 0;
}

void veilDockHideForBoot(VeilState *state)
{
	(void)state;
	gDockBootHidden = true;
	gDockEntranceActive = false;
	gDockEntranceElapsed = 0.0;
	veilBootLog("dockHideForBoot: count=%d", gDockCount);
	for (int i = 0; i < gDockCount; i++)
	{
		gDocks[i].hideSpring.value = 1.0;
		gDocks[i].hideSpring.target = 1.0;
		gDocks[i].hideSpring.velocity = 0.0;
		gDocks[i].formSpring.value = 0.0;
		gDocks[i].formSpring.target = 0.0;
		gDocks[i].formSpring.velocity = 0.0;
	}
	gDockDirty = true;
}

void veilDockPlayEntrance(VeilState *state)
{
	gDockBootHidden = false;
	veilBootLog(
		"dockPlayEntrance: count=%d reducedMotion=%d vis=%d",
		gDockCount,
		(state != NULL && state->config.reducedMotion) ? 1 : 0,
		state != NULL ? (int)state->config.dockVisibility : -1
	);
	if (state != NULL && state->config.reducedMotion)
	{
		gDockEntranceActive = false;
		gDockEntranceElapsed = 0.90;
		for (int i = 0; i < gDockCount; i++)
		{
			gDocks[i].hideSpring.value = 0.0;
			gDocks[i].hideSpring.velocity = 0.0;
			gDocks[i].formSpring.value = 1.0;
			gDocks[i].formSpring.target = 1.0;
			gDocks[i].formSpring.velocity = 0.0;
		}
	}
	else
	{
		gDockEntranceActive = true;
		gDockEntranceElapsed = 0.0;
		for (int i = 0; i < gDockCount; i++)
		{
			gDocks[i].hideSpring.value = 1.0;
			gDocks[i].hideSpring.velocity = 0.0;
			gDocks[i].formSpring.value = 0.0;
			gDocks[i].formSpring.target = 1.0;
			gDocks[i].formSpring.velocity = 0.0;
		}
	}
	gDockDirty = true;
}

static bool shouldShowDockOnMonitor(const VeilState *state, int monitorIndex)
{
	if (state->config.dockPlacement == VEIL_DOCK_ALL_MONITORS)
	{
		return true;
	}

	if (state->config.dockPlacement == VEIL_DOCK_PRIMARY_ONLY)
	{
		return monitorIndex == state->primaryMonitorIndex;
	}

	int target = state->cursorMonitorIndex >= 0 && state->cursorMonitorIndex < state->monitorCount
		? state->cursorMonitorIndex
		: state->primaryMonitorIndex;
	return monitorIndex == target;
}

void veilDockResizeOrUpdate(VeilState *state)
{
	if (state == NULL || state->display == NULL)
	{
		return;
	}

	int expectedCount = 0;
	for (int i = 0; i < state->monitorCount; i++)
	{
		if (shouldShowDockOnMonitor(state, i))
		{
			expectedCount++;
		}
	}

	if (expectedCount != gDockCount || gDockCount == 0)
	{
		veilDockRebuild(state);
		return;
	}

	int maxIcon = (int)((double)state->config.dockIconSize * state->config.dockMagnifyScale) + 6;
	int winH = maxIcon + 64;
	int reserved = state->config.dockIconSize + 24;

	for (int d = 0; d < gDockCount; d++)
	{
		DockInstance *dock = &gDocks[d];
		if (dock->monitorIndex < 0 || dock->monitorIndex >= state->monitorCount || dock->win == None)
		{
			veilDockRebuild(state);
			return;
		}
		const VeilMonitor *mon = &state->monitors[dock->monitorIndex];
		int newY = mon->y + mon->height - winH;
		if (dock->winH != winH || dock->winW != mon->width || dock->winX != mon->x || dock->winY != newY)
		{
			dock->winX = mon->x;
			dock->winY = newY;
			dock->winW = mon->width;
			dock->winH = winH;
			XMoveResizeWindow(state->display, dock->win, dock->winX, dock->winY, (unsigned int)dock->winW, (unsigned int)dock->winH);
			if (dock->target != NULL)
			{
				veilRenderTargetDestroy(dock->target);
				dock->target = NULL;
			}
			if (state->renderer != NULL)
			{
				dock->target = veilRenderTargetCreate(state->renderer, dock->win, state->argbVisual, 32, dock->winW, dock->winH);
			}
		}

		if (state->config.dockVisibility == VEIL_DOCK_VIS_ALWAYS && mon->width >= 600)
		{
			veilX11SetStrutBottom(state, dock->win, mon, reserved);
		}
		else
		{
			veilX11ClearStrut(state, dock->win);
		}
		veilDockRenderInstance(state, dock);
	}
	XFlush(state->display);
}

void veilDockRebuild(VeilState *state)
{
	veilDockDestroy(state);

	int maxIcon = (int)((double)state->config.dockIconSize * state->config.dockMagnifyScale) + 6;
	int winH = maxIcon + 64;
	int reserved = state->config.dockIconSize + 24;

	for (int i = 0; i < state->monitorCount; i++)
	{
		if (!shouldShowDockOnMonitor(state, i))
		{
			continue;
		}

		const VeilMonitor *mon = &state->monitors[i];
		DockInstance *dock = &gDocks[gDockCount];
		memset(dock, 0, sizeof(*dock));
		dock->monitorIndex = i;
		dock->winW = mon->width;
		dock->winH = winH;
		dock->winX = mon->x;
		dock->winY = mon->y + mon->height - winH;
		dock->hoveredIndex = -1;
		dock->dragIndex = -1;
		dock->dragTargetIndex = -1;
		dock->dragActive = false;
		veilDockItemsBuildForMonitor(state, dock->monitorIndex, dock->items, &dock->itemCount);
		double initialHide = state->config.dockVisibility == VEIL_DOCK_VIS_AUTOHIDE ? 1.0 : 0.0;
		veilSpringInit(&dock->hideSpring, initialHide, 95.0, 18.0);
		veilSpringInit(&dock->formSpring, 1.0, 75.0, 16.0);
		veilSpringInit(&dock->dropInviteSpring, 0.0, 320.0, 24.0);
		veilSpringInit(&dock->superHintSpring, 0.0, 380.0, 26.0);
		for (int k = 0; k < VEIL_DOCK_MAX_ITEMS; k++)
		{
			veilSpringInit(&dock->scaleSpring[k], 1.0, 260.0, 22.0);
			veilSpringInit(&dock->bounceSpring[k], 0.0, 320.0, 18.0);
			veilSpringInit(&dock->offsetXSpring[k], 0.0, 340.0, 26.0);
		}

		long mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | EnterWindowMask | LeaveWindowMask | StructureNotifyMask;
		dock->win = veilX11CreateArgbWindow(
			state,
			dock->winX,
			dock->winY,
			dock->winW,
			dock->winH,
			true,
			VEIL_WINTYPE_DOCK,
			"veilDock",
			"Gellium Dock",
			mask
		);

		if (state->config.dockVisibility == VEIL_DOCK_VIS_ALWAYS && mon->width >= 600)
		{
			veilX11SetStrutBottom(state, dock->win, mon, reserved);
		}
		else
		{
			veilX11ClearStrut(state, dock->win);
		}

		XMapWindow(state->display, dock->win);
		XMoveResizeWindow(state->display, dock->win, dock->winX, dock->winY, (unsigned int)dock->winW, (unsigned int)dock->winH);

		if (state->renderer != NULL)
		{
			dock->target = veilRenderTargetCreate(state->renderer, dock->win, state->argbVisual, 32, dock->winW, dock->winH);
		}
		gDockCount++;
	}

	veilDockMenuInit(state);
	gFollowMonitor = state->cursorMonitorIndex;
	gPendingFollowMonitor = -1;
	gPendingFollowSince = 0.0;
	XSync(state->display, False);
}

static void relocateFollowDockInPlace(VeilState *state, int targetMon)
{
	if (gDockCount != 1 || targetMon < 0 || targetMon >= state->monitorCount)
	{
		veilDockRebuild(state);
		return;
	}

	DockInstance *dock = &gDocks[0];
	const VeilMonitor *mon = &state->monitors[targetMon];
	int newW = mon->width;
	int newH = dock->winH;
	int newX = mon->x;
	int newY = mon->y + mon->height - newH;

	dock->monitorIndex = targetMon;
	dock->winX = newX;
	dock->winY = newY;
	dock->pointerInside = false;
	dock->hoveredIndex = -1;
	dock->lastShapeX = -1;
	dock->lastShapeY = -1;
	dock->lastShapeW = -1;
	dock->lastShapeH = -1;

	XMoveResizeWindow(state->display, dock->win, newX, newY, (unsigned int)newW, (unsigned int)newH);
	if (newW != dock->winW)
	{
		dock->winW = newW;
		if (dock->target != NULL)
		{
			veilRenderTargetResize(dock->target, newW, newH);
		}
	}

	if (state->config.dockVisibility == VEIL_DOCK_VIS_ALWAYS)
	{
		int reserved = state->config.dockIconSize + 24;
		veilX11SetStrutBottom(state, dock->win, mon, reserved);
	}
	else
	{
		veilX11ClearStrut(state, dock->win);
	}

	if (!state->config.reducedMotion)
	{
		dock->hideSpring.value = 0.55;
		dock->hideSpring.velocity = 0.0;
	}

	gFollowMonitor = targetMon;
	gPendingFollowMonitor = -1;
	state->needsRedraw = true;
	XFlush(state->display);
}

static double gSuperHoldElapsed = 0.0;
static bool gSuperUsedWithKey = false;
static bool gSuperHintsVisible = false;

static bool isKeyDownInMap(const char keymap[32], KeyCode kc)
{
	if (kc == 0)
	{
		return false;
	}
	return (keymap[kc >> 3] & (1 << (kc & 7))) != 0;
}

static void updateSuperHoldHints(VeilState *state, double dt)
{
	if (state == NULL || state->display == NULL || !state->config.dockSuperNumbers)
	{
		gSuperHoldElapsed = 0.0;
		gSuperUsedWithKey = false;
		gSuperHintsVisible = false;
		return;
	}

	char keymap[32];
	XQueryKeymap(state->display, keymap);
	KeyCode superL = XKeysymToKeycode(state->display, XK_Super_L);
	KeyCode superR = XKeysymToKeycode(state->display, XK_Super_R);
	KeyCode caps = XKeysymToKeycode(state->display, XK_Caps_Lock);
	KeyCode num = XKeysymToKeycode(state->display, XK_Num_Lock);

	bool superDown = isKeyDownInMap(keymap, superL) || isKeyDownInMap(keymap, superR);
	if (!superDown)
	{
		gSuperHoldElapsed = 0.0;
		gSuperUsedWithKey = false;
		gSuperHintsVisible = false;
		return;
	}

	for (int b = 0; b < 32; b++)
	{
		unsigned char byte = (unsigned char)keymap[b];
		if (byte == 0)
		{
			continue;
		}
		for (int bit = 0; bit < 8; bit++)
		{
			if ((byte & (1 << bit)) == 0)
			{
				continue;
			}
			KeyCode kc = (KeyCode)(b * 8 + bit);
			if (kc != superL && kc != superR && kc != caps && kc != num)
			{
				gSuperUsedWithKey = true;
				gSuperHintsVisible = false;
				return;
			}
		}
	}

	if (!gSuperUsedWithKey)
	{
		gSuperHoldElapsed += dt;
		if (gSuperHoldElapsed >= 0.35)
		{
			gSuperHintsVisible = true;
		}
	}
}

void veilDockSetExternalDropHover(VeilState *state, int monitorIndex, bool active)
{
	(void)state;
	for (int i = 0; i < gDockCount; i++)
	{
		if (!active || monitorIndex < 0 || gDocks[i].monitorIndex == monitorIndex)
		{
			gDocks[i].dropInviteActive = active;
		}
	}
}

bool veilDockActivateSlot(VeilState *state, int monitorIndex, int slotOneBased, bool forceNewWindow)
{
	if (state == NULL || gDockCount <= 0 || slotOneBased < 1 || slotOneBased > 10)
	{
		return false;
	}

	DockInstance *dock = &gDocks[0];
	for (int d = 0; d < gDockCount; d++)
	{
		if (gDocks[d].monitorIndex == monitorIndex)
		{
			dock = &gDocks[d];
			break;
		}
	}

	veilDockItemsBuildForMonitor(state, dock->monitorIndex, dock->items, &dock->itemCount);
	int slot = 0;
	for (int i = 0; i < dock->itemCount; i++)
	{
		VeilDockItem *it = &dock->items[i];
		if (it->isSeparator)
		{
			continue;
		}
		slot++;
		if (slot != slotOneBased)
		{
			continue;
		}

		if (forceNewWindow)
		{
			if (it->appIndex >= 0)
			{
				if (dock->winW >= 600)
				{
					dock->bounceSpring[i].velocity = 8.5;
				}
				veilAppsLaunch(&state->apps[it->appIndex]);
				state->needsRedraw = true;
				return true;
			}
			return false;
		}

		if (it->isRunning && it->windowId != None)
		{
			if (it->isActive)
			{
				veilX11MinimizeWindow(state, it->windowId);
			}
			else
			{
				veilX11ActivateWindow(state, it->windowId);
			}
			state->needsRedraw = true;
			return true;
		}
		if (it->appIndex >= 0)
		{
			if (dock->winW >= 600)
			{
				dock->bounceSpring[i].velocity = 8.5;
			}
			veilAppsLaunch(&state->apps[it->appIndex]);
			state->needsRedraw = true;
			return true;
		}
		return false;
	}
	return false;
}

static bool isMonitorFullscreen(const VeilState *state, int monitorIndex)
{
	if (state == NULL || monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		return false;
	}
	const VeilMonitor *mon = &state->monitors[monitorIndex];
	for (int i = 0; i < state->clientCount; i++)
	{
		const VeilClientWindow *c = &state->clients[i];
		if (!c->viewable || c->minimized)
		{
			continue;
		}
		int cx = c->x + c->width / 2;
		int cy = c->y + c->height / 2;
		if (cx < mon->x || cx >= mon->x + mon->width || cy < mon->y || cy >= mon->y + mon->height)
		{
			continue;
		}
		if (c->fullscreen)
		{
			return true;
		}
		if (c->xid == state->activeWindow &&
			c->x <= mon->x + 2 &&
			c->y <= mon->y + 2 &&
			c->x + c->width >= mon->x + mon->width - 2 &&
			c->y + c->height >= mon->y + mon->height - 2)
		{
			return true;
		}
	}
	return false;
}

bool veilDockUpdate(VeilState *state, double dt)
{
	if (state->config.dockPlacement == VEIL_DOCK_FOLLOW_CURSOR &&
		state->cursorMonitorIndex >= 0 &&
		state->cursorMonitorIndex < state->monitorCount)
	{
		if (state->cursorMonitorIndex != gFollowMonitor)
		{
			const VeilMonitor *cand = &state->monitors[state->cursorMonitorIndex];
			bool pastMargin = state->pointerX >= cand->x + 20 &&
				state->pointerX < cand->x + cand->width - 20 &&
				state->pointerY >= cand->y + 12 &&
				state->pointerY < cand->y + cand->height;

			if (gPendingFollowMonitor != state->cursorMonitorIndex)
			{
				gPendingFollowMonitor = state->cursorMonitorIndex;
				gPendingFollowSince = state->nowSec;
			}
			else if (pastMargin && (state->nowSec - gPendingFollowSince) >= 0.18)
			{
				relocateFollowDockInPlace(state, state->cursorMonitorIndex);
			}
		}
		else
		{
			gPendingFollowMonitor = -1;
		}
	}

	double baseSize = (double)state->config.dockIconSize;
	double maxScale = (state->config.dockMagnify && !state->config.reducedMotion) ? state->config.dockMagnifyScale : 1.0;
	bool animating = gDockDirty;
	gDockDirty = false;
	updateSuperHoldHints(state, dt);
	animating |= veilDockMenuUpdate(state, dt);

	if (gDockEntranceActive)
	{
		bool isFirst = (gDockEntranceElapsed == 0.0);
		gDockEntranceElapsed += dt;
		if (gDockEntranceElapsed >= 0.90)
		{
			gDockEntranceActive = false;
			veilBootLog("dockUpdate: entrance complete elapsed=%.4f", gDockEntranceElapsed);
		}
		else if (isFirst)
		{
			veilBootLog("dockUpdate: entrance first frame dt=%.4f elapsed=%.4f", dt, gDockEntranceElapsed);
		}
		animating = true;
	}

	for (int d = 0; d < gDockCount; d++)
	{
		DockInstance *dock = &gDocks[d];
		veilDockItemsBuildForMonitor(state, dock->monitorIndex, dock->items, &dock->itemCount);
		int itemCount = dock->itemCount;
		VeilDockItem *items = dock->items;
		const VeilMonitor *mon = &state->monitors[dock->monitorIndex];

		bool nearBottomEdge = state->pointerX >= mon->x &&
			state->pointerX < mon->x + mon->width &&
			state->pointerY >= mon->y + mon->height - 10 &&
			state->pointerY <= mon->y + mon->height;

		bool insidePill = dock->pointerInside &&
			dock->localMouseX >= dock->pillX - 20.0 &&
			dock->localMouseX <= dock->pillX + dock->pillW + 20.0 &&
			dock->localMouseY >= dock->pillY - 38.0;

		Window menuDockWin = None;
		int menuItemIdx = -1;
		bool hasMenuTarget = veilDockMenuTarget(&menuDockWin, &menuItemIdx);
		bool menuOnThisDock = hasMenuTarget && menuDockWin == dock->win;
		bool menuAnchoredHere = menuOnThisDock && menuItemIdx >= 0 && menuItemIdx < itemCount;

		bool locatorHere = veilIpcIsLocatorOpen(state) && veilIpcLocatorMonitor(state) == dock->monitorIndex;
		bool menuPinned = menuOnThisDock || dock->dragActive || locatorHere || gSuperHintsVisible;
		bool fullscreenHere = isMonitorFullscreen(state, dock->monitorIndex);
		if (fullscreenHere != dock->fullscreenSuppressed)
		{
			animating = true;
		}
		dock->fullscreenSuppressed = fullscreenHere;

		double prevTarget = dock->hideSpring.target;
		if (fullscreenHere)
		{
			dock->hideSpring.target = 1.0;
			dock->hideSpring.value = 1.0;
			dock->hideSpring.velocity = 0.0;
			dock->pointerInside = false;
			dock->hoveredIndex = -1;
		}
		else if (gDockBootHidden)
		{
			dock->hideSpring.target = 1.0;
		}
		else if (menuPinned)
		{
			dock->hideSpring.target = 0.0;
		}
		else if (mon->width < 600)
		{
			bool covered = veilDockIsAreaCovered(state, dock->monitorIndex, dock->pillW);
			dock->hideSpring.target = covered ? 1.0 : 0.0;
		}
		else if (state->config.dockVisibility == VEIL_DOCK_VIS_ALWAYS)
		{
			dock->hideSpring.target = 0.0;
		}
		else if (state->config.dockVisibility == VEIL_DOCK_VIS_INTELLIGENT)
		{
			bool covered = veilDockIsAreaCovered(state, dock->monitorIndex, dock->pillW);
			dock->hideSpring.target = (covered && !nearBottomEdge && !insidePill) ? 1.0 : 0.0;
		}
		else
		{
			dock->hideSpring.target = (nearBottomEdge || insidePill) ? 0.0 : 1.0;
		}

		if (locatorHere && !dock->locatorWasHere)
		{
			dock->locatorRaiseTicks = 8;
		}
		dock->locatorWasHere = locatorHere;
		if (!locatorHere)
		{
			dock->locatorRaiseTicks = 0;
		}
		bool raiseForLocator = (locatorHere && dock->locatorRaiseTicks > 0);
		if (dock->locatorRaiseTicks > 0)
		{
			dock->locatorRaiseTicks--;
		}

		bool shouldRaise = !fullscreenHere && dock->win != None && (
			(prevTarget > 0.5 && dock->hideSpring.target < 0.5) ||
			(dock->hideSpring.target < 0.5 && state->activeWindow != dock->lastRaisedActiveWin) ||
			raiseForLocator ||
			dock->dragActive
		);
		if (shouldRaise)
		{
			XRaiseWindow(state->display, dock->win);
			dock->lastRaisedActiveWin = state->activeWindow;
		}

		if (gDockEntranceActive)
		{
			double riseT = veilClamp(gDockEntranceElapsed / 0.48, 0.0, 1.0);
			double formT = veilClamp((gDockEntranceElapsed - 0.22) / 0.68, 0.0, 1.0);
			dock->hideSpring.value = 1.0 - veilEaseOutCubic(riseT);
			dock->hideSpring.velocity = 0.0;
			dock->formSpring.value = veilEaseOutCubic(formT);
			dock->formSpring.velocity = 0.0;
		}
		else
		{
			if (veilSpringStep(&dock->hideSpring, dt, state->config.reducedMotion))
			{
				animating = true;
			}

			dock->formSpring.target = gDockBootHidden ? 0.0 : 1.0;
			if (veilSpringStep(&dock->formSpring, dt, state->config.reducedMotion))
			{
				animating = true;
			}
		}

		dock->dropInviteSpring.target = (dock->dropInviteActive && locatorHere) ? 1.0 : 0.0;
		if (!locatorHere)
		{
			dock->dropInviteActive = false;
		}
		if (veilSpringStep(&dock->dropInviteSpring, dt, state->config.reducedMotion))
		{
			animating = true;
		}

		dock->superHintSpring.target = (state->config.dockSuperNumbers && gSuperHintsVisible) ? 1.0 : 0.0;
		if (veilSpringStep(&dock->superHintSpring, dt, state->config.reducedMotion))
		{
			animating = true;
		}

		bool dockHover = (insidePill && !veilDockMenuIsOpen()) || menuAnchoredHere;
		dockHover = dockHover && dock->hideSpring.value < 0.25;
		if (!insidePill || veilDockMenuIsOpen())
		{
			dock->hoveredIndex = -1;
		}

		double magFocusX = dock->localMouseX;
		if (menuAnchoredHere)
		{
			magFocusX = dock->itemX[menuItemIdx] + dock->itemSize[menuItemIdx] * 0.5;
		}

		bool isMobile = mon->width < 600;
		bool draggingHere = (dock->dragActive && dock->dragIndex >= 0 && dock->dragIndex < itemCount && items[dock->dragIndex].isPinned);
		if (draggingHere)
		{
			dock->dragPhysics = handlerPhysicsStep(
				dock->dragPhysics,
				dock->dragCurX,
				dock->dragCurY,
				dt,
				state->config.reducedMotion
			);
			animating = true;
		}
		for (int i = 0; i < itemCount; i++)
		{
			double targetOffset = 0.0;
			if (draggingHere && i != dock->dragIndex)
			{
				if (dock->dragOutside)
				{
					if (i > dock->dragIndex)
					{
						targetOffset = -(baseSize + 10.0);
					}
				}
				else if (items[i].isPinned && dock->dragTargetIndex >= 0)
				{
					if (dock->dragIndex < dock->dragTargetIndex && i > dock->dragIndex && i <= dock->dragTargetIndex)
					{
						targetOffset = -(baseSize + 10.0);
					}
					else if (dock->dragIndex > dock->dragTargetIndex && i >= dock->dragTargetIndex && i < dock->dragIndex)
					{
						targetOffset = (baseSize + 10.0);
					}
				}
			}
			dock->offsetXSpring[i].target = targetOffset;
			if (veilSpringStep(&dock->offsetXSpring[i], dt, state->config.reducedMotion))
			{
				animating = true;
			}

			if (items[i].isSeparator)
			{
				continue;
			}

			double targetScale = 1.0;
			if (!isMobile && dockHover && dock->dragIndex < 0 && maxScale > 1.01)
			{
				double itemCenter = dock->itemX[i] + dock->itemSize[i] * 0.5;
				double dist = fabs(magFocusX - itemCenter);
				double radius = baseSize * 2.4;
				if (dist < radius)
				{
					double t = cos((dist / radius) * 1.5707963);
					targetScale = 1.0 + (maxScale - 1.0) * t * t;
				}
			}

			dock->scaleSpring[i].target = targetScale;
			if (veilSpringStep(&dock->scaleSpring[i], dt, state->config.reducedMotion))
			{
				animating = true;
			}

			dock->bounceSpring[i].target = 0.0;
			if (veilSpringStep(&dock->bounceSpring[i], dt, state->config.reducedMotion))
			{
				animating = true;
			}
		}
	}

	return animating;
}

static int findDockByWindow(Window win)
{
	for (int i = 0; i < gDockCount; i++)
	{
		if (gDocks[i].win == win)
		{
			return i;
		}
	}

	return -1;
}

bool veilDockHandleEvent(VeilState *state, const XEvent *ev)
{
	if (veilDockMenuHandleEvent(state, ev))
	{
		return true;
	}

	int dIdx = findDockByWindow(ev->xany.window);
	if (dIdx < 0)
	{
		return false;
	}

	DockInstance *dock = &gDocks[dIdx];

	if (ev->type == ConfigureNotify)
	{
		if (ev->xconfigure.x != dock->winX || ev->xconfigure.y != dock->winY)
		{
			XMoveWindow(state->display, dock->win, dock->winX, dock->winY);
		}

		return true;
	}

	if (ev->type == Expose && ev->xexpose.count == 0)
	{
		veilDockRenderInstance(state, dock);
		return true;
	}

	if (ev->type == EnterNotify)
	{
		if (dock->fullscreenSuppressed || dock->hideSpring.value > 0.65 || veilDockMenuIsOpen())
		{
			dock->hoveredIndex = -1;
			return true;
		}
		dock->pointerInside = true;
		dock->localMouseX = (double)ev->xcrossing.x;
		dock->localMouseY = (double)ev->xcrossing.y;
		gDockDirty = true;
		return true;
	}

	if (ev->type == LeaveNotify)
	{
		if (!dock->dragActive)
		{
			dock->pointerInside = false;
			dock->hoveredIndex = -1;
			gDockDirty = true;
		}
		return true;
	}

	if (ev->type == MotionNotify)
	{
		if (dock->fullscreenSuppressed || dock->hideSpring.value > 0.65 || veilDockMenuIsOpen())
		{
			dock->hoveredIndex = -1;
			return true;
		}
		dock->pointerInside = true;
		dock->localMouseX = (double)ev->xmotion.x;
		dock->localMouseY = (double)ev->xmotion.y;

		if (dock->dragIndex >= 0 && dock->dragIndex < dock->itemCount && dock->items[dock->dragIndex].isPinned)
		{
			dock->dragCurX = dock->localMouseX;
			dock->dragCurY = dock->localMouseY;
			double dx = dock->dragCurX - dock->dragStartX;
			double dy = dock->dragCurY - dock->dragStartY;
			if (!dock->dragActive && hypot(dx, dy) > 6.0)
			{
				dock->dragActive = true;
				dock->dragPhysics = handlerPhysicsCreate(dock->dragCurX, dock->dragCurY);
				if (dock->win != None)
				{
					XRaiseWindow(state->display, dock->win);
				}
			}
			if (dock->dragActive)
			{
				dock->dragOutside = (dock->dragCurY < dock->pillY - 36.0);
				int pinnedEnd = 0;
				while (pinnedEnd < dock->itemCount && dock->items[pinnedEnd].isPinned)
				{
					pinnedEnd++;
				}
				int target = 0;
				if (!dock->dragOutside && pinnedEnd > 0)
				{
					double bestDist = 1e9;
					for (int i = 0; i < pinnedEnd; i++)
					{
						double dist = fabs(dock->dragCurX - dock->slotCenterX[i]);
						if (dist < bestDist)
						{
							bestDist = dist;
							target = i;
						}
					}
				}
				dock->dragTargetIndex = target;
			}
		}

		gDockDirty = true;
		return true;
	}

	if (ev->type == ButtonPress)
	{
		if (dock->fullscreenSuppressed || dock->hideSpring.value > 0.65)
		{
			dock->hoveredIndex = -1;
			return true;
		}
		int itemCount = dock->itemCount;
		VeilDockItem *items = dock->items;
		int hit = dock->hoveredIndex;
		if (hit < 0 || hit >= itemCount || items[hit].isSeparator)
		{
			return true;
		}

		VeilDockItem *it = &items[hit];
		unsigned int btn = ev->xbutton.button;

		if (btn == Button1)
		{
			dock->dragIndex = hit;
			dock->dragTargetIndex = hit;
			dock->dragStartX = dock->localMouseX;
			dock->dragStartY = dock->localMouseY;
			dock->dragCurX = dock->localMouseX;
			dock->dragCurY = dock->localMouseY;
			dock->dragActive = false;
			dock->dragOutside = false;
		}
		else if (btn == Button2 && it->appIndex >= 0)
		{
			if (dock->winW >= 600)
			{
				dock->bounceSpring[hit].velocity = 8.5;
			}
			veilAppsLaunch(&state->apps[it->appIndex]);
			state->needsRedraw = true;
		}
		else if (btn == Button3)
		{
			veilDockMenuOpen(state, dock, hit);
		}

		return true;
	}

	if (ev->type == ButtonRelease && ev->xbutton.button == Button1)
	{
		if (dock->fullscreenSuppressed && dock->dragIndex < 0)
		{
			return true;
		}
		if (dock->dragIndex >= 0 && dock->dragIndex < dock->itemCount)
		{
			int hit = dock->dragIndex;
			bool wasDrag = dock->dragActive;
			bool wasOutside = dock->dragOutside;
			int target = dock->dragTargetIndex;
			dock->dragIndex = -1;
			dock->dragTargetIndex = -1;
			dock->dragActive = false;
			dock->dragOutside = false;
			for (int k = 0; k < VEIL_DOCK_MAX_ITEMS; k++)
			{
				dock->offsetXSpring[k].value = 0.0;
				dock->offsetXSpring[k].target = 0.0;
			}

			if (wasDrag && dock->items[hit].isPinned && wasOutside)
			{
				if (dock->items[hit].appId[0] != '\0')
				{
					veilStateTogglePin(state, dock->items[hit].appId);
					state->needsDockRebuild = true;
					state->needsRedraw = true;
				}
			}
			else if (wasDrag && dock->items[hit].isPinned && target >= 0 && target != hit)
			{
				if (veilStateMovePin(state, hit, target))
				{
					state->needsDockRebuild = true;
					state->needsRedraw = true;
				}
			}
			else if (!wasDrag && !dock->items[hit].isSeparator)
			{
				VeilDockItem *it = &dock->items[hit];
				if (it->isRunning && it->windowId != None)
				{
					if (it->isActive)
					{
						veilX11MinimizeWindow(state, it->windowId);
					}
					else
					{
						veilX11ActivateWindow(state, it->windowId);
					}
				}
				else if (it->appIndex >= 0)
				{
					if (dock->winW >= 600)
					{
						dock->bounceSpring[hit].velocity = 8.5;
					}
					veilAppsLaunch(&state->apps[it->appIndex]);
					state->needsRedraw = true;
				}
			}
			gDockDirty = true;
		}
		return true;
	}

	return true;
}
