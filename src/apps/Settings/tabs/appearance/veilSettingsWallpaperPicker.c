#define _POSIX_C_SOURCE 200809L

#include "veilSettingsInternal.h"
#include "state/veilState.h"
#include "veilSettingsSearch.h"
#include "veilSettingsAbout.h"
#include "veilSettingsDisplays.h"
#include "veilSettingsKeyboard.h"
#include "veilSettingsPower.h"
#include "veilSettingsSound.h"
#include "veilSettingsNetwork.h"
#include "utils/veilLog.h"

#include <X11/keysym.h>

#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t gWallpaperPickerPid = -1;
static int gWallpaperPickerFd = -1;
static char gWallpaperError[160] = "";

const char *veilSettingsWallpaperPickerError(void)
{
	return gWallpaperError;
}

bool veilSettingsIsWallpaperPickerRunning(void)
{
	return gWallpaperPickerPid > 0;
}

void veilSettingsCleanupWallpaperPicker(void)
{
	if (gWallpaperPickerFd >= 0)
	{
		close(gWallpaperPickerFd);
		gWallpaperPickerFd = -1;
	}
	if (gWallpaperPickerPid > 0)
	{
		waitpid(gWallpaperPickerPid, NULL, WNOHANG);
		gWallpaperPickerPid = -1;
	}
}

void veilSettingsLaunchWallpaperPicker(const VeilState *state)
{
	if (gWallpaperPickerPid > 0)
	{
		return;
	}

	gWallpaperError[0] = '\0';
	int pipeFds[2];
	if (pipe(pipeFds) != 0)
	{
		veilLog("settings", "wallpaper picker pipe failed: %s", strerror(errno));
		snprintf(gWallpaperError, sizeof(gWallpaperError), "Failed to open picker pipe.");
		return;
	}

	char selfExe[1024];
	char siblingBin[1024];
	const char *bin = "gellium-canopener";
	const char *envBin = getenv("GELLIUM_CANOPENER_BIN");
	if (envBin != NULL && envBin[0] != '\0' && access(envBin, X_OK) == 0)
	{
		bin = envBin;
	}
	else
	{
		ssize_t len = readlink("/proc/self/exe", selfExe, sizeof(selfExe) - 1);
		bool foundSibling = false;
		if (len > 0)
		{
			selfExe[len] = '\0';
			char *dir = dirname(selfExe);
			int n = snprintf(siblingBin, sizeof(siblingBin), "%s/gellium-canopener", dir);
			if (n > 0 && (size_t)n < sizeof(siblingBin) && access(siblingBin, X_OK) == 0)
			{
				bin = siblingBin;
				foundSibling = true;
			}
		}
#ifdef GELLIUM_CANOPENER_BIN
		if (!foundSibling && access(GELLIUM_CANOPENER_BIN, X_OK) == 0)
		{
			bin = GELLIUM_CANOPENER_BIN;
			foundSibling = true;
		}
#endif
#ifdef GELLIUM_CANOPENER_BUILD_BIN
		if (!foundSibling && access(GELLIUM_CANOPENER_BUILD_BIN, X_OK) == 0)
		{
			bin = GELLIUM_CANOPENER_BUILD_BIN;
		}
#endif
	}

	veilLog("settings", "launching wallpaper picker: %s", bin);
	pid_t pid = fork();
	if (pid < 0)
	{
		veilLog("settings", "wallpaper picker fork failed: %s", strerror(errno));
		snprintf(gWallpaperError, sizeof(gWallpaperError), "Failed to fork gellium-canopener.");
		close(pipeFds[0]);
		close(pipeFds[1]);
		return;
	}

	if (pid == 0)
	{
		close(pipeFds[0]);
		dup2(pipeFds[1], STDOUT_FILENO);
		close(pipeFds[1]);

		const char *argv[10];
		int argc = 0;
		argv[argc++] = bin;
		argv[argc++] = "--mode";
		argv[argc++] = "open";
		argv[argc++] = "--title";
		argv[argc++] = "Choose Wallpaper";
		argv[argc++] = "--accept-label";
		argv[argc++] = "Use Image";
		argv[argc] = NULL;
		execvp(bin, (char *const *)argv);
		veilLog("settings", "execvp(%s) failed: %s", bin, strerror(errno));
		_exit(127);
	}

	close(pipeFds[1]);
	int flags = fcntl(pipeFds[0], F_GETFL, 0);
	if (flags >= 0)
	{
		fcntl(pipeFds[0], F_SETFL, flags | O_NONBLOCK);
	}
	gWallpaperPickerPid = pid;
	gWallpaperPickerFd = pipeFds[0];
	(void)state;
}

