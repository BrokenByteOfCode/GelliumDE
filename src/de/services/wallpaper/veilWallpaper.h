#ifndef VEIL_WALLPAPER_H
#define VEIL_WALLPAPER_H

#include "renderer/veilImage.h"
#include "state/veilStateFwd.h"
#include "state/veilStateDisplay.h"
#include "state/veilConfig.h"
#include "state/veilTokens.h"

#include <stdbool.h>

void veilWallpaperApply(VeilState *state);
bool veilWallpaperUpdate(VeilState *state, double dt);
int veilWallpaperGetNotifyFd(void);
void veilWallpaperDrainNotify(void);
void veilWallpaperSetCrossfadeEnabled(bool enabled);
void veilWallpaperShutdown(VeilState *state);
const char *veilWallpaperPresetLabel(VeilWallpaperPreset preset);
const VeilImage *veilWallpaperGetMonitorImage(int monitorIndex);
VeilImage *veilWallpaperRenderPreview(VeilWallpaperPreset preset, VeilColor accent, int width, int height);
VeilImage *veilWallpaperRenderCustomPreview(const VeilImage *src, VeilWallpaperFit fit, int width, int height);

#endif
