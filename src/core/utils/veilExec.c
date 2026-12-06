#define _POSIX_C_SOURCE 200809L

#include "utils/veilExec.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

static void closeInheritedFds(void)
{
	long maxFd = sysconf(_SC_OPEN_MAX);
	if (maxFd < 0 || maxFd > 1024)
	{
		maxFd = 1024;
	}

	for (int fd = 3; fd < (int)maxFd; fd++)
	{
		close(fd);
	}
}

void veilExecSpawnDetached(const char *command)
{
	if (command == NULL || command[0] == '\0')
	{
		return;
	}

	pid_t pid = fork();
	if (pid < 0)
	{
		fprintf(stderr, "gellium-shell: fork failed: %s\n", strerror(errno));
		return;
	}

	if (pid == 0)
	{
		setsid();
		pid_t grandchild = fork();
		if (grandchild == 0)
		{
			closeInheritedFds();
			int devnull = open("/dev/null", O_RDWR);
			if (devnull >= 0)
			{
				dup2(devnull, STDIN_FILENO);
				if (devnull > 2)
				{
					close(devnull);
				}
			}

			execl("/bin/sh", "sh", "-c", command, (char *)NULL);
			_exit(127);
		}

		_exit(0);
	}

	waitpid(pid, NULL, 0);
}

void veilExecSpawnArgv(char *const argv[])
{
	if (argv == NULL || argv[0] == NULL)
	{
		return;
	}

	pid_t pid = fork();
	if (pid < 0)
	{
		return;
	}

	if (pid == 0)
	{
		setsid();
		pid_t grandchild = fork();
		if (grandchild == 0)
		{
			closeInheritedFds();
			execvp(argv[0], argv);
			_exit(127);
		}

		_exit(0);
	}

	waitpid(pid, NULL, 0);
}

bool veilExecRunCapture(const char *command, char *output, int outputSize)
{
	if (command == NULL || output == NULL || outputSize <= 1)
	{
		return false;
	}

	output[0] = '\0';
	FILE *pipe = popen(command, "r");
	if (pipe == NULL)
	{
		return false;
	}

	size_t total = 0;
	while (total < (size_t)(outputSize - 1))
	{
		size_t n = fread(output + total, 1, (size_t)(outputSize - 1) - total, pipe);
		if (n == 0)
		{
			break;
		}

		total += n;
	}

	output[total] = '\0';
	int status = pclose(pipe);
	return status == 0;
}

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

int veilIpcCreateServer(char *socketPathOut, int pathSize)
{
	buildSocketPath(socketPathOut, pathSize);
	unlink(socketPathOut);

	int fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (fd < 0)
	{
		fprintf(stderr, "gellium-shell: ipc socket failed: %s\n", strerror(errno));
		return -1;
	}

	int flags = fcntl(fd, F_GETFL, 0);
	if (flags >= 0)
	{
		fcntl(fd, F_SETFL, flags | O_NONBLOCK);
	}

	fcntl(fd, F_SETFD, FD_CLOEXEC);

	struct sockaddr_un addr;
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", socketPathOut);

	if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
	{
		fprintf(stderr, "gellium-shell: ipc bind failed: %s\n", strerror(errno));
		close(fd);
		return -1;
	}

	chmod(socketPathOut, 0600);

	if (listen(fd, 8) < 0)
	{
		fprintf(stderr, "gellium-shell: ipc listen failed: %s\n", strerror(errno));
		close(fd);
		unlink(socketPathOut);
		return -1;
	}

	return fd;
}

int veilIpcAcceptCommand(int serverFd, char *cmdOut, int cmdSize)
{
	if (serverFd < 0 || cmdOut == NULL || cmdSize <= 1)
	{
		return -1;
	}

	int clientFd = accept(serverFd, NULL, NULL);
	if (clientFd < 0)
	{
		return -1;
	}

	int cflags = fcntl(clientFd, F_GETFL, 0);
	if (cflags >= 0)
	{
		fcntl(clientFd, F_SETFL, cflags | O_NONBLOCK);
	}

	struct pollfd pfd;
	pfd.fd = clientFd;
	pfd.events = POLLIN;
	pfd.revents = 0;

	ssize_t n = -1;
	if (poll(&pfd, 1, 100) > 0 && (pfd.revents & POLLIN))
	{
		n = read(clientFd, cmdOut, (size_t)(cmdSize - 1));
	}

	if (n <= 0)
	{
		close(clientFd);
		return -1;
	}

	cmdOut[n] = '\0';
	while (n > 0 && (cmdOut[n - 1] == '\n' || cmdOut[n - 1] == '\r' || cmdOut[n - 1] == ' '))
	{
		cmdOut[n - 1] = '\0';
		n--;
	}

	if (cmdOut[0] == '\0')
	{
		close(clientFd);
		return -1;
	}

	return clientFd;
}

void veilIpcReplyAndClose(int clientFd, const char *reply)
{
	if (clientFd < 0)
	{
		return;
	}
	if (reply != NULL && reply[0] != '\0')
	{
		size_t len = strlen(reply);
		ssize_t ignored = send(clientFd, reply, len, MSG_NOSIGNAL);
		(void)ignored;
		if (reply[len - 1] != '\n')
		{
			ssize_t nl = send(clientFd, "\n", 1, MSG_NOSIGNAL);
			(void)nl;
		}
	}
	close(clientFd);
}

bool veilIpcReadCommand(int serverFd, char *cmdOut, int cmdSize)
{
	int clientFd = veilIpcAcceptCommand(serverFd, cmdOut, cmdSize);
	if (clientFd < 0)
	{
		return false;
	}
	close(clientFd);
	return true;
}

bool veilIpcSend(const char *cmd)
{
	if (cmd == NULL || cmd[0] == '\0')
	{
		return false;
	}

	char path[108];
	buildSocketPath(path, (int)sizeof(path));

	int fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (fd < 0)
	{
		return false;
	}

	struct sockaddr_un addr;
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path);

	if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
	{
		close(fd);
		return false;
	}

	ssize_t written = write(fd, cmd, strlen(cmd));
	close(fd);
	return written > 0;
}

void veilIpcCloseServer(int serverFd, const char *socketPath)
{
	if (serverFd >= 0)
	{
		close(serverFd);
	}

	if (socketPath != NULL && socketPath[0] != '\0')
	{
		unlink(socketPath);
	}
}
