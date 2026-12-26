#include "components/control/veilControl.h"
#include "state/veilState.h"
#include "components/osd/veilOsd.h"
#include "renderer/veilRenderer.h"
#include "services/power/veilPower.h"
#include "services/system/veilSystem.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"
#include "utils/veilExec.h"

#include <X11/keysym.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CONTROL_W 360
#define CONTROL_H 454

typedef enum
{
	POWER_ARM_NONE = 0,
	POWER_ARM_LOGOUT,
	POWER_ARM_REBOOT,
	POWER_ARM_OFF
} PowerArmState;

static Window gControlWin = None;
static VeilRenderTarget *gControlTarget = NULL;
static bool gOpen = false;
static bool gDraggingVol = false;
static double gLastVolCommitSec = 0.0;
static int gLastCommittedVol = -1;
static int gMonitorIndex = 0;
static int gPendingQuickAction = -1;
static PowerArmState gPowerArm = POWER_ARM_NONE;
static int gHoveredZone = -1;
static VeilCursorKind gLastCursor = VEIL_CURSOR_DEFAULT;
static VeilControlCallbacks gCallbacks;

void veilControlInit(VeilState *state, VeilControlCallbacks callbacks)
{
	(void)state;
	gCallbacks = callbacks;
	gControlWin = None;
	gControlTarget = NULL;
	gOpen = false;
	gDraggingVol = false;
	gLastVolCommitSec = 0.0;
	gLastCommittedVol = -1;
	gPendingQuickAction = -1;
	gPowerArm = POWER_ARM_NONE;
	gHoveredZone = -1;
	gLastCursor = VEIL_CURSOR_DEFAULT;
}

bool veilControlIsOpen(void)
{
	return gOpen;
}

void veilControlClose(VeilState *state)
{
	if (!gOpen)
	{
		return;
	}

	gOpen = false;
	gDraggingVol = false;
	gPendingQuickAction = -1;
	gPowerArm = POWER_ARM_NONE;
	gHoveredZone = -1;
	gLastCursor = VEIL_CURSOR_DEFAULT;
	if (gControlWin != None && state->display != NULL)
	{
		XUnmapWindow(state->display, gControlWin);
		XFlush(state->display);
	}
}

void veilControlToggle(VeilState *state, int monitorIndex)
{
	if (gOpen)
	{
		veilControlClose(state);
		return;
	}
	if (state->monitorCount <= 0)
	{
		return;
	}

	veilOsdHideImmediate(state);

	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = state->cursorMonitorIndex;
	}
	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = 0;
	}

	gMonitorIndex = monitorIndex;
	const VeilMonitor *mon = &state->monitors[monitorIndex];
	int x = (state->config.barLogoSide == VEIL_BAR_LOGO_LEFT)
		? (mon->x + 12)
		: (mon->x + mon->width - CONTROL_W - 12);
	if (mon->width > CONTROL_W + 16)
	{
		if (x < mon->x + 8)
		{
			x = mon->x + 8;
		}
		if (x > mon->x + mon->width - CONTROL_W - 8)
		{
			x = mon->x + mon->width - CONTROL_W - 8;
		}
	}
	int y = mon->y + state->config.barHeight + 10;

	if (gControlWin == None)
	{
		long mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | Button1MotionMask | KeyPressMask | FocusChangeMask;
		gControlWin = veilX11CreateArgbWindow(
			state,
			x,
			y,
			CONTROL_W,
			CONTROL_H,
			true,
			VEIL_WINTYPE_POPUP,
			"veilControl",
			"Gellium Control",
			mask
		);
		if (state->renderer != NULL)
		{
			gControlTarget = veilRenderTargetCreate(state->renderer, gControlWin, state->argbVisual, 32, CONTROL_W, CONTROL_H);
		}
	}
	else
	{
		XMoveWindow(state->display, gControlWin, x, y);
	}

	veilSystemRefreshAll(state);
	gOpen = true;
	gPowerArm = POWER_ARM_NONE;
	XMapRaised(state->display, gControlWin);
	XSetInputFocus(state->display, gControlWin, RevertToPointerRoot, CurrentTime);
	veilControlRender(state);
}

