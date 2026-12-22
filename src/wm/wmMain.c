#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmComp.h"
#include "wm/wmClient.h"
#include "wm/wmEwmh.h"
#include "wm/wmFrame.h"
#include "wm/wmInput.h"
#include "wm/wmState.h"
#include "utils/veilWatchdog.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <unistd.h>

static double wmNowSec(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static volatile sig_atomic_t gStopFlag = 0;
static volatile sig_atomic_t gReloadConfigFlag = 0;
static volatile sig_atomic_t gRestartFlag = 0;
static int gSigPipe[2] = { -1, -1 };
static bool gOtherWmDetected = false;

static void notifySignalPipe(void)
{
	if (gSigPipe[1] >= 0)
	{
		char b = 1;
		ssize_t ignored = write(gSigPipe[1], &b, 1);
		(void)ignored;
	}
}

static void onStopSignal(int sig)
{
	(void)sig;
	gStopFlag = 1;
	notifySignalPipe();
}

static void onReloadSignal(int sig)
{
	(void)sig;
	gReloadConfigFlag = 1;
	notifySignalPipe();
}

static void onRestartSignal(int sig)
{
	(void)sig;
	gRestartFlag = 1;
	notifySignalPipe();
}

static void installSignalHandler(int sig, void (*handler)(int))
{
	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = handler;
	sa.sa_flags = SA_RESTART;
	sigemptyset(&sa.sa_mask);
	sigaction(sig, &sa, NULL);
}

static void initSignalPipe(void)
{
	if (pipe(gSigPipe) != 0)
	{
		gSigPipe[0] = -1;
		gSigPipe[1] = -1;
		return;
	}
	for (int i = 0; i < 2; i++)
	{
		int flags = fcntl(gSigPipe[i], F_GETFL, 0);
		if (flags >= 0)
		{
			fcntl(gSigPipe[i], F_SETFL, flags | O_NONBLOCK);
		}
		fcntl(gSigPipe[i], F_SETFD, FD_CLOEXEC);
	}
}

static void drainSignalPipe(void)
{
	if (gSigPipe[0] < 0)
	{
		return;
	}
	char buf[32];
	while (read(gSigPipe[0], buf, sizeof(buf)) > 0)
	{
	}
}

static int startupErrorHandler(Display *dpy, XErrorEvent *ev)
{
	(void)dpy;
	if (ev->error_code == BadAccess)
	{
		gOtherWmDetected = true;
	}
	return 0;
}

static int runtimeErrorHandler(Display *dpy, XErrorEvent *ev)
{
	(void)dpy;
	(void)ev;
	return 0;
}

static void resolveExecutablePath(char *outBuf, int outSize, const char *argv0)
{
	ssize_t n = readlink("/proc/self/exe", outBuf, (size_t)(outSize - 1));
	if (n > 0)
	{
		outBuf[n] = '\0';
		char *deleted = strstr(outBuf, " (deleted)");
		if (deleted != NULL)
		{
			*deleted = '\0';
		}
		return;
	}
	snprintf(outBuf, (size_t)outSize, "%s", argv0 ? argv0 : "gellium-wm");
}

static void refreshMonitors(WmState *state)
{
	Window rootRet = None;
	int rx = 0;
	int ry = 0;
	unsigned int rw = 0;
	unsigned int rh = 0;
	unsigned int rb = 0;
	unsigned int rd = 0;
	if (XGetGeometry(state->display, state->root, &rootRet, &rx, &ry, &rw, &rh, &rb, &rd) && rw > 0 && rh > 0)
	{
		state->rootW = (int)rw;
		state->rootH = (int)rh;
	}
	else
	{
		state->rootW = DisplayWidth(state->display, state->screen);
		state->rootH = DisplayHeight(state->display, state->screen);
	}
	state->monitorCount = 0;
	state->primaryMonitor = 0;

	int count = 0;
	XRRMonitorInfo *infos = XRRGetMonitors(state->display, state->root, True, &count);
	if (infos && count > 0)
	{
		for (int i = 0; i < count && state->monitorCount < WM_MAX_MONITORS; i++)
		{
			if (infos[i].width <= 0 || infos[i].height <= 0)
			{
				continue;
			}
			WmMonitor *m = &state->monitors[state->monitorCount];
			memset(m, 0, sizeof(*m));
			char *name = XGetAtomName(state->display, infos[i].name);
			if (name)
			{
				snprintf(m->name, sizeof(m->name), "%s", name);
				XFree(name);
			}
			else
			{
				snprintf(m->name, sizeof(m->name), "Display-%d", i + 1);
			}
			m->x = infos[i].x;
			m->y = infos[i].y;
			m->w = infos[i].width;
			m->h = infos[i].height;
			m->isPrimary = infos[i].primary != 0;
			if (m->isPrimary)
			{
				state->primaryMonitor = state->monitorCount;
			}
			state->monitorCount++;
		}
		XRRFreeMonitors(infos);
	}

	if (state->monitorCount == 0)
	{
		WmMonitor *m = &state->monitors[0];
		snprintf(m->name, sizeof(m->name), "Default");
		m->x = 0;
		m->y = 0;
		m->w = state->rootW;
		m->h = state->rootH;
		m->isPrimary = true;
		state->monitorCount = 1;
		state->primaryMonitor = 0;
	}

	if (state->config.primaryMonitor[0] != '\0')
	{
		for (int i = 0; i < state->monitorCount; i++)
		{
			if (strcmp(state->monitors[i].name, state->config.primaryMonitor) == 0)
			{
				state->primaryMonitor = i;
				break;
			}
		}
	}
}

static Window readActiveWindowHint(WmState *state)
{
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long itemCount = 0;
	unsigned long bytesAfter = 0;
	unsigned char *data = NULL;
	Window active = None;
	if (XGetWindowProperty(
			state->display,
			state->root,
			state->atoms.netActiveWindow,
			0,
			1,
			False,
			XA_WINDOW,
			&actualType,
			&actualFormat,
			&itemCount,
			&bytesAfter,
			&data
		) == Success && data != NULL)
	{
		if (actualType == XA_WINDOW && actualFormat == 32 && itemCount >= 1)
		{
			active = *(const Window *)data;
		}
		XFree(data);
	}
	return active;
}

static void adoptExistingWindows(WmState *state)
{
	Window prevActive = readActiveWindowHint(state);
	Window rootRet = None;
	Window parentRet = None;
	Window *children = NULL;
	unsigned int count = 0;
	if (!XQueryTree(state->display, state->root, &rootRet, &parentRet, &children, &count))
	{
		return;
	}
	for (unsigned int i = 0; i < count; i++)
	{
		wmClientManage(state, children[i], true);
	}
	if (children)
	{
		XFree(children);
	}
	wmClientReclampMonitors(state);
	WmClient *target = prevActive != None ? wmClientFind(state, prevActive) : NULL;
	if (target != NULL && wmClientIsVisible(state, target) && !target->isDock && !target->isDesktop)
	{
		wmClientFocus(state, target);
	}
	else
	{
		wmClientFocusTopVisible(state);
	}
}

static void handleScreenLayoutChanged(WmState *state, XEvent *ev)
{
	if (ev != NULL)
	{
		XRRUpdateConfiguration(ev);
	}
	refreshMonitors(state);
	wmEwmhPublishWorkarea(state);
	wmClientReclampMonitors(state);
	wmCompHandleResizeScreen(state);
	wmClientRerenderAll(state);
}

static void handleReloadConfig(WmState *state)
{
	veilWatchdogBeat("wm", "reload_config");
	VeilRenderMode prevRender = state->config.renderMode;
	char prevPrimary[VEIL_NAME_MAX];
	snprintf(prevPrimary, sizeof(prevPrimary), "%s", state->config.primaryMonitor);
	veilConfigLoad(&state->config);
	const char *forceSw = getenv("GELLIUM_FORCE_SOFTWARE");
	if (forceSw != NULL && strcmp(forceSw, "1") == 0)
	{
		state->config.renderMode = VEIL_RENDER_SOFTWARE;
	}
	VeilTokens nextTarget;
	veilTokensResolve(&state->config, &nextTarget);
	bool tokensChanged = (
		fabs(nextTarget.accent.r - state->themeTarget.accent.r) > 0.001 ||
		fabs(nextTarget.accent.g - state->themeTarget.accent.g) > 0.001 ||
		fabs(nextTarget.accent.b - state->themeTarget.accent.b) > 0.001 ||
		fabs(nextTarget.panelSurface.r - state->themeTarget.panelSurface.r) > 0.001 ||
		fabs(nextTarget.panelSurface.g - state->themeTarget.panelSurface.g) > 0.001 ||
		fabs(nextTarget.panelSurface.b - state->themeTarget.panelSurface.b) > 0.001 ||
		fabs(nextTarget.radiusMedium - state->themeTarget.radiusMedium) > 0.01
	);
	if (tokensChanged)
	{
		state->themeFrom = state->tokens;
		state->themeTarget = nextTarget;
		if (state->config.reducedMotion)
		{
			state->tokens = state->themeTarget;
			state->themeAnimProgress = 1.0;
		}
		else
		{
			state->themeAnimProgress = 0.0;
		}
	}
	bool renderChanged = (state->config.renderMode != prevRender || state->renderer == NULL);
	bool primaryChanged = (strcmp(prevPrimary, state->config.primaryMonitor) != 0);
	if (renderChanged)
	{
		for (int i = 0; i < state->clientCount; i++)
		{
			wmFrameDestroySurfaces(&state->clients[i]);
		}
		wmInputShutdown(state);
		veilRendererDestroy(state->renderer);
		state->renderer = veilRendererCreate(state->display, state->screen, VEIL_RENDER_SOFTWARE);
		wmInputInit(state);
	}
	if (renderChanged || primaryChanged)
	{
		refreshMonitors(state);
		wmEwmhPublishWorkarea(state);
		wmClientReclampMonitors(state);
		wmCompHandleResizeScreen(state);
	}
	wmInputGrabKeys(state);
	wmClientRerenderAll(state);
	wmCompReloadConfig(state);
	XFlush(state->display);
}

static void dispatchEvent(WmState *state, XEvent *ev)
{
	if (state->randrEventBase > 0 && (ev->type == state->randrEventBase + RRScreenChangeNotify || ev->type == state->randrEventBase + RRNotify))
	{
		handleScreenLayoutChanged(state, ev);
		return;
	}

	if (ev->type == ConfigureNotify && !ev->xconfigure.send_event && ev->xconfigure.window == state->root)
	{
		handleScreenLayoutChanged(state, ev);
		return;
	}

	if (ev->type == PropertyNotify && ev->xproperty.window == state->root && ev->xproperty.atom == state->atoms.gelliumThemeSerial)
	{
		gReloadConfigFlag = 1;
		return;
	}

	if (wmCompHandleEvent(state, ev))
	{
		return;
	}

	if (state->hasSync && ev->type == state->syncEventBase + XSyncAlarmNotify)
	{
		wmInputHandleSyncAlarm(state);
		return;
	}

	switch (ev->type)
	{
		case MapRequest:
			wmClientManage(state, ev->xmaprequest.window, false);
			break;
		case ConfigureRequest:
			wmClientHandleConfigureRequest(state, &ev->xconfigurerequest);
			break;
		case MapNotify:
		{
			WmClient *c = wmClientFindByFrame(state, ev->xmap.window);
			if (c)
			{
				wmFrameRender(state, c);
			}
			break;
		}
		case UnmapNotify:
		{
			WmClient *c = wmClientFind(state, ev->xunmap.window);
			if (!c)
			{
				break;
			}
			if (ev->xunmap.event == state->root && !ev->xunmap.send_event)
			{
				break;
			}
			if (c->ignoreUnmap > 0 && !ev->xunmap.send_event)
			{
				c->ignoreUnmap--;
				break;
			}
			wmClientUnmanage(state, ev->xunmap.window, false);
			break;
		}
		case DestroyNotify:
			wmClientUnmanage(state, ev->xdestroywindow.window, true);
			break;
		case Expose:
		{
			if (ev->xexpose.count == 0)
			{
				WmClient *c = wmClientFindByFrame(state, ev->xexpose.window);
				if (c && ev->xexpose.y < wmFrameTitleHeight(c))
				{
					wmFrameRender(state, c);
				}
			}
			break;
		}
		case PropertyNotify:
			wmClientHandlePropertyNotify(state, &ev->xproperty);
			break;
		case ClientMessage:
			wmClientHandleClientMessage(state, &ev->xclient);
			break;
		case KeyPress:
			wmInputHandleKeyPress(state, &ev->xkey);
			break;
		case KeyRelease:
			wmInputHandleKeyRelease(state, &ev->xkey);
			break;
		case ButtonPress:
			wmInputHandleButtonPress(state, &ev->xbutton);
			break;
		case ButtonRelease:
			wmInputHandleButtonRelease(state, &ev->xbutton);
			break;
		case MotionNotify:
		{
			XEvent latest = *ev;
			if (state->dragMode != WM_DRAG_NONE)
			{
				while (XEventsQueued(state->display, QueuedAlready) > 0)
				{
					XEvent nextEv;
					XPeekEvent(state->display, &nextEv);
					if (nextEv.type != MotionNotify)
					{
						break;
					}
					XNextEvent(state->display, &latest);
				}
			}
			wmInputHandleMotionNotify(state, &latest.xmotion);
			break;
		}
		case LeaveNotify:
			wmInputHandleLeaveNotify(state, &ev->xcrossing);
			break;
		case MappingNotify:
			XRefreshKeyboardMapping(&ev->xmapping);
			if (ev->xmapping.request == MappingKeyboard)
			{
				wmInputGrabKeys(state);
			}
			break;
		default:
			break;
	}
}

static bool tickRibbonAnimations(WmState *state, double dt)
{
	static double gLastThemeRerenderSec = 0.0;
	bool anyActive = false;
	if (state->themeAnimProgress < 1.0)
	{
		bool finished = false;
		if (state->config.reducedMotion)
		{
			state->themeAnimProgress = 1.0;
			state->tokens = state->themeTarget;
			finished = true;
		}
		else
		{
			state->themeAnimProgress += dt / 0.28;
			if (state->themeAnimProgress >= 1.0)
			{
				state->themeAnimProgress = 1.0;
				state->tokens = state->themeTarget;
				finished = true;
			}
			else
			{
				double inv = 1.0 - state->themeAnimProgress;
				double eased = 1.0 - inv * inv * inv;
				veilTokensLerp(&state->themeFrom, &state->themeTarget, eased, &state->tokens);
			}
		}
		double nowSec = wmNowSec();
		if (finished || nowSec - gLastThemeRerenderSec >= 0.05)
		{
			gLastThemeRerenderSec = nowSec;
			wmClientRerenderAll(state);
		}
		anyActive = (state->themeAnimProgress < 1.0);
	}
	for (int i = 0; i < state->clientCount; i++)
	{
		WmClient *c = &state->clients[i];
		if (!c->decorated || c->fullscreen || !c->hasRibbon)
		{
			continue;
		}
		veilUiRibbonSyncStripAnimTargets(
			&c->ribbon,
			(double)c->w,
			(double)wmFrameTitleHeight(c),
			3.0 * 34.0 + 4.0,
			state->config.reducedMotion
		);
		if (veilUiRibbonUpdate(&c->ribbon, dt, state->config.reducedMotion))
		{
			wmFrameRender(state, c);
			anyActive = true;
		}
	}
	return anyActive;
}

int main(int argc, char **argv)
{
	(void)argc;
	XInitThreads();
	WmState state;
	memset(&state, 0, sizeof(state));
	state.running = true;
	state.dragPreviewMon = -1;
	state.themeAnimProgress = 1.0;
	veilWatchdogBeat("wm", "init");
	resolveExecutablePath(state.executablePath, (int)sizeof(state.executablePath), argv[0]);

	initSignalPipe();
	installSignalHandler(SIGINT, onStopSignal);
	installSignalHandler(SIGTERM, onStopSignal);
	installSignalHandler(SIGUSR2, onReloadSignal);
	installSignalHandler(SIGHUP, onRestartSignal);
	signal(SIGCHLD, SIG_IGN);

	state.display = XOpenDisplay(NULL);
	if (!state.display)
	{
		fprintf(stderr, "gellium-wm: failed to open X display\n");
		return 42;
	}

	state.screen = DefaultScreen(state.display);
	state.root = RootWindow(state.display, state.screen);

	XVisualInfo vinfo;
	if (XMatchVisualInfo(state.display, state.screen, 32, TrueColor, &vinfo))
	{
		state.argbVisual = vinfo.visual;
		state.argbDepth = 32;
		state.argbColormap = XCreateColormap(state.display, state.root, vinfo.visual, AllocNone);
	}

	gOtherWmDetected = false;
	XSetErrorHandler(startupErrorHandler);
	XSelectInput(
		state.display,
		state.root,
		SubstructureRedirectMask |
		SubstructureNotifyMask |
		PropertyChangeMask |
		StructureNotifyMask
	);
	XSync(state.display, False);

	if (gOtherWmDetected)
	{
		fprintf(stderr, "gellium-wm: another window manager is already running\n");
		XCloseDisplay(state.display);
		return 1;
	}

	XSetErrorHandler(runtimeErrorHandler);

	if (XRRQueryExtension(state.display, &state.randrEventBase, &state.randrErrorBase))
	{
		XRRSelectInput(state.display, state.root, RRScreenChangeNotifyMask | RROutputChangeNotifyMask | RRCrtcChangeNotifyMask);
	}

	if (XSyncQueryExtension(state.display, &state.syncEventBase, &state.syncErrorBase))
	{
		int syncMaj = 0;
		int syncMin = 0;
		state.hasSync = XSyncInitialize(state.display, &syncMaj, &syncMin) != 0;
	}

	veilConfigInitDefaults(&state.config);
	veilConfigLoad(&state.config);
	const char *forceSw = getenv("GELLIUM_FORCE_SOFTWARE");
	if (forceSw != NULL && strcmp(forceSw, "1") == 0)
	{
		state.config.renderMode = VEIL_RENDER_SOFTWARE;
	}
	veilTokensResolve(&state.config, &state.tokens);
	state.themeFrom = state.tokens;
	state.themeTarget = state.tokens;
	state.themeAnimProgress = 1.0;
	veilWatchdogBeat("wm", "init");
	state.renderer = veilRendererCreate(state.display, state.screen, VEIL_RENDER_SOFTWARE);

	refreshMonitors(&state);
	wmFrameInitCursors(&state);
	XDefineCursor(state.display, state.root, state.cursors[WM_HIT_NONE]);
	wmEwmhInit(&state);
	wmInputInit(&state);
	adoptExistingWindows(&state);
	wmCompInit(&state);
	XFlush(state.display);

	int xfd = ConnectionNumber(state.display);
	double lastRibbonTickSec = wmNowSec();
	while (state.running && !gStopFlag && !gRestartFlag)
	{
		if (gReloadConfigFlag)
		{
			gReloadConfigFlag = 0;
			handleReloadConfig(&state);
		}

		veilWatchdogBeat("wm", "events");
		while (XPending(state.display) > 0)
		{
			XEvent ev;
			XNextEvent(state.display, &ev);
			dispatchEvent(&state, &ev);
		}
		wmInputPumpSyncResize(&state);
		wmInputLayoutGestureTick(&state);
		XFlush(state.display);
		double nowRibbonSec = wmNowSec();
		double ribbonDt = nowRibbonSec - lastRibbonTickSec;
		lastRibbonTickSec = nowRibbonSec;
		if (ribbonDt < 0.001) { ribbonDt = 0.001; }
		if (ribbonDt > 0.05) { ribbonDt = 0.05; }
		bool ribbonAnimating = tickRibbonAnimations(&state, ribbonDt);
		veilWatchdogBeat("wm", "comp_render");
		wmCompTickAndRender(&state, wmNowSec());
		XFlush(state.display);
		veilWatchdogBeat("wm", "idle");

		if (gStopFlag || gRestartFlag || gReloadConfigFlag || XEventsQueued(state.display, QueuedAfterReading) > 0)
		{
			continue;
		}

		struct pollfd pfds[2];
		int nfds = 1;
		pfds[0].fd = xfd;
		pfds[0].events = POLLIN;
		pfds[0].revents = 0;
		if (gSigPipe[0] >= 0)
		{
			pfds[1].fd = gSigPipe[0];
			pfds[1].events = POLLIN;
			pfds[1].revents = 0;
			nfds = 2;
		}

		int pollTimeout = wmCompHasPendingWork(&state)
			? 1
			: ((ribbonAnimating || (state.dragMode == WM_DRAG_RESIZE && state.syncPending)) ? 16 : 250);
		int layoutPollMs = wmInputLayoutGesturePollMs(&state);
		if (layoutPollMs >= 0 && layoutPollMs < pollTimeout)
		{
			pollTimeout = layoutPollMs;
		}
		int rc = poll(pfds, (nfds_t)nfds, pollTimeout);
		if (rc < 0 && errno != EINTR)
		{
			break;
		}
		if (nfds == 2 && (pfds[1].revents & POLLIN))
		{
			drainSignalPipe();
		}
	}

	bool doRestart = gRestartFlag != 0;
	char exePath[VEIL_PATH_MAX];
	snprintf(exePath, sizeof(exePath), "%s", state.executablePath);

	wmCompShutdown(&state);
	wmInputCancelLayoutGesture(&state);
	wmInputShutdown(&state);
	wmClientUnmanageAll(&state, doRestart);
	wmEwmhShutdown(&state);
	wmFrameFreeCursors(&state);
	veilRendererDestroy(state.renderer);
	state.renderer = NULL;
	if (state.argbColormap != None)
	{
		XFreeColormap(state.display, state.argbColormap);
	}
	XSync(state.display, False);
	XCloseDisplay(state.display);

	if (gSigPipe[0] >= 0)
	{
		close(gSigPipe[0]);
	}
	if (gSigPipe[1] >= 0)
	{
		close(gSigPipe[1]);
	}

	if (doRestart)
	{
		char *restartArgv[] = { exePath, NULL };
		execv(exePath, restartArgv);
		execvp("gellium-wm", restartArgv);
	}

	return 0;
}
