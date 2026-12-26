#define _POSIX_C_SOURCE 200809L

#include "components/dock/veilDockMenu.h"
#include "state/veilState.h"
#include "renderer/veilRenderer.h"
#include "services/apps/veilApps.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"

#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <string.h>

#define DOCK_MENU_MAX_ROWS 16
#define DOCK_MENU_ROW_H 34.0
#define DOCK_MENU_DIV_H 9.0
#define DOCK_MENU_PAD 8.0
#define DOCK_MENU_ARROW_H 8.0
#define DOCK_MENU_MIN_W 196.0
#define DOCK_MENU_MAX_W 290.0

typedef enum
{
	DOCK_MENU_ACT_DESKTOP = 0,
	DOCK_MENU_ACT_OPEN = 1,
	DOCK_MENU_ACT_NEW_WIN = 2,
	DOCK_MENU_ACT_TOGGLE_PIN = 3,
	DOCK_MENU_ACT_CLOSE = 4,
	DOCK_MENU_ACT_DIVIDER = 5
} DockMenuActionKind;

typedef struct
{
	DockMenuActionKind kind;
	int desktopActionIdx;
	char label[128];
} DockMenuRow;

static Window gMenuWin = None;
static Window gTargetDockWin = None;
static int gTargetItemIndex = -1;
static VeilRenderTarget *gMenuTarget = NULL;
static bool gMenuOpen = false;
static bool gMenuMapped = false;
static int gMenuW = 210;
static int gMenuH = 120;
static double gArrowOffsetX = 105.0;
static int gHoveredRow = -1;
static VeilSpring gMenuSpring;
static VeilDockItem gTargetItem;
static DockMenuRow gRows[DOCK_MENU_MAX_ROWS];
static int gRowCount = 0;

static void addRow(DockMenuActionKind kind, int desktopIdx, const char *label)
{
	if (gRowCount >= DOCK_MENU_MAX_ROWS)
	{
		return;
	}
	DockMenuRow *r = &gRows[gRowCount++];
	r->kind = kind;
	r->desktopActionIdx = desktopIdx;
	if (label != NULL)
	{
		snprintf(r->label, sizeof(r->label), "%s", label);
	}
	else
	{
		r->label[0] = '\0';
	}
}

static void buildRows(const VeilState *state, const VeilDockItem *item)
{
	gRowCount = 0;
	if (item->appIndex >= 0 && item->appIndex < state->appCount)
	{
		const VeilAppEntry *app = &state->apps[item->appIndex];
		for (int i = 0; i < app->actionCount && gRowCount < DOCK_MENU_MAX_ROWS - 6; i++)
		{
			addRow(DOCK_MENU_ACT_DESKTOP, i, app->actions[i].name);
		}
		if (app->actionCount > 0)
		{
			addRow(DOCK_MENU_ACT_DIVIDER, -1, NULL);
		}
	}

	if (item->isRunning || item->appIndex >= 0)
	{
		addRow(DOCK_MENU_ACT_OPEN, -1, "Open");
	}
	if (item->appIndex >= 0)
	{
		addRow(DOCK_MENU_ACT_NEW_WIN, -1, "Open New Window");
	}

	if (item->appId[0] != '\0' || (item->isRunning && item->windowId != None))
	{
		addRow(DOCK_MENU_ACT_DIVIDER, -1, NULL);
	}
	if (item->appId[0] != '\0')
	{
		addRow(DOCK_MENU_ACT_TOGGLE_PIN, -1, item->isPinned ? "Remove from Dock" : "Pin to Dock");
	}
	if (item->isRunning && item->windowId != None)
	{
		addRow(DOCK_MENU_ACT_CLOSE, -1, "Close");
	}
}

void veilDockMenuInit(VeilState *state)
{
	(void)state;
	gMenuWin = None;
	gMenuTarget = NULL;
	gMenuOpen = false;
	gMenuMapped = false;
	gHoveredRow = -1;
	gRowCount = 0;
	veilSpringInit(&gMenuSpring, 0.0, 460.0, 32.0);
}

void veilDockMenuClose(VeilState *state)
{
	if (!gMenuOpen && !gMenuMapped)
	{
		return;
	}
	gMenuOpen = false;
	gMenuSpring.target = 0.0;
	gHoveredRow = -1;
	if (state != NULL && state->display != NULL)
	{
		XUngrabPointer(state->display, CurrentTime);
		XUngrabKeyboard(state->display, CurrentTime);
		if (gMenuMapped && gMenuWin != None)
		{
			XUnmapWindow(state->display, gMenuWin);
		}
		XFlush(state->display);
	}
	gMenuMapped = false;
}

