#include <errno.h>
#include <poll.h>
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
		"  status           Show theme, displays, windows, and PIDs\n"
		"  monitors         List detected XRandR displays\n"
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

int main(int argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "help") == 0 || strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)
	{
		printUsage(argc < 2 ? stderr : stdout);
		return argc < 2 ? 1 : 0;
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
