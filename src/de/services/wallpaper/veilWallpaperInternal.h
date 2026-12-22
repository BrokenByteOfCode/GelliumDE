#ifndef VEIL_WALLPAPER_INTERNAL_H
#define VEIL_WALLPAPER_INTERNAL_H

#include "services/wallpaper/veilWallpaper.h"

typedef struct
{
	VeilWallpaperPreset preset;
	VeilWallpaperFit fit;
	char path[VEIL_PATH_MAX];
	VeilColor accent;
	int rootWidth;
	int rootHeight;
	int monitorCount;
	VeilMonitor monitors[VEIL_MAX_MONITORS];
} VeilWallpaperJob;

uint32_t veilWallpaperPackRgbDithered(double r, double g, double b, int x, int y);
void veilWallpaperDrawPresetMonitor(VeilImage *dst, VeilWallpaperPreset preset, VeilColor accent, int mx, int my, int mw, int mh);
void veilWallpaperDrawImageMonitor(VeilImage *dst, const VeilImage *img, VeilWallpaperFit fit, int mx, int my, int mw, int mh);
VeilImage *veilWallpaperBuildRootImage(const VeilWallpaperJob *job);
void veilWallpaperWorkerSubmit(const VeilWallpaperJob *job);
bool veilWallpaperWorkerTakeReady(VeilImage **imgOut, VeilWallpaperJob *jobOut);
void veilWallpaperWorkerShutdown(void);

#endif