void veilDockMenuDestroy(VeilState *state)
{
	veilDockMenuClose(state);
	if (gMenuTarget != NULL)
	{
		veilRenderTargetDestroy(gMenuTarget);
		gMenuTarget = NULL;
	}
	if (gMenuWin != None && state != NULL && state->display != NULL)
	{
		XDestroyWindow(state->display, gMenuWin);
		gMenuWin = None;
	}
}

bool veilDockMenuIsOpen(void)
{
	return gMenuOpen;
}

bool veilDockMenuTarget(Window *dockWinOut, int *itemIndexOut)
{
	if (!gMenuOpen)
	{
		return false;
	}
	if (dockWinOut != NULL)
	{
		*dockWinOut = gTargetDockWin;
	}
	if (itemIndexOut != NULL)
	{
		*itemIndexOut = gTargetItemIndex;
	}
	return true;
}

static void updateMenuBlurRect(VeilState *state)
{
	if (gMenuWin == None || state == NULL || state->display == NULL)
	{
		return;
	}
	static Atom blurAtom = None;
	if (blurAtom == None)
	{
		blurAtom = XInternAtom(state->display, "_GELLIUM_BLUR_RECT", False);
	}
	int bh = gMenuH - (int)DOCK_MENU_ARROW_H;
	if (bh < 1)
	{
		bh = 1;
	}
	int br = (int)(state->tokens.radiusMedium + 0.5);
	unsigned long vals[5] = {
		0UL,
		0UL,
		(unsigned long)gMenuW,
		(unsigned long)bh,
		(unsigned long)(br > 0 ? br : 0)
	};
	XChangeProperty(state->display, gMenuWin, blurAtom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)vals, 5);
}

void veilDockMenuOpen(VeilState *state, const DockInstance *dock, int itemIndex)
{
	if (state == NULL || state->display == NULL || dock == NULL ||
		itemIndex < 0 || itemIndex >= dock->itemCount)
	{
		return;
	}

	gTargetItem = dock->items[itemIndex];
	gTargetDockWin = dock->win;
	gTargetItemIndex = itemIndex;
	buildRows(state, &gTargetItem);
	if (gRowCount <= 0)
	{
		return;
	}

	double totalH = DOCK_MENU_PAD * 2.0 + DOCK_MENU_ARROW_H;
	for (int i = 0; i < gRowCount; i++)
	{
		totalH += (gRows[i].kind == DOCK_MENU_ACT_DIVIDER) ? DOCK_MENU_DIV_H : DOCK_MENU_ROW_H;
	}
	gMenuW = (int)DOCK_MENU_MIN_W;
	for (int i = 0; i < gRowCount; i++)
	{
		if (gRows[i].kind == DOCK_MENU_ACT_DIVIDER)
		{
			continue;
		}
		int est = (int)(strlen(gRows[i].label) * 7.8 + 44.0);
		if (est > gMenuW)
		{
			gMenuW = est;
		}
	}
	if (gMenuW > (int)DOCK_MENU_MAX_W)
	{
		gMenuW = (int)DOCK_MENU_MAX_W;
	}
	gMenuH = (int)totalH;

	int iconCenterX = dock->winX + (int)(dock->itemX[itemIndex] + dock->itemSize[itemIndex] * 0.5);
	int x = iconCenterX - gMenuW / 2;
	int y = dock->winY + (int)dock->pillY - gMenuH - 2;

	int monIdx = dock->monitorIndex;
	if (monIdx >= 0 && monIdx < state->monitorCount)
	{
		const VeilMonitor *m = &state->monitors[monIdx];
		if (x < m->x + 8)
		{
			x = m->x + 8;
		}
		if (x + gMenuW > m->x + m->width - 8)
		{
			x = m->x + m->width - gMenuW - 8;
		}
		if (y < m->y + 8)
		{
			y = m->y + 8;
		}
	}

	gArrowOffsetX = (double)(iconCenterX - x);
	if (gArrowOffsetX < 22.0)
	{
		gArrowOffsetX = 22.0;
	}
	if (gArrowOffsetX > (double)gMenuW - 22.0)
	{
		gArrowOffsetX = (double)gMenuW - 22.0;
	}

	if (gMenuWin == None)
	{
		long mask = ExposureMask | ButtonPressMask | PointerMotionMask | LeaveWindowMask | KeyPressMask;
		gMenuWin = veilX11CreateArgbWindow(
			state,
			x,
			y,
			gMenuW,
			gMenuH,
			true,
			VEIL_WINTYPE_POPUP,
			"veilDockMenu",
			"Dock Menu",
			mask
		);
		if (state->renderer != NULL)
		{
			gMenuTarget = veilRenderTargetCreate(state->renderer, gMenuWin, state->argbVisual, 32, gMenuW, gMenuH);
		}
	}
	else
	{
		XMoveResizeWindow(state->display, gMenuWin, x, y, (unsigned int)gMenuW, (unsigned int)gMenuH);
		if (gMenuTarget != NULL)
		{
			veilRenderTargetResize(gMenuTarget, gMenuW, gMenuH);
		}
	}

	gMenuOpen = true;
	gMenuMapped = true;
	gHoveredRow = -1;
	updateMenuBlurRect(state);
	veilSpringInit(&gMenuSpring, state->config.reducedMotion ? 1.0 : 0.0, 460.0, 32.0);
	gMenuSpring.target = 1.0;

	XMapRaised(state->display, gMenuWin);
	int ptrGrab = XGrabPointer(
		state->display,
		gMenuWin,
		False,
		ButtonPressMask | PointerMotionMask | LeaveWindowMask,
		GrabModeAsync,
		GrabModeAsync,
		None,
		None,
		CurrentTime
	);
	if (ptrGrab != GrabSuccess)
	{
		veilDockMenuClose(state);
		return;
	}
	XGrabKeyboard(state->display, gMenuWin, False, GrabModeAsync, GrabModeAsync, CurrentTime);
	XFlush(state->display);
	veilDockMenuRender(state);
}

