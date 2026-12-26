#define _POSIX_C_SOURCE 200809L

#include "canOpenerInternal.h"
#include "state/veilState.h"
#include "state/veilState.h"
#include "services/x11/veilX11.h"

#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static volatile sig_atomic_t gSignalStop = 0;

static void onSignal(int sig)
{
	(void)sig;
	gSignalStop = 1;
}

static bool pollThemeConfigChange(VeilState *state, CanOpenerApp *app, const char *confPath, struct timespec *lastMtime, off_t *lastSize)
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
	veilTokensResolve(&state->config, &state->tokens);
	if (state->renderer != NULL)
	{
		VeilFont *font = veilRendererGetFont(state->renderer);
		veilInputSetFont(&app->pathInput, font, state->tokens.monoFamily);
		veilInputSetFont(&app->nameInput, font, state->tokens.fontFamily);
		veilInputSetFont(&app->newFolderInput, font, state->tokens.fontFamily);
	}
	return true;
}

static void printSelectedItem(const CanOpenerModel *model, const char *path)
{
	if (model->printUri)
	{
		char uri[CAN_OPENER_PATH_MAX * 2];
		if (canOpenerFormatFileUri(path, uri, sizeof(uri)))
		{
			printf("%s\n", uri);
		}
	}
	else
	{
		printf("%s\n", path);
	}
}

static void printSelection(const CanOpenerApp *app)
{
	if (app->model.mode == CAN_OPENER_MODE_SAVE)
	{
		char outPath[CAN_OPENER_PATH_MAX];
		if (canOpenerBuildSavePath(app->model.currentDir, app->nameInput.text, outPath, sizeof(outPath)))
		{
			printSelectedItem(&app->model, outPath);
		}
		return;
	}
	if (app->model.mode == CAN_OPENER_MODE_DIR && canOpenerModelSelectedCount(&app->model) == 0)
	{
		printSelectedItem(&app->model, app->model.currentDir);
		return;
	}
	for (int i = 0; i < app->model.entryCount; i++)
	{
		if (app->model.entries[i].selected)
		{
			printSelectedItem(&app->model, app->model.entries[i].fullPath);
		}
	}
}

static void parseCliArgs(int argc, char **argv, CanOpenerModel *model, char *initialName, size_t nameSize)
{
	char initialDir[CAN_OPENER_PATH_MAX];
	initialDir[0] = '\0';
	int activeFilterIdx = -1;

	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--mode") == 0 && i + 1 < argc)
		{
			i++;
			if (strcmp(argv[i], "save") == 0)
			{
				model->mode = CAN_OPENER_MODE_SAVE;
				snprintf(model->title, sizeof(model->title), "Save File");
				snprintf(model->acceptLabel, sizeof(model->acceptLabel), "Save");
			}
			else if (strcmp(argv[i], "dir") == 0)
			{
				model->mode = CAN_OPENER_MODE_DIR;
				snprintf(model->title, sizeof(model->title), "Select Folder");
				snprintf(model->acceptLabel, sizeof(model->acceptLabel), "Select Folder");
			}
			else
			{
				model->mode = CAN_OPENER_MODE_OPEN;
				snprintf(model->title, sizeof(model->title), "Open File");
				snprintf(model->acceptLabel, sizeof(model->acceptLabel), "Open");
			}
		}
		else if (strcmp(argv[i], "--title") == 0 && i + 1 < argc)
		{
			snprintf(model->title, sizeof(model->title), "%s", argv[++i]);
		}
		else if (strcmp(argv[i], "--accept-label") == 0 && i + 1 < argc)
		{
			snprintf(model->acceptLabel, sizeof(model->acceptLabel), "%s", argv[++i]);
		}
		else if (strcmp(argv[i], "--dir") == 0 && i + 1 < argc)
		{
			snprintf(initialDir, sizeof(initialDir), "%s", argv[++i]);
		}
		else if (strcmp(argv[i], "--name") == 0 && i + 1 < argc)
		{
			snprintf(initialName, nameSize, "%s", argv[++i]);
		}
		else if ((strcmp(argv[i], "--filter") == 0 || strcmp(argv[i], "--accept") == 0) && i + 1 < argc)
		{
			canOpenerModelAddFilterSpec(model, argv[++i]);
		}
		else if (strcmp(argv[i], "--active-filter") == 0 && i + 1 < argc)
		{
			char *end = NULL;
			long parsed = strtol(argv[++i], &end, 10);
			if (end != NULL && *end == '\0' && parsed >= 0 && parsed < CAN_OPENER_MAX_FILTERS)
			{
				activeFilterIdx = (int)parsed;
			}
		}
		else if (strcmp(argv[i], "--multiple") == 0)
		{
			model->multiple = true;
		}
		else if (strcmp(argv[i], "--print-uri") == 0)
		{
			model->printUri = true;
		}
	}

	if (activeFilterIdx >= 0)
	{
		canOpenerModelSetActiveFilter(model, activeFilterIdx);
	}
	if (initialDir[0] != '\0')
	{
		canOpenerModelLoadDir(model, initialDir);
	}
	else if (model->filterCount > 0 || model->mode == CAN_OPENER_MODE_DIR)
	{
		char reloadDir[CAN_OPENER_PATH_MAX];
		snprintf(reloadDir, sizeof(reloadDir), "%s", model->currentDir);
		canOpenerModelLoadDir(model, reloadDir);
	}
}

