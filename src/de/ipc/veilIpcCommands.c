#include "ipc/veilIpcCommands.h"

#include "components/boot/veilBoot.h"
#include "components/control/veilControl.h"
#include "components/dock/veilDock.h"
#include "components/launcher/veilLauncher.h"
#include "components/osd/veilOsd.h"
#include "components/perf/veilPerfHud.h"
#include "services/notify/veilNotifyService.h"
#include "components/switcher/veilSwitcher.h"
#include "renderer/veilRenderer.h"
#include "services/apps/veilApps.h"
#include "services/media/veilMedia.h"
#include "services/snap/veilSnap.h"
#include "services/system/veilSystem.h"
#include "services/system/veilKeyboard.h"
#include "services/x11/veilX11.h"
#include "utils/veilExec.h"

#include <X11/Xatom.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

void veilIpcLaunchSettings(VeilState *state, int monitorIndex)
{
	if (state != NULL && state->display != NULL)
	{
		Atom atom = XInternAtom(state->display, "_GELLIUM_SETTINGS_WIN", False);
		Atom actualType = None;
		int actualFormat = 0;
		unsigned long nitems = 0;
		unsigned long bytesAfter = 0;
		unsigned char *prop = NULL;
		if (XGetWindowProperty(state->display, state->root, atom, 0, 1, False, XA_WINDOW, &actualType, &actualFormat, &nitems, &bytesAfter, &prop) == Success && prop != NULL)
		{
			if (actualType == XA_WINDOW && actualFormat == 32 && nitems == 1)
			{
				Window win = *(Window *)prop;
				XWindowAttributes attr;
				if (win != None && XGetWindowAttributes(state->display, win, &attr) != 0)
				{
					XMapRaised(state->display, win);
					Atom activeAtom = XInternAtom(state->display, "_NET_ACTIVE_WINDOW", False);
					XEvent xev;
					memset(&xev, 0, sizeof(xev));
					xev.type = ClientMessage;
					xev.xclient.window = win;
					xev.xclient.message_type = activeAtom;
					xev.xclient.format = 32;
					xev.xclient.data.l[0] = 2;
					xev.xclient.data.l[1] = CurrentTime;
					XSendEvent(state->display, state->root, False, SubstructureRedirectMask | SubstructureNotifyMask, &xev);
					XFlush(state->display);
					XFree(prop);
					return;
				}
			}
			XFree(prop);
		}
	}

	char exeBuf[VEIL_PATH_MAX];
	const char *exe = "gellium-settings";
	if (state != NULL && state->executablePath[0] != '\0')
	{
		const char *slash = strrchr(state->executablePath, '/');
		if (slash != NULL)
		{
			size_t dirLen = (size_t)(slash - state->executablePath);
			if (dirLen + 1 + strlen("gellium-settings") < sizeof(exeBuf))
			{
				memcpy(exeBuf, state->executablePath, dirLen);
				exeBuf[dirLen] = '/';
				strcpy(exeBuf + dirLen + 1, "gellium-settings");
				exe = exeBuf;
			}
		}
	}

	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = state->cursorMonitorIndex >= 0 ? state->cursorMonitorIndex : state->primaryMonitorIndex;
	}
	char monBuf[16];
	snprintf(monBuf, sizeof(monBuf), "%d", monitorIndex);
	char *argv[] = { (char *)exe, "--monitor", monBuf, NULL };
	veilExecSpawnArgv(argv);
}

static pid_t queryLocatorPid(VeilState *state)
{
	if (state == NULL || state->display == NULL || state->root == None)
	{
		return 0;
	}
	Atom atom = XInternAtom(state->display, "_GELLIUM_LOCATOR_PID", False);
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long nitems = 0;
	unsigned long bytesAfter = 0;
	unsigned char *prop = NULL;
	if (XGetWindowProperty(state->display, state->root, atom, 0, 1, False, XA_CARDINAL, &actualType, &actualFormat, &nitems, &bytesAfter, &prop) != Success || prop == NULL)
	{
		return 0;
	}
	pid_t pid = 0;
	if (actualType == XA_CARDINAL && actualFormat == 32 && nitems == 1)
	{
		unsigned long raw = *(unsigned long *)prop;
		if (raw > 1 && kill((pid_t)raw, 0) == 0)
		{
			pid = (pid_t)raw;
		}
		else
		{
			XDeleteProperty(state->display, state->root, atom);
			XFlush(state->display);
		}
	}
	XFree(prop);
	return pid;
}

