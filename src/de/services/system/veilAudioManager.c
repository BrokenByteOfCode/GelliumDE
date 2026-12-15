#define _POSIX_C_SOURCE 200809L

#include "services/system/veilAudioManager.h"
#include "utils/veilExec.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define AUDIO_CMD_MAX 16

typedef enum
{
	AUDIO_CMD_SET_DEFAULT_VOL = 0,
	AUDIO_CMD_TOGGLE_DEFAULT_MUTE,
	AUDIO_CMD_SET_OUTPUT_VOL,
	AUDIO_CMD_TOGGLE_OUTPUT_MUTE,
	AUDIO_CMD_SET_DEFAULT_OUTPUT,
	AUDIO_CMD_SET_INPUT_VOL,
	AUDIO_CMD_TOGGLE_INPUT_MUTE,
	AUDIO_CMD_SET_DEFAULT_INPUT,
	AUDIO_CMD_SET_STREAM_VOL,
	AUDIO_CMD_TOGGLE_STREAM_MUTE
} AudioCmdKind;

typedef struct
{
	AudioCmdKind kind;
	char id[128];
	int value;
} AudioCmd;

static pthread_mutex_t gAudioMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_t gAudioThread;
static bool gAudioStarted = false;
static bool gAudioRunning = false;
static bool gAudioFullMixer = false;
static bool gAudioLoading = false;
static bool gAudioRefreshReq = false;
static char gAudioPref[64] = "";

static VeilAudioSnapshot gAudioSnapshot;
static int gAudioVolPercent = 0;
static bool gAudioVolMuted = false;
static VeilAudioBackendKind gAudioBackend = VEIL_AUDIO_AUTO;
static uint64_t gAudioVersion = 1;

static AudioCmd gCmdQueue[AUDIO_CMD_MAX];
static int gCmdCount = 0;

static int gWakePipe[2] = { -1, -1 };
static int gNotifyPipe[2] = { -1, -1 };

static double audioNowSec(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static int clampVol(int pct, int maxPct)
{
	if (pct < 0)
	{
		return 0;
	}
	if (pct > maxPct)
	{
		return maxPct;
	}
	return pct;
}

static void createNonBlockPipe(int fds[2])
{
	if (pipe(fds) != 0)
	{
		fds[0] = -1;
		fds[1] = -1;
		return;
	}
	for (int i = 0; i < 2; i++)
	{
		int flags = fcntl(fds[i], F_GETFL, 0);
		if (flags >= 0)
		{
			fcntl(fds[i], F_SETFL, flags | O_NONBLOCK);
		}
		fcntl(fds[i], F_SETFD, FD_CLOEXEC);
	}
}

static void closePipePair(int fds[2])
{
	for (int i = 0; i < 2; i++)
	{
		if (fds[i] >= 0)
		{
			close(fds[i]);
			fds[i] = -1;
		}
	}
}

static void signalPipeByte(int fd)
{
	if (fd >= 0)
	{
		char b = 1;
		ssize_t ignored = write(fd, &b, 1);
		(void)ignored;
	}
}

static void drainPipeFd(int fd)
{
	if (fd < 0)
	{
		return;
	}
	char buf[64];
	while (read(fd, buf, sizeof(buf)) > 0)
	{
	}
}

bool veilAudioManagerShouldHandleEventLine(const char *line)
{
	if (line == NULL || line[0] == '\0')
	{
		return false;
	}
	return strstr(line, " on sink ") != NULL ||
		strstr(line, " on sink-input ") != NULL ||
		strstr(line, " on source ") != NULL ||
		strstr(line, " on server ") != NULL ||
		strstr(line, " on card ") != NULL;
}

static int spawnPactlSubscribe(pid_t *pidOut)
{
	*pidOut = -1;
	if (!veilAudioHasServerSocket() || !veilExecFindInPath("pactl", NULL, 0))
	{
		return -1;
	}

	int pipefd[2];
	if (pipe(pipefd) != 0)
	{
		return -1;
	}

	pid_t pid = fork();
	if (pid < 0)
	{
		close(pipefd[0]);
		close(pipefd[1]);
		return -1;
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
		long maxFd = sysconf(_SC_OPEN_MAX);
		if (maxFd < 0 || maxFd > 1024)
		{
			maxFd = 1024;
		}
		for (int fd = 3; fd < (int)maxFd; fd++)
		{
			close(fd);
		}
		char *const argv[] = { "pactl", "subscribe", NULL };
		execvp("pactl", argv);
		_exit(127);
	}

	close(pipefd[1]);
	int flags = fcntl(pipefd[0], F_GETFL, 0);
	if (flags >= 0)
	{
		fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);
	}
	fcntl(pipefd[0], F_SETFD, FD_CLOEXEC);
	*pidOut = pid;
	return pipefd[0];
}

