#define _POSIX_C_SOURCE 200809L

#include "utils/veilWatchdog.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAX_RESTART_HIST 8
#define INCIDENT_MSG_MAX 384

static volatile sig_atomic_t gStop = 0;
static volatile sig_atomic_t gClearFuse = 0;

static void handleSignal(int sig)
{
	(void)sig;
	gStop = 1;
}

static void handleClearFuse(int sig)
{
	(void)sig;
	gClearFuse = 1;
}

static void sleepMs(int ms)
{
	struct timespec req;
	req.tv_sec = ms / 1000;
	req.tv_nsec = (long)(ms % 1000) * 1000000L;
	while (nanosleep(&req, &req) < 0 && errno == EINTR && !gStop)
	{
	}
}

static void logIncident(const char *dir, const char *message)
{
	fprintf(stderr, "gellium-watchdog: %s\n", message);
	if (dir == NULL || dir[0] == '\0')
	{
		return;
	}
	char path[640];
	snprintf(path, sizeof(path), "%s/incidents.log", dir);
	FILE *f = fopen(path, "a");
	if (f == NULL)
	{
		return;
	}
	time_t now = time(NULL);
	struct tm tmBuf;
	char ts[32] = "unknown";
	if (localtime_r(&now, &tmBuf) != NULL)
	{
		strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tmBuf);
	}
	fprintf(f, "[%s] %s\n", ts, message);
	fclose(f);
}

static void formatExitReason(int status, char *out, size_t outSize)
{
	if (WIFSIGNALED(status))
	{
		snprintf(out, outSize, "crashed (signal %d)", WTERMSIG(status));
		return;
	}
	if (WIFEXITED(status))
	{
		snprintf(out, outSize, "exited (code %d)", WEXITSTATUS(status));
		return;
	}
	snprintf(out, outSize, "terminated");
}

static pid_t spawnProcess(char *const argv[], bool noBootSplash, bool forceSoftware, const char *stderrLogPath)
{
	pid_t pid = fork();
	if (pid < 0)
	{
		return -1;
	}
	if (pid == 0)
	{
		if (noBootSplash)
		{
			setenv("GELLIUM_NO_BOOT_SPLASH", "1", 1);
		}
		if (forceSoftware)
		{
			setenv("GELLIUM_FORCE_SOFTWARE", "1", 1);
		}
		if (stderrLogPath != NULL && stderrLogPath[0] != '\0')
		{
			int logFd = open(stderrLogPath, O_WRONLY | O_CREAT | O_APPEND, 0600);
			if (logFd >= 0)
			{
				dup2(logFd, STDERR_FILENO);
				close(logFd);
			}
		}
		execvp(argv[0], argv);
		_exit(127);
	}
	return pid;
}

static void terminatePid(pid_t pid)
{
	if (pid <= 1)
	{
		return;
	}
	kill(pid, SIGTERM);
	for (int i = 0; i < 15; i++)
	{
		int status = 0;
		pid_t done = waitpid(pid, &status, WNOHANG);
		if (done == pid || (done < 0 && errno == ECHILD))
		{
			return;
		}
		sleepMs(100);
	}
	kill(pid, SIGKILL);
	int status = 0;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
	{
	}
}

static void writeFuseFlag(const char *fusePath)
{
	FILE *ff = fopen(fusePath, "w");
	if (ff != NULL)
	{
		fprintf(ff, "1\n");
		fclose(ff);
	}
}

static pid_t spawnRecoveryNotification(const char *message)
{
	char arg[INCIDENT_MSG_MAX + 32];
	snprintf(arg, sizeof(arg), "watchdog-notify DE Recovered|%s", message);
	char *argv[] = { "gellium-ctl", arg, NULL };
	pid_t pid = fork();
	if (pid == 0)
	{
		execvp(argv[0], argv);
		_exit(127);
	}
	return pid;
}

typedef struct
{
	int64_t times[MAX_RESTART_HIST];
	int count;
} RestartHistory;