bool veilDockMenuUpdate(VeilState *state, double dt)
{
	if (!gMenuOpen || state == NULL)
	{
		return false;
	}
	return veilSpringStep(&gMenuSpring, dt, state->config.reducedMotion);
}

void veilDockMenuRender(VeilState *state)
{
	if (!gMenuOpen || !gMenuMapped || gMenuTarget == NULL || state == NULL)
	{
		return;
	}
	VeilCanvas *c = veilRenderTargetBegin(gMenuTarget);
	if (c == NULL)
	{
		return;
	}

	const VeilTokens *t = &state->tokens;
	double p = veilClamp(gMenuSpring.value, 0.0, 1.0);
	double w = (double)gMenuW;
	double bodyH = (double)gMenuH - DOCK_MENU_ARROW_H;
	double offY = (1.0 - p) * 8.0;

	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });
	veilCanvasSetAlpha(c, p);
	VeilColor panelFill = veilColorAlpha(t->panelSurface, 0.96);
	veilDrawGlassPanel(c, t, 0.0, offY, w, bodyH, t->radiusMedium, panelFill);

	double ax = gArrowOffsetX;
	double ay = offY + bodyH - 1.0;
	for (int row = 0; row < (int)DOCK_MENU_ARROW_H; row++)
	{
		double half = DOCK_MENU_ARROW_H - (double)row;
		if (half < 1.0)
		{
			half = 1.0;
		}
		veilCanvasLine(c, ax - half, ay + (double)row, ax + half, ay + (double)row, 1.2, panelFill);
	}
	veilCanvasLine(c, ax - DOCK_MENU_ARROW_H, ay, ax, ay + DOCK_MENU_ARROW_H - 1.0, 1.2, t->border);
	veilCanvasLine(c, ax + DOCK_MENU_ARROW_H, ay, ax, ay + DOCK_MENU_ARROW_H - 1.0, 1.2, t->border);

	double y = DOCK_MENU_PAD + offY;
	for (int i = 0; i < gRowCount; i++)
	{
		if (gRows[i].kind == DOCK_MENU_ACT_DIVIDER)
		{
			veilCanvasLine(c, 12.0, y + DOCK_MENU_DIV_H * 0.5, w - 12.0, y + DOCK_MENU_DIV_H * 0.5, 1.0, t->border);
			y += DOCK_MENU_DIV_H;
			continue;
		}

		bool hov = (gHoveredRow == i);
		if (hov)
		{
			veilCanvasFillRect(c, 6.0, y + 1.0, w - 12.0, DOCK_MENU_ROW_H - 2.0, t->radiusSmall, t->accent);
		}
		VeilColor fg = hov ? t->accentText : (gRows[i].kind == DOCK_MENU_ACT_CLOSE ? t->danger : t->textPrimary);
		veilDrawTextEllipsized(c, t->fontFamily, 13.0, hov, fg, 14.0, y + 21.5, w - 28.0, gRows[i].label);
		y += DOCK_MENU_ROW_H;
	}

	veilCanvasSetAlpha(c, 1.0);
	veilRenderTargetEnd(gMenuTarget, c);
}

