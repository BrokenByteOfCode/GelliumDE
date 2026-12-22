#define _POSIX_C_SOURCE 200809L

#include "utils/veilWatchdog.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int gFailures = 0;

static void check(bool cond, const char *name)
{
	if (!cond)
	{
		fprintf(stderr, "FAIL: %s\n", name);
		gFailures++;
	}
}

static void testHeartbeatRoundTrip(void)
{
	char tmpl[] = "/tmp/gellium-wd-test-XXXXXX";
	char *tmpDir = mkdtemp(tmpl);
	check(tmpDir != NULL, "mkdtemp");
	if (tmpDir == NULL)
	{
		return;
	}
	setenv("XDG_RUNTIME_DIR", tmpDir, 1);

	veilWatchdogBeat("wm", "comp_render");
	veilWatchdogBeat("wm", "idle");

	char wdDir[512];
	veilWatchdogGetDir(wdDir, (int)sizeof(wdDir));
	VeilWatchdogHeartbeat hb;
	memset(&hb, 0, sizeof(hb));
	check(veilWatchdogReadHeartbeat(wdDir, "wm", &hb), "read heartbeat");
	check(hb.pid == getpid(), "heartbeat pid matches");
	check(hb.monotonicMs > 0, "heartbeat timestamp positive");
	check(strcmp(hb.phase, "comp_render") == 0, "rapid phase change stays throttled within 500ms");
}

static void testEvaluatePolicy(void)
{
	VeilWatchdogPolicy policy = {
		.timeoutMs = 6000,
		.graceMs = 8000,
		.maxRestartsInWindow = 4,
		.windowMs = 60000
	};
	VeilWatchdogHeartbeat hb = {
		.pid = 1234,
		.monotonicMs = 10000,
		.phase = "events"
	};
	int64_t stallMs = 0;

	check(veilWatchdogEvaluate(&policy, 5000, 1000, 1234, false, NULL, 0, &stallMs) == VEIL_WD_OK, "grace period returns OK");
	check(veilWatchdogEvaluate(&policy, 12000, 1000, 1234, true, &hb, 0, &stallMs) == VEIL_WD_OK, "fresh heartbeat returns OK");
	check(stallMs == 2000, "fresh stallMs is 2000");

	check(veilWatchdogEvaluate(&policy, 16500, 1000, 1234, true, &hb, 0, &stallMs) == VEIL_WD_SOFTLOCK, "stale heartbeat returns SOFTLOCK");
	check(stallMs == 6500, "stale stallMs is 6500");

	VeilWatchdogHeartbeat wrongPid = {
		.pid = 9999,
		.monotonicMs = 16000,
		.phase = "idle"
	};
	check(veilWatchdogEvaluate(&policy, 16500, 1000, 1234, true, &wrongPid, 0, &stallMs) == VEIL_WD_SOFTLOCK, "mismatched pid after grace returns SOFTLOCK");
	check(stallMs == 15500, "mismatched pid uses startedAtMs");

	check(veilWatchdogEvaluate(&policy, 12000, 1000, 1234, true, &hb, 4, &stallMs) == VEIL_WD_OK, "healthy process stays OK at restart threshold");
	check(veilWatchdogEvaluate(&policy, 5000, 1000, 1234, false, NULL, 4, &stallMs) == VEIL_WD_OK, "grace period stays OK at restart threshold");
	check(veilWatchdogEvaluate(&policy, 16500, 1000, 1234, true, &hb, 4, &stallMs) == VEIL_WD_CRASH_LOOP, "stalled process at restart threshold returns CRASH_LOOP");
}

static void testFormatIncident(void)
{
	char msg[256];
	veilWatchdogFormatIncident(msg, (int)sizeof(msg), "gellium-wm", 4321, "softlocked", 6200, "comp_render");
	check(strstr(msg, "gellium-wm") != NULL, "format contains component");
	check(strstr(msg, "4321") != NULL, "format contains pid");
	check(strstr(msg, "comp_render") != NULL, "format contains phase");
	check(strstr(msg, "6.2s") != NULL, "format contains duration");
	check(strstr(msg, "preserved") != NULL, "format mentions preserved apps");
}

int main(void)
{
	testHeartbeatRoundTrip();
	testEvaluatePolicy();
	testFormatIncident();

	if (gFailures > 0)
	{
		fprintf(stderr, "watchdog: %d failures\n", gFailures);
		return 1;
	}
	printf("watchdog: all tests passed\n");
	return 0;
}
