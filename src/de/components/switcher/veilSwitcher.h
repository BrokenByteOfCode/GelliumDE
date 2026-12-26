#ifndef VEIL_SWITCHER_H
#define VEIL_SWITCHER_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilSwitcherInit(VeilState *state);
void veilSwitcherDestroy(VeilState *state);
bool veilSwitcherIsOpen(void);
bool veilSwitcherTrigger(VeilState *state, int monitorIndex, int direction, bool holdAltMode, char *summaryOut, int summarySize);
void veilSwitcherClose(VeilState *state, bool commitSelection);
bool veilSwitcherUpdate(VeilState *state, double dt);
void veilSwitcherRender(VeilState *state);
bool veilSwitcherHandleEvent(VeilState *state, const XEvent *ev);

#endif
