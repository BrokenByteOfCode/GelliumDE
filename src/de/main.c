#define _POSIX_C_SOURCE 200809L

#include "ipc/veilIpcCommands.h"
#include "components/bar/veilBar.h"
#include "components/boot/veilBoot.h"
#include "components/control/veilControl.h"
#include "components/dock/veilDock.h"
#include "components/home/veilMobileHome.h"
#include "components/launcher/veilLauncher.h"
#include "components/layout/veilLayoutOverlay.h"
#include "components/notify/veilNotify.h"
#include "components/osd/veilOsd.h"
#include "components/perf/veilPerfHud.h"
#include "components/switcher/veilSwitcher.h"
#include "renderer/veilRenderer.h"
#include "services/apps/veilApps.h"
#include "services/autostart/veilAutostart.h"
#include "services/media/veilMedia.h"
#include "services/notify/veilNotifyService.h"
#include "services/power/veilPower.h"
#include "services/snap/veilSnap.h"
#include "services/system/veilAudioManager.h"
#include "services/system/veilSystem.h"
#include "services/system/veilKeyboard.h"
#include "services/theme/veilThemeSync.h"
#include "services/tray/veilTray.h"
#include "services/wallpaper/veilWallpaper.h"
#include "services/x11/veilX11.h"
#include "state/veilState.h"
#include "ui/x11/veilUiInputX11.h"
#include "utils/veilAnim.h"
#include "utils/veilWatchdog.h"
#include "utils/veilExec.h"

#include <X11/XKBlib.h>
#include <locale.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t gSignalStop = 0;

static void handleSignal(int sig)
{
	(void)sig;
	gSignalStop = 1;
}

static void onOpenSettings(VeilState *state, int monitorIndex)
{
	veilSwitcherClose(state, false);
	veilLauncherClose(state);
	veilIpcCloseLocator(state);
	veilControlClose(state);
	veilIpcLaunchSettings(state, monitorIndex);
}

static void onToggleLauncher(VeilState *state, int monitorIndex)
{
	veilSwitcherClose(state, false);
	veilLauncherClose(state);
	veilControlClose(state);
	veilIpcToggleLocator(state, monitorIndex);
}

static void onToggleLocator(VeilState *state, int monitorIndex)
{
	veilSwitcherClose(state, false);
	veilLauncherClose(state);
	veilControlClose(state);
	veilIpcToggleLocator(state, monitorIndex);
}

static void onToggleControl(VeilState *state, int monitorIndex)
{
	veilSwitcherClose(state, false);
	veilLauncherClose(state);
	veilIpcCloseLocator(state);
	veilControlToggle(state, monitorIndex);
}

static void runUserScriptSync(const char *relPath)
{
	char configDir[VEIL_PATH_MAX];
	veilConfigGetDir(configDir, (int)sizeof(configDir));

	char path[VEIL_PATH_MAX];
	snprintf(path, sizeof(path), "%.460s/%s", configDir, relPath);
	if (access(path, X_OK) != 0)
	{
		return;
	}

	pid_t pid = fork();
	if (pid == 0)
	{
		execl(path, path, (char *)NULL);
		_exit(127);
	}
	else if (pid > 0)
	{
		waitpid(pid, NULL, 0);
	}
}

static void handleSystemResume(VeilState *state)
{
	struct timespec delay = { 0, 400000000L };
	nanosleep(&delay, NULL);

	const char *sessionInitDone = getenv("GELLIUM_SESSION_INIT_DONE");
	if (sessionInitDone == NULL || strcmp(sessionInitDone, "1") != 0)
	{
		runUserScriptSync("displays.sh");
		runUserScriptSync("keyboard.sh");
	}

	veilX11RefreshMonitors(state);
	veilX11RefreshWindows(state);
	veilSystemRefreshAll(state);
	state->needsWallpaperApply = true;
	state->needsLayoutRebuild = true;
	state->needsRedraw = true;
}

