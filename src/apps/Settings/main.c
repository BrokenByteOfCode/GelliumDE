#define _POSIX_C_SOURCE 200809L

#include "veilSettings.h"
#include "renderer/veilRenderer.h"
#include "services/system/veilAudioManager.h"
#include "services/x11/veilX11.h"
#include "state/veilState.h"
#include "ui/x11/veilUiInputX11.h"
#include "utils/veilAnim.h"
#include "utils/veilExec.h"

#include <X11/Xlib.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static volatile sig_atomic_t gSignalStop = 0;

static void handleSignal(int sig)
{
	(void)sig;
	gSignalStop = 1;
}

static int parseMonitorArg(int argc, char **argv)
{
	for (int i = 1; i + 1 < argc; i++)
	{
		if (strcmp(argv[i], "--monitor") == 0)
		{
			return atoi(argv[i + 1]);
		}
	}

	return 0;
}

static void syncShellChanges(VeilState *state)
{
	bool renderLocal = false;

	if (state->needsWallpaperApply)
	{
		state->needsWallpaperApply = false;
		veilIpcSend("sync-wallpaper");
	}

	if (state->needsRendererRebuild)
	{
		state->needsRendererRebuild = false;
		state->needsThemeApply = false;
		state->needsLayoutRebuild = false;
		state->needsTopBarRebuild = false;
		state->needsDockRebuild = false;
		state->needsRedraw = false;
		veilSettingsDestroy(state);
		veilRendererDestroy(state->renderer);
		state->renderer = veilRendererCreate(state->display, state->screen, state->config.renderMode);
		veilTokensResolve(&state->config, &state->tokens);
		veilSettingsInit(state);
		veilSettingsOpen(state, state->activeMonitorIndex);
		veilIpcSend("sync-renderer");
		return;
	}

	if (state->needsThemeApply)
	{
		state->needsThemeApply = false;
		state->needsRedraw = false;
		if (!veilIpcSend("sync-theme"))
		{
			veilX11BroadcastThemeChange(state->display, state->root);
		}
		renderLocal = true;
	}

	if (state->needsLayoutRebuild)
	{
		state->needsLayoutRebuild = false;
		state->needsTopBarRebuild = false;
		state->needsDockRebuild = false;
		state->needsRedraw = false;
		veilIpcSend("sync-layout");
		renderLocal = true;
	}

	if (state->needsTopBarRebuild)
	{
		state->needsTopBarRebuild = false;
		state->needsRedraw = false;
		veilIpcSend("sync-topbar");
		renderLocal = true;
	}

	if (state->needsDockRebuild)
	{
		state->needsDockRebuild = false;
		state->needsRedraw = false;
		veilIpcSend("sync-dock");
		renderLocal = true;
	}

	if (state->needsRedraw)
	{
		state->needsRedraw = false;
		veilIpcSend("sync-config");
		renderLocal = true;
	}

	if (renderLocal && veilSettingsIsOpen())
	{
		veilSettingsRender(state);
	}
}

static void dispatchSettingsEvent(VeilState *state, const XEvent *ev, void *userData)
{
	(void)userData;
	veilSettingsHandleEvent(state, ev);
}

int main(int argc, char **argv)
{
	XInitThreads();
	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = handleSignal;
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);

	VeilState state;
	veilStateInit(&state);
	veilConfigInitDefaults(&state.config);
	veilConfigLoad(&state.config);
	veilTokensResolve(&state.config, &state.tokens);
	state.activeMonitorIndex = parseMonitorArg(argc, argv);

	if (!veilX11Init(&state))
	{
		veilStateDestroy(&state);
		return 1;
	}

	veilX11RefreshMonitors(&state);
	state.renderer = veilRendererCreate(state.display, state.screen, state.config.renderMode);
	if (state.renderer == NULL)
	{
		fprintf(stderr, "gellium-settings: failed to create renderer\n");
		veilX11Shutdown(&state);
		veilStateDestroy(&state);
		return 1;
	}

	veilSettingsInit(&state);
	if (state.activeMonitorIndex < 0)
	{
		veilX11UpdatePointer(&state);
		state.activeMonitorIndex = state.cursorMonitorIndex;
	}
	veilSettingsOpen(&state, state.activeMonitorIndex);
	if (!veilSettingsIsOpen())
	{
		veilRendererDestroy(state.renderer);
		veilX11Shutdown(&state);
		veilStateDestroy(&state);
		return 1;
	}

	int xfd = ConnectionNumber(state.display);
	double lastFrame = veilAnimNowSec();
	bool wasAnimating = false;

	while (state.running && !gSignalStop && veilSettingsIsOpen())
	{
		int audioFd = veilAudioManagerGetNotifyFd();
		struct pollfd pfds[2];
		int nfds = 0;
		pfds[nfds].fd = xfd;
		pfds[nfds].events = POLLIN;
		pfds[nfds].revents = 0;
		nfds++;

		int audioSlot = -1;
		if (audioFd >= 0)
		{
			audioSlot = nfds;
			pfds[nfds].fd = audioFd;
			pfds[nfds].events = POLLIN;
			pfds[nfds].revents = 0;
			nfds++;
		}

		int timeoutMs = 60;
		if (wasAnimating)
		{
			double elapsed = veilAnimNowSec() - lastFrame;
			double remainingMs = (1.0 / 120.0 - elapsed) * 1000.0;
			timeoutMs = remainingMs > 1.0 ? (int)remainingMs : 0;
		}

		int ready = poll(pfds, (nfds_t)nfds, timeoutMs);
		if (ready < 0)
		{
			continue;
		}
		if (pfds[0].revents & (POLLHUP | POLLERR))
		{
			break;
		}
		if (audioSlot >= 0 && (pfds[audioSlot].revents & POLLIN))
		{
			veilAudioManagerDrainNotify();
		}

		double now = veilAnimNowSec();
		double dt = now - lastFrame;
		if (dt < 0.001)
		{
			dt = 0.001;
		}
		lastFrame = now;
		state.nowSec = now;

		veilX11PumpWindowEvents(&state, veilSettingsWindow(), dispatchSettingsEvent, NULL);

		if (!veilSettingsIsOpen())
		{
			break;
		}

		syncShellChanges(&state);
		wasAnimating = veilSettingsUpdate(&state, dt);
		if (wasAnimating && veilSettingsIsOpen())
		{
			veilSettingsRender(&state);
		}
	}

	veilSettingsDestroy(&state);
	veilInputX11Shutdown();
	veilRendererDestroy(state.renderer);
	state.renderer = NULL;
	veilX11Shutdown(&state);
	veilStateDestroy(&state);
	return 0;
}
