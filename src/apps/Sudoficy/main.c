#define _POSIX_C_SOURCE 200809L

#include "sudoficyInternal.h"
#include "state/veilState.h"
#include "utils/veilAnim.h"

#include <poll.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <unistd.h>

static volatile sig_atomic_t gStop = 0;

static void onSignal(int sig)
{
	(void)sig;
	gStop = 1;
}

static void dispatchEvent(VeilState *state, const XEvent *ev, void *userData)
{
	sudoficyHandleEvent(state, (SudoficyApp *)userData, ev);
}

static void buildCmdPreview(SudoficyApp *app)
{
	app->cmdPreview[0] = '\0';
	size_t len = 0;
	for (int i = 0; i < app->cmdArgc && app->cmdArgv[i] != NULL; i++)
	{
		int n = snprintf(
			app->cmdPreview + len,
			sizeof(app->cmdPreview) - len,
			"%s%s",
			i > 0 ? " " : "",
			app->cmdArgv[i]
		);
		if (n <= 0 || len + (size_t)n >= sizeof(app->cmdPreview))
		{
			break;
		}
		len += (size_t)n;
	}
}

static void parseArgs(int argc, char **argv, SudoficyApp *app)
{
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--askpass") == 0)
		{
			app->askpassMode = true;
		}
		else if (strcmp(argv[i], "--no-input-anim") == 0)
		{
			app->inputAnimDisabled = true;
		}
		else if (strcmp(argv[i], "--reason") == 0 && i + 1 < argc)
		{
			snprintf(app->reason, sizeof(app->reason), "%s", argv[++i]);
		}
		else if (strcmp(argv[i], "--") == 0 && i + 1 < argc)
		{
			app->cmdArgv = (const char **)&argv[i + 1];
			app->cmdArgc = argc - (i + 1);
			buildCmdPreview(app);
			break;
		}
		else if (app->askpassMode && app->reason[0] == '\0')
		{
			snprintf(app->reason, sizeof(app->reason), "%s", argv[i]);
		}
	}
}

int main(int argc, char **argv)
{
	prctl(PR_SET_DUMPABLE, 0);
	SudoficyApp app;
	memset(&app, 0, sizeof(app));
	parseArgs(argc, argv, &app);

	struct passwd *pw = getpwuid(getuid());
	if (pw != NULL && pw->pw_name != NULL)
	{
		snprintf(app.userName, sizeof(app.userName), "%s", pw->pw_name);
	}
	else
	{
		const char *envUser = getenv("USER");
		if (envUser != NULL)
		{
			snprintf(app.userName, sizeof(app.userName), "%s", envUser);
		}
	}

	VeilState state;
	veilStateInit(&state);
	veilConfigInitDefaults(&state.config);
	veilConfigLoad(&state.config);
	veilTokensResolve(&state.config, &state.tokens);
	veilStateLoadLanguage(&state);

	if (!veilX11Init(&state))
	{
		fprintf(stderr, "gellium-sudoficy: failed to connect to X11 display\n");
		veilStateDestroy(&state);
		return 1;
	}

	veilX11RefreshMonitors(&state);
	veilX11UpdatePointer(&state);
	state.renderer = veilRendererCreate(state.display, state.screen, state.config.renderMode);
	if (state.renderer == NULL)
	{
		fprintf(stderr, "gellium-sudoficy: failed to create renderer\n");
		veilX11Shutdown(&state);
		veilStateDestroy(&state);
		return 1;
	}

	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = onSignal;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);

	sudoficyWindowInit(&state, &app);
	int x11Fd = ConnectionNumber(state.display);
	double lastTick = veilAnimNowSec();

	while (app.running && !gStop)
	{
		veilX11PumpWindowEvents(&state, app.win, dispatchEvent, &app);
		double now = veilAnimNowSec();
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

		bool animating = sudoficyUpdate(&state, &app, dt);
		if (animating && app.running)
		{
			sudoficyRender(&state, &app);
		}

		if (XPending(state.display) == 0 && app.running && !gStop)
		{
			struct pollfd pfd;
			pfd.fd = x11Fd;
			pfd.events = POLLIN;
			pfd.revents = 0;
			poll(&pfd, 1, (animating || app.busy) ? 16 : 60);
		}
	}

	sudoficyWindowDestroy(&state, &app);
	veilRendererDestroy(state.renderer);
	veilX11Shutdown(&state);
	veilStateDestroy(&state);
	return app.exitCode;
}
