#define _POSIX_C_SOURCE 200809L

#include "veilLocator.h"
#include "renderer/veilRenderer.h"
#include "services/apps/veilApps.h"
#include "services/x11/veilX11.h"
#include "state/veilState.h"
#include "ui/x11/veilUiInputX11.h"
#include "utils/veilAnim.h"

#include <X11/Xatom.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t gStop = 0;

static void handleSignal(int sig)
{
	(void)sig;
	gStop = 1;
}

static void publishPidProp(VeilState *state, bool active)
{
	if (state == NULL || state->display == NULL || state->root == None)
	{
		return;
	}
	Atom atom = XInternAtom(state->display, "_GELLIUM_LOCATOR_PID", False);
	if (active)
	{
		unsigned long pid = (unsigned long)getpid();
		XChangeProperty(state->display, state->root, atom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&pid, 1);
	}
	else
	{
		XDeleteProperty(state->display, state->root, atom);
	}
	XFlush(state->display);
}

static void dispatchLocatorEvent(VeilState *state, const XEvent *ev, void *userData)
{
	(void)userData;
	veilLocatorHandleEvent(state, ev);
}

int main(int argc, char **argv)
{
	int monitorIndex = -1;
	for (int i = 1; i < argc - 1; i++)
	{
		if (strcmp(argv[i], "--monitor") == 0)
		{
			monitorIndex = atoi(argv[i + 1]);
		}
	}

	signal(SIGINT, handleSignal);
	signal(SIGTERM, handleSignal);

	VeilState state;
	veilStateInit(&state);
	veilConfigLoad(&state.config);
	veilStateLoadLanguage(&state);
	veilTokensResolve(&state.config, &state.tokens);
	veilAppsLoadAll(&state);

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

	veilLocatorInit(&state);
	if (monitorIndex < 0)
	{
		veilX11UpdatePointer(&state);
		monitorIndex = state.cursorMonitorIndex;
	}
	veilLocatorToggle(&state, monitorIndex);
	if (!veilLocatorIsOpen())
	{
		veilLocatorDestroy(&state);
		veilRendererDestroy(state.renderer);
		veilX11Shutdown(&state);
		veilStateDestroy(&state);
		return 1;
	}
	publishPidProp(&state, true);

	int xfd = ConnectionNumber(state.display);
	double lastTime = veilAnimNowSec();
	bool wasAnimating = false;

	while (!gStop && veilLocatorIsOpen())
	{
		struct pollfd pfd = { xfd, POLLIN, 0 };
		int timeoutMs = wasAnimating ? 16 : 250;
		poll(&pfd, 1, timeoutMs);

		veilX11PumpWindowEvents(&state, veilLocatorWindow(), dispatchLocatorEvent, NULL);

		double now = veilAnimNowSec();
		double dt = now - lastTime;
		lastTime = now;
		if (dt < 0.0)
		{
			dt = 0.0;
		}
		if (dt > 0.05)
		{
			dt = 0.05;
		}

		wasAnimating = veilLocatorUpdate(&state, dt);
		if (wasAnimating && veilLocatorIsOpen())
		{
			veilLocatorRender(&state);
		}
	}

	publishPidProp(&state, false);
	veilLocatorDestroy(&state);
	veilInputX11Shutdown();
	veilRendererDestroy(state.renderer);
	state.renderer = NULL;
	veilX11Shutdown(&state);
	veilStateDestroy(&state);
	return 0;
}
