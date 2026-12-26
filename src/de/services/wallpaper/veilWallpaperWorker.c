#define _POSIX_C_SOURCE 200809L

#include "services/wallpaper/veilWallpaperInternal.h"
#include "state/veilState.h"
#include "renderer/veilImage.h"

#include <fcntl.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

static pthread_mutex_t gWpMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gWpCond = PTHREAD_COND_INITIALIZER;
static pthread_t gWpThread;
static bool gWpRunning = false;
static bool gWpStop = false;
static bool gWpHasPending = false;
static VeilWallpaperJob gWpPendingJob;
static VeilImage *gWpReadyImg = NULL;
static VeilWallpaperJob gWpReadyJob;
static int gWpPipe[2] = { -1, -1 };

VeilImage *veilWallpaperBuildRootImage(const VeilWallpaperJob *job)
{
	if (job == NULL || job->rootWidth <= 0 || job->rootHeight <= 0)
	{
		return NULL;
	}

	VeilImage *rootImg = veilImageCreate(job->rootWidth, job->rootHeight);
	if (rootImg == NULL)
	{
		return NULL;
	}

	uint32_t bg = veilWallpaperPackRgbDithered(0.014, 0.018, 0.028, 0, 0);
	size_t totalPixels = (size_t)job->rootWidth * (size_t)job->rootHeight;
	for (size_t i = 0; i < totalPixels; i++)
	{
		rootImg->pixels[i] = bg;
	}

	VeilImage *customImg = NULL;
	if (job->preset == VEIL_WALLPAPER_CUSTOM && job->path[0] != '\0')
	{
		customImg = veilImageLoadFile(job->path);
	}

	for (int i = 0; i < job->monitorCount && i < VEIL_MAX_MONITORS; i++)
	{
		const VeilMonitor *mon = &job->monitors[i];
		if (customImg != NULL)
		{
			veilWallpaperDrawImageMonitor(rootImg, customImg, job->fit, mon->x, mon->y, mon->width, mon->height);
		}
		else
		{
			veilWallpaperDrawPresetMonitor(rootImg, job->preset, job->accent, mon->x, mon->y, mon->width, mon->height);
		}
	}

	if (customImg != NULL)
	{
		veilImageDestroy(customImg);
	}

	return rootImg;
}

static void initNotifyPipeLocked(void)
{
	if (gWpPipe[0] >= 0)
	{
		return;
	}
	if (pipe(gWpPipe) != 0)
	{
		gWpPipe[0] = -1;
		gWpPipe[1] = -1;
		return;
	}
	for (int i = 0; i < 2; i++)
	{
		int flags = fcntl(gWpPipe[i], F_GETFL, 0);
		if (flags >= 0)
		{
			fcntl(gWpPipe[i], F_SETFL, flags | O_NONBLOCK);
		}
		fcntl(gWpPipe[i], F_SETFD, FD_CLOEXEC);
	}
}

static void *wallpaperWorkerMain(void *arg)
{
	(void)arg;
	for (;;)
	{
		VeilWallpaperJob job;
		pthread_mutex_lock(&gWpMutex);
		while (!gWpStop && !gWpHasPending)
		{
			pthread_cond_wait(&gWpCond, &gWpMutex);
		}
		if (gWpStop)
		{
			pthread_mutex_unlock(&gWpMutex);
			break;
		}
		job = gWpPendingJob;
		gWpHasPending = false;
		pthread_mutex_unlock(&gWpMutex);

		VeilImage *rendered = veilWallpaperBuildRootImage(&job);
		if (rendered == NULL)
		{
			continue;
		}

		pthread_mutex_lock(&gWpMutex);
		if (gWpStop)
		{
			pthread_mutex_unlock(&gWpMutex);
			veilImageDestroy(rendered);
			break;
		}
		if (gWpReadyImg != NULL)
		{
			veilImageDestroy(gWpReadyImg);
		}
		gWpReadyImg = rendered;
		gWpReadyJob = job;
		int notifyFd = gWpPipe[1];
		pthread_mutex_unlock(&gWpMutex);

		if (notifyFd >= 0)
		{
			char b = 1;
			ssize_t ignored = write(notifyFd, &b, 1);
			(void)ignored;
		}
	}
	return NULL;
}

void veilWallpaperWorkerSubmit(const VeilWallpaperJob *job)
{
	if (job == NULL)
	{
		return;
	}
	pthread_mutex_lock(&gWpMutex);
	initNotifyPipeLocked();
	gWpPendingJob = *job;
	gWpHasPending = true;
	if (!gWpRunning)
	{
		gWpStop = false;
		if (pthread_create(&gWpThread, NULL, wallpaperWorkerMain, NULL) == 0)
		{
			gWpRunning = true;
		}
	}
	pthread_cond_signal(&gWpCond);
	pthread_mutex_unlock(&gWpMutex);
}

bool veilWallpaperWorkerTakeReady(VeilImage **imgOut, VeilWallpaperJob *jobOut)
{
	bool taken = false;
	pthread_mutex_lock(&gWpMutex);
	if (gWpReadyImg != NULL)
	{
		if (imgOut != NULL)
		{
			*imgOut = gWpReadyImg;
		}
		else
		{
			veilImageDestroy(gWpReadyImg);
		}
		if (jobOut != NULL)
		{
			*jobOut = gWpReadyJob;
		}
		gWpReadyImg = NULL;
		taken = true;
	}
	pthread_mutex_unlock(&gWpMutex);
	return taken;
}

int veilWallpaperGetNotifyFd(void)
{
	pthread_mutex_lock(&gWpMutex);
	initNotifyPipeLocked();
	int fd = gWpPipe[0];
	pthread_mutex_unlock(&gWpMutex);
	return fd;
}

void veilWallpaperDrainNotify(void)
{
	int fd = -1;
	pthread_mutex_lock(&gWpMutex);
	fd = gWpPipe[0];
	pthread_mutex_unlock(&gWpMutex);
	if (fd < 0)
	{
		return;
	}
	char buf[32];
	while (read(fd, buf, sizeof(buf)) > 0)
	{
	}
}

void veilWallpaperWorkerShutdown(void)
{
	bool joinThread = false;
	pthread_mutex_lock(&gWpMutex);
	if (gWpRunning)
	{
		gWpStop = true;
		pthread_cond_signal(&gWpCond);
		joinThread = true;
	}
	pthread_mutex_unlock(&gWpMutex);

	if (joinThread)
	{
		pthread_join(gWpThread, NULL);
	}

	pthread_mutex_lock(&gWpMutex);
	gWpRunning = false;
	gWpStop = false;
	gWpHasPending = false;
	if (gWpReadyImg != NULL)
	{
		veilImageDestroy(gWpReadyImg);
		gWpReadyImg = NULL;
	}
	for (int i = 0; i < 2; i++)
	{
		if (gWpPipe[i] >= 0)
		{
			close(gWpPipe[i]);
			gWpPipe[i] = -1;
		}
	}
	pthread_mutex_unlock(&gWpMutex);
}
