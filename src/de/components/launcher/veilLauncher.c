#define _POSIX_C_SOURCE 200809L

#include "components/launcher/veilLauncher.h"
#include "state/veilState.h"
#include "renderer/veilRenderer.h"
#include "services/apps/veilApps.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"
#include "ui/x11/veilUiInputX11.h"
#include "utils/veilAnim.h"
#include "utils/veilExec.h"

#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define LAUNCHER_W 560
#define LAUNCHER_H 434
#define LAUNCHER_MAX_VISIBLE 6
#define LAUNCHER_LIST_Y 78.0
#define LAUNCHER_ROW_H 54.0
#define LAUNCHER_SCROLL_STEP (LAUNCHER_ROW_H * 1.5)

static const VeilRect kInputRect = { 18.0, 18.0, LAUNCHER_W - 36.0, 46.0 };

static Window gLauncherWin = None;
static VeilRenderTarget *gLauncherTarget = NULL;
static bool gOpen = false;
static bool gCommandMode = false;
static VeilInput gInput;
static int gResults[64];
static int gResultCount = 0;
static int gSelected = 0;
static VeilSmoothScroll gScroll;
static VeilCursorKind gLastCursor = VEIL_CURSOR_DEFAULT;

static void initLauncherInput(const VeilState *state)
{
	veilInputInit(&gInput, VEIL_INPUT_STYLE_HERO, gCommandMode ? "Run command (r to hot-reload)" : "Search applications");
	veilInputSetLeadingIcon(&gInput, true, gCommandMode ? VEIL_ICON_TERMINAL : VEIL_ICON_SEARCH);
	veilInputSetBadge(&gInput, gCommandMode ? "CMD" : "");
	gInput.monospace = gCommandMode;
	gInput.maxLength = 127;
	if (state != NULL && state->renderer != NULL)
	{
		veilInputSetFont(&gInput, veilRendererGetFont(state->renderer), gCommandMode ? state->tokens.monoFamily : state->tokens.fontFamily);
	}
	veilInputSetBounds(&gInput, kInputRect);
}

static double launcherMaxScroll(void)
{
	if (gResultCount <= LAUNCHER_MAX_VISIBLE)
	{
		return 0.0;
	}

	return (double)(gResultCount - LAUNCHER_MAX_VISIBLE) * LAUNCHER_ROW_H;
}

static void syncScrollToSelection(void)
{
	double maxScroll = launcherMaxScroll();
	veilScrollSetBounds(&gScroll, maxScroll);
	if (maxScroll <= 0.0)
	{
		veilScrollReset(&gScroll, 0.0);
		return;
	}

	double viewH = (double)LAUNCHER_MAX_VISIBLE * LAUNCHER_ROW_H;
	double itemTop = (double)gSelected * LAUNCHER_ROW_H;
	double itemBottom = itemTop + LAUNCHER_ROW_H;
	veilScrollEnsureVisible(&gScroll, itemTop, itemBottom, viewH);
}

void veilLauncherInit(VeilState *state)
{
	gLauncherWin = None;
	gLauncherTarget = NULL;
	gOpen = false;
	gCommandMode = false;
	initLauncherInput(state);
	gResultCount = 0;
	gSelected = 0;
	veilScrollInit(&gScroll, 0.22);
	gLastCursor = VEIL_CURSOR_DEFAULT;
}

static void refreshResults(const VeilState *state)
{
	gResultCount = veilAppsSearch(state, gInput.text, gResults, 64);
	if (gSelected >= gResultCount)
	{
		gSelected = gResultCount > 0 ? gResultCount - 1 : 0;
	}

	if (gSelected < 0)
	{
		gSelected = 0;
	}
	veilScrollSetBounds(&gScroll, launcherMaxScroll());
	veilScrollReset(&gScroll, 0.0);
	syncScrollToSelection();
}

bool veilLauncherIsOpen(void)
{
	return gOpen;
}

