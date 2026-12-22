#define _POSIX_C_SOURCE 200809L

#include "utils/veilWatchdog.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

int64_t veilWatchdogNowMs(void)
{
	struct timespec ts;
	if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
	{
		return 0;
	}
	return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000L);
}

static void sanitizeDisplayName(char *out, int outSize)
{
	const char *display = getenv("DISPLAY");
	if (display == NULL || display[0] == '\0')
	{
		snprintf(out, (size_t)outSize, "0");
		return;
	}
	const char *colon = strrchr(display, ':');
	const char *dotAfterColon = colon != NULL ? strchr(colon, '.') : NULL;
	int j = 0;
	for (int i = 0; display[i] != '\0' && j < outSize - 1; i++)
	{
		if (dotAfterColon != NULL && &display[i] == dotAfterColon)
		{
			break;
		}
		char c = display[i];
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
		{
			out[j++] = c;
		}
		else
		{
			out[j++] = '_';
		}
	}
	out[j] = '\0';
	if (j == 0)
	{
		snprintf(out, (size_t)outSize, "0");
	}
}

void veilWatchdogGetDir(char *out, int outSize)
{
	if (out == NULL || outSize <= 0)
	{
		return;
	}
	const char *xdgRuntime = getenv("XDG_RUNTIME_DIR");
	char base[512];
	if (xdgRuntime != NULL && xdgRuntime[0] == '/')
	{
		snprintf(base, sizeof(base), "%s", xdgRuntime);
	}
	else
	{
		snprintf(base, sizeof(base), "/tmp/gellium-runtime-%lu", (unsigned long)getuid());
		mkdir(base, 0700);
	}
	char dispTag[32];
	sanitizeDisplayName(dispTag, (int)sizeof(dispTag));
	if (strcmp(dispTag, "0") == 0 || strcmp(dispTag, "_0") == 0)
	{
		snprintf(out, (size_t)outSize, "%.480s/gellium-watchdog", base);
	}
	else
	{
		snprintf(out, (size_t)outSize, "%.440s/gellium-watchdog-%s", base, dispTag);
	}
	mkdir(out, 0700);
}

static int64_t gLastBeatMs = 0;
static char gLastBeatComp[32] = "";
static char gLastBeatXdg[512] = "";
static char gLastBeatDisplay[64] = "";

void veilWatchdogBeat(const char *component, const char *phase)
{
	if (component == NULL || component[0] == '\0')
	{
		return;
	}
	const char *safePhase = (phase != NULL && phase[0] != '\0') ? phase : "run";
	const char *xdgEnv = getenv("XDG_RUNTIME_DIR");
	const char *safeXdg = xdgEnv != NULL ? xdgEnv : "";
	const char *dispEnv = getenv("DISPLAY");
	const char *safeDisp = dispEnv != NULL ? dispEnv : "";
	int64_t nowMs = veilWatchdogNowMs();
	if (gLastBeatMs > 0 &&
		strcmp(component, gLastBeatComp) == 0 &&
		strcmp(safeXdg, gLastBeatXdg) == 0 &&
		strcmp(safeDisp, gLastBeatDisplay) == 0 &&
		nowMs - gLastBeatMs < 500)
	{
		return;
	}
	gLastBeatMs = nowMs;
	snprintf(gLastBeatComp, sizeof(gLastBeatComp), "%s", component);
	snprintf(gLastBeatXdg, sizeof(gLastBeatXdg), "%s", safeXdg);
	snprintf(gLastBeatDisplay, sizeof(gLastBeatDisplay), "%s", safeDisp);

	char dir[512];
	veilWatchdogGetDir(dir, (int)sizeof(dir));
	char tmpPath[640];
	char dstPath[640];
	snprintf(tmpPath, sizeof(tmpPath), "%s/%s.hb.tmp", dir, component);
	snprintf(dstPath, sizeof(dstPath), "%s/%s.hb", dir, component);

	FILE *f = fopen(tmpPath, "w");
	if (f == NULL)
	{
		return;
	}
	int written = fprintf(f, "%ld %lld %s\n", (long)getpid(), (long long)nowMs, safePhase);
	int closed = fclose(f);
	if (written < 0 || closed != 0)
	{
		unlink(tmpPath);
		return;
	}
	if (rename(tmpPath, dstPath) != 0)
	{
		unlink(tmpPath);
	}
}

bool veilWatchdogReadHeartbeat(const char *dir, const char *component, VeilWatchdogHeartbeat *out)
{
	if (dir == NULL || component == NULL || out == NULL)
	{
		return false;
	}
	char path[640];
	snprintf(path, sizeof(path), "%s/%s.hb", dir, component);
	FILE *f = fopen(path, "r");
	if (f == NULL)
	{
		return false;
	}
	long pidVal = 0;
	long long msVal = 0;
	char phaseBuf[VEIL_WATCHDOG_PHASE_MAX];
	phaseBuf[0] = '\0';
	int matched = fscanf(f, "%ld %lld %63s", &pidVal, &msVal, phaseBuf);
	fclose(f);
	if (matched < 2)
	{
		return false;
	}
	out->pid = (pid_t)pidVal;
	out->monotonicMs = (int64_t)msVal;
	snprintf(out->phase, sizeof(out->phase), "%s", phaseBuf[0] != '\0' ? phaseBuf : "unknown");
	return true;
}

VeilWatchdogVerdict veilWatchdogEvaluate(
	const VeilWatchdogPolicy *policy,
	int64_t nowMs,
	int64_t startedAtMs,
	pid_t expectedPid,
	bool hasHb,
	const VeilWatchdogHeartbeat *hb,
	int recentRestartCount,
	int64_t *stallMsOut
)
{
	if (stallMsOut != NULL)
	{
		*stallMsOut = 0;
	}
	if (policy == NULL)
	{
		return VEIL_WD_OK;
	}
	if (nowMs - startedAtMs < policy->graceMs)
	{
		return VEIL_WD_OK;
	}
	int64_t lastSeenMs = (hasHb && hb != NULL && hb->pid == expectedPid) ? hb->monotonicMs : startedAtMs;
	int64_t stallMs = nowMs - lastSeenMs;
	if (stallMs < 0)
	{
		stallMs = 0;
	}
	if (stallMsOut != NULL)
	{
		*stallMsOut = stallMs;
	}
	if (stallMs < policy->timeoutMs)
	{
		return VEIL_WD_OK;
	}
	return recentRestartCount >= policy->maxRestartsInWindow ? VEIL_WD_CRASH_LOOP : VEIL_WD_SOFTLOCK;
}

void veilWatchdogFormatIncident(
	char *out,
	int outSize,
	const char *component,
	pid_t pid,
	const char *reason,
	int64_t stallMs,
	const char *phase
)
{
	if (out == NULL || outSize <= 0)
	{
		return;
	}
	const char *comp = (component != NULL && component[0] != '\0') ? component : "de";
	const char *why = (reason != NULL && reason[0] != '\0') ? reason : "softlocked";
	const char *ph = (phase != NULL && phase[0] != '\0') ? phase : "unknown";
	double secs = (double)stallMs / 1000.0;
	snprintf(
		out,
		(size_t)outSize,
		"%s (PID %ld) %s in '%s' for %.1fs and was restarted. Open apps were preserved.",
		comp,
		(long)pid,
		why,
		ph,
		secs
	);
}