bool veilSettingsPollWallpaperPicker(VeilState *state)
{
	if (gWallpaperPickerPid <= 0)
	{
		return false;
	}

	int status = 0;
	pid_t done = waitpid(gWallpaperPickerPid, &status, WNOHANG);
	if (done <= 0)
	{
		return false;
	}

	char picked[VEIL_PATH_MAX];
	picked[0] = '\0';
	if (gWallpaperPickerFd >= 0)
	{
		ssize_t n = read(gWallpaperPickerFd, picked, sizeof(picked) - 1);
		if (n > 0)
		{
			picked[n] = '\0';
			picked[strcspn(picked, "\r\n")] = '\0';
		}
		close(gWallpaperPickerFd);
		gWallpaperPickerFd = -1;
	}
	gWallpaperPickerPid = -1;

	if (WIFEXITED(status))
	{
		int code = WEXITSTATUS(status);
		veilLog("settings", "wallpaper picker exited code=%d picked='%s'", code, picked);
		if (code == 0 && picked[0] != '\0')
		{
			gWallpaperError[0] = '\0';
			snprintf(state->config.wallpaperPath, sizeof(state->config.wallpaperPath), "%s", picked);
			state->config.wallpaperPreset = VEIL_WALLPAPER_CUSTOM;
			veilSettingsSaveConfig(state, "wallpaper path");
			state->needsWallpaperApply = true;
		}
		else if (code == 127)
		{
			snprintf(gWallpaperError, sizeof(gWallpaperError), "gellium-canopener not found (see %s)", veilLogFilePath());
		}
		else if (code != 1)
		{
			snprintf(gWallpaperError, sizeof(gWallpaperError), "Picker failed with exit code %d (see %s)", code, veilLogFilePath());
		}
	}
	else if (WIFSIGNALED(status))
	{
		veilLog("settings", "wallpaper picker killed by signal %d", WTERMSIG(status));
		snprintf(gWallpaperError, sizeof(gWallpaperError), "Picker crashed (signal %d)", WTERMSIG(status));
	}
	return true;
}

bool veilSettingsHandleKeyPress(VeilState *state, const XEvent *ev)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	XKeyEvent kev = ev->xkey;
	KeySym sym = XLookupKeysym(&kev, 0);

	if ((kev.state & ControlMask) != 0 && (sym == XK_f || sym == XK_F))
	{
		veilSettingsSearchFocus(state);
		veilSettingsRender(state);
		return true;
	}

	SettingsTab searchTarget = r->tab;
	if (veilSettingsSearchKey(state, r->win, &kev, sym, &searchTarget))
	{
		if (searchTarget != r->tab)
		{
			r->tab = searchTarget;
			r->recordingShortcut = -1;
			veilScrollInit(&r->pageScroll, 0.22);
			veilSettingsTabsInitCustomForm(state, &r->customForm);
			veilSettingsDisplaysReset();
			veilSettingsKeyboardReset();
			veilSettingsShortcutsReset();
			veilSettingsLanguageReset();
			veilSettingsPowerReset();
			veilSettingsSoundReset();
			veilSettingsAboutReset();
			if (r->tab == TAB_DISPLAYS)
			{
				veilSettingsDisplaysRefresh(state);
			}
			else if (r->tab == TAB_SOUND)
			{
				veilSettingsSoundRefresh(state);
			}
			else if (r->tab == TAB_NETWORK)
			{
				veilSettingsNetworkRefresh(state);
			}
			else if (r->tab == TAB_LANGUAGE)
			{
				veilSettingsLanguageRefresh();
			}
			veilSettingsUpdate(state, 0.008);
		}
		veilSettingsRender(state);
		return true;
	}

	if (r->tab == TAB_SHORTCUTS && veilSettingsShortcutsKey(state, r->win, &kev, sym, &r->recordingShortcut, &r->customForm))
	{
		veilSettingsRender(state);
		return true;
	}
	if (r->tab == TAB_DISPLAYS && veilSettingsDisplaysKey(state, sym))
	{
		veilSettingsRender(state);
		return true;
	}
	if (r->tab == TAB_POWER && veilSettingsPowerKey(state, sym))
	{
		veilSettingsRender(state);
		return true;
	}
	if (r->tab == TAB_SOUND && veilSettingsSoundKey(state, sym))
	{
		veilSettingsRender(state);
		return true;
	}
	if (r->tab == TAB_NETWORK && veilSettingsNetworkKey(state, r->win, &kev, sym))
	{
		veilSettingsRender(state);
		return true;
	}
	if (r->tab == TAB_ABOUT && veilSettingsAboutKey(sym))
	{
		veilSettingsRender(state);
		return true;
	}

	if (sym == XK_Up || sym == XK_Down || sym == XK_Page_Up || sym == XK_Page_Down)
	{
		int dir = (sym == XK_Up || sym == XK_Page_Up) ? -1 : 1;
		int nextTab = ((int)r->tab + dir + SETTINGS_TAB_COUNT) % SETTINGS_TAB_COUNT;
		r->tab = (SettingsTab)nextTab;
		r->recordingShortcut = -1;
		veilSettingsTabsInitCustomForm(state, &r->customForm);
		veilSettingsDisplaysReset();
		veilSettingsKeyboardReset();
		veilSettingsShortcutsReset();
		veilSettingsLanguageReset();
		veilSettingsPowerReset();
		veilSettingsSoundReset();
		veilSettingsAboutReset();
		if (r->tab == TAB_DISPLAYS)
		{
			veilSettingsDisplaysRefresh(state);
		}
		else if (r->tab == TAB_SOUND)
		{
			veilSettingsSoundRefresh(state);
		}
		else if (r->tab == TAB_NETWORK)
		{
			veilSettingsNetworkRefresh(state);
		}
		else if (r->tab == TAB_LANGUAGE)
		{
			veilSettingsLanguageRefresh();
		}
		veilSettingsUpdate(state, 0.008);
		veilSettingsRender(state);
		return true;
	}

	if (sym == XK_Escape)
	{
		veilSettingsClose(state);
		return true;
	}

	return true;
}
