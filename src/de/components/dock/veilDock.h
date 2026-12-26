#ifndef VEIL_DOCK_H
#define VEIL_DOCK_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilDockInit(VeilState *state);
void veilDockRebuild(VeilState *state);
void veilDockResizeOrUpdate(VeilState *state);
void veilDockHideForBoot(VeilState *state);
void veilDockPlayEntrance(VeilState *state);
void veilDockSetExternalDropHover(VeilState *state, int monitorIndex, bool active);
bool veilDockActivateSlot(VeilState *state, int monitorIndex, int slotOneBased, bool forceNewWindow);
bool veilDockUpdate(VeilState *state, double dt);
void veilDockRenderAll(VeilState *state);
bool veilDockHandleEvent(VeilState *state, const XEvent *ev);
void veilDockDestroy(VeilState *state);

#endif