static void executeAudioCmd(const AudioCmd *cmd, const char *pref, VeilAudioBackendKind activeBackend)
{
	switch (cmd->kind)
	{
		case AUDIO_CMD_SET_DEFAULT_VOL:
			veilAudioSetVolume(pref, activeBackend, cmd->value);
			break;
		case AUDIO_CMD_TOGGLE_DEFAULT_MUTE:
			veilAudioToggleMute(pref, activeBackend);
			break;
		case AUDIO_CMD_SET_OUTPUT_VOL:
			veilAudioMixerSetOutputVolume(activeBackend, cmd->id, cmd->value);
			break;
		case AUDIO_CMD_TOGGLE_OUTPUT_MUTE:
			veilAudioMixerToggleOutputMute(activeBackend, cmd->id);
			break;
		case AUDIO_CMD_SET_DEFAULT_OUTPUT:
			veilAudioMixerSetDefaultOutput(activeBackend, cmd->id);
			break;
		case AUDIO_CMD_SET_INPUT_VOL:
			veilAudioMixerSetInputVolume(activeBackend, cmd->id, cmd->value);
			break;
		case AUDIO_CMD_TOGGLE_INPUT_MUTE:
			veilAudioMixerToggleInputMute(activeBackend, cmd->id);
			break;
		case AUDIO_CMD_SET_DEFAULT_INPUT:
			veilAudioMixerSetDefaultInput(activeBackend, cmd->id);
			break;
		case AUDIO_CMD_SET_STREAM_VOL:
			veilAudioMixerSetStreamVolume(activeBackend, cmd->id, cmd->value);
			break;
		case AUDIO_CMD_TOGGLE_STREAM_MUTE:
			veilAudioMixerToggleStreamMute(activeBackend, cmd->id);
			break;
	}
}

static void runAudioQueryAndPublish(bool fullMixer, const char *pref)
{
	if (fullMixer)
	{
		VeilAudioSnapshot next;
		veilAudioMixerQuery(pref, &next);

		pthread_mutex_lock(&gAudioMutex);
		bool hasPendingWrites = (gCmdCount > 0);
		if (!hasPendingWrites)
		{
			bool changed = gAudioLoading || memcmp(&gAudioSnapshot, &next, sizeof(VeilAudioSnapshot)) != 0;
			gAudioSnapshot = next;
			gAudioBackend = next.backend;
			if (next.defaultOutputIndex >= 0 && next.defaultOutputIndex < next.outputCount)
			{
				gAudioVolPercent = next.outputs[next.defaultOutputIndex].volumePercent;
				gAudioVolMuted = next.outputs[next.defaultOutputIndex].muted;
			}
			gAudioLoading = false;
			if (changed)
			{
				gAudioVersion++;
				signalPipeByte(gNotifyPipe[1]);
			}
		}
		pthread_mutex_unlock(&gAudioMutex);
		return;
	}

	int pct = 0;
	bool muted = false;
	VeilAudioBackendKind backend = VEIL_AUDIO_AUTO;
	bool ok = veilAudioQuery(pref, &pct, &muted, &backend);

	pthread_mutex_lock(&gAudioMutex);
	bool hasPendingWrites = (gCmdCount > 0);
	if (!hasPendingWrites && ok)
	{
		bool changed = gAudioLoading ||
			gAudioVolPercent != pct ||
			gAudioVolMuted != muted ||
			gAudioBackend != backend;
		gAudioVolPercent = pct;
		gAudioVolMuted = muted;
		gAudioBackend = backend;
		gAudioLoading = false;
		if (changed)
		{
			gAudioVersion++;
			signalPipeByte(gNotifyPipe[1]);
		}
	}
	else if (gAudioLoading)
	{
		gAudioLoading = false;
		gAudioVersion++;
		signalPipeByte(gNotifyPipe[1]);
	}
	pthread_mutex_unlock(&gAudioMutex);
}

