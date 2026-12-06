#ifndef VEIL_SETTINGS_SYSTEM_INFO_H
#define VEIL_SETTINGS_SYSTEM_INFO_H

#include "renderer/veilImage.h"

#include <stdbool.h>

typedef struct
{
	bool loaded;
	char hostname[128];
	char model[128];
	char osName[128];
	char osId[64];
	char osIdLike[64];
	char kernel[256];
	char cpu[128];
	char memory[64];
	char graphics[256];
} VeilSystemInfo;

const VeilSystemInfo *veilSettingsSystemInfoGet(void);
VeilImage *veilSettingsSystemInfoIcon(const VeilSystemInfo *sys);

#endif
