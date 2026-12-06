#define _POSIX_C_SOURCE 200809L

#include "veilUreniumInternal.h"
#include "renderer/veilRenderer.h"
#include "services/apps/veilApps.h"
#include "services/x11/veilX11.h"
#include "state/veilState.h"
#include "utils/veilAnim.h"

#include <X11/Xatom.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t gStop = 0;
static volatile sig_atomic_t gReload = 0;

static void handleSignal(int sig)
{
	if (sig == SIGUSR1)
	{
		gReload = 1;
		return;
	}
	gStop = 1;
}

static void updateClockMetrics(VeilState *state)
{
	time_t now = time(NULL);
	struct tm tmNow;
	if (localtime_r(&now, &tmNow) == NULL)
	{
		return;
	}
	strftime(state->metrics.clockText, sizeof(state->metrics.clockText), "%H:%M", &tmNow);
	strftime(state->metrics.dateText, sizeof(state->metrics.dateText), "%a, %d %b", &tmNow);
}

int main(void)
{
	signal(SIGINT, handleSignal);
	signal(SIGTERM, handleSignal);
	signal(SIGUSR1, handleSignal);

	VeilState state;
	veilStateInit(&state);
	veilConfigLoad(&state.config);
	veilStateLoadLanguage(&state);
	veilTokensResolve(&state.config, &state.tokens);
	veilAppsLoadAll(&state);
	updateClockMetrics(&state);

	if (!veilX11Init(&state))
	{
		veilStateDestroy(&state);
		return 1;
	}
	state.renderer = veilRendererCreate(state.display, state.screen, state.config.renderMode);
	if (state.renderer == NULL)
	{
		veilX11Shutdown(&state);
		veilStateDestroy(&state);
		return 1;
	}

	ureniumInit(&state);

	int xfd = ConnectionNumber(state.display);
	double lastTime = veilAnimNowSec();
	double clockTimer = 0.0;
	bool wasAnimating = false;

	while (!gStop)
	{
		if (gReload)
		{
			gReload = 0;
			veilConfigLoad(&state.config);
			veilStateLoadLanguage(&state);
			veilTokensResolve(&state.config, &state.tokens);
			ureniumRebuild(&state);
		}

		while (XPending(state.display) > 0)
		{
			XEvent ev;
			XNextEvent(state.display, &ev);
			if (ureniumHandleEvent(&state, &ev))
			{
				continue;
			}
			if (ev.type == ConfigureNotify && ev.xconfigure.window == state.root)
			{
				veilX11RefreshMonitors(&state);
				ureniumRebuild(&state);
			}
		}

		struct pollfd pfd = { .fd = xfd, .events = POLLIN, .revents = 0 };
		int timeoutMs = wasAnimating ? 8 : 350;
		poll(&pfd, 1, timeoutMs);

		double now = veilAnimNowSec();
		double dt = now - lastTime;
		lastTime = now;
		if (dt < 0.0)
		{
			dt = 0.0;
		}
		if (dt > 0.1)
		{
			dt = 0.1;
		}

		clockTimer += dt;
		if (clockTimer >= 1.0)
		{
			clockTimer = 0.0;
			updateClockMetrics(&state);
		}

		wasAnimating = ureniumUpdate(&state, dt);
	}

	ureniumDestroy(&state);
	veilRendererDestroy(state.renderer);
	veilX11Shutdown(&state);
	veilStateDestroy(&state);
	return 0;
}
