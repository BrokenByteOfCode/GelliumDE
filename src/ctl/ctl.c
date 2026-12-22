#define _POSIX_C_SOURCE 200809L

#include "utils/veilWatchdog.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

static void buildSocketPath(char *pathOut, int pathSize)
{
	const char *display = getenv("DISPLAY");
	if (display == NULL || display[0] == '\0')
	{
		display = "0";
	}

	const char *colon = strrchr(display, ':');
	const char *dotAfterColon = colon != NULL ? strchr(colon, '.') : NULL;

	char sanitized[32];
	int j = 0;
	for (int i = 0; display[i] != '\0' && j < (int)sizeof(sanitized) - 1; i++)
	{
		if (dotAfterColon != NULL && &display[i] == dotAfterColon)
		{
			break;
		}

		char c = display[i];
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
		{
			sanitized[j++] = c;
		}
		else
		{
			sanitized[j++] = '_';
		}
	}

	sanitized[j] = '\0';

	const char *runtimeDir = getenv("XDG_RUNTIME_DIR");
	struct stat st;
	if (runtimeDir != NULL && runtimeDir[0] == '/' && stat(runtimeDir, &st) == 0 && S_ISDIR(st.st_mode))
	{
		snprintf(pathOut, (size_t)pathSize, "%.56s/gellium-%s.sock", runtimeDir, sanitized);
		return;
	}

	snprintf(pathOut, (size_t)pathSize, "/tmp/gellium-%d-%s.sock", (int)getuid(), sanitized);
}

static void printUsage(FILE *stream)
{
	fprintf(stream,
		"GelliumDE Control CLI (gellium-ctl)\n"
		"Usage: gellium-ctl <command>\n\n"
		"Inspection:\n"
		"  status                      Show theme, displays, windows, and PIDs\n"
		"  watchdog                    Show watchdog install, process, heartbeat, and incident status\n"
		"  watchdog clear-blown-fuse   Reset safe software mode and restore normal renderer\n"
		"  monitors                    List detected XRandR displays\n"
		"  windows          List managed windows\n\n"
		"Shell & UI:\n"
		"  launcher         Toggle Quick Search\n"
		"  locator          Toggle Locator app grid\n"
		"  run              Toggle Run / Hot-Reload modal\n"
		"  control          Toggle Control Center\n"
		"  settings         Open Settings window\n"
		"  bootscreen       Show 5s boot screen animation\n"
		"  perf             Toggle compositor performance HUD\n"
		"  switcher-next    Open / advance Alt+Tab window switcher\n"
		"  switcher-prev    Open / step backward in window switcher\n"
		"  switcher-close   Close window switcher\n"
		"  theme-toggle     Switch between Dark and Light theme\n\n"
		"Session:\n"
		"  reload           Reload config, apps, wallpaper, and theme\n"
		"  restart          Hot-reload WM and Shell in place\n"
		"  resume-refresh   Re-apply displays, keyboard, and compositor\n"
		"  quit             Stop gellium-shell\n\n"
		"Window Management:\n"
		"  snap-left | snap-right | snap-max | snap-toggle-max | snap-down\n"
		"  snap-tl | snap-tr | snap-bl | snap-br | snap-center\n"
		"  move-mon-prev | move-mon-next\n"
		"  nudge-left | nudge-right | nudge-up | nudge-down\n"
	);
}

static bool findInPath(const char *binaryName, char *outPath, size_t outSize)
{
	const char *pathEnv = getenv("PATH");
	if (pathEnv == NULL || pathEnv[0] == '\0')
	{
		return false;
	}
	char copy[4096];
	snprintf(copy, sizeof(copy), "%s", pathEnv);
	char *savePtr = NULL;
	char *dir = strtok_r(copy, ":", &savePtr);
	while (dir != NULL)
	{
		if (dir[0] != '\0')
		{
			char cand[1024];
			snprintf(cand, sizeof(cand), "%s/%s", dir, binaryName);
			if (access(cand, X_OK) == 0)
			{
				snprintf(outPath, outSize, "%s", cand);
				return true;
			}
		}
		dir = strtok_r(NULL, ":", &savePtr);
	}
	return false;
}