bool veilLauncherUpdate(VeilState *state, double dt)
{
	if (!gOpen)
	{
		return false;
	}

	bool active = veilInputUpdate(&gInput, dt, state->config.reducedMotion, veilAnimNowSec());
	if (!gCommandMode)
	{
		active |= veilScrollUpdate(&gScroll, dt, state->config.reducedMotion);
	}
	return active;
}

void veilLauncherClose(VeilState *state)
{
	if (!gOpen)
	{
		return;
	}

	gOpen = false;
	gLastCursor = VEIL_CURSOR_DEFAULT;
	veilInputSetFocus(&gInput, false, veilAnimNowSec(), true);
	if (gLauncherWin != None && state->display != NULL)
	{
		XUnmapWindow(state->display, gLauncherWin);
		XFlush(state->display);
	}
}

static void openLauncherInMode(VeilState *state, int monitorIndex, bool commandMode)
{
	if (gOpen && gCommandMode == commandMode)
	{
		veilLauncherClose(state);
		return;
	}
	if (state->monitorCount <= 0)
	{
		return;
	}

	gCommandMode = commandMode;

	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = state->cursorMonitorIndex;
	}
	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = 0;
	}

	const VeilMonitor *mon = &state->monitors[monitorIndex];
	int x = mon->x + (mon->width - LAUNCHER_W) / 2;
	int y = mon->y + (int)((double)mon->height * 0.18);
	if (y < mon->y + state->config.barHeight + 16)
	{
		y = mon->y + state->config.barHeight + 16;
	}

	if (gLauncherWin == None)
	{
		long mask = ExposureMask | KeyPressMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | FocusChangeMask;
		gLauncherWin = veilX11CreateArgbWindow(
			state,
			x,
			y,
			LAUNCHER_W,
			LAUNCHER_H,
			true,
			VEIL_WINTYPE_POPUP,
			"veilLauncher",
			"Gellium Search",
			mask
		);
		if (state->renderer != NULL)
		{
			gLauncherTarget = veilRenderTargetCreate(state->renderer, gLauncherWin, state->argbVisual, 32, LAUNCHER_W, LAUNCHER_H);
		}
	}
	else
	{
		XMoveWindow(state->display, gLauncherWin, x, y);
	}

	initLauncherInput(state);
	veilInputSetFocus(&gInput, true, veilAnimNowSec(), state->config.reducedMotion);
	gSelected = 0;
	veilScrollReset(&gScroll, 0.0);
	if (!gCommandMode)
	{
		refreshResults(state);
	}

	gOpen = true;

	XMapRaised(state->display, gLauncherWin);
	XSetInputFocus(state->display, gLauncherWin, RevertToPointerRoot, CurrentTime);
	veilLauncherRender(state);
}

void veilLauncherToggle(VeilState *state, int monitorIndex)
{
	openLauncherInMode(state, monitorIndex, false);
}

void veilLauncherToggleCommand(VeilState *state, int monitorIndex)
{
	openLauncherInMode(state, monitorIndex, true);
}

static int listIndexAtPoint(double mx, double my)
{
	bool hasScroll = gResultCount > LAUNCHER_MAX_VISIBLE;
	double rowW = hasScroll ? (LAUNCHER_W - 38.0) : (LAUNCHER_W - 28.0);
	double viewH = (double)LAUNCHER_MAX_VISIBLE * LAUNCHER_ROW_H;
	if (mx < 14.0 || mx > 14.0 + rowW)
	{
		return -1;
	}
	if (my < LAUNCHER_LIST_Y || my >= LAUNCHER_LIST_Y + viewH)
	{
		return -1;
	}

	double contentY = (my - LAUNCHER_LIST_Y) + gScroll.position;
	int idx = (int)floor(contentY / LAUNCHER_ROW_H);
	double inRowY = contentY - (double)idx * LAUNCHER_ROW_H;
	if (inRowY > LAUNCHER_ROW_H - 4.0)
	{
		return -1;
	}

	if (idx >= 0 && idx < gResultCount)
	{
		return idx;
	}
	return -1;
}

