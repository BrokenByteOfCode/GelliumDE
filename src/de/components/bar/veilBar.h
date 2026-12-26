#ifndef VEIL_BAR_H
#define VEIL_BAR_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

typedef struct
{
	void (*onOpenSettings)(VeilState *state, int monitorIndex);
	void (*onToggleLauncher)(VeilState *state, int monitorIndex);
	void (*onToggleLocator)(VeilState *state, int monitorIndex);
	void (*onToggleControl)(VeilState *state, int monitorIndex);
} VeilBarCallbacks;

void veilBarInit(VeilState *state, VeilBarCallbacks callbacks);
void veilBarRebuild(VeilState *state);
void veilBarResizeOrUpdate(VeilState *state);
void veilBarHideForBoot(VeilState *state);
void veilBarPlayEntrance(VeilState *state);
bool veilBarUpdate(VeilState *state, double dt);
void veilBarRenderAll(VeilState *state);
bool veilBarHandleEvent(VeilState *state, const XEvent *ev);
void veilBarCheckActiveMonitor(VeilState *state);
void veilBarDestroy(VeilState *state);

#endif