static void *audioManagerThread(void *arg)
{
	(void)arg;
	int subFd = -1;
	pid_t subPid = -1;
	double nextSubRetrySec = 0.0;
	double eventDeadlineSec = 0.0;
	double confirmDeadlineSec = 0.0;
	double lastFallbackSec = 0.0;
	char lineBuf[1024];
	int lineLen = 0;

	pthread_mutex_lock(&gAudioMutex);
	bool fullMixer = gAudioFullMixer;
	char pref[64];
	snprintf(pref, sizeof(pref), "%s", gAudioPref);
	gAudioRefreshReq = false;
	pthread_mutex_unlock(&gAudioMutex);

	runAudioQueryAndPublish(fullMixer, pref);
	lastFallbackSec = audioNowSec();

	for (;;)
	{
		AudioCmd cmds[AUDIO_CMD_MAX];
		int cmdCount = 0;
		bool refreshNow = false;
		VeilAudioBackendKind activeBackend = VEIL_AUDIO_AUTO;

		pthread_mutex_lock(&gAudioMutex);
		if (!gAudioRunning)
		{
			pthread_mutex_unlock(&gAudioMutex);
			break;
		}
		fullMixer = gAudioFullMixer;
		snprintf(pref, sizeof(pref), "%s", gAudioPref);
		activeBackend = gAudioBackend;
		refreshNow = gAudioRefreshReq;
		gAudioRefreshReq = false;
		if (gCmdCount > 0)
		{
			cmdCount = gCmdCount;
			memcpy(cmds, gCmdQueue, (size_t)cmdCount * sizeof(AudioCmd));
			gCmdCount = 0;
		}
		pthread_mutex_unlock(&gAudioMutex);

		for (int i = 0; i < cmdCount; i++)
		{
			executeAudioCmd(&cmds[i], pref, activeBackend);
		}
		if (cmdCount > 0)
		{
			double now = audioNowSec();
			confirmDeadlineSec = (subFd >= 0) ? (now + 0.08) : now;
		}

		double now = audioNowSec();
		if (subFd < 0 && now >= nextSubRetrySec)
		{
			subFd = spawnPactlSubscribe(&subPid);
			lineLen = 0;
			if (subFd < 0)
			{
				nextSubRetrySec = now + 2.0;
			}
		}

		if (refreshNow ||
			(eventDeadlineSec > 0.0 && now >= eventDeadlineSec) ||
			(confirmDeadlineSec > 0.0 && now >= confirmDeadlineSec) ||
			(subFd < 0 && (now - lastFallbackSec) >= 1.5))
		{
			eventDeadlineSec = 0.0;
			confirmDeadlineSec = 0.0;
			runAudioQueryAndPublish(fullMixer, pref);
			lastFallbackSec = audioNowSec();
			continue;
		}

		int timeoutMs = (subFd >= 0) ? -1 : 1500;
		double soonest = 0.0;
		if (eventDeadlineSec > 0.0)
		{
			soonest = eventDeadlineSec;
		}
		if (confirmDeadlineSec > 0.0 && (soonest <= 0.0 || confirmDeadlineSec < soonest))
		{
			soonest = confirmDeadlineSec;
		}
		if (soonest > 0.0)
		{
			int ms = (int)((soonest - now) * 1000.0 + 0.5);
			timeoutMs = ms > 1 ? ms : 1;
		}

		struct pollfd pfds[2];
		int nfds = 0;
		pfds[nfds].fd = gWakePipe[0];
		pfds[nfds].events = POLLIN;
		pfds[nfds].revents = 0;
		nfds++;

		int subSlot = -1;
		if (subFd >= 0)
		{
			subSlot = nfds;
			pfds[nfds].fd = subFd;
			pfds[nfds].events = POLLIN;
			pfds[nfds].revents = 0;
			nfds++;
		}

		int rc = poll(pfds, (nfds_t)nfds, timeoutMs);
		if (rc < 0 && errno != EINTR)
		{
			break;
		}

		if (pfds[0].revents & POLLIN)
		{
			drainPipeFd(gWakePipe[0]);
		}

		if (subSlot >= 0)
		{
			if (pfds[subSlot].revents & POLLIN)
			{
				char chunk[512];
				ssize_t n = 0;
				bool relevant = false;
				while ((n = read(subFd, chunk, sizeof(chunk))) > 0)
				{
					for (ssize_t i = 0; i < n; i++)
					{
						if (chunk[i] == '\n')
						{
							lineBuf[lineLen] = '\0';
							if (veilAudioManagerShouldHandleEventLine(lineBuf))
							{
								relevant = true;
							}
							lineLen = 0;
						}
						else if (lineLen < (int)sizeof(lineBuf) - 1)
						{
							lineBuf[lineLen++] = chunk[i];
						}
					}
				}
				if (relevant && eventDeadlineSec <= 0.0)
				{
					eventDeadlineSec = audioNowSec() + 0.025;
				}
				if (n == 0)
				{
					close(subFd);
					subFd = -1;
					if (subPid > 0)
					{
						waitpid(subPid, NULL, 0);
						subPid = -1;
					}
					nextSubRetrySec = audioNowSec() + 1.5;
				}
			}
			else if (pfds[subSlot].revents & (POLLHUP | POLLERR))
			{
				close(subFd);
				subFd = -1;
				if (subPid > 0)
				{
					waitpid(subPid, NULL, 0);
					subPid = -1;
				}
				nextSubRetrySec = audioNowSec() + 1.5;
			}
		}
	}

	if (subFd >= 0)
	{
		close(subFd);
	}
	if (subPid > 0)
	{
		kill(subPid, SIGTERM);
		waitpid(subPid, NULL, 0);
	}
	return NULL;
}