void veilLauncherRender(VeilState *state)
{
	if (!gOpen || gLauncherTarget == NULL)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(gLauncherTarget);
	if (c == NULL)
	{
		return;
	}

	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });

	const VeilTokens *t = &state->tokens;
	veilDrawGlassPanel(c, t, 1.0, 1.0, LAUNCHER_W - 2.0, LAUNCHER_H - 2.0, t->radiusLarge, t->panelSurface);
	veilInputRender(c, t, &gInput, kInputRect);

	if (gCommandMode)
	{
		veilCanvasFillStrokeRect(c, 18.0, LAUNCHER_LIST_Y + 6.0, LAUNCHER_W - 36.0, 74.0, t->radiusMedium, t->cardSurface, 1.0, t->border);
		veilDrawText(c, t->fontFamily, 13.5, true, t->textPrimary, 34.0, LAUNCHER_LIST_Y + 34.0, "Hot-Reload Desktop Shell");
		veilDrawText(c, t->fontFamily, 12.0, false, t->textSecondary, 34.0, LAUNCHER_LIST_Y + 56.0, "Type r and press Enter to restart Gellium without closing open windows.");

		veilCanvasFillStrokeRect(c, 18.0, LAUNCHER_LIST_Y + 92.0, LAUNCHER_W - 36.0, 74.0, t->radiusMedium, t->cardSurface, 1.0, t->border);
		veilDrawText(c, t->fontFamily, 13.5, true, t->textPrimary, 34.0, LAUNCHER_LIST_Y + 120.0, "Run Shell Command");
		veilDrawText(c, t->fontFamily, 12.0, false, t->textSecondary, 34.0, LAUNCHER_LIST_Y + 142.0, "Enter any executable or command and press Enter to launch.");
	}
	else
	{
		bool hasScroll = gResultCount > LAUNCHER_MAX_VISIBLE;
		double rowW = hasScroll ? (LAUNCHER_W - 38.0) : (LAUNCHER_W - 28.0);
		double viewH = (double)LAUNCHER_MAX_VISIBLE * LAUNCHER_ROW_H;

		veilScrollSetBounds(&gScroll, launcherMaxScroll());

		if (gResultCount == 0)
		{
			veilDrawText(c, t->fontFamily, 14.0, false, t->textSecondary, 28.0, LAUNCHER_LIST_Y + 32.0, "No matching applications found");
		}
		else
		{
			int firstIdx = (int)floor(gScroll.position / LAUNCHER_ROW_H);
			if (firstIdx < 0)
			{
				firstIdx = 0;
			}
			int lastIdx = (int)ceil((gScroll.position + viewH) / LAUNCHER_ROW_H);
			if (lastIdx > gResultCount)
			{
				lastIdx = gResultCount;
			}

			veilCanvasPushClip(c, 12.0, LAUNCHER_LIST_Y, LAUNCHER_W - 24.0, viewH);

			for (int resIdx = firstIdx; resIdx < lastIdx; resIdx++)
			{
				int appIdx = gResults[resIdx];
				const VeilAppEntry *app = &state->apps[appIdx];
				double ry = LAUNCHER_LIST_Y + (double)resIdx * LAUNCHER_ROW_H - gScroll.position;
				bool isSel = (resIdx == gSelected);

				if (isSel)
				{
					veilCanvasFillRect(c, 14.0, ry, rowW, LAUNCHER_ROW_H - 4.0, t->radiusMedium, t->accent);
				}

				VeilImage *icon = veilAppsGetIcon(state, appIdx);
				if (icon != NULL)
				{
					veilDrawImageScaled(c, icon, 24.0, ry + 7.0, 36.0);
				}
				else
				{
					veilDrawFallbackAppIcon(c, t, app->name, 24.0, ry + 7.0, 36.0);
				}

				VeilColor nameCol = isSel ? t->accentText : t->textPrimary;
				VeilColor subCol = isSel ? t->accentText : t->textSecondary;
				double textMaxW = rowW - 74.0;
				veilDrawTextEllipsizedPlain(c, t->fontFamily, 14.0, true, nameCol, 72.0, ry + 23.0, textMaxW, app->name);
				if (app->comment[0] != '\0')
				{
					veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, false, subCol, 72.0, ry + 40.0, textMaxW, app->comment);
				}
			}

			veilCanvasPopClip(c);
		}

		if (hasScroll)
		{
			veilUiDrawScrollbar(c, t, LAUNCHER_W - 14.0, LAUNCHER_LIST_Y, viewH - 4.0, LAUNCHER_MAX_VISIBLE, gResultCount, gScroll.position / LAUNCHER_ROW_H);
		}
	}

	veilRenderTargetEnd(gLauncherTarget, c);
}

