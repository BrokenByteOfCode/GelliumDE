#ifndef VEIL_WALLPAPER_INTERNAL_H
#define VEIL_WALLPAPER_INTERNAL_H

#include "services/wallpaper/veilWallpaper.h"

uint32_t veilWallpaperPackRgbDithered(double r, double g, double b, int x, int y);
void veilWallpaperDrawPresetMonitor(VeilImage *dst, VeilWallpaperPreset preset, VeilColor accent, int mx, int my, int mw, int mh);
void veilWallpaperDrawImageMonitor(VeilImage *dst, const VeilImage *img, VeilWallpaperFit fit, int mx, int my, int mw, int mh);

#endif