static void recordRestart(RestartHistory *hist, int64_t nowMs)
{
	if (hist->count < MAX_RESTART_HIST)
	{
		hist->times[hist->count++] = nowMs;
		return;
	}
	memmove(hist->times, hist->times + 1, sizeof(hist->times[0]) * (MAX_RESTART_HIST - 1));
	hist->times[MAX_RESTART_HIST - 1] = nowMs;
}

static int countRecentRestarts(const RestartHistory *hist, int64_t nowMs, int64_t windowMs)
{
	int n = 0;
	for (int i = 0; i < hist->count; i++)
	{
		if (nowMs - hist->times[i] <= windowMs)
		{
			n++;
		}
	}
	return n;
}

static pid_t startWm(const char *wdDir, bool forceSoftware, int64_t *startedAtOut)
{
	char logPath[640];
	snprintf(logPath, sizeof(logPath), "%s/wm.log", wdDir);
	char *argv[] = { "gellium-wm", NULL };
	pid_t pid = spawnProcess(argv, false, forceSoftware, logPath);
	if (pid > 0)
	{
		char pidBuf[32];
		snprintf(pidBuf, sizeof(pidBuf), "%ld", (long)pid);
		setenv("GELLIUM_WM_PID", pidBuf, 1);
		setenv("GELLIUM_SESSION_INIT_DONE", "1", 1);
		*startedAtOut = veilWatchdogNowMs();
	}
	return pid;
}

static pid_t startShell(bool recovery, int64_t *startedAtOut)
{
	char *argvNormal[] = { "gellium-shell", NULL };
	char *argvRecovery[] = { "gellium-shell", "--no-autostart", NULL };
	pid_t pid = spawnProcess(recovery ? argvRecovery : argvNormal, recovery, false, NULL);
	if (pid > 0)
	{
		*startedAtOut = veilWatchdogNowMs();
	}
	return pid;
}

