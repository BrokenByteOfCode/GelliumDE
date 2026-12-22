#define _POSIX_C_SOURCE 200809L

#include "fileManagerInternal.h"
#include "services/x11/veilX11.h"

#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static volatile sig_atomic_t gSignalStop = 0;

static void onSignal(int sig)
{
	(void)sig;
	gSignalStop = 1;
}

static bool pollThemeConfigChange(VeilState *state, FmApp *app, const char *confPath, struct timespec *lastMtime, off_t *lastSize)
{
	if (confPath[0] == '\0')
	{
		return false;
	}
	struct stat st;
	if (stat(confPath, &st) != 0)
	{
		return false;
	}
	if (st.st_mtim.tv_sec == lastMtime->tv_sec &&
		st.st_mtim.tv_nsec == lastMtime->tv_nsec &&
		st.st_size == *lastSize)
	{
		return false;
	}
	*lastMtime = st.st_mtim;
	*lastSize = st.st_size;
	veilConfigLoad(&state->config);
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
	veilStateLoadLanguage(state);
	if (state->renderer != NULL)
	{
		VeilFont *font = veilRendererGetFont(state->renderer);
		veilInputSetFont(&app->pathInput, font, state->tokens.monoFamily);
		veilInputSetFont(&app->filterInput, font, state->tokens.fontFamily);
		veilInputSetFont(&app->promptInput, font, state->tokens.fontFamily);
	}
	if (app->win != None && state->display != NULL)
	{
		fmSetWindowIcon(state->display, app->win, state->tokens.accent);
	}
	return true;
}

static void parseCliArgs(int argc, char **argv, FmModel *model)
{
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--dir") == 0 && i + 1 < argc)
		{
			fmModelLoadDir(model, argv[++i], true);
		}
		else if (strcmp(argv[i], "--show-hidden") == 0)
		{
			model->showHidden = true;
			fmModelApplyFilterAndSort(model);
		}
		else if (strcmp(argv[i], "--view") == 0 && i + 1 < argc)
		{
			i++;
			if (strcmp(argv[i], "grid") == 0)
			{
				model->viewMode = FM_VIEW_GRID;
			}
			else
			{
				model->viewMode = FM_VIEW_LIST;
			}
		}
		else if (argv[i][0] != '-')
		{
			fmModelLoadDir(model, argv[i], true);
		}
	}
}

static void dispatchFmEvent(VeilState *state, const XEvent *ev, void *userData)
{
	fmWindowHandleEvent(state, (FmApp *)userData, ev);
}

int main(int argc, char **argv)
{
	VeilState state;
	veilStateInit(&state);
	veilConfigInitDefaults(&state.config);
	veilConfigLoad(&state.config);
	veilTokensResolve(&state.config, &state.tokens);
	veilStateLoadLanguage(&state);

	FmApp app;
	memset(&app, 0, sizeof(app));
	fmModelInit(&app.model);
	parseCliArgs(argc, argv, &app.model);

	if (!veilX11Init(&state))
	{
		fprintf(stderr, "gellium-file-manager: failed to connect to X11 display\n");
		fmModelDestroy(&app.model);
		veilStateDestroy(&state);
		return 1;
	}

	veilX11RefreshMonitors(&state);
	state.renderer = veilRendererCreate(state.display, state.screen, state.config.renderMode);
	if (state.renderer == NULL)
	{
		fprintf(stderr, "gellium-file-manager: failed to create renderer\n");
		fmModelDestroy(&app.model);
		veilX11Shutdown(&state);
		veilStateDestroy(&state);
		return 1;
	}

	fmWindowInit(&state, &app);
	app.viewModeAnim.value = (app.model.viewMode == FM_VIEW_GRID) ? 1.0 : 0.0;
	app.viewModeAnim.target = app.viewModeAnim.value;

	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = onSignal;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);

	int x11Fd = ConnectionNumber(state.display);
	double lastTick = veilAnimNowSec();
	double lastConfCheck = lastTick;
	char confPath[1024] = "";
	struct timespec confMtime = { 0, 0 };
	off_t confSize = 0;
	struct timespec placesMtime = { 0, 0 };
	off_t placesSize = 0;
	veilPlacesHasChanged(&placesMtime, &placesSize);

	veilConfigGetPath(confPath, (int)sizeof(confPath));
	if (confPath[0] != '\0')
	{
		struct stat st;
		if (stat(confPath, &st) == 0)
		{
			confMtime = st.st_mtim;
			confSize = st.st_size;
		}
	}

	veilX11WatchThemeChanges(state.display, state.root);
	while (app.running && !gSignalStop)
	{
		veilX11PumpWindowEvents(&state, app.win, dispatchFmEvent, &app);

		double now = veilAnimNowSec();
		if (state.needsThemeApply)
		{
			state.needsThemeApply = false;
			veilConfigLoad(&state.config);
			state.themeFrom = state.tokens;
			veilTokensResolve(&state.config, &state.themeTarget);
			if (state.config.reducedMotion)
			{
				state.tokens = state.themeTarget;
				state.themeAnimProgress = 1.0;
			}
			else
			{
				state.themeAnimProgress = 0.0;
			}
			veilStateLoadLanguage(&state);
			fmRequestRedraw(&app);
		}
		if (now - lastConfCheck >= 0.25)
		{
			lastConfCheck = now;
			bool changed = pollThemeConfigChange(&state, &app, confPath, &confMtime, &confSize);
			if (veilPlacesHasChanged(&placesMtime, &placesSize))
			{
				fmModelReloadPlaces(&app.model);
				changed = true;
			}
			if (changed)
			{
				fmRequestRedraw(&app);
			}
		}

		double dt = now - lastTick;
		if (dt < 0.001) { dt = 0.001; }
		if (dt > 0.05) { dt = 0.05; }
		lastTick = now;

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
			fmRequestRedraw(&app);
			themeAnim = (state.themeAnimProgress < 1.0);
		}

		bool animating = fmWindowUpdate(&state, &app, dt) || themeAnim;
		bool infoUpdated = fmInfoModalPoll(&app);
		if (animating || infoUpdated || app.needsRedraw)
		{
			fmRender(&state, &app);
			app.needsRedraw = false;
		}

		if (XPending(state.display) == 0 && app.running && !gSignalStop)
		{
			struct pollfd pfd;
			pfd.fd = x11Fd;
			pfd.events = POLLIN;
			pfd.revents = 0;
			int timeoutMs = animating ? 8 : (app.infoModal.scanning ? 40 : 100);
			poll(&pfd, 1, timeoutMs);
		}
	}

	fmWindowDestroy(&state, &app);
	fmModelDestroy(&app.model);
	if (state.renderer != NULL)
	{
		veilRendererDestroy(state.renderer);
	}
	veilX11Shutdown(&state);
	veilStateDestroy(&state);
	return 0;
}