static int gLocatorMonitorIndex = -1;

bool veilIpcIsLocatorOpen(VeilState *state)
{
	return queryLocatorPid(state) > 0;
}

int veilIpcLocatorMonitor(VeilState *state)
{
	if (!veilIpcIsLocatorOpen(state))
	{
		return -1;
	}
	return gLocatorMonitorIndex;
}

void veilIpcCloseLocator(VeilState *state)
{
	pid_t pid = queryLocatorPid(state);
	if (pid > 0)
	{
		kill(pid, SIGTERM);
		Atom atom = XInternAtom(state->display, "_GELLIUM_LOCATOR_PID", False);
		XDeleteProperty(state->display, state->root, atom);
		XFlush(state->display);
	}
}

void veilIpcToggleLocator(VeilState *state, int monitorIndex)
{
	if (queryLocatorPid(state) > 0)
	{
		veilIpcCloseLocator(state);
		return;
	}

	char exeBuf[VEIL_PATH_MAX];
	const char *exe = "gellium-locator";
	if (state != NULL && state->executablePath[0] != '\0')
	{
		const char *slash = strrchr(state->executablePath, '/');
		if (slash != NULL)
		{
			size_t dirLen = (size_t)(slash - state->executablePath);
			if (dirLen + 1 + strlen("gellium-locator") < sizeof(exeBuf))
			{
				memcpy(exeBuf, state->executablePath, dirLen);
				exeBuf[dirLen] = '/';
				strcpy(exeBuf + dirLen + 1, "gellium-locator");
				exe = exeBuf;
			}
		}
	}

	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = state->cursorMonitorIndex >= 0 ? state->cursorMonitorIndex : state->primaryMonitorIndex;
	}
	gLocatorMonitorIndex = monitorIndex;
	char monBuf[16];
	snprintf(monBuf, sizeof(monBuf), "%d", monitorIndex);
	char *argv[] = { (char *)exe, "--monitor", monBuf, NULL };
	veilExecSpawnArgv(argv);
}

static void formatStatus(const VeilState *state, char *out, int outSize)
{
	const char *theme = state->config.themeMode == VEIL_THEME_LIGHT ? "Light" : "Dark";
	const char *accent = veilTokensAccentLabel(state->config.accentId);
	const char *dockVis = "Always";
	if (state->config.dockVisibility == VEIL_DOCK_VIS_INTELLIGENT)
	{
		dockVis = "Intelligent";
	}
	else if (state->config.dockVisibility == VEIL_DOCK_VIS_AUTOHIDE)
	{
		dockVis = "Auto-Hide";
	}

	const char *primaryName = "Unknown";
	if (state->primaryMonitorIndex >= 0 && state->primaryMonitorIndex < state->monitorCount)
	{
		primaryName = state->monitors[state->primaryMonitorIndex].name;
	}

	const char *wmPid = getenv("GELLIUM_WM_PID");
	const char *wmKind = (wmPid != NULL && wmPid[0] != '\0') ? "gellium-wm" : "none";
	const char *compKind = (wmPid != NULL && wmPid[0] != '\0') ? "native (gellium-wm)" : "none";
	const char *compPid = (wmPid != NULL && wmPid[0] != '\0') ? wmPid : "n/a";
	const char *backendName = veilRendererBackendLabel(veilRendererGetBackend(state->renderer));
	const char *deviceName = veilRendererGetDeviceName(state->renderer);

	snprintf(
		out,
		(size_t)outSize,
		"GelliumDE Status\n"
		"  Theme:      %s (Accent: %s, Opacity: %.0f%%)\n"
		"  Renderer:   %s (%s, Mode: %s)\n"
		"  Motion:     %s\n"
		"  Displays:   %d connected (Primary: %s)\n"
		"  Windows:    %d managed (Active: %s)\n"
		"  Alt+Tab:    %s displays%s\n"
		"  Dock:       %s (Icon: %dpx, %s displays)\n"
		"  WM:         %s (PID: %s)\n"
		"  Compositor: %s (PID: %s)",
		theme,
		accent,
		state->config.glassOpacity * 100.0,
		backendName,
		deviceName,
		veilRendererModeLabel(state->config.renderMode),
		state->config.reducedMotion ? "Reduced" : "Full",
		state->monitorCount,
		primaryName,
		state->clientCount,
		state->activeTitle[0] != '\0' ? state->activeTitle : "Desktop",
		state->config.switcherAllMonitors ? "all" : "active",
		state->config.switcherShowMinimized ? ", +min" : "",
		dockVis,
		state->config.dockIconSize,
		state->config.dockAllMonitors ? "all" : "per-display",
		wmKind,
		wmPid ? wmPid : "n/a",
		compKind,
		compPid
	);
}

