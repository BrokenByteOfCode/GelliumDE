#ifndef VEIL_OSD_H
#define VEIL_OSD_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilOsdInit(VeilState *state);
void veilOsdDestroy(VeilState *state);
void veilOsdShowVolume(VeilState *state);
void veilOsdShowVolumeOnMonitor(VeilState *state, int monitorIndex);
void veilOsdToggleOnMonitor(VeilState *state, int monitorIndex);
void veilOsdShowMedia(VeilState *state);
void veilOsdHide(VeilState *state);
void veilOsdHideImmediate(VeilState *state);
bool veilOsdIsOpen(void);
bool veilOsdUpdate(VeilState *state, double dt);
void veilOsdRender(VeilState *state);
bool veilOsdHandleEvent(VeilState *state, const XEvent *ev);

#endif
