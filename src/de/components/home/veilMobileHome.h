#ifndef VEIL_MOBILE_HOME_H
#define VEIL_MOBILE_HOME_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilMobileHomeInit(VeilState *state);
void veilMobileHomeRebuild(VeilState *state);
bool veilMobileHomeUpdate(VeilState *state, double dt);
void veilMobileHomeRender(VeilState *state);
bool veilMobileHomeHandleEvent(VeilState *state, const XEvent *ev);
void veilMobileHomeDestroy(VeilState *state);

#endif