static void launchSelected(VeilState *state)
{
	if (gCommandMode)
	{
		char cmd[VEIL_INPUT_MAX];
		snprintf(cmd, sizeof(cmd), "%s", gInput.text);
		veilLauncherClose(state);
		if (strcmp(cmd, "r") == 0 || strcmp(cmd, "restart") == 0)
		{
			state->needsRestart = true;
			state->running = false;
			return;
		}

		if (cmd[0] != '\0')
		{
			veilExecSpawnDetached(cmd);
		}

		return;
	}

	if (gSelected >= 0 && gSelected < gResultCount)
	{
		int appIdx = gResults[gSelected];
		veilLauncherClose(state);
		veilAppsLaunch(&state->apps[appIdx]);
	}
}

bool veilLauncherHandleEvent(VeilState *state, const XEvent *ev)
{
	double nowSec = veilAnimNowSec();
	bool pasteChanged = false;
	if (veilInputX11HandleSelectionEvent(state->display, ev, gOpen ? &gInput : NULL, nowSec, &pasteChanged))
	{
		if (pasteChanged && gOpen)
		{
			if (!gCommandMode)
			{
				gSelected = 0;
				refreshResults(state);
			}
			veilLauncherRender(state);
		}
		return true;
	}

	if (!gOpen || gLauncherWin == None)
	{
		return false;
	}

	if (ev->type == KeyPress)
	{
		XKeyEvent kev = ev->xkey;
		KeySym sym = XLookupKeysym(&kev, 0);
		if (sym == XK_Down)
		{
			if (!gCommandMode && gSelected + 1 < gResultCount)
			{
				gSelected++;
				syncScrollToSelection();
				veilLauncherRender(state);
			}
			return true;
		}

		if (sym == XK_Up)
		{
			if (!gCommandMode && gSelected > 0)
			{
				gSelected--;
				syncScrollToSelection();
				veilLauncherRender(state);
			}
			return true;
		}

		if (sym == XK_Page_Down || sym == XK_Page_Up)
		{
			if (!gCommandMode && gResultCount > 0)
			{
				int step = sym == XK_Page_Down ? LAUNCHER_MAX_VISIBLE : -LAUNCHER_MAX_VISIBLE;
				int next = gSelected + step;
				if (next < 0)
				{
					next = 0;
				}
				if (next >= gResultCount)
				{
					next = gResultCount - 1;
				}
				if (next != gSelected)
				{
					gSelected = next;
					syncScrollToSelection();
					veilLauncherRender(state);
				}
			}
			return true;
		}

		VeilInputAction act = veilInputX11HandleKeyEvent(state->display, gLauncherWin, &gInput, &kev, nowSec);
		if (act == VEIL_INPUT_ACTION_CANCEL)
		{
			veilLauncherClose(state);
			return true;
		}
		if (act == VEIL_INPUT_ACTION_SUBMIT)
		{
			launchSelected(state);
			return true;
		}
		if (act == VEIL_INPUT_ACTION_CHANGED)
		{
			if (!gCommandMode)
			{
				gSelected = 0;
				refreshResults(state);
			}
		}
		veilLauncherRender(state);
		return true;
	}

	if (ev->xany.window != gLauncherWin)
	{
		if (ev->type == ButtonPress)
		{
			veilLauncherClose(state);
		}

		return false;
	}

	if (ev->type == FocusOut && ev->xfocus.window == gLauncherWin && ev->xfocus.mode == NotifyNormal)
	{
		veilLauncherClose(state);
		return true;
	}

	if (ev->type == Expose && ev->xexpose.count == 0)
	{
		veilLauncherRender(state);
		return true;
	}

	if (ev->type == ButtonRelease && ev->xbutton.button == Button1)
	{
		veilInputMouseUp(&gInput);
		return true;
	}

	if (ev->type == MotionNotify)
	{
		double mx = (double)ev->xmotion.x;
		double my = (double)ev->xmotion.y;
		if (veilInputMouseMove(&gInput, kInputRect, mx, my))
		{
			veilLauncherRender(state);
		}

		VeilCursorKind cur = VEIL_CURSOR_DEFAULT;
		int inputCur = veilInputCursorKindAt(&gInput, kInputRect, mx, my);
		if (inputCur == 2 || gInput.dragging)
		{
			cur = VEIL_CURSOR_TEXT;
		}
		else if (inputCur == 1)
		{
			cur = VEIL_CURSOR_HAND;
		}
		else if (gCommandMode)
		{
			if (mx >= 18.0 && mx <= LAUNCHER_W - 18.0 && my >= LAUNCHER_LIST_Y + 6.0 && my <= LAUNCHER_LIST_Y + 80.0)
			{
				cur = VEIL_CURSOR_HAND;
			}
		}
		else if (!gInput.dragging)
		{
			int idx = listIndexAtPoint(mx, my);
			if (idx >= 0)
			{
				cur = VEIL_CURSOR_HAND;
				if (idx != gSelected)
				{
					gSelected = idx;
					veilLauncherRender(state);
				}
			}
		}

		if (cur != gLastCursor)
		{
			gLastCursor = cur;
			veilX11SetWindowCursor(state, gLauncherWin, cur);
		}

		return true;
	}

	if (ev->type == ButtonPress)
	{
		double mx = (double)ev->xbutton.x;
		double my = (double)ev->xbutton.y;
		if (!gCommandMode && (ev->xbutton.button == Button4 || ev->xbutton.button == Button5))
		{
			int dir = ev->xbutton.button == Button4 ? -1 : 1;
			veilScrollSetBounds(&gScroll, launcherMaxScroll());
			if (veilScrollWheel(&gScroll, dir, LAUNCHER_ROW_H, nowSec) && state->config.reducedMotion)
			{
				veilScrollUpdate(&gScroll, 0.0, true);
				veilLauncherRender(state);
			}
			return true;
		}

		if (ev->xbutton.button != Button1)
		{
			return true;
		}

		bool cleared = false;
		if (veilInputMouseDown(&gInput, kInputRect, mx, my, (ev->xbutton.state & ShiftMask) != 0, nowSec, state->config.reducedMotion, &cleared))
		{
			if (cleared && !gCommandMode)
			{
				gSelected = 0;
				refreshResults(state);
			}
			veilLauncherRender(state);
			return true;
		}

		if (gCommandMode)
		{
			if (mx >= 18.0 && mx <= LAUNCHER_W - 18.0 && my >= LAUNCHER_LIST_Y + 6.0 && my <= LAUNCHER_LIST_Y + 80.0)
			{
				veilLauncherClose(state);
				state->needsRestart = true;
				state->running = false;
			}

			return true;
		}

		int idx = listIndexAtPoint(mx, my);
		if (idx >= 0)
		{
			gSelected = idx;
			launchSelected(state);
		}

		return true;
	}

	return true;
}

void veilLauncherDestroy(VeilState *state)
{
	veilLauncherClose(state);
	if (gLauncherTarget != NULL)
	{
		veilRenderTargetDestroy(gLauncherTarget);
		gLauncherTarget = NULL;
	}

	if (gLauncherWin != None)
	{
		veilInputX11ForgetWindow(gLauncherWin);
		if (state->display != NULL)
		{
			XDestroyWindow(state->display, gLauncherWin);
		}
		gLauncherWin = None;
	}
}