static void dispatchCanOpenerEvent(VeilState *state, const XEvent *ev, void *userData)
{
	canOpenerWindowHandleEvent(state, (CanOpenerApp *)userData, ev);
}

int main(int argc, char **argv)
{
	VeilState state;
	veilStateInit(&state);
	veilConfigInitDefaults(&state.config);
	veilConfigLoad(&state.config);
	veilTokensResolve(&state.config, &state.tokens);
	veilStateLoadLanguage(&state);

	CanOpenerApp app;
	memset(&app, 0, sizeof(app));
	canOpenerModelInit(&app.model, CAN_OPENER_MODE_OPEN);
	char initialName[CAN_OPENER_NAME_MAX] = "";
	parseCliArgs(argc, argv, &app.model, initialName, sizeof(initialName));

	if (!veilX11Init(&state))
	{
		fprintf(stderr, "gellium-canopener: failed to connect to X11 display\n");
		canOpenerModelDestroy(&app.model);
		veilStateDestroy(&state);
		return 1;
	}

	veilX11RefreshMonitors(&state);
	state.renderer = veilRendererCreate(state.display, state.screen, state.config.renderMode);
	if (state.renderer == NULL)
	{
		fprintf(stderr, "gellium-canopener: failed to create renderer\n");
		canOpenerModelDestroy(&app.model);
		veilX11Shutdown(&state);
		veilStateDestroy(&state);
		return 1;
	}

	canOpenerWindowInit(&state, &app);
	if (initialName[0] != '\0')
	{
		veilInputSetText(&app.nameInput, initialName);
		canOpenerRender(&state, &app);
	}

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
	const char *home = getenv("HOME");
	if (home != NULL && home[0] != '\0')
	{
		snprintf(confPath, sizeof(confPath), "%s/.config/gellium/settings.conf", home);
		struct stat st;
		if (stat(confPath, &st) == 0)
		{
			confMtime = st.st_mtim;
			confSize = st.st_size;
		}
	}

	while (app.running && !gSignalStop)
	{
		veilX11PumpWindowEvents(&state, app.win, dispatchCanOpenerEvent, &app);

		double now = veilAnimNowSec();
		if (now - lastConfCheck >= 0.25)
		{
			lastConfCheck = now;
			bool changed = pollThemeConfigChange(&state, &app, confPath, &confMtime, &confSize);
			if (veilPlacesHasChanged(&placesMtime, &placesSize))
			{
				canOpenerModelBuildPlaces(&app.model);
				changed = true;
			}
			if (changed)
			{
				canOpenerRender(&state, &app);
			}
		}
		double dt = now - lastTick;
		if (dt < 0.001)
		{
			dt = 0.001;
		}
		if (dt > 0.05)
		{
			dt = 0.05;
		}
		lastTick = now;

		bool animating = canOpenerWindowUpdate(&state, &app, dt);
		if (animating)
		{
			canOpenerRender(&state, &app);
		}

		if (XPending(state.display) == 0 && app.running && !gSignalStop)
		{
			struct pollfd pfd;
			pfd.fd = x11Fd;
			pfd.events = POLLIN;
			pfd.revents = 0;
			poll(&pfd, 1, animating ? 8 : 40);
		}
	}

	int exitCode = app.accepted ? 0 : 1;
	if (app.accepted)
	{
		printSelection(&app);
	}

	canOpenerWindowDestroy(&state, &app);
	canOpenerModelDestroy(&app.model);
	if (state.renderer != NULL)
	{
		veilRendererDestroy(state.renderer);
	}
	veilX11Shutdown(&state);
	veilStateDestroy(&state);
	return exitCode;
}