static void executeMenuRow(VeilState *state, int rowIdx)
{
	if (rowIdx < 0 || rowIdx >= gRowCount)
	{
		return;
	}
	const DockMenuRow *r = &gRows[rowIdx];
	if (r->kind == DOCK_MENU_ACT_DESKTOP)
	{
		if (gTargetItem.appIndex >= 0 && gTargetItem.appIndex < state->appCount)
		{
			const VeilAppEntry *app = &state->apps[gTargetItem.appIndex];
			if (r->desktopActionIdx >= 0 && r->desktopActionIdx < app->actionCount)
			{
				veilAppsLaunchCommand(app->actions[r->desktopActionIdx].execCmd);
			}
		}
	}
	else if (r->kind == DOCK_MENU_ACT_OPEN)
	{
		if (gTargetItem.isRunning && gTargetItem.windowId != None)
		{
			veilX11ActivateWindow(state, gTargetItem.windowId);
		}
		else if (gTargetItem.appIndex >= 0 && gTargetItem.appIndex < state->appCount)
		{
			veilAppsLaunch(&state->apps[gTargetItem.appIndex]);
		}
	}
	else if (r->kind == DOCK_MENU_ACT_NEW_WIN)
	{
		if (gTargetItem.appIndex >= 0 && gTargetItem.appIndex < state->appCount)
		{
			veilAppsLaunch(&state->apps[gTargetItem.appIndex]);
		}
	}
	else if (r->kind == DOCK_MENU_ACT_TOGGLE_PIN)
	{
		if (gTargetItem.appId[0] != '\0')
		{
			veilStateTogglePin(state, gTargetItem.appId);
			state->needsRedraw = true;
		}
	}
	else if (r->kind == DOCK_MENU_ACT_CLOSE)
	{
		if (gTargetItem.isRunning && gTargetItem.windowId != None)
		{
			veilX11CloseWindow(state, gTargetItem.windowId);
		}
	}
}

bool veilDockMenuHandleEvent(VeilState *state, const XEvent *ev)
{
	if (!gMenuOpen || !gMenuMapped || gMenuWin == None || ev == NULL)
	{
		return false;
	}

	if (ev->xany.window != gMenuWin)
	{
		if (ev->type == ButtonPress)
		{
			veilDockMenuClose(state);
		}
		return false;
	}

	if (ev->type == UnmapNotify)
	{
		veilDockMenuClose(state);
		return true;
	}

	if (ev->type == Expose && ev->xexpose.count == 0)
	{
		veilDockMenuRender(state);
		return true;
	}

	if (ev->type == KeyPress)
	{
		KeySym sym = XLookupKeysym((XKeyEvent *)&ev->xkey, 0);
		if (sym == XK_Escape)
		{
			veilDockMenuClose(state);
			return true;
		}
		return true;
	}

	if (ev->type == LeaveNotify)
	{
		gHoveredRow = -1;
		veilDockMenuRender(state);
		return true;
	}

	if (ev->type == MotionNotify)
	{
		double mx = (double)ev->xmotion.x;
		double my = (double)ev->xmotion.y;
		int nextHov = -1;
		if (mx >= 0.0 && mx <= (double)gMenuW && my >= 0.0 && my <= (double)gMenuH - DOCK_MENU_ARROW_H)
		{
			double y = DOCK_MENU_PAD;
			for (int i = 0; i < gRowCount; i++)
			{
				double h = (gRows[i].kind == DOCK_MENU_ACT_DIVIDER) ? DOCK_MENU_DIV_H : DOCK_MENU_ROW_H;
				if (gRows[i].kind != DOCK_MENU_ACT_DIVIDER && my >= y && my < y + h)
				{
					nextHov = i;
					break;
				}
				y += h;
			}
		}
		if (nextHov != gHoveredRow)
		{
			gHoveredRow = nextHov;
			veilDockMenuRender(state);
		}
		return true;
	}

	if (ev->type == ButtonPress)
	{
		double mx = (double)ev->xbutton.x;
		double my = (double)ev->xbutton.y;
		if (mx < 0.0 || mx > (double)gMenuW || my < 0.0 || my > (double)gMenuH - DOCK_MENU_ARROW_H)
		{
			veilDockMenuClose(state);
			return true;
		}
		if (ev->xbutton.button == Button1)
		{
			double y = DOCK_MENU_PAD;
			int hit = -1;
			for (int i = 0; i < gRowCount; i++)
			{
				double h = (gRows[i].kind == DOCK_MENU_ACT_DIVIDER) ? DOCK_MENU_DIV_H : DOCK_MENU_ROW_H;
				if (gRows[i].kind != DOCK_MENU_ACT_DIVIDER && my >= y && my < y + h)
				{
					hit = i;
					break;
				}
				y += h;
			}
			veilDockMenuClose(state);
			if (hit >= 0)
			{
				executeMenuRow(state, hit);
			}
		}
		return true;
	}

	return true;
}
