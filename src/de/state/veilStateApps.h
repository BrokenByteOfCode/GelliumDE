#ifndef VEIL_STATE_APPS_H
#define VEIL_STATE_APPS_H

#include "state/veilStateFwd.h"
#include "renderer/veilImage.h"
#include "state/veilConfig.h"

#include <stdbool.h>

#define VEIL_MAX_APPS 256
#define VEIL_APP_MAX_ACTIONS 8

struct VeilAppAction
{
	char id[64];
	char name[128];
	char execCmd[512];
};

struct VeilAppEntry
{
	char id[VEIL_NAME_MAX];
	char name[128];
	char comment[256];
	char execCmd[512];
	char iconName[256];
	char wmClass[128];
	char categories[256];
	VeilAppAction actions[VEIL_APP_MAX_ACTIONS];
	int actionCount;
	VeilImage *iconImage;
	bool iconLoaded;
};

#endif