int main(int argc, char **argv)
{
	bool noBootSplash = false;
	bool noAutostart = false;
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--no-boot-splash") == 0)
		{
			noBootSplash = true;
		}
		else if (strcmp(argv[i], "--no-autostart") == 0)
		{
			noAutostart = true;
		}
	}
	const char *noBootEnv = getenv("GELLIUM_NO_BOOT_SPLASH");
	if (noBootEnv != NULL && strcmp(noBootEnv, "1") == 0)
	{
		noBootSplash = true;
	}

	setlocale(LC_CTYPE, "");
	XInitThreads();
	signal(SIGINT, handleSignal);
	signal(SIGTERM, handleSignal);
	signal(SIGPIPE, SIG_IGN);

	VeilState state;
	veilStateInit(&state);
	veilWatchdogBeat("shell", "init");

	const char *sessionInitDone = getenv("GELLIUM_SESSION_INIT_DONE");
	if (sessionInitDone == NULL || strcmp(sessionInitDone, "1") != 0)
	{
		runUserScriptSync("displays.sh");
		runUserScriptSync("keyboard.sh");
	}

	ssize_t exeLen = readlink("/proc/self/exe", state.executablePath, sizeof(state.executablePath) - 1);
	if (exeLen > 0)
	{
		state.executablePath[exeLen] = '\0';
		const char *delSuffix = " (deleted)";
		size_t delLen = strlen(delSuffix);
		if ((size_t)exeLen > delLen && strcmp(state.executablePath + exeLen - delLen, delSuffix) == 0)
		{
			state.executablePath[exeLen - delLen] = '\0';
		}
	}
	else
	{
		snprintf(state.executablePath, sizeof(state.executablePath), "gellium-shell");
	}

	if (!veilX11Init(&state))
	{
		veilStateDestroy(&state);
		return 1;
	}

	state.renderer = veilRendererCreate(state.display, state.screen, state.config.renderMode);

	veilBootInit(&state);
	bool bootStarted = !noBootSplash && veilBootStart(&state, false);
	veilBootLog("main: exe=%s bootStarted=%d noBootSplash=%d", state.executablePath, bootStarted ? 1 : 0, noBootSplash ? 1 : 0);

	veilPowerInit(state.display, state.root);
	if (veilPowerGetBrightnessBackend() == VEIL_BRIGHTNESS_HARDWARE)
	{
		double hwPct = 100.0;
		if (veilPowerReadHardwareBrightness(&hwPct))
		{
			state.config.brightnessPercent = hwPct;
		}
	}
	else if (veilPowerGetBrightnessBackend() == VEIL_BRIGHTNESS_SOFTWARE_GAMMA && state.config.brightnessPercent < 99.5)
	{
		veilPowerSetBrightness(state.display, state.root, state.config.brightnessPercent);
	}
	veilPowerApplyDisplayTimeout(state.display, state.config.screenOffMinutes);

	veilAppsLoadAll(&state);
	veilAppsSeedDefaultPins(&state);
	veilSystemStartAsync(&state);
	veilKeyboardLayoutInit(&state);
	veilNotifyServiceInit(&state);

	char socketPath[VEIL_PATH_MAX];
	int ipcFd = veilIpcCreateServer(socketPath, (int)sizeof(socketPath));

	VeilBarCallbacks barCb = {
		onOpenSettings,
		onToggleLauncher,
		onToggleLocator,
		onToggleControl
	};
	VeilControlCallbacks ctrlCb = {
		onOpenSettings
	};

	veilBarInit(&state, barCb);
	veilTrayInit(&state);
	veilDockInit(&state);
	veilMobileHomeInit(&state);
	veilLauncherInit(&state);
	veilControlInit(&state, ctrlCb);
	veilSwitcherInit(&state);
	veilNotifyInit(&state);
	veilOsdInit(&state);
	veilLayoutOverlayInit(&state);
	veilPerfHudInit(&state);
	veilSnapInit(&state);

	veilWallpaperApply(&state);
	veilThemeSyncApply(&state);
	veilBarRebuild(&state);
	veilDockRebuild(&state);
	if (bootStarted && veilBootIsActive())
	{
		veilBarHideForBoot(&state);
		veilDockHideForBoot(&state);
		veilBootRaise(&state);
	}
	else
	{
		veilBarPlayEntrance(&state);
		veilDockPlayEntrance(&state);
	}
	veilBarRenderAll(&state);
	veilDockRenderAll(&state);

	if (!noAutostart)
	{
		veilAutostartRun(state.config.terminalCommand);
	}

	int xfd = ConnectionNumber(state.display);
	double lastFrame = veilAnimNowSec();
	double lastSuspendOffset = veilAnimBoottimeSec() - lastFrame;
	double lastClockTick = lastFrame;
	double lastPointerTick = lastFrame;
	double lastGeomTick = lastFrame;
	bool wasAnimating = false;
	bool hadInitialSystemSync = false;

	while (state.running && !gSignalStop)
	{
		int dbusFd = veilNotifyServiceGetFd();
		int audioFd = veilAudioManagerGetNotifyFd();
		int wpFd = veilWallpaperGetNotifyFd();
		struct pollfd fds[5];
		int nfds = 0;

		fds[nfds].fd = xfd;
		fds[nfds].events = POLLIN;
		fds[nfds].revents = 0;
		nfds++;

		int ipcSlot = -1;
		if (ipcFd >= 0)
		{
			ipcSlot = nfds;
			fds[nfds].fd = ipcFd;
			fds[nfds].events = POLLIN;
			fds[nfds].revents = 0;
			nfds++;
		}

		int dbusSlot = -1;
		if (dbusFd >= 0)
		{
			dbusSlot = nfds;
			fds[nfds].fd = dbusFd;
			fds[nfds].events = POLLIN;
			fds[nfds].revents = 0;
			nfds++;
		}

		int audioSlot = -1;
		if (audioFd >= 0)
		{
			audioSlot = nfds;
			fds[nfds].fd = audioFd;
			fds[nfds].events = POLLIN;
			fds[nfds].revents = 0;
			nfds++;
		}

		int wpSlot = -1;
		if (wpFd >= 0)
		{
			wpSlot = nfds;
			fds[nfds].fd = wpFd;
			fds[nfds].events = POLLIN;
			fds[nfds].revents = 0;
			nfds++;
		}

		int timeoutMs = 60;
		if (wasAnimating)
		{
			double elapsed = veilAnimNowSec() - lastFrame;
			double remainingMs = (1.0 / 120.0 - elapsed) * 1000.0;
			timeoutMs = remainingMs > 1.0 ? (int)remainingMs : 0;
		}
		int ready = poll(fds, (nfds_t)nfds, timeoutMs);
		if (ready < 0)
		{
			continue;
		}

		if (fds[0].revents & (POLLHUP | POLLERR))
		{
			state.running = false;
			break;
		}

		if (dbusSlot >= 0 && (fds[dbusSlot].revents & (POLLHUP | POLLERR)))
		{
			veilNotifyServiceShutdown();
		}

		if (audioSlot >= 0 && (fds[audioSlot].revents & POLLIN))
		{
			veilAudioManagerDrainNotify();
		}

		if (wpSlot >= 0 && (fds[wpSlot].revents & POLLIN))
		{
			veilWallpaperDrainNotify();
		}

		double now = veilAnimNowSec();
		double dt = now - lastFrame;
		if (dt < 0.0)
		{
			dt = 0.0;
		}

		lastFrame = now;
		state.nowSec = now;

		double curSuspendOffset = veilAnimBoottimeSec() - now;
		if (curSuspendOffset - lastSuspendOffset > 2.0)
		{
			lastSuspendOffset = curSuspendOffset;
			handleSystemResume(&state);
		}
		else if (curSuspendOffset < lastSuspendOffset)
		{
			lastSuspendOffset = curSuspendOffset;
		}

		if (ipcSlot >= 0 && (fds[ipcSlot].revents & POLLIN))
		{
			char cmd[128];
			int clientFd = -1;
			while ((clientFd = veilIpcAcceptCommand(ipcFd, cmd, (int)sizeof(cmd))) >= 0)
			{
				char reply[4096];
				reply[0] = '\0';
				veilIpcDispatch(&state, cmd, handleSystemResume, reply, (int)sizeof(reply));
				veilIpcReplyAndClose(clientFd, reply);
			}
		}

		veilNotifyServicePoll(&state);
		veilPerfHudSync(&state, now);

		while (XPending(state.display) > 0)
		{
			XEvent ev;
			XNextEvent(state.display, &ev);

			if (state.xkbEventBase > 0 && ev.type == state.xkbEventBase)
			{
				XkbEvent *xkbEv = (XkbEvent *)&ev;
				if (xkbEv->any.xkb_type == XkbNamesNotify)
				{
					veilKeyboardLayoutInvalidateCache();
				}
				veilKeyboardLayoutSync(&state);
				state.needsRedraw = true;
				continue;
			}

			if (veilX11HandleRootEvent(&state, &ev))
			{
				continue;
			}

			if (veilTrayHandleEvent(&state, &ev))
			{
				continue;
			}

			if (veilSwitcherHandleEvent(&state, &ev))
			{
				continue;
			}

			if (veilLauncherHandleEvent(&state, &ev))
			{
				continue;
			}
			if (veilMobileHomeHandleEvent(&state, &ev))
			{
				continue;
			}

			if (veilControlHandleEvent(&state, &ev))
			{
				continue;
			}

			if (veilNotifyHandleEvent(&state, &ev))
			{
				continue;
			}

			if (veilBootHandleEvent(&state, &ev))
			{
				continue;
			}

			if (veilOsdHandleEvent(&state, &ev))
			{
				continue;
			}

			if (veilLayoutOverlayHandleEvent(&state, &ev))
			{
				continue;
			}

			if (veilBarHandleEvent(&state, &ev))
			{
				continue;
			}

			veilDockHandleEvent(&state, &ev);
		}

		if (now - lastPointerTick >= 0.05)
		{
			lastPointerTick = now;
			veilX11UpdatePointer(&state);
		}
		veilWatchdogBeat("shell", "idle");

		if (!wasAnimating && now - lastGeomTick >= 0.50)
		{
			lastGeomTick = now;
			veilX11RefreshWindowGeometries(&state);
		}

		if (now - lastClockTick >= 1.0)
		{
			lastClockTick = now;
			veilSystemRefreshClock(&state);
			veilPowerTick(state.display, state.config.sleepMinutes, now, state.config.suspendCommand);
			state.needsRedraw = true;
		}

		int prevVol = state.metrics.volumePercent;
		bool prevMuted = state.metrics.volumeMuted;
		if (veilSystemSyncSnapshot(&state))
		{
			state.needsRedraw = true;
			if (hadInitialSystemSync &&
				!veilBootIsActive() &&
				(state.metrics.volumePercent != prevVol || state.metrics.volumeMuted != prevMuted))
			{
				veilOsdShowVolume(&state);
			}
			hadInitialSystemSync = true;
		}

		if (state.needsThemeApply)
		{
			veilWatchdogBeat("shell", "theme_sync");
			state.needsThemeApply = false;
			veilThemeSyncApply(&state);
		}

		if (state.needsWallpaperApply)
		{
			veilWatchdogBeat("shell", "wallpaper");
			state.needsWallpaperApply = false;
			veilWallpaperApply(&state);
		}

		if (state.needsRendererRebuild)
		{
			state.needsRendererRebuild = false;
			veilSnapDestroy(&state);
			veilPerfHudDestroy(&state);
			veilOsdDestroy(&state);
			veilNotifyDestroy(&state);
			veilLayoutOverlayDestroy(&state);
			veilSwitcherDestroy(&state);
			veilControlDestroy(&state);
			veilLauncherDestroy(&state);
			veilMobileHomeDestroy(&state);
			veilDockDestroy(&state);
			veilBootDestroy(&state);
			veilBarDestroy(&state);
			veilRendererDestroy(state.renderer);
			state.renderer = veilRendererCreate(state.display, state.screen, state.config.renderMode);
			veilPerfHudInit(&state);
			veilSnapInit(&state);
			veilOsdInit(&state);
			veilLayoutOverlayInit(&state);
			veilBootLog("main: needsLayoutRebuild bootActive=%d", veilBootIsActive() ? 1 : 0);
			veilBarRebuild(&state);
			veilDockRebuild(&state);
			veilMobileHomeRebuild(&state);
			if (veilBootIsActive())
			{
				veilBarHideForBoot(&state);
				veilDockHideForBoot(&state);
				veilBootRaise(&state);
			}
			state.needsRedraw = true;
		}

		if (state.needsLayoutRebuild)
		{
			state.needsLayoutRebuild = false;
			state.needsTopBarRebuild = false;
			state.needsDockRebuild = false;
			if (veilPowerGetBrightnessBackend() == VEIL_BRIGHTNESS_SOFTWARE_GAMMA && state.config.brightnessPercent < 99.5)
			{
				veilPowerSetBrightness(state.display, state.root, state.config.brightnessPercent);
			}
			veilBootLog("main: needsLayoutRebuild bootActive=%d", veilBootIsActive() ? 1 : 0);
			veilBarRebuild(&state);
			veilDockRebuild(&state);
			veilMobileHomeRebuild(&state);
			if (veilBootIsActive())
			{
				veilBarHideForBoot(&state);
				veilDockHideForBoot(&state);
				veilBootRaise(&state);
			}
			state.needsRedraw = true;
		}

		if (state.needsTopBarRebuild)
		{
			state.needsTopBarRebuild = false;
			veilBarResizeOrUpdate(&state);
			if (veilBootIsActive())
			{
				veilBarHideForBoot(&state);
				veilBootRaise(&state);
			}
			state.needsRedraw = true;
		}

		if (state.needsDockRebuild)
		{
			state.needsDockRebuild = false;
			veilDockResizeOrUpdate(&state);
			if (veilBootIsActive())
			{
				veilDockHideForBoot(&state);
				veilBootRaise(&state);
			}
			state.needsRedraw = true;
		}

		veilBarCheckActiveMonitor(&state);

		bool themeAnim = false;
		if (state.themeAnimProgress < 1.0)
		{
			if (state.config.reducedMotion)
			{
				state.themeAnimProgress = 1.0;
				state.tokens = state.themeTarget;
			}
			else
			{
				state.themeAnimProgress += dt / 0.28;
				if (state.themeAnimProgress >= 1.0)
				{
					state.themeAnimProgress = 1.0;
					state.tokens = state.themeTarget;
				}
				else
				{
					double inv = 1.0 - state.themeAnimProgress;
					double eased = 1.0 - inv * inv * inv;
					veilTokensLerp(&state.themeFrom, &state.themeTarget, eased, &state.tokens);
				}
			}
			state.needsRedraw = true;
			themeAnim = (state.themeAnimProgress < 1.0);
		}

		bool bootAnim = veilBootUpdate(&state, dt);
		bool wpAnim = veilWallpaperUpdate(&state, dt);
		bool barAnim = veilBarUpdate(&state, dt);
		bool dockAnim = veilDockUpdate(&state, dt);
		bool notifyAnim = veilNotifyUpdate(&state, dt);
		bool osdAnim = veilOsdUpdate(&state, dt);
		bool layoutAnim = veilLayoutOverlayUpdate(&state, dt);
		bool switcherAnim = veilSwitcherUpdate(&state, dt);
		bool launcherAnim = veilLauncherUpdate(&state, dt);
		bool mobileHomeAnim = veilMobileHomeUpdate(&state, dt);
		wasAnimating = themeAnim || bootAnim || wpAnim || barAnim || dockAnim || notifyAnim || osdAnim || layoutAnim || switcherAnim || launcherAnim || mobileHomeAnim;

		if (state.needsRedraw)
		{
			veilWatchdogBeat("shell", "render");
			state.needsRedraw = false;
			veilBarRenderAll(&state);
			veilDockRenderAll(&state);
			veilMobileHomeRender(&state);
			veilNotifyRender(&state);
			veilOsdRender(&state);
			veilLayoutOverlayRender(&state);
			veilSnapRenderPreview(&state);
			if (veilSwitcherIsOpen())
			{
				veilSwitcherRender(&state);
			}
			if (veilLauncherIsOpen())
			{
				veilLauncherRender(&state);
			}

			if (veilControlIsOpen())
			{
				veilControlRender(&state);
			}
		}
		else if (wasAnimating)
		{
			if (dockAnim)
			{
				veilDockRenderAll(&state);
			}

			if (notifyAnim)
			{
				veilNotifyRender(&state);
			}

			if (osdAnim)
			{
				veilOsdRender(&state);
			}

			if (switcherAnim)
			{
				veilSwitcherRender(&state);
			}

			if (launcherAnim && veilLauncherIsOpen())
			{
				veilLauncherRender(&state);
			}
		}
	}

	bool shouldRestart = state.needsRestart;
	char restartExe[VEIL_PATH_MAX];
	snprintf(restartExe, sizeof(restartExe), "%s", state.executablePath);

	veilSystemStopAsync();
	veilMediaShutdown();
	veilIpcCloseServer(ipcFd, socketPath);
	veilNotifyServiceShutdown();
	veilTrayShutdown(&state);
	veilPerfHudDestroy(&state);
	veilSnapDestroy(&state);
	veilLayoutOverlayDestroy(&state);
	veilOsdDestroy(&state);
	veilNotifyDestroy(&state);
	veilSwitcherDestroy(&state);
	veilControlDestroy(&state);
	veilLauncherDestroy(&state);
	veilMobileHomeDestroy(&state);
	veilDockDestroy(&state);
	veilBootDestroy(&state);
	veilBarDestroy(&state);
	veilInputX11Shutdown();
	veilRendererDestroy(state.renderer);
	state.renderer = NULL;
	veilWallpaperShutdown(&state);
	veilX11Shutdown(&state);
	veilStateDestroy(&state);

	if (shouldRestart)
	{
		const char *wmPidEnv = getenv("GELLIUM_WM_PID");
		if (wmPidEnv != NULL && wmPidEnv[0] != '\0')
		{
			pid_t wmPid = (pid_t)atoi(wmPidEnv);
			if (wmPid > 1)
			{
				kill(wmPid, SIGHUP);
			}
		}

		struct timespec waitWm = { 0, 180000000L };
		nanosleep(&waitWm, NULL);

		char *restartArgv[] = { restartExe, NULL };
		execv(restartExe, restartArgv);
		execvp("gellium-shell", restartArgv);
	}

	return 0;
}
