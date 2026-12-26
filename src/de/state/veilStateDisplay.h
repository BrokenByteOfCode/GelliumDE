#ifndef VEIL_STATE_DISPLAY_H
#define VEIL_STATE_DISPLAY_H

#include "state/veilStateFwd.h"
#include "state/veilConfig.h"

#include <stdbool.h>

#define VEIL_MAX_MONITORS 8

struct VeilMonitor
{
	char name[VEIL_NAME_MAX];
	int x;
	int y;
	int width;
	int height;
	bool isPrimary;
};

#endif
