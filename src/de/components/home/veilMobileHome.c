#define _POSIX_C_SOURCE 200809L

#include "components/home/veilMobileHome.h"
#include "state/veilState.h"

#include <math.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t gUreniumPid = -1;

static bool hasMobileMonitor(const VeilState *state)
{
	if (state == NULL)
	{
		return false;
	}
	double s = state->uiScale > 0.1 ? state->uiScale : 1.0;
	for (int i = 0; i < state->monitorCount; i++)
	{
		int logW = (int)llround((double)state->monitors[i].width / s);
		if (logW >= 220 && logW < 600)
		{
			return true;
		}
	}
	return false;
}

static void stopUrenium(void)
{
	if (gUreniumPid <= 0)
	{
		return;
	}
	kill(gUreniumPid, SIGTERM);
	waitpid(gUreniumPid, NULL, 0);
	gUreniumPid = -1;
}

static void startUrenium(void)
{
	if (gUreniumPid > 0)
	{
		int st = 0;
		if (waitpid(gUreniumPid, &st, WNOHANG) == 0)
		{
			kill(gUreniumPid, SIGUSR1);
			return;
		}
		gUreniumPid = -1;
	}

	char exeBuf[VEIL_PATH_MAX];
	const char *exe = "gellium-urenium";
	ssize_t n = readlink("/proc/self/exe", exeBuf, sizeof(exeBuf) - 1);
	if (n > 0)
	{
		exeBuf[n] = '\0';
		char *slash = strrchr(exeBuf, '/');
		if (slash != NULL)
		{
			size_t dirLen = (size_t)(slash - exeBuf);
			if (dirLen + 1 + strlen("gellium-urenium") < sizeof(exeBuf))
			{
				strcpy(exeBuf + dirLen + 1, "gellium-urenium");
				if (access(exeBuf, X_OK) == 0)
				{
					exe = exeBuf;
				}
			}
		}
	}

	pid_t pid = fork();
	if (pid == 0)
	{
		const char *argv[] = { exe, NULL };
		execvp(exe, (char *const *)argv);
		_exit(127);
	}
	if (pid > 0)
	{
		gUreniumPid = pid;
	}
}

void veilMobileHomeInit(VeilState *state)
{
	veilMobileHomeRebuild(state);
}

void veilMobileHomeRebuild(VeilState *state)
{
	if (hasMobileMonitor(state))
	{
		startUrenium();
	}
	else
	{
		stopUrenium();
	}
}

bool veilMobileHomeUpdate(VeilState *state, double dt)
{
	(void)state;
	(void)dt;
	if (gUreniumPid > 0)
	{
		int st = 0;
		if (waitpid(gUreniumPid, &st, WNOHANG) > 0)
		{
			gUreniumPid = -1;
		}
	}
	return false;
}

void veilMobileHomeRender(VeilState *state)
{
	(void)state;
}

bool veilMobileHomeHandleEvent(VeilState *state, const XEvent *ev)
{
	(void)state;
	(void)ev;
	return false;
}

void veilMobileHomeDestroy(VeilState *state)
{
	(void)state;
	stopUrenium();
}