void veilControlRender(VeilState *state)
{
	if (!gOpen || gControlTarget == NULL)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(gControlTarget);
	if (c == NULL)
	{
		return;
	}

	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });

	const VeilTokens *t = &state->tokens;
	veilDrawGlassPanel(c, t, 1.0, 1.0, CONTROL_W - 2.0, CONTROL_H - 2.0, t->radiusLarge, t->panelSurface);

	veilDrawText(c, t->fontFamily, 15.0, true, t->textPrimary, 18.0, 29.0, "Control Center");
	veilCanvasFillStrokeRect(c, 16.0, 42.0, CONTROL_W - 32.0, 70.0, t->radiusMedium, t->cardSurface, 1.0, t->border);

	char volLabel[32];
	if (state->metrics.volumeMuted)
	{
		snprintf(volLabel, sizeof(volLabel), "Muted");
	}
	else
	{
		snprintf(volLabel, sizeof(volLabel), "%d%%", state->metrics.volumePercent);
	}
	veilDrawText(c, t->fontFamily, 12.5, true, t->textPrimary, 30.0, 61.0, "Sound");
	double vw = veilDrawMeasureText(c, t->fontFamily, 12.0, false, volLabel);
	veilDrawText(c, t->fontFamily, 12.0, false, t->textSecondary, CONTROL_W - 30.0 - vw, 61.0, volLabel);

	veilDrawVolumeIcon(
		c,
		40.0,
		91.0,
		16.0,
		state->metrics.volumePercent,
		state->metrics.volumeMuted,
		t->textPrimary,
		t->textSecondary,
		t->accent
	);
	double frac = state->metrics.volumeMuted ? 0.0 : ((double)state->metrics.volumePercent / 100.0);
	veilDrawSlider(c, t, 64.0, 82.0, CONTROL_W - 96.0, 18.0, frac);

	double tileW = (CONTROL_W - 42.0) * 0.5;
	double tileH = 56.0;
	double row1Y = 122.0;
	double row2Y = 188.0;

	veilCanvasFillStrokeRect(
		c,
		16.0,
		row1Y,
		tileW,
		tileH,
		t->radiusMedium,
		t->cardSurface,
		1.0,
		t->border
	);

	VeilColor netFg = t->textPrimary;
	VeilColor netSub = t->textSecondary;
	VeilColor netIcon = state->metrics.networkConnected ? t->accent : t->textSecondary;
	veilDrawNetworkIcon(c, 16.0 + 22.0, row1Y + tileH * 0.5, 16.0, (int)state->metrics.networkKind, state->metrics.wifiSignal, netIcon, netSub);
	const char *netTitle = state->metrics.networkKind == VEIL_NET_ETHERNET ? "Ethernet" : "Wi-Fi";
	veilDrawTextEllipsized(c, t->fontFamily, 12.5, true, netFg, 16.0 + 40.0, row1Y + tileH * 0.5 - 1.0, tileW - 48.0, netTitle);
	const char *networkDetail = state->metrics.networkConnected ? state->metrics.networkName : corbanI18nGetCurrent("Offline");
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.0, false, netSub, 16.0 + 40.0, row1Y + tileH * 0.5 + 15.0, tileW - 48.0, networkDetail);

	veilUiDrawTile(
		c,
		t,
		(VeilRect){ 26.0 + tileW, row1Y, tileW, tileH },
		state->config.themeMode == VEIL_THEME_LIGHT ? VEIL_ICON_SUN : VEIL_ICON_MOON,
		"Theme",
		state->config.themeMode == VEIL_THEME_LIGHT ? "Light" : "Dark",
		false,
		gHoveredZone == 3
	);

	const char *dockVisLabel = "Always";
	if (state->config.dockVisibility == VEIL_DOCK_VIS_INTELLIGENT)
	{
		dockVisLabel = "Intelligent";
	}
	else if (state->config.dockVisibility == VEIL_DOCK_VIS_AUTOHIDE)
	{
		dockVisLabel = "Auto-Hide";
	}

	veilUiDrawTile(
		c,
		t,
		(VeilRect){ 16.0, row2Y, tileW, tileH },
		VEIL_ICON_DOCK,
		"Dock Hide",
		dockVisLabel,
		false,
		gHoveredZone == 4
	);

	veilUiDrawTile(
		c,
		t,
		(VeilRect){ 26.0 + tileW, row2Y, tileW, tileH },
		VEIL_ICON_SLIDERS,
		"Motion",
		state->config.reducedMotion ? "Reduced" : "Animated",
		false,
		gHoveredZone == 5
	);

	double setY = 254.0;
	veilCanvasFillStrokeRect(c, 16.0, setY, CONTROL_W - 32.0, 40.0, t->radiusMedium, gHoveredZone == 8 ? t->hoverSurface : t->cardSurface, 1.0, t->border);
	veilDrawIcon(c, VEIL_ICON_SETTINGS, 38.0, setY + 21.0, 15.0, t->accent);
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, 56.0, setY + 25.5, "Settings");

	double pwrY = 394.0;
	veilDrawText(c, t->fontFamily, 12.5, true, t->textSecondary, 16.0, 315.0, "Quick actions");
	double quickW = (CONTROL_W - 42.0) * 0.5;
	veilUiDrawButton(
		c,
		t,
		(VeilRect){ 16.0, 323.0, quickW, 42.0 },
		"Turn off display",
		VEIL_BTN_PRIMARY,
		true,
		VEIL_ICON_MONITOR,
		gHoveredZone == 6,
		false
	);
	veilUiDrawButton(
		c,
		t,
		(VeilRect){ 26.0 + quickW, 323.0, quickW, 42.0 },
		"Suspend now",
		VEIL_BTN_SECONDARY,
		true,
		VEIL_ICON_MOON,
		gHoveredZone == 7,
		false
	);
	double pwrW = (CONTROL_W - 52.0) / 3.0;
	static const VeilIconKind pwrIcons[3] = { VEIL_ICON_LOGOUT, VEIL_ICON_REBOOT, VEIL_ICON_POWER };
	static const char *pwrLabels[3] = { "Log out", "Reboot", "Power off" };

	for (int i = 0; i < 3; i++)
	{
		double bx = 16.0 + (double)i * (pwrW + 10.0);
		bool armed = ((int)gPowerArm == i + 1);
		veilUiDrawButton(
			c,
			t,
			(VeilRect){ bx, pwrY, pwrW, 44.0 },
			armed ? "Confirm" : pwrLabels[i],
			armed ? VEIL_BTN_DANGER : VEIL_BTN_SECONDARY,
			true,
			pwrIcons[i],
			gHoveredZone == (9 + i),
			false
		);
	}

		veilDrawText(c, t->fontFamily, 12.5, true, t->textSecondary, 16.0, 386.0, "System");
	veilRenderTargetEnd(gControlTarget, c);
}