int main(int argc, char **argv)
{
	VeilWatchdogPolicy policy = {
		.timeoutMs = 6000,
		.graceMs = 8000,
		.maxRestartsInWindow = 4,
		.windowMs = 60000
	};

	const char *envTimeout = getenv("GELLIUM_WATCHDOG_TIMEOUT_MS");
	if (envTimeout != NULL && envTimeout[0] != '\0')
	{
		long parsed = strtol(envTimeout, NULL, 10);
		if (parsed >= 1500 && parsed <= 120000)
		{
			policy.timeoutMs = (int64_t)parsed;
		}
	}

	for (int i = 1; i + 1 < argc; i++)
	{
		if (strcmp(argv[i], "--timeout-ms") == 0)
		{
			long parsed = strtol(argv[++i], NULL, 10);
			if (parsed >= 1500 && parsed <= 120000)
			{
				policy.timeoutMs = (int64_t)parsed;
			}
		}
		else if (strcmp(argv[i], "--grace-ms") == 0)
		{
			long parsed = strtol(argv[++i], NULL, 10);
			if (parsed >= 1000 && parsed <= 60000)
			{
				policy.graceMs = (int64_t)parsed;
			}
		}
	}

	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = handleSignal;
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);

	struct sigaction saFuse;
	memset(&saFuse, 0, sizeof(saFuse));
	saFuse.sa_handler = handleClearFuse;
	sigaction(SIGUSR1, &saFuse, NULL);

	char wdDir[512];
	veilWatchdogGetDir(wdDir, (int)sizeof(wdDir));

	char fusePath[640];
	snprintf(fusePath, sizeof(fusePath), "%s/fuse.blown", wdDir);
	unlink(fusePath);

	char pidPath[640];
	snprintf(pidPath, sizeof(pidPath), "%s/watchdog.pid", wdDir);
	FILE *existingPidFile = fopen(pidPath, "r");
	if (existingPidFile != NULL)
	{
		long oldPid = 0;
		if (fscanf(existingPidFile, "%ld", &oldPid) == 1 && oldPid > 1 && (pid_t)oldPid != getpid())
		{
			if (kill((pid_t)oldPid, 0) == 0)
			{
				kill((pid_t)oldPid, SIGTERM);
				sleepMs(150);
			}
		}
		fclose(existingPidFile);
	}
	FILE *pidFile = fopen(pidPath, "w");
	if (pidFile != NULL)
	{
		fprintf(pidFile, "%ld\n", (long)getpid());
		fclose(pidFile);
	}

	int64_t wmStartedMs = 0;
	int64_t shellStartedMs = 0;
	int64_t wmLastHbMs = 0;
	int64_t shellLastHbMs = 0;
	int64_t wmBackoffUntilMs = 0;
	int64_t shellBackoffUntilMs = 0;
	pid_t notifyPid = -1;
	int64_t notifyStartedMs = 0;
	RestartHistory wmRestarts = { 0 };
	RestartHistory shellRestarts = { 0 };
	char pendingIncident[INCIDENT_MSG_MAX] = "";
	bool wmForceSoftware = false;
	int wmFastCrashes = 0;

	pid_t wmPid = startWm(wdDir, wmForceSoftware, &wmStartedMs);
	if (wmPid <= 0)
	{
		logIncident(wdDir, "failed to launch gellium-wm");
		return 1;
	}
	wmLastHbMs = wmStartedMs;
	sleepMs(350);
	pid_t shellPid = startShell(false, &shellStartedMs);
	if (shellPid <= 0)
	{
		logIncident(wdDir, "failed to launch gellium-shell");
		terminatePid(wmPid);
		return 1;
	}
	shellLastHbMs = shellStartedMs;

	while (!gStop)
	{
		sleepMs(500);
		if (gStop)
		{
			break;
		}

		int64_t nowMs = veilWatchdogNowMs();
		int status = 0;
		pid_t exited;
		while ((exited = waitpid(-1, &status, WNOHANG)) > 0)
		{
			if (exited == notifyPid)
			{
				notifyPid = -1;
				notifyStartedMs = 0;
			}
			else if (exited == wmPid)
			{
				if (WIFEXITED(status) && (WEXITSTATUS(status) == 0 || WEXITSTATUS(status) == 42))
				{
					if (WEXITSTATUS(status) == 42)
					{
						logIncident(wdDir, "X display unavailable; stopping watchdog cleanly");
					}
					wmPid = -1;
					gStop = 1;
					break;
				}
				VeilWatchdogHeartbeat hb;
				bool hasHb = veilWatchdogReadHeartbeat(wdDir, "wm", &hb);
				char reasonBuf[64];
				formatExitReason(status, reasonBuf, sizeof(reasonBuf));
				veilWatchdogFormatIncident(pendingIncident, (int)sizeof(pendingIncident), "gellium-wm", wmPid, reasonBuf, 0, hasHb ? hb.phase : "unknown");
				logIncident(wdDir, pendingIncident);
				recordRestart(&wmRestarts, nowMs);
				if (nowMs - wmStartedMs < 15000)
				{
					wmFastCrashes++;
				}
				else
				{
					wmFastCrashes = 1;
				}
				if (wmFastCrashes >= 2 && !wmForceSoftware)
				{
					wmForceSoftware = true;
					writeFuseFlag(fusePath);
					logIncident(wdDir, "switching gellium-wm to safe software mode");
				}
				if (countRecentRestarts(&wmRestarts, nowMs, policy.windowMs) >= policy.maxRestartsInWindow)
				{
					logIncident(wdDir, "gellium-wm crash loop detected; backing off 5s in safe mode (apps preserved)");
					wmForceSoftware = true;
					writeFuseFlag(fusePath);
					wmPid = -1;
					wmBackoffUntilMs = nowMs + 5000;
					continue;
				}
				sleepMs(300);
				wmPid = startWm(wdDir, wmForceSoftware, &wmStartedMs);
				wmLastHbMs = wmStartedMs;
				sleepMs(350);
				terminatePid(shellPid);
				shellPid = startShell(true, &shellStartedMs);
				shellLastHbMs = shellStartedMs;
				shellBackoffUntilMs = 0;
			}
			else if (exited == shellPid && !gStop)
			{
				VeilWatchdogHeartbeat hb;
				bool hasHb = veilWatchdogReadHeartbeat(wdDir, "shell", &hb);
				char reasonBuf[64];
				formatExitReason(status, reasonBuf, sizeof(reasonBuf));
				veilWatchdogFormatIncident(pendingIncident, (int)sizeof(pendingIncident), "gellium-shell", shellPid, reasonBuf, 0, hasHb ? hb.phase : "unknown");
				logIncident(wdDir, pendingIncident);
				recordRestart(&shellRestarts, nowMs);
				if (countRecentRestarts(&shellRestarts, nowMs, policy.windowMs) >= policy.maxRestartsInWindow)
				{
					logIncident(wdDir, "gellium-shell crash loop detected; backing off 5s (apps preserved)");
					shellPid = -1;
					shellBackoffUntilMs = nowMs + 5000;
					continue;
				}
				shellPid = startShell(true, &shellStartedMs);
				shellLastHbMs = shellStartedMs;
			}
		}

		if (gStop)
		{
			break;
		}

		if (notifyPid > 0 && nowMs - notifyStartedMs >= 5000)
		{
			kill(notifyPid, SIGKILL);
			waitpid(notifyPid, &status, WNOHANG);
			notifyPid = -1;
			notifyStartedMs = 0;
		}

		if (gClearFuse)
		{
			gClearFuse = 0;
			wmForceSoftware = false;
			wmFastCrashes = 0;
			wmRestarts.count = 0;
			shellRestarts.count = 0;
			wmBackoffUntilMs = 0;
			shellBackoffUntilMs = 0;
			unlink(fusePath);
			logIncident(wdDir, "blown fuse cleared; restarting gellium-wm with normal renderer (apps preserved)");
			terminatePid(wmPid);
			sleepMs(300);
			wmPid = startWm(wdDir, false, &wmStartedMs);
			wmLastHbMs = wmStartedMs;
			sleepMs(350);
			terminatePid(shellPid);
			shellPid = startShell(true, &shellStartedMs);
			shellLastHbMs = shellStartedMs;
			snprintf(pendingIncident, sizeof(pendingIncident), "Watchdog fuse cleared; restored normal renderer. Open apps were preserved.");
			continue;
		}

		if (wmPid <= 0 && nowMs >= wmBackoffUntilMs)
		{
			wmBackoffUntilMs = 0;
			wmPid = startWm(wdDir, wmForceSoftware, &wmStartedMs);
			wmLastHbMs = wmStartedMs;
			if (wmPid > 0)
			{
				sleepMs(350);
				terminatePid(shellPid);
				shellPid = startShell(true, &shellStartedMs);
				shellLastHbMs = shellStartedMs;
				shellBackoffUntilMs = 0;
			}
		}

		if (wmPid > 0)
		{
			VeilWatchdogHeartbeat wmHb;
			bool hasWmHb = veilWatchdogReadHeartbeat(wdDir, "wm", &wmHb);
			if (hasWmHb && wmHb.pid == wmPid && wmHb.monotonicMs > wmLastHbMs)
			{
				wmLastHbMs = wmHb.monotonicMs;
			}
			VeilWatchdogHeartbeat effWmHb;
			effWmHb.pid = wmPid;
			effWmHb.monotonicMs = wmLastHbMs > 0 ? wmLastHbMs : wmStartedMs;
			snprintf(effWmHb.phase, sizeof(effWmHb.phase), "%s", (hasWmHb && wmHb.pid == wmPid) ? wmHb.phase : "startup");
			int64_t wmStallMs = 0;
			VeilWatchdogVerdict wmVerdict = veilWatchdogEvaluate(
				&policy,
				nowMs,
				wmStartedMs,
				wmPid,
				true,
				&effWmHb,
				countRecentRestarts(&wmRestarts, nowMs, policy.windowMs),
				&wmStallMs
			);
			if (wmVerdict == VEIL_WD_SOFTLOCK || wmVerdict == VEIL_WD_CRASH_LOOP)
			{
				veilWatchdogFormatIncident(pendingIncident, (int)sizeof(pendingIncident), "gellium-wm", wmPid, "softlocked", wmStallMs, effWmHb.phase);
				logIncident(wdDir, pendingIncident);
				recordRestart(&wmRestarts, nowMs);
				terminatePid(wmPid);
				if (wmVerdict == VEIL_WD_CRASH_LOOP)
				{
					logIncident(wdDir, "gellium-wm crash loop detected; backing off 5s in safe mode (apps preserved)");
					wmForceSoftware = true;
					writeFuseFlag(fusePath);
					wmPid = -1;
					wmBackoffUntilMs = nowMs + 5000;
				}
				else
				{
					sleepMs(300);
					wmPid = startWm(wdDir, wmForceSoftware, &wmStartedMs);
					wmLastHbMs = wmStartedMs;
					sleepMs(350);
					terminatePid(shellPid);
					shellPid = startShell(true, &shellStartedMs);
					shellLastHbMs = shellStartedMs;
					shellBackoffUntilMs = 0;
				}
			}
		}

		if (shellPid <= 0 && wmPid > 0 && nowMs >= shellBackoffUntilMs)
		{
			shellBackoffUntilMs = 0;
			shellPid = startShell(true, &shellStartedMs);
			shellLastHbMs = shellStartedMs;
		}

		if (shellPid > 0)
		{
			VeilWatchdogHeartbeat shellHb;
			bool hasShellHb = veilWatchdogReadHeartbeat(wdDir, "shell", &shellHb);
			if (hasShellHb && shellHb.pid == shellPid && shellHb.monotonicMs > shellLastHbMs)
			{
				shellLastHbMs = shellHb.monotonicMs;
			}
			VeilWatchdogHeartbeat effShellHb;
			effShellHb.pid = shellPid;
			effShellHb.monotonicMs = shellLastHbMs > 0 ? shellLastHbMs : shellStartedMs;
			snprintf(effShellHb.phase, sizeof(effShellHb.phase), "%s", (hasShellHb && shellHb.pid == shellPid) ? shellHb.phase : "startup");
			int64_t shellStallMs = 0;
			VeilWatchdogVerdict shellVerdict = veilWatchdogEvaluate(
				&policy,
				nowMs,
				shellStartedMs,
				shellPid,
				true,
				&effShellHb,
				countRecentRestarts(&shellRestarts, nowMs, policy.windowMs),
				&shellStallMs
			);
			if (shellVerdict == VEIL_WD_SOFTLOCK || shellVerdict == VEIL_WD_CRASH_LOOP)
			{
				veilWatchdogFormatIncident(pendingIncident, (int)sizeof(pendingIncident), "gellium-shell", shellPid, "softlocked", shellStallMs, effShellHb.phase);
				logIncident(wdDir, pendingIncident);
				recordRestart(&shellRestarts, nowMs);
				terminatePid(shellPid);
				if (shellVerdict == VEIL_WD_CRASH_LOOP)
				{
					logIncident(wdDir, "gellium-shell crash loop detected; backing off 5s (apps preserved)");
					shellPid = -1;
					shellBackoffUntilMs = nowMs + 5000;
				}
				else
				{
					shellPid = startShell(true, &shellStartedMs);
					shellLastHbMs = shellStartedMs;
				}
			}
			else if (pendingIncident[0] != '\0' && notifyPid <= 0 && hasShellHb && shellHb.pid == shellPid && nowMs - shellStartedMs >= 1000)
			{
				notifyPid = spawnRecoveryNotification(pendingIncident);
				notifyStartedMs = notifyPid > 0 ? nowMs : 0;
				pendingIncident[0] = '\0';
			}
		}
	}

	terminatePid(notifyPid);
	terminatePid(shellPid);
	terminatePid(wmPid);
	FILE *checkPid = fopen(pidPath, "r");
	if (checkPid != NULL)
	{
		long curPid = 0;
		bool isMine = (fscanf(checkPid, "%ld", &curPid) == 1 && (pid_t)curPid == getpid());
		fclose(checkPid);
		if (isMine)
		{
			unlink(pidPath);
			unlink(fusePath);
		}
	}
	return 0;
}
