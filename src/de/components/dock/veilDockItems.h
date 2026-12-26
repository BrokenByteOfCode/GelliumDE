#ifndef VEIL_DOCK_ITEMS_H
#define VEIL_DOCK_ITEMS_H

#include "renderer/veilImage.h"
#include "state/veilStateFwd.h"
#include "state/veilConfig.h"
#include "utils/veilAnim.h"

#include <X11/Xlib.h>
#include <stdbool.h>

#define VEIL_DOCK_MAX_ITEMS 32

typedef struct
{
	bool isPinned;
	bool isSeparator;
	int appIndex;
	Window windowId;
	bool isRunning;
	bool isActive;
	int windowCount;
	char label[128];
	char appId[VEIL_NAME_MAX];
} VeilDockItem;

void veilDockItemsBuildForMonitor(VeilState *state, int monitorIndex, VeilDockItem *outItems, int *outCount);
VeilImage *veilDockItemsResolveImage(VeilState *state, const VeilDockItem *item);
bool veilDockIsAreaCovered(const VeilState *state, int monitorIndex, double pillW);

#endif
