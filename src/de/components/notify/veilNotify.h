#ifndef VEIL_NOTIFY_H
#define VEIL_NOTIFY_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilNotifyInit(VeilState *state);
bool veilNotifyUpdate(VeilState *state, double dt);
void veilNotifyRender(VeilState *state);
bool veilNotifyHandleEvent(VeilState *state, const XEvent *ev);
void veilNotifyDestroy(VeilState *state);

#endif
