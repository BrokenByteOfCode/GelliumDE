#ifndef VEIL_LOCATOR_H
#define VEIL_LOCATOR_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilLocatorInit(VeilState *state);
void veilLocatorToggle(VeilState *state, int monitorIndex);
void veilLocatorClose(VeilState *state);
bool veilLocatorIsOpen(void);
Window veilLocatorWindow(void);
bool veilLocatorUpdate(VeilState *state, double dt);
void veilLocatorRender(VeilState *state);
bool veilLocatorHandleEvent(VeilState *state, const XEvent *ev);
void veilLocatorDestroy(VeilState *state);

#endif
