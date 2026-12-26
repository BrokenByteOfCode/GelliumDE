#define _POSIX_C_SOURCE 200809L

#include "utils/veilRootExec.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int64_t monotonicNowMs(void)
{
	struct timespec ts;
	if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
	{
		return 0;
	}
	return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000L);
}

static bool writeAllNoSigpipe(int fd, const char *buf, size_t len)
{
	sigset_t sigpipeSet;
	sigset_t oldSet;
	sigemptyset(&sigpipeSet);
	sigaddset(&sigpipeSet, SIGPIPE);
	pthread_sigmask(SIG_BLOCK, &sigpipeSet, &oldSet);

	size_t total = 0;
	bool ok = true;
	while (total < len)
	{
		ssize_t n = write(fd, buf + total, len - total);
		if (n > 0)
		{
			total += (size_t)n;
		}
		else if (n < 0 && errno == EINTR)
		{
			continue;
		}
		else
		{
			ok = false;
			break;
		}
	}

	struct timespec zeroTs = { 0, 0 };
	while (sigtimedwait(&sigpipeSet, NULL, &zeroTs) > 0)
	{
	}
	pthread_sigmask(SIG_SETMASK, &oldSet, NULL);
	return ok;
}

void veilRootZeroMemory(void *ptr, size_t len)
{
	if (ptr == NULL || len == 0)
	{
		return;
	}
	volatile unsigned char *p = (volatile unsigned char *)ptr;
	for (size_t i = 0; i < len; i++)
	{
		p[i] = 0;
	}
}

int veilRootBuildSudoArgv(const char *const *cmdArgv, const char **outArgv, int maxOut)
{
	if (cmdArgv == NULL || cmdArgv[0] == NULL || outArgv == NULL || maxOut < 8)
	{
		return 0;
	}
	int n = 0;
	outArgv[n++] = "sudo";
	outArgv[n++] = "-S";
	outArgv[n++] = "-k";
	outArgv[n++] = "-p";
	outArgv[n++] = "";
	outArgv[n++] = "--";
	for (int i = 0; cmdArgv[i] != NULL; i++)
	{
		if (n >= maxOut - 1)
		{
			return 0;
		}
		outArgv[n++] = cmdArgv[i];
	}
	outArgv[n] = NULL;
	return n;
}

bool veilRootIsAuthError(const char *stderrText)
{
	if (stderrText == NULL || stderrText[0] == '\0')
	{
		return false;
	}
	return strstr(stderrText, "incorrect password") != NULL
		|| strstr(stderrText, "Sorry, try again") != NULL
		|| strstr(stderrText, "authentication failure") != NULL
		|| strstr(stderrText, "password is required") != NULL
		|| strstr(stderrText, "not in the sudoers") != NULL;
}

static void trimErr(char *buf)
{
	if (buf == NULL)
	{
		return;
	}
	size_t len = strlen(buf);
	while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r' || buf[len - 1] == ' '))
	{
		buf[--len] = '\0';
	}
}