static void printHeartbeatLine(const char *wdDir, const char *label, const char *component, int64_t nowMs)
{
	VeilWatchdogHeartbeat hb;
	if (!veilWatchdogReadHeartbeat(wdDir, component, &hb))
	{
		printf("  %-10s no heartbeat\n", label);
		return;
	}
	double ageSec = (double)(nowMs - hb.monotonicMs) / 1000.0;
	if (ageSec < 0.0)
	{
		ageSec = 0.0;
	}
	bool alive = (hb.pid > 1 && kill(hb.pid, 0) == 0);
	printf("  %-10s PID %-6ld %-5s  age=%.1fs  phase=%s\n", label, (long)hb.pid, alive ? "alive" : "dead", ageSec, hb.phase);
}

static void printWatchdogStatus(void)
{
	char binPath[1024];
	if (findInPath("gellium-watchdog", binPath, sizeof(binPath)))
	{
		printf("Installed:  %s\n", binPath);
	}
	else
	{
		printf("Installed:  no (run ./scripts/install.sh)\n");
	}

	char wdDir[512];
	veilWatchdogGetDir(wdDir, (int)sizeof(wdDir));

	char pidPath[640];
	snprintf(pidPath, sizeof(pidPath), "%s/watchdog.pid", wdDir);
	long wdPid = 0;
	FILE *pf = fopen(pidPath, "r");
	if (pf != NULL)
	{
		if (fscanf(pf, "%ld", &wdPid) != 1)
		{
			wdPid = 0;
		}
		fclose(pf);
	}
	if (wdPid > 1 && kill((pid_t)wdPid, 0) == 0)
	{
		printf("Daemon:     running (PID %ld)\n", wdPid);
	}
	else
	{
		printf("Daemon:     not running\n");
	}

	char fusePath[640];
	snprintf(fusePath, sizeof(fusePath), "%s/fuse.blown", wdDir);
	if (access(fusePath, F_OK) == 0)
	{
		printf("Fuse:       BLOWN (safe software mode; run 'gellium-ctl watchdog clear-blown-fuse')\n");
	}
	else
	{
		printf("Fuse:       ok\n");
	}

	int64_t nowMs = veilWatchdogNowMs();
	printf("Heartbeats:\n");
	printHeartbeatLine(wdDir, "wm:", "wm", nowMs);
	printHeartbeatLine(wdDir, "shell:", "shell", nowMs);

	char logPath[640];
	snprintf(logPath, sizeof(logPath), "%s/incidents.log", wdDir);
	FILE *lf = fopen(logPath, "r");
	printf("Incidents:\n");
	char buf[512];
	if (lf == NULL)
	{
		printf("  none\n");
	}
	else
	{
		char lines[5][512];
		int total = 0;
		while (fgets(buf, (int)sizeof(buf), lf) != NULL)
		{
			snprintf(lines[total % 5], sizeof(lines[0]), "%s", buf);
			total++;
		}
		fclose(lf);
		if (total == 0)
		{
			printf("  none\n");
		}
		else
		{
			int start = total > 5 ? total - 5 : 0;
			for (int i = start; i < total; i++)
			{
				fputs("  ", stdout);
				fputs(lines[i % 5], stdout);
			}
		}
	}

	char wmLogPath[640];
	snprintf(wmLogPath, sizeof(wmLogPath), "%s/wm.log", wdDir);
	FILE *wf = fopen(wmLogPath, "r");
	if (wf != NULL)
	{
		char wLines[5][512];
		int wTotal = 0;
		while (fgets(buf, (int)sizeof(buf), wf) != NULL)
		{
			snprintf(wLines[wTotal % 5], sizeof(wLines[0]), "%s", buf);
			wTotal++;
		}
		fclose(wf);
		if (wTotal > 0)
		{
			printf("WM Log (last 5 lines):\n");
			int wStart = wTotal > 5 ? wTotal - 5 : 0;
			for (int i = wStart; i < wTotal; i++)
			{
				fputs("  ", stdout);
				fputs(wLines[i % 5], stdout);
			}
		}
	}
}

