#define _POSIX_C_SOURCE 200809L

#include "utils/veilExec.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int64_t execNowMs(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000);
}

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

void veilExecSpawnArgvInDir(char *const argv[], const char *workingDir)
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
			int devnull = open("/dev/null", O_RDWR);
			if (devnull >= 0)
			{
				dup2(devnull, STDIN_FILENO);
				if (devnull > 2)
				{
					close(devnull);
				}
			}
			if (workingDir != NULL && workingDir[0] != '\0')
			{
				if (chdir(workingDir) != 0)
				{
					fprintf(stderr, "gellium-shell: chdir failed for %s: %s\n", workingDir, strerror(errno));
				}
			}
			execvp(argv[0], argv);
			_exit(127);
		}

		_exit(0);
	}

	waitpid(pid, NULL, 0);
}

void veilExecSpawnArgv(char *const argv[])
{
	veilExecSpawnArgvInDir(argv, NULL);
}

static bool isExecutableFile(const char *path)
{
	struct stat st;
	if (stat(path, &st) != 0)
	{
		return false;
	}
	if (S_ISDIR(st.st_mode))
	{
		return false;
	}
	return access(path, X_OK) == 0;
}

bool veilExecFindInPath(const char *name, char *pathOut, int pathSize)
{
	if (pathOut != NULL && pathSize > 0)
	{
		pathOut[0] = '\0';
	}
	if (name == NULL || name[0] == '\0')
	{
		return false;
	}

	if (strchr(name, '/') != NULL)
	{
		if (!isExecutableFile(name))
		{
			return false;
		}
		if (pathOut != NULL && pathSize > 0)
		{
			snprintf(pathOut, (size_t)pathSize, "%s", name);
		}
		return true;
	}

	const char *envPath = getenv("PATH");
	if (envPath == NULL || envPath[0] == '\0')
	{
		envPath = "/usr/local/bin:/usr/bin:/bin:/usr/local/sbin:/usr/sbin:/sbin";
	}

	char pathCopy[4096];
	snprintf(pathCopy, sizeof(pathCopy), "%s", envPath);

	char *savePtr = NULL;
	char *dir = strtok_r(pathCopy, ":", &savePtr);
	while (dir != NULL)
	{
		if (dir[0] != '\0')
		{
			char candidate[1024];
			int n = snprintf(candidate, sizeof(candidate), "%s/%s", dir, name);
			if (n > 0 && (size_t)n < sizeof(candidate) && isExecutableFile(candidate))
			{
				if (pathOut != NULL && pathSize > 0)
				{
					snprintf(pathOut, (size_t)pathSize, "%s", candidate);
				}
				return true;
			}
		}
		dir = strtok_r(NULL, ":", &savePtr);
	}

	return false;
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

bool veilExecRunArgvCapture(char *const argv[], char *output, int outputSize)
{
	if (argv == NULL || argv[0] == NULL || output == NULL || outputSize <= 1)
	{
		return false;
	}

	output[0] = '\0';
	int pipefd[2];
	if (pipe(pipefd) != 0)
	{
		return false;
	}

	pid_t pid = fork();
	if (pid < 0)
	{
		close(pipefd[0]);
		close(pipefd[1]);
		return false;
	}

	if (pid == 0)
	{
		close(pipefd[0]);
		dup2(pipefd[1], STDOUT_FILENO);
		close(pipefd[1]);
		int devnull = open("/dev/null", O_RDWR);
		if (devnull >= 0)
		{
			dup2(devnull, STDIN_FILENO);
			dup2(devnull, STDERR_FILENO);
			if (devnull > 2)
			{
				close(devnull);
			}
		}
		closeInheritedFds();
		execvp(argv[0], argv);
		_exit(127);
	}

	close(pipefd[1]);
	int rflags = fcntl(pipefd[0], F_GETFL, 0);
	if (rflags >= 0)
	{
		fcntl(pipefd[0], F_SETFL, rflags | O_NONBLOCK);
	}

	int64_t deadlineMs = execNowMs() + 1500;
	bool timedOut = false;
	size_t total = 0;
	while (total < (size_t)(outputSize - 1))
	{
		int64_t remaining = deadlineMs - execNowMs();
		if (remaining <= 0)
		{
			timedOut = true;
			break;
		}
		struct pollfd pfd;
		pfd.fd = pipefd[0];
		pfd.events = POLLIN;
		pfd.revents = 0;
		int prc = poll(&pfd, 1, (int)remaining);
		if (prc < 0)
		{
			if (errno == EINTR)
			{
				continue;
			}
			break;
		}
		if (prc == 0)
		{
			timedOut = true;
			break;
		}
		ssize_t n = read(pipefd[0], output + total, (size_t)(outputSize - 1) - total);
		if (n < 0)
		{
			if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)
			{
				continue;
			}
			break;
		}
		if (n == 0)
		{
			break;
		}
		total += (size_t)n;
	}
	output[total] = '\0';
	close(pipefd[0]);

	int status = 0;
	if (timedOut)
	{
		kill(pid, SIGKILL);
		while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		{
		}
		return false;
	}

	for (;;)
	{
		pid_t done = waitpid(pid, &status, WNOHANG);
		if (done == pid)
		{
			break;
		}
		if (done < 0)
		{
			if (errno == EINTR)
			{
				continue;
			}
			return false;
		}
		if (execNowMs() >= deadlineMs)
		{
			kill(pid, SIGKILL);
			while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
			{
			}
			return false;
		}
		struct timespec nap = { 0, 5000000L };
		nanosleep(&nap, NULL);
	}
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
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

	int flags = fcntl(fd, F_GETFL, 0);
	if (flags >= 0)
	{
		fcntl(fd, F_SETFL, flags | O_NONBLOCK);
	}

	struct sockaddr_un addr;
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path);

	if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
	{
		if (errno != EINPROGRESS)
		{
			close(fd);
			return false;
		}
		struct pollfd pfd;
		pfd.fd = fd;
		pfd.events = POLLOUT;
		pfd.revents = 0;
		if (poll(&pfd, 1, 200) <= 0 || (pfd.revents & POLLOUT) == 0)
		{
			close(fd);
			return false;
		}
		int soErr = 0;
		socklen_t soLen = (socklen_t)sizeof(soErr);
		if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &soErr, &soLen) < 0 || soErr != 0)
		{
			close(fd);
			return false;
		}
	}

	struct pollfd wpfd;
	wpfd.fd = fd;
	wpfd.events = POLLOUT;
	wpfd.revents = 0;
	ssize_t written = -1;
	if (poll(&wpfd, 1, 200) > 0 && (wpfd.revents & POLLOUT))
	{
		written = send(fd, cmd, strlen(cmd), MSG_NOSIGNAL);
	}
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
