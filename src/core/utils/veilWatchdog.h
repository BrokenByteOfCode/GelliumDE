#ifndef VEIL_WATCHDOG_H
#define VEIL_WATCHDOG_H

#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

#define VEIL_WATCHDOG_PHASE_MAX 64

typedef enum
{
	VEIL_WD_OK = 0,
	VEIL_WD_SOFTLOCK,
	VEIL_WD_CRASH_LOOP
} VeilWatchdogVerdict;

typedef struct
{
	pid_t pid;
	int64_t monotonicMs;
	char phase[VEIL_WATCHDOG_PHASE_MAX];
} VeilWatchdogHeartbeat;

typedef struct
{
	int64_t timeoutMs;
	int64_t graceMs;
	int maxRestartsInWindow;
	int64_t windowMs;
} VeilWatchdogPolicy;

int64_t veilWatchdogNowMs(void);
void veilWatchdogGetDir(char *out, int outSize);
void veilWatchdogBeat(const char *component, const char *phase);
bool veilWatchdogReadHeartbeat(const char *dir, const char *component, VeilWatchdogHeartbeat *out);
VeilWatchdogVerdict veilWatchdogEvaluate(
	const VeilWatchdogPolicy *policy,
	int64_t nowMs,
	int64_t startedAtMs,
	pid_t expectedPid,
	bool hasHb,
	const VeilWatchdogHeartbeat *hb,
	int recentRestartCount,
	int64_t *stallMsOut
);
void veilWatchdogFormatIncident(
	char *out,
	int outSize,
	const char *component,
	pid_t pid,
	const char *reason,
	int64_t stallMs,
	const char *phase
);

#endif
