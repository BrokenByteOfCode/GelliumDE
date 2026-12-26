#ifndef VEIL_MEDIA_H
#define VEIL_MEDIA_H

#include "state/veilConfig.h"


#include <stdbool.h>

typedef struct
{
	bool active;
	bool isMpris;
	bool isPlaying;
	char busName[128];
	char appName[128];
	char title[256];
	char artist[256];
	char artPath[VEIL_PATH_MAX];
} VeilMediaInfo;

bool veilMediaQuery(VeilMediaInfo *out);
void veilMediaRequestRefresh(void);
void veilMediaGetCached(VeilMediaInfo *out);
bool veilMediaConsumeSnapshot(VeilMediaInfo *out);
void veilMediaShutdown(void);
void veilMediaTogglePlayPause(const VeilMediaInfo *info);
void veilMediaNext(const VeilMediaInfo *info);
void veilMediaPrev(const VeilMediaInfo *info);

#endif