VeilRootResult veilRootExecArgv(
	const char *password,
	const char *const *cmdArgv,
	char *errBuf,
	size_t errSize,
	int timeoutMs
)
{
	if (errBuf != NULL && errSize > 0)
	{
		errBuf[0] = '\0';
	}
	if (cmdArgv == NULL || cmdArgv[0] == NULL)
	{
		return VEIL_ROOT_CMD_FAILED;
	}

	bool useSudo = (password != NULL && password[0] != '\0');
	const char *argvBuf[32];
	const char *prog = NULL;
	if (useSudo)
	{
		if (veilRootBuildSudoArgv(cmdArgv, argvBuf, 32) <= 0)
		{
			if (errBuf != NULL && errSize > 0)
			{
				snprintf(errBuf, errSize, "%s", "Privileged command has too many arguments.");
			}
			return VEIL_ROOT_CMD_FAILED;
		}
		prog = "sudo";
	}
	else
	{
		int n = 0;
		argvBuf[n++] = "pkexec";
		for (int i = 0; cmdArgv[i] != NULL; i++)
		{
			if (n >= 31)
			{
				if (errBuf != NULL && errSize > 0)
				{
					snprintf(errBuf, errSize, "%s", "Privileged command has too many arguments.");
				}
				return VEIL_ROOT_CMD_FAILED;
			}
			argvBuf[n++] = cmdArgv[i];
		}
		argvBuf[n] = NULL;
		prog = "pkexec";
	}

	int inPipe[2] = { -1, -1 };
	int outPipe[2] = { -1, -1 };
	if (pipe(outPipe) != 0)
	{
		return VEIL_ROOT_CMD_FAILED;
	}
	if (useSudo && pipe(inPipe) != 0)
	{
		close(outPipe[0]);
		close(outPipe[1]);
		return VEIL_ROOT_CMD_FAILED;
	}

	pid_t pid = fork();
	if (pid < 0)
	{
		close(outPipe[0]);
		close(outPipe[1]);
		if (useSudo)
		{
			close(inPipe[0]);
			close(inPipe[1]);
		}
		return VEIL_ROOT_CMD_FAILED;
	}

	if (pid == 0)
	{
		if (useSudo)
		{
			close(inPipe[1]);
			if (dup2(inPipe[0], STDIN_FILENO) < 0)
			{
				_exit(126);
			}
			close(inPipe[0]);
		}
		close(outPipe[0]);
		if (dup2(outPipe[1], STDOUT_FILENO) < 0 || dup2(outPipe[1], STDERR_FILENO) < 0)
		{
			_exit(126);
		}
		close(outPipe[1]);
		if (setenv("LC_ALL", "C", 1) != 0)
		{
			_exit(126);
		}
		execvp(prog, (char *const *)argvBuf);
		_exit(127);
	}

	if (useSudo)
	{
		close(inPipe[0]);
		size_t pwLen = strlen(password);
		bool wrotePw = writeAllNoSigpipe(inPipe[1], password, pwLen);
		if (wrotePw)
		{
			(void)writeAllNoSigpipe(inPipe[1], "\n", 1);
		}
		close(inPipe[1]);
	}
	close(outPipe[1]);

	int flags = fcntl(outPipe[0], F_GETFL, 0);
	if (flags >= 0)
	{
		if (fcntl(outPipe[0], F_SETFL, flags | O_NONBLOCK) < 0)
		{
			close(outPipe[0]);
			kill(pid, SIGKILL);
			int st = 0;
			while (waitpid(pid, &st, 0) < 0 && errno == EINTR)
			{
			}
			return VEIL_ROOT_CMD_FAILED;
		}
	}

	char outBuf[1024];
	outBuf[0] = '\0';
	size_t total = 0;
	int64_t deadlineMs = monotonicNowMs() + (int64_t)timeoutMs;
	bool eof = false;
	while (!eof)
	{
		int64_t remainingMs = deadlineMs - monotonicNowMs();
		if (remainingMs <= 0)
		{
			break;
		}
		int waitMs = remainingMs > 50 ? 50 : (int)remainingMs;
		struct pollfd pfd;
		pfd.fd = outPipe[0];
		pfd.events = POLLIN;
		pfd.revents = 0;
		int pr = poll(&pfd, 1, waitMs);
		if (pr > 0)
		{
			char tmp[256];
			ssize_t n = read(outPipe[0], tmp, sizeof(tmp));
			if (n > 0)
			{
				if (total + 1 < sizeof(outBuf))
				{
					size_t copy = (size_t)n;
					if (total + copy >= sizeof(outBuf))
					{
						copy = sizeof(outBuf) - total - 1;
					}
					memcpy(outBuf + total, tmp, copy);
					total += copy;
					outBuf[total] = '\0';
				}
			}
			else if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK))
			{
				eof = true;
			}
		}
		else if (pr < 0 && errno != EINTR)
		{
			break;
		}
	}
	close(outPipe[0]);

	if (!eof)
	{
		kill(pid, SIGKILL);
	}
	int status = 0;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
	{
	}
	trimErr(outBuf);

	if (!eof)
	{
		if (errBuf != NULL && errSize > 0)
		{
			snprintf(errBuf, errSize, "%s", "Privileged command timed out.");
		}
		return VEIL_ROOT_TIMEOUT;
	}
	if (!WIFEXITED(status))
	{
		return VEIL_ROOT_CMD_FAILED;
	}
	int code = WEXITSTATUS(status);
	if (code == 0)
	{
		return VEIL_ROOT_OK;
	}
	if (code == 127)
	{
		if (errBuf != NULL && errSize > 0)
		{
			snprintf(errBuf, errSize, "%s", "Privilege helper (sudo/pkexec) not found.");
		}
		return VEIL_ROOT_NOT_FOUND;
	}
	if (veilRootIsAuthError(outBuf))
	{
		if (errBuf != NULL && errSize > 0)
		{
			snprintf(errBuf, errSize, "%s", "Authentication failed. Check your password.");
		}
		return VEIL_ROOT_AUTH_FAILED;
	}
	if (errBuf != NULL && errSize > 0)
	{
		snprintf(errBuf, errSize, "%s", outBuf[0] != '\0' ? outBuf : "Command failed.");
	}
	return VEIL_ROOT_CMD_FAILED;
}