static void formatMonitors(const VeilState *state, char *out, int outSize)
{
	int pos = snprintf(out, (size_t)outSize, "Monitors (%d):", state->monitorCount);
	for (int i = 0; i < state->monitorCount && pos < outSize - 1; i++)
	{
		const VeilMonitor *m = &state->monitors[i];
		pos += snprintf(
			out + pos,
			(size_t)(outSize - pos),
			"\n  [%d] %-12s %dx%d+%d+%d%s",
			i,
			m->name,
			m->width,
			m->height,
			m->x,
			m->y,
			i == state->primaryMonitorIndex ? " (primary)" : ""
		);
	}
}

static void formatWindows(const VeilState *state, char *out, int outSize)
{
	int pos = snprintf(out, (size_t)outSize, "Windows (%d):", state->clientCount);
	for (int i = 0; i < state->clientCount && pos < outSize - 1; i++)
	{
		const VeilClientWindow *c = &state->clients[i];
		const char *flags = c->active ? "*" : (c->minimized ? "-" : " ");
		pos += snprintf(
			out + pos,
			(size_t)(outSize - pos),
			"\n  %s 0x%07lx  %-16s  %s",
			flags,
			(unsigned long)c->xid,
			c->wmClass[0] != '\0' ? c->wmClass : "-",
			c->title
		);
	}
}

static const char *activeWinLabel(const VeilState *state)
{
	return state->activeTitle[0] != '\0' ? state->activeTitle : "active window";
}