static void applySliderAtX(VeilState *state, double mx, bool forceCommit)
{
	double frac = veilUiSliderFractionFromX(64.0, CONTROL_W - 96.0, mx);

	int pct = (int)(frac * 100.0 + 0.5);
	state->metrics.volumePercent = pct;
	state->metrics.volumeMuted = false;

	double now = veilAnimNowSec();
	if (forceCommit || (pct != gLastCommittedVol && (now - gLastVolCommitSec) >= 0.045))
	{
		veilSystemSetVolume(state, pct);
		gLastCommittedVol = pct;
		gLastVolCommitSec = now;
	}
	veilControlRender(state);
}

bool veilControlHandleEvent(VeilState *state, const XEvent *ev)
{
	if (!gOpen || gControlWin == None)
	{
		return false;
	}

	if (ev->xany.window != gControlWin)
	{
		if (ev->type == ButtonPress)
		{
			veilControlClose(state);
		}

		return false;
	}

	if (ev->type == FocusOut && ev->xfocus.mode == NotifyNormal)
	{
		veilControlClose(state);
		return true;
	}

	if (ev->type == KeyPress)
	{
		XKeyEvent kev = ev->xkey;
		KeySym sym = XLookupKeysym(&kev, 0);
		if (sym == XK_Escape)
		{
			veilControlClose(state);
			return true;
		}
	}

	if (ev->type == Expose && ev->xexpose.count == 0)
	{
		veilControlRender(state);
		return true;
	}

	if (ev->type == ButtonRelease && ev->xbutton.button == Button1)
	{
		int pendingQuickAction = gPendingQuickAction;
		gPendingQuickAction = -1;
		if (pendingQuickAction >= 0 && pendingQuickAction <= 1 &&
			ev->xbutton.y >= 323 && ev->xbutton.y <= 365)
		{
			double quickW = (CONTROL_W - 42.0) * 0.5;
			double mx = (double)ev->xbutton.x;
			if (pendingQuickAction == 0 && mx >= 16.0 && mx <= 16.0 + quickW)
			{
				veilPowerScreenOffNow(state->display);
			}
			else if (pendingQuickAction == 1 && mx >= 26.0 + quickW && mx <= CONTROL_W - 16.0)
			{
				veilControlClose(state);
				veilPowerSuspendNow(state->config.suspendCommand);
			}
		}
		if (gDraggingVol)
		{
			gDraggingVol = false;
			applySliderAtX(state, (double)ev->xbutton.x, true);
			state->needsRedraw = true;
		}
		if (gLastCursor == VEIL_CURSOR_GRABBING)
		{
			gLastCursor = VEIL_CURSOR_HAND;
			veilX11SetWindowCursor(state, gControlWin, VEIL_CURSOR_HAND);
		}
		return true;
	}

	if (ev->type == MotionNotify)
	{
		XEvent latest = *ev;
		while (XCheckTypedWindowEvent(state->display, gControlWin, MotionNotify, &latest))
		{
		}
		double mx = (double)latest.xmotion.x;
		double my = (double)latest.xmotion.y;
		if (gDraggingVol)
		{
			if (gLastCursor != VEIL_CURSOR_GRABBING)
			{
				gLastCursor = VEIL_CURSOR_GRABBING;
				veilX11SetWindowCursor(state, gControlWin, VEIL_CURSOR_GRABBING);
			}
			applySliderAtX(state, mx, false);
			return true;
		}

		double tileW = (CONTROL_W - 42.0) * 0.5;
		int zone = -1;
		if (my >= 76.0 && my <= 104.0)
		{
			if (mx >= 24.0 && mx <= 56.0)
			{
				zone = 0;
			}
			else if (mx >= 58.0 && mx <= CONTROL_W - 24.0)
			{
				zone = 1;
			}
		}
		else if (my >= 122.0 && my <= 178.0)
		{
			if (mx >= 16.0 && mx <= 16.0 + tileW)
			{
				zone = 2;
			}
			else if (mx >= 26.0 + tileW && mx <= CONTROL_W - 16.0)
			{
				zone = 3;
			}
		}
		else if (my >= 188.0 && my <= 244.0)
		{
			if (mx >= 16.0 && mx <= 16.0 + tileW)
			{
				zone = 4;
			}
			else if (mx >= 26.0 + tileW && mx <= CONTROL_W - 16.0)
			{
				zone = 5;
			}
		}
		else if (my >= 254.0 && my <= 294.0 && mx >= 16.0 && mx <= CONTROL_W - 16.0)
		{
			zone = 8;
		}
		else if (my >= 323.0 && my <= 365.0)
		{
			double quickW = (CONTROL_W - 42.0) * 0.5;
			if (mx >= 16.0 && mx <= 16.0 + quickW)
			{
				zone = 6;
			}
			else if (mx >= 26.0 + quickW && mx <= CONTROL_W - 16.0)
			{
				zone = 7;
			}
		}
		else if (my >= 394.0 && my <= 438.0)
		{
			double pwrW = (CONTROL_W - 52.0) / 3.0;
			for (int i = 0; i < 3; i++)
			{
				double bx = 16.0 + (double)i * (pwrW + 10.0);
				if (mx >= bx && mx <= bx + pwrW)
				{
					zone = 9 + i;
					break;
				}
			}
		}

		if (zone != gHoveredZone)
		{
			gHoveredZone = zone;
			veilControlRender(state);
		}
		VeilCursorKind cur = zone >= 0 ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT;
		if (cur != gLastCursor)
		{
			gLastCursor = cur;
			veilX11SetWindowCursor(state, gControlWin, cur);
		}
		return true;
	}

	if (ev->type == ButtonPress && ev->xbutton.button == Button1)
	{
		gPendingQuickAction = -1;
		double mx = (double)ev->xbutton.x;
		double my = (double)ev->xbutton.y;

		if (my >= 76.0 && my <= 104.0)
		{
			if (mx >= 24.0 && mx <= 56.0)
			{
				veilSystemToggleMute(state);
				veilControlRender(state);
				return true;
			}

			if (mx >= 58.0 && mx <= CONTROL_W - 24.0)
			{
				gDraggingVol = true;
				applySliderAtX(state, mx, true);
				return true;
			}
		}

		double tileW = (CONTROL_W - 42.0) * 0.5;
		if (my >= 122.0 && my <= 178.0)
		{
			if (mx >= 16.0 && mx <= 16.0 + tileW)
			{
				veilSystemToggleWifi(state);
				veilControlRender(state);
				return true;
			}

			if (mx >= 26.0 + tileW && mx <= CONTROL_W - 16.0)
			{
				state->config.themeMode = state->config.themeMode == VEIL_THEME_DARK ? VEIL_THEME_LIGHT : VEIL_THEME_DARK;
				veilTokensResolve(&state->config, &state->tokens);
				veilConfigSave(&state->config);
				state->needsThemeApply = true;
				state->needsRedraw = true;
				veilControlRender(state);
				return true;
			}
		}

		if (my >= 188.0 && my <= 244.0)
		{
			if (mx >= 16.0 && mx <= 16.0 + tileW)
			{
				state->config.dockVisibility = (VeilDockVisibility)(((int)state->config.dockVisibility + 1) % 3);
				veilConfigSave(&state->config);
				state->needsDockRebuild = true;
				state->needsRedraw = true;
				veilControlRender(state);
				return true;
			}

			if (mx >= 26.0 + tileW && mx <= CONTROL_W - 16.0)
			{
				state->config.reducedMotion = !state->config.reducedMotion;
				veilConfigSave(&state->config);
				state->needsThemeApply = true;
				state->needsRedraw = true;
				veilControlRender(state);
				return true;
			}
		}

		if (my >= 254.0 && my <= 294.0 && mx >= 16.0 && mx <= CONTROL_W - 16.0)
		{
			veilControlClose(state);
			if (gCallbacks.onOpenSettings != NULL)
			{
				gCallbacks.onOpenSettings(state, gMonitorIndex);
			}

			return true;
		}

		if (my >= 323.0 && my <= 365.0)
		{
			double quickW = (CONTROL_W - 42.0) * 0.5;
			if (mx >= 16.0 && mx <= 16.0 + quickW)
			{
				gPendingQuickAction = 0;
				return true;
			}
			if (mx >= 26.0 + quickW && mx <= CONTROL_W - 16.0)
			{
				gPendingQuickAction = 1;
				return true;
			}
		}

		if (my >= 394.0 && my <= 438.0)
		{
			double pwrW = (CONTROL_W - 52.0) / 3.0;
			for (int i = 0; i < 3; i++)
			{
				double bx = 16.0 + (double)i * (pwrW + 10.0);
				if (mx >= bx && mx <= bx + pwrW)
				{
					PowerArmState clicked = (PowerArmState)(i + 1);
					if (gPowerArm == clicked)
					{
						veilControlClose(state);
						if (clicked == POWER_ARM_LOGOUT)
						{
							const char *wmPidEnv = getenv("GELLIUM_WM_PID");
							if (wmPidEnv != NULL && wmPidEnv[0] != '\0')
							{
								pid_t wmPid = (pid_t)atoi(wmPidEnv);
								if (wmPid > 1)
								{
									kill(wmPid, SIGTERM);
								}
							}

							state->running = false;
						}
						else if (clicked == POWER_ARM_REBOOT)
						{
							veilPowerRebootNow(state->config.rebootCommand);
						}
						else if (clicked == POWER_ARM_OFF)
						{
							veilPowerPoweroffNow(state->config.poweroffCommand);
						}
					}
					else
					{
						gPowerArm = clicked;
						veilControlRender(state);
					}

					return true;
				}
			}
		}

		gPowerArm = POWER_ARM_NONE;
		veilControlRender(state);
		return true;
	}

	return true;
}

void veilControlDestroy(VeilState *state)
{
	veilControlClose(state);
	if (gControlTarget != NULL)
	{
		veilRenderTargetDestroy(gControlTarget);
		gControlTarget = NULL;
	}

	if (gControlWin != None && state->display != NULL)
	{
		XDestroyWindow(state->display, gControlWin);
		gControlWin = None;
	}
}
