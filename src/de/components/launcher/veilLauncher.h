#ifndef VEIL_LAUNCHER_H
#define VEIL_LAUNCHER_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilLauncherInit(VeilState *state);
void veilLauncherToggle(VeilState *state, int monitorIndex);
void veilLauncherToggleCommand(VeilState *state, int monitorIndex);
void veilLauncherClose(VeilState *state);
bool veilLauncherIsOpen(void);
bool veilLauncherUpdate(VeilState *state, double dt);
void veilLauncherRender(VeilState *state);
bool veilLauncherHandleEvent(VeilState *state, const XEvent *ev);
void veilLauncherDestroy(VeilState *state);

#endif