void veilIpcDispatch(VeilState *state, const char *cmd, VeilResumeFn onResume, char *replyOut, int replySize)
{
	veilX11UpdatePointer(state);
	int mon = state->cursorMonitorIndex;
	const char *monName = (mon >= 0 && mon < state->monitorCount) ? state->monitors[mon].name : "primary";

	if (strcmp(cmd, "status") == 0)
	{
		veilX11RefreshWindows(state);
		formatStatus(state, replyOut, replySize);
	}
	else if (strcmp(cmd, "monitors") == 0)
	{
		veilX11RefreshMonitors(state);
		formatMonitors(state, replyOut, replySize);
	}
	else if (strcmp(cmd, "windows") == 0)
	{
		veilX11RefreshWindows(state);
		formatWindows(state, replyOut, replySize);
	}
	else if (strcmp(cmd, "launcher") == 0)
	{
		bool wasOpen = veilIpcIsLocatorOpen(state);
		veilSwitcherClose(state, false);
		veilLauncherClose(state);
		veilControlClose(state);
		veilIpcToggleLocator(state, mon);
		snprintf(replyOut, (size_t)replySize, "Locator %s on %s", wasOpen ? "closed" : "opened", monName);
	}
	else if (strcmp(cmd, "locator") == 0)
	{
		bool wasOpen = veilIpcIsLocatorOpen(state);
		veilSwitcherClose(state, false);
		veilLauncherClose(state);
		veilControlClose(state);
		veilIpcToggleLocator(state, mon);
		snprintf(replyOut, (size_t)replySize, "Locator %s on %s", wasOpen ? "closed" : "opened", monName);
	}
	else if (strcmp(cmd, "run") == 0)
	{
		veilSwitcherClose(state, false);
		veilIpcCloseLocator(state);
		veilControlClose(state);
		veilLauncherToggleCommand(state, mon);
		snprintf(replyOut, (size_t)replySize, "Run dialog %s on %s", veilLauncherIsOpen() ? "opened" : "closed", monName);
	}
	else if (strcmp(cmd, "control") == 0)
	{
		veilSwitcherClose(state, false);
		veilLauncherClose(state);
		veilIpcCloseLocator(state);
		veilControlToggle(state, mon);
		snprintf(replyOut, (size_t)replySize, "Control Center %s on %s", veilControlIsOpen() ? "opened" : "closed", monName);
	}
	else if (strcmp(cmd, "settings") == 0)
	{
		veilSwitcherClose(state, false);
		veilLauncherClose(state);
		veilIpcCloseLocator(state);
		veilControlClose(state);
		veilIpcLaunchSettings(state, mon);
		snprintf(replyOut, (size_t)replySize, "Settings opened on %s", monName);
	}
	else if (strcmp(cmd, "bootscreen") == 0)
	{
		veilSwitcherClose(state, false);
		veilLauncherClose(state);
		veilControlClose(state);
		if (veilBootStart(state, true))
		{
			snprintf(replyOut, (size_t)replySize, "Boot screen started");
		}
		else
		{
			snprintf(replyOut, (size_t)replySize, "Failed to start boot screen");
		}
	}
	else if (strcmp(cmd, "switcher-next") == 0)
	{
		veilLauncherClose(state);
		veilControlClose(state);
		veilSwitcherTrigger(state, mon, 1, false, replyOut, replySize);
	}
	else if (strcmp(cmd, "switcher-prev") == 0)
	{
		veilLauncherClose(state);
		veilControlClose(state);
		veilSwitcherTrigger(state, mon, -1, false, replyOut, replySize);
	}
	else if (strcmp(cmd, "switcher-alt-next") == 0)
	{
		veilLauncherClose(state);
		veilControlClose(state);
		veilSwitcherTrigger(state, mon, 1, true, replyOut, replySize);
	}
	else if (strcmp(cmd, "switcher-alt-prev") == 0)
	{
		veilLauncherClose(state);
		veilControlClose(state);
		veilSwitcherTrigger(state, mon, -1, true, replyOut, replySize);
	}
	else if (strcmp(cmd, "switcher-close") == 0)
	{
		veilSwitcherClose(state, false);
		snprintf(replyOut, (size_t)replySize, "Switcher closed");
	}
	else if (strcmp(cmd, "restart") == 0)
	{
		state->needsRestart = true;
		state->running = false;
		snprintf(replyOut, (size_t)replySize, "Restarting GelliumDE (WM + Shell)...");
	}
	else if (strcmp(cmd, "apply-keyboard") == 0)
	{
		veilConfigLoad(&state->config);
		veilSystemUpdateConfig(&state->config);
		if (veilKeyboardLayoutApplyConfig(state))
		{
			snprintf(replyOut, (size_t)replySize, "Keyboard layouts applied");
		}
		else
		{
			snprintf(replyOut, (size_t)replySize, "Failed to apply keyboard layouts");
		}
	}
	else if (strcmp(cmd, "layout-toggle") == 0)
	{
		veilKeyboardLayoutToggle(state);
		snprintf(replyOut, (size_t)replySize, "Keyboard layout toggled");
	}
	else if (strcmp(cmd, "layout-gesture-start") == 0)
	{
		veilKeyboardLayoutGestureStart(state);
		snprintf(replyOut, (size_t)replySize, "Keyboard layout gesture started");
	}
	else if (strcmp(cmd, "layout-gesture-next") == 0)
	{
		veilKeyboardLayoutGestureNext(state);
		snprintf(replyOut, (size_t)replySize, "Keyboard layout gesture next");
	}
	else if (strcmp(cmd, "layout-gesture-end") == 0)
	{
		veilKeyboardLayoutGestureEnd(state);
		snprintf(replyOut, (size_t)replySize, "Keyboard layout gesture ended");
	}
	else if (strcmp(cmd, "resume-refresh") == 0)
	{
		if (onResume)
		{
			onResume(state);
		}
		snprintf(replyOut, (size_t)replySize, "Refreshed displays, keyboard, compositor, and shell");
	}
	else if (strcmp(cmd, "reload") == 0)
	{
		VeilRenderMode prevMode = state->config.renderMode;
		veilConfigLoad(&state->config);
		veilSystemUpdateConfig(&state->config);
		veilSystemRefreshClock(state);
		if (!veilStateLoadLanguage(state))
		{
			fprintf(stderr, "gellium-shell: failed to load language catalogs\n");
		}
		veilTokensResolve(&state->config, &state->tokens);
		veilAppsLoadAll(state);
		veilAppsSeedDefaultPins(state);
		veilX11RefreshMonitors(state);
		if (state->config.renderMode != prevMode)
		{
			state->needsRendererRebuild = true;
		}
		state->needsLayoutRebuild = true;
		if (state->config.wallpaperPreset != VEIL_WALLPAPER_CUSTOM)
		{
			state->needsWallpaperApply = true;
		}
		state->needsThemeApply = true;
		state->needsRedraw = true;
		snprintf(
			replyOut,
			(size_t)replySize,
			"Reloaded config (Theme: %s, Accent: %s, Displays: %d)",
			state->config.themeMode == VEIL_THEME_LIGHT ? "Light" : "Dark",
			veilTokensAccentLabel(state->config.accentId),
			state->monitorCount
		);
	}
	else if (strcmp(cmd, "theme-toggle") == 0)
	{
		state->config.themeMode = state->config.themeMode == VEIL_THEME_DARK ? VEIL_THEME_LIGHT : VEIL_THEME_DARK;
		state->themeFrom = state->tokens;
		veilTokensResolve(&state->config, &state->themeTarget);
		if (state->config.reducedMotion)
		{
			state->tokens = state->themeTarget;
			state->themeAnimProgress = 1.0;
		}
		else
		{
			state->themeAnimProgress = 0.0;
		}
		veilConfigSave(&state->config);
		if (state->config.wallpaperPreset != VEIL_WALLPAPER_CUSTOM)
		{
			state->needsWallpaperApply = true;
		}
		state->needsThemeApply = true;
		state->needsRedraw = true;
		snprintf(
			replyOut,
			(size_t)replySize,
			"Theme switched to %s (Accent: %s)",
			state->config.themeMode == VEIL_THEME_LIGHT ? "Light" : "Dark",
			veilTokensAccentLabel(state->config.accentId)
		);
	}
	else if (strcmp(cmd, "snap-left") == 0)
	{
		veilSnapApplyActive(state, VEIL_SNAP_LEFT);
		snprintf(replyOut, (size_t)replySize, "Snapped '%s' -> Left", activeWinLabel(state));
	}
	else if (strcmp(cmd, "snap-right") == 0)
	{
		veilSnapApplyActive(state, VEIL_SNAP_RIGHT);
		snprintf(replyOut, (size_t)replySize, "Snapped '%s' -> Right", activeWinLabel(state));
	}
	else if (strcmp(cmd, "snap-max") == 0)
	{
		veilSnapApplyActive(state, VEIL_SNAP_MAXIMIZE);
		snprintf(replyOut, (size_t)replySize, "Maximized '%s'", activeWinLabel(state));
	}
	else if (strcmp(cmd, "snap-toggle-max") == 0)
	{
		veilSnapToggleMaxActive(state);
		snprintf(replyOut, (size_t)replySize, "Toggled maximize on '%s'", activeWinLabel(state));
	}
	else if (strcmp(cmd, "snap-down") == 0)
	{
		veilSnapDownActive(state);
		snprintf(replyOut, (size_t)replySize, "Restored/minimized '%s'", activeWinLabel(state));
	}
	else if (strcmp(cmd, "snap-tl") == 0)
	{
		veilSnapApplyActive(state, VEIL_SNAP_TOP_LEFT);
		snprintf(replyOut, (size_t)replySize, "Snapped '%s' -> Top-Left", activeWinLabel(state));
	}
	else if (strcmp(cmd, "snap-tr") == 0)
	{
		veilSnapApplyActive(state, VEIL_SNAP_TOP_RIGHT);
		snprintf(replyOut, (size_t)replySize, "Snapped '%s' -> Top-Right", activeWinLabel(state));
	}
	else if (strcmp(cmd, "snap-bl") == 0)
	{
		veilSnapApplyActive(state, VEIL_SNAP_BOTTOM_LEFT);
		snprintf(replyOut, (size_t)replySize, "Snapped '%s' -> Bottom-Left", activeWinLabel(state));
	}
	else if (strcmp(cmd, "snap-br") == 0)
	{
		veilSnapApplyActive(state, VEIL_SNAP_BOTTOM_RIGHT);
		snprintf(replyOut, (size_t)replySize, "Snapped '%s' -> Bottom-Right", activeWinLabel(state));
	}
	else if (strcmp(cmd, "snap-center") == 0)
	{
		veilSnapApplyActive(state, VEIL_SNAP_CENTER);
		snprintf(replyOut, (size_t)replySize, "Centered '%s'", activeWinLabel(state));
	}
	else if (strcmp(cmd, "move-mon-prev") == 0)
	{
		veilSnapMoveMonitorActive(state, -1);
		snprintf(replyOut, (size_t)replySize, "Moved '%s' to previous display", activeWinLabel(state));
	}
	else if (strcmp(cmd, "move-mon-next") == 0)
	{
		veilSnapMoveMonitorActive(state, 1);
		snprintf(replyOut, (size_t)replySize, "Moved '%s' to next display", activeWinLabel(state));
	}
	else if (strcmp(cmd, "nudge-left") == 0)
	{
		veilSnapNudgeActive(state, -48, 0);
		snprintf(replyOut, (size_t)replySize, "Nudged '%s' left", activeWinLabel(state));
	}
	else if (strcmp(cmd, "nudge-right") == 0)
	{
		veilSnapNudgeActive(state, 48, 0);
		snprintf(replyOut, (size_t)replySize, "Nudged '%s' right", activeWinLabel(state));
	}
	else if (strcmp(cmd, "nudge-up") == 0)
	{
		veilSnapNudgeActive(state, 0, -48);
		snprintf(replyOut, (size_t)replySize, "Nudged '%s' up", activeWinLabel(state));
	}
	else if (strcmp(cmd, "nudge-down") == 0)
	{
		veilSnapNudgeActive(state, 0, 48);
		snprintf(replyOut, (size_t)replySize, "Nudged '%s' down", activeWinLabel(state));
	}
	else if (strcmp(cmd, "volume-up") == 0)
	{
		veilSystemAdjustVolume(state, 5);
		veilOsdShowVolume(state);
		snprintf(replyOut, (size_t)replySize, "Volume: %d%%", state->metrics.volumePercent);
	}
	else if (strcmp(cmd, "volume-down") == 0)
	{
		veilSystemAdjustVolume(state, -5);
		veilOsdShowVolume(state);
		snprintf(replyOut, (size_t)replySize, "Volume: %d%%", state->metrics.volumePercent);
	}
	else if (strcmp(cmd, "volume-mute") == 0)
	{
		veilSystemToggleMute(state);
		veilOsdShowVolume(state);
		snprintf(replyOut, (size_t)replySize, "Volume: %s", state->metrics.volumeMuted ? "Muted" : "Unmuted");
	}
	else if (strcmp(cmd, "media-toggle") == 0)
	{
		VeilMediaInfo mi;
		veilMediaQuery(&mi);
		veilMediaTogglePlayPause(&mi);
		veilOsdShowMedia(state);
		snprintf(replyOut, (size_t)replySize, "Media Play/Pause");
	}
	else if (strcmp(cmd, "media-next") == 0)
	{
		VeilMediaInfo mi;
		veilMediaQuery(&mi);
		veilMediaNext(&mi);
		veilOsdShowMedia(state);
		snprintf(replyOut, (size_t)replySize, "Media Next");
	}
	else if (strcmp(cmd, "media-prev") == 0)
	{
		VeilMediaInfo mi;
		veilMediaQuery(&mi);
		veilMediaPrev(&mi);
		veilOsdShowMedia(state);
		snprintf(replyOut, (size_t)replySize, "Media Previous");
	}
	else if (strcmp(cmd, "osd-show") == 0)
	{
		veilOsdShowVolume(state);
		snprintf(replyOut, (size_t)replySize, "OSD shown");
	}
	else if (strcmp(cmd, "perf") == 0)
	{
		state->config.perfOverlay = !state->config.perfOverlay;
		veilConfigSave(&state->config);
		veilPerfHudSync(state, state->nowSec);
		state->needsRedraw = true;
		snprintf(replyOut, (size_t)replySize, "Performance HUD: %s", state->config.perfOverlay ? "ON" : "OFF");
	}
	else if (strcmp(cmd, "sync-config") == 0)
	{
		veilConfigLoad(&state->config);
		veilSystemUpdateConfig(&state->config);
		veilSystemRefreshClock(state);
		if (!veilStateLoadLanguage(state))
		{
			fprintf(stderr, "gellium-shell: failed to load language catalogs\n");
		}
		state->themeFrom = state->tokens;
		veilTokensResolve(&state->config, &state->themeTarget);
		if (state->config.reducedMotion)
		{
			state->tokens = state->themeTarget;
			state->themeAnimProgress = 1.0;
		}
		else
		{
			state->themeAnimProgress = 0.0;
		}
		state->needsRedraw = true;
		snprintf(replyOut, (size_t)replySize, "Config synced");
	}
	else if (strncmp(cmd, "dock-drop-hover ", 16) == 0)
	{
		bool active = (atoi(cmd + 16) != 0);
		veilDockSetExternalDropHover(state, veilIpcLocatorMonitor(state), active);
		state->needsRedraw = true;
		snprintf(replyOut, (size_t)replySize, "Dock drop hover %s", active ? "on" : "off");
	}
	else if (strncmp(cmd, "dock-slot-new ", 14) == 0)
	{
		int slot = atoi(cmd + 14);
		bool ok = veilDockActivateSlot(state, mon, slot, true);
		snprintf(replyOut, (size_t)replySize, "Dock slot new %d: %s", slot, ok ? "ok" : "empty");
	}
	else if (strncmp(cmd, "dock-slot ", 10) == 0)
	{
		int slot = atoi(cmd + 10);
		bool ok = veilDockActivateSlot(state, mon, slot, false);
		snprintf(replyOut, (size_t)replySize, "Dock slot %d: %s", slot, ok ? "ok" : "empty");
	}
	else if (strcmp(cmd, "sync-theme") == 0)
	{
		veilConfigLoad(&state->config);
		veilSystemUpdateConfig(&state->config);
		veilSystemRefreshClock(state);
		if (!veilStateLoadLanguage(state))
		{
			fprintf(stderr, "gellium-shell: failed to load language catalogs\n");
		}
		state->themeFrom = state->tokens;
		veilTokensResolve(&state->config, &state->themeTarget);
		if (state->config.reducedMotion)
		{
			state->tokens = state->themeTarget;
			state->themeAnimProgress = 1.0;
		}
		else
		{
			state->themeAnimProgress = 0.0;
		}
		if (state->config.wallpaperPreset != VEIL_WALLPAPER_CUSTOM)
		{
			state->needsWallpaperApply = true;
		}
		state->needsThemeApply = true;
		state->needsRedraw = true;
		snprintf(replyOut, (size_t)replySize, "Theme synced");
	}
	else if (strcmp(cmd, "sync-topbar") == 0)
	{
		veilConfigLoad(&state->config);
		veilSystemUpdateConfig(&state->config);
		veilSystemRefreshClock(state);
		state->needsTopBarRebuild = true;
		state->needsRedraw = true;
		snprintf(replyOut, (size_t)replySize, "Top bar synced");
	}
	else if (strcmp(cmd, "sync-dock") == 0)
	{
		veilConfigLoad(&state->config);
		veilSystemUpdateConfig(&state->config);
		state->needsDockRebuild = true;
		state->needsRedraw = true;
		snprintf(replyOut, (size_t)replySize, "Dock synced");
	}
	else if (strcmp(cmd, "sync-layout") == 0)
	{
		veilConfigLoad(&state->config);
		veilSystemUpdateConfig(&state->config);
		if (!veilStateLoadLanguage(state))
		{
			fprintf(stderr, "gellium-shell: failed to load language catalogs\n");
		}
		state->needsLayoutRebuild = true;
		state->needsRedraw = true;
		snprintf(replyOut, (size_t)replySize, "Layout synced");
	}
	else if (strcmp(cmd, "sync-renderer") == 0)
	{
		veilConfigLoad(&state->config);
		veilSystemUpdateConfig(&state->config);
		if (!veilStateLoadLanguage(state))
		{
			fprintf(stderr, "gellium-shell: failed to load language catalogs\n");
		}
		veilTokensResolve(&state->config, &state->tokens);
		state->needsRendererRebuild = true;
		state->needsThemeApply = true;
		state->needsRedraw = true;
		snprintf(replyOut, (size_t)replySize, "Renderer synced");
	}
	else if (strcmp(cmd, "sync-wallpaper") == 0)
	{
		veilConfigLoad(&state->config);
		veilSystemUpdateConfig(&state->config);
		if (!veilStateLoadLanguage(state))
		{
			fprintf(stderr, "gellium-shell: failed to load language catalogs\n");
		}
		state->themeFrom = state->tokens;
		veilTokensResolve(&state->config, &state->themeTarget);
		if (state->config.reducedMotion)
		{
			state->tokens = state->themeTarget;
			state->themeAnimProgress = 1.0;
		}
		else
		{
			state->themeAnimProgress = 0.0;
		}
		state->needsWallpaperApply = true;
		snprintf(replyOut, (size_t)replySize, "Wallpaper synced");
	}
	else if (strcmp(cmd, "notify-test") == 0)
	{
		double timeoutSec = (double)(state->config.notifyTimeoutSec >= 2 ? state->config.notifyTimeoutSec : 5);
		veilNotifyServicePushLocal(state, "Gellium Settings", "Notification check", "Desktop notifications are active on this display.", timeoutSec);
		snprintf(replyOut, (size_t)replySize, "Test notification sent");
	}
	else if (strncmp(cmd, "watchdog-notify ", 16) == 0)
	{
		const char *payload = cmd + 16;
		const char *sep = strchr(payload, '|');
		if (sep != NULL)
		{
			char summary[128];
			size_t sumLen = (size_t)(sep - payload);
			if (sumLen >= sizeof(summary))
			{
				sumLen = sizeof(summary) - 1;
			}
			memcpy(summary, payload, sumLen);
			summary[sumLen] = '\0';
			veilNotifyServicePushLocal(state, "Gellium Watchdog", summary, sep + 1, 10.0);
		}
		else
		{
			veilNotifyServicePushLocal(state, "Gellium Watchdog", "Watchdog Recovery", payload, 10.0);
		}
		snprintf(replyOut, (size_t)replySize, "Watchdog notification sent");
	}
	else if (strcmp(cmd, "quit") == 0)
	{
		state->running = false;
		snprintf(replyOut, (size_t)replySize, "Stopping gellium-shell...");
	}
	else
	{
		snprintf(replyOut, (size_t)replySize, "ERR: unknown command '%s'. Run 'gellium-ctl help' for usage.", cmd);
	}
}