static int clearWatchdogFuse(void)
{
	char wdDir[512];
	veilWatchdogGetDir(wdDir, (int)sizeof(wdDir));

	char fusePath[640];
	snprintf(fusePath, sizeof(fusePath), "%s/fuse.blown", wdDir);
	unlink(fusePath);

	char pidPath[640];
	snprintf(pidPath, sizeof(pidPath), "%s/watchdog.pid", wdDir);
	long wdPid = 0;
	FILE *pf = fopen(pidPath, "r");
	if (pf != NULL)
	{
		if (fscanf(pf, "%ld", &wdPid) != 1)
		{
			wdPid = 0;
		}
		fclose(pf);
	}

	if (wdPid > 1 && kill((pid_t)wdPid, 0) == 0)
	{
		if (kill((pid_t)wdPid, SIGUSR1) == 0)
		{
			printf("Watchdog fuse cleared; signaled daemon (PID %ld) to restore normal renderer.\n", wdPid);
			return 0;
		}
		fprintf(stderr, "gellium-ctl: failed to signal watchdog PID %ld: %s\n", wdPid, strerror(errno));
		return 1;
	}

	printf("Watchdog fuse cleared (daemon not running).\n");
	return 0;
}

int main(int argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "help") == 0 || strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)
	{
		printUsage(argc < 2 ? stderr : stdout);
		return argc < 2 ? 1 : 0;
	}

	if (strcmp(argv[1], "watchdog") == 0)
	{
		if (argc >= 3 && strcmp(argv[2], "clear-blown-fuse") == 0)
		{
			return clearWatchdogFuse();
		}
		printWatchdogStatus();
		return 0;
	}

	char path[104];
	buildSocketPath(path, (int)sizeof(path));

	int fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (fd < 0)
	{
		fprintf(stderr, "gellium-ctl: socket creation failed: %s\n", strerror(errno));
		return 1;
	}

	struct sockaddr_un addr;
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path);

	if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
	{
		const char *disp = getenv("DISPLAY");
		fprintf(
			stderr,
			"gellium-ctl: cannot connect to %s (%s)\n"
			"Hint: check that gellium-shell is running on DISPLAY=%s\n",
			path,
			strerror(errno),
			(disp && disp[0] != '\0') ? disp : "<unset>"
		);
		close(fd);
		return 1;
	}

	ssize_t len = (ssize_t)strlen(argv[1]);
	if (write(fd, argv[1], (size_t)len) != len)
	{
		fprintf(stderr, "gellium-ctl: failed to send '%s': %s\n", argv[1], strerror(errno));
		close(fd);
		return 1;
	}
	shutdown(fd, SHUT_WR);

	char reply[4096];
	size_t total = 0;
	while (total < sizeof(reply) - 1)
	{
		struct pollfd pfd;
		pfd.fd = fd;
		pfd.events = POLLIN;
		pfd.revents = 0;
		int rc = poll(&pfd, 1, 1500);
		if (rc <= 0)
		{
			break;
		}
		ssize_t n = read(fd, reply + total, sizeof(reply) - 1 - total);
		if (n <= 0)
		{
			break;
		}
		total += (size_t)n;
	}
	close(fd);

	reply[total] = '\0';
	if (total == 0)
	{
		printf("gellium-ctl: sent '%s' (no reply)\n", argv[1]);
		return 0;
	}

	bool isErr = strncmp(reply, "ERR:", 4) == 0;
	FILE *out = isErr ? stderr : stdout;
	fputs(reply, out);
	if (reply[total - 1] != '\n')
	{
		fputc('\n', out);
	}
	return isErr ? 1 : 0;
}