void veilAudioManagerStart(const char *preferredBackend, bool fullMixer)
{
	pthread_mutex_lock(&gAudioMutex);
	gAudioFullMixer = fullMixer;
	snprintf(gAudioPref, sizeof(gAudioPref), "%s", preferredBackend != NULL ? preferredBackend : "");
	if (gAudioStarted)
	{
		pthread_mutex_unlock(&gAudioMutex);
		return;
	}

	memset(&gAudioSnapshot, 0, sizeof(gAudioSnapshot));
	gAudioSnapshot.defaultOutputIndex = -1;
	gAudioSnapshot.defaultInputIndex = -1;
	gAudioLoading = true;
	gAudioRefreshReq = true;
	gCmdCount = 0;

	createNonBlockPipe(gWakePipe);
	createNonBlockPipe(gNotifyPipe);

	gAudioRunning = true;
	if (pthread_create(&gAudioThread, NULL, audioManagerThread, NULL) == 0)
	{
		gAudioStarted = true;
	}
	else
	{
		gAudioRunning = false;
		gAudioLoading = false;
		closePipePair(gWakePipe);
		closePipePair(gNotifyPipe);
	}
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerStop(void)
{
	pthread_mutex_lock(&gAudioMutex);
	if (!gAudioStarted)
	{
		pthread_mutex_unlock(&gAudioMutex);
		return;
	}
	gAudioRunning = false;
	signalPipeByte(gWakePipe[1]);
	pthread_mutex_unlock(&gAudioMutex);

	pthread_join(gAudioThread, NULL);

	pthread_mutex_lock(&gAudioMutex);
	gAudioStarted = false;
	closePipePair(gWakePipe);
	closePipePair(gNotifyPipe);
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerSetBackend(const char *preferredBackend)
{
	pthread_mutex_lock(&gAudioMutex);
	const char *next = preferredBackend != NULL ? preferredBackend : "";
	if (strcmp(gAudioPref, next) != 0)
	{
		snprintf(gAudioPref, sizeof(gAudioPref), "%s", next);
		gAudioRefreshReq = true;
		signalPipeByte(gWakePipe[1]);
	}
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerRequestRefresh(void)
{
	pthread_mutex_lock(&gAudioMutex);
	gAudioRefreshReq = true;
	signalPipeByte(gWakePipe[1]);
	pthread_mutex_unlock(&gAudioMutex);
}

int veilAudioManagerGetNotifyFd(void)
{
	return gNotifyPipe[0];
}

void veilAudioManagerDrainNotify(void)
{
	drainPipeFd(gNotifyPipe[0]);
}

bool veilAudioManagerSyncVolume(int *percentOut, bool *mutedOut, VeilAudioBackendKind *backendOut, uint64_t *lastVersionInOut)
{
	pthread_mutex_lock(&gAudioMutex);
	if (lastVersionInOut != NULL && *lastVersionInOut == gAudioVersion)
	{
		pthread_mutex_unlock(&gAudioMutex);
		return false;
	}
	if (percentOut != NULL)
	{
		*percentOut = gAudioVolPercent;
	}
	if (mutedOut != NULL)
	{
		*mutedOut = gAudioVolMuted;
	}
	if (backendOut != NULL)
	{
		*backendOut = gAudioBackend;
	}
	if (lastVersionInOut != NULL)
	{
		*lastVersionInOut = gAudioVersion;
	}
	pthread_mutex_unlock(&gAudioMutex);
	return true;
}

bool veilAudioManagerSyncSnapshot(VeilAudioSnapshot *snapshotOut, bool *loadingOut, uint64_t *lastVersionInOut)
{
	pthread_mutex_lock(&gAudioMutex);
	if (lastVersionInOut != NULL && *lastVersionInOut == gAudioVersion)
	{
		pthread_mutex_unlock(&gAudioMutex);
		return false;
	}
	if (snapshotOut != NULL)
	{
		*snapshotOut = gAudioSnapshot;
	}
	if (loadingOut != NULL)
	{
		*loadingOut = gAudioLoading;
	}
	if (lastVersionInOut != NULL)
	{
		*lastVersionInOut = gAudioVersion;
	}
	pthread_mutex_unlock(&gAudioMutex);
	return true;
}

static void enqueueCmdLocked(AudioCmdKind kind, const char *id, int value, bool coalesce)
{
	const char *safeId = id != NULL ? id : "";
	if (coalesce)
	{
		for (int i = 0; i < gCmdCount; i++)
		{
			if (gCmdQueue[i].kind == kind && strcmp(gCmdQueue[i].id, safeId) == 0)
			{
				gCmdQueue[i].value = value;
				signalPipeByte(gWakePipe[1]);
				return;
			}
		}
	}
	if (gCmdCount < AUDIO_CMD_MAX)
	{
		gCmdQueue[gCmdCount].kind = kind;
		snprintf(gCmdQueue[gCmdCount].id, sizeof(gCmdQueue[gCmdCount].id), "%s", safeId);
		gCmdQueue[gCmdCount].value = value;
		gCmdCount++;
	}
	signalPipeByte(gWakePipe[1]);
}

void veilAudioManagerSetDefaultVolume(int percent)
{
	int clamped = clampVol(percent, 150);
	pthread_mutex_lock(&gAudioMutex);
	gAudioVolPercent = clamped;
	gAudioVolMuted = false;
	if (gAudioSnapshot.defaultOutputIndex >= 0 && gAudioSnapshot.defaultOutputIndex < gAudioSnapshot.outputCount)
	{
		gAudioSnapshot.outputs[gAudioSnapshot.defaultOutputIndex].volumePercent = clamped;
		gAudioSnapshot.outputs[gAudioSnapshot.defaultOutputIndex].muted = false;
	}
	gAudioVersion++;
	enqueueCmdLocked(AUDIO_CMD_SET_DEFAULT_VOL, "", clamped, true);
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerToggleDefaultMute(void)
{
	pthread_mutex_lock(&gAudioMutex);
	gAudioVolMuted = !gAudioVolMuted;
	if (gAudioSnapshot.defaultOutputIndex >= 0 && gAudioSnapshot.defaultOutputIndex < gAudioSnapshot.outputCount)
	{
		gAudioSnapshot.outputs[gAudioSnapshot.defaultOutputIndex].muted = gAudioVolMuted;
	}
	gAudioVersion++;
	enqueueCmdLocked(AUDIO_CMD_TOGGLE_DEFAULT_MUTE, "", 0, false);
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerSetOutputVolume(const char *id, int percent)
{
	int clamped = clampVol(percent, 150);
	pthread_mutex_lock(&gAudioMutex);
	enqueueCmdLocked(AUDIO_CMD_SET_OUTPUT_VOL, id, clamped, true);
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerToggleOutputMute(const char *id)
{
	pthread_mutex_lock(&gAudioMutex);
	enqueueCmdLocked(AUDIO_CMD_TOGGLE_OUTPUT_MUTE, id, 0, false);
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerSetDefaultOutput(const char *id)
{
	pthread_mutex_lock(&gAudioMutex);
	enqueueCmdLocked(AUDIO_CMD_SET_DEFAULT_OUTPUT, id, 0, false);
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerSetInputVolume(const char *id, int percent)
{
	int clamped = clampVol(percent, 150);
	pthread_mutex_lock(&gAudioMutex);
	enqueueCmdLocked(AUDIO_CMD_SET_INPUT_VOL, id, clamped, true);
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerToggleInputMute(const char *id)
{
	pthread_mutex_lock(&gAudioMutex);
	enqueueCmdLocked(AUDIO_CMD_TOGGLE_INPUT_MUTE, id, 0, false);
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerSetDefaultInput(const char *id)
{
	pthread_mutex_lock(&gAudioMutex);
	enqueueCmdLocked(AUDIO_CMD_SET_DEFAULT_INPUT, id, 0, false);
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerSetStreamVolume(const char *id, int percent)
{
	int clamped = clampVol(percent, 150);
	pthread_mutex_lock(&gAudioMutex);
	enqueueCmdLocked(AUDIO_CMD_SET_STREAM_VOL, id, clamped, true);
	pthread_mutex_unlock(&gAudioMutex);
}

void veilAudioManagerToggleStreamMute(const char *id)
{
	pthread_mutex_lock(&gAudioMutex);
	enqueueCmdLocked(AUDIO_CMD_TOGGLE_STREAM_MUTE, id, 0, false);
	pthread_mutex_unlock(&gAudioMutex);
}
