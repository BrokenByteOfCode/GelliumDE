#ifndef VEIL_LAYOUT_OVERLAY_H
#define VEIL_LAYOUT_OVERLAY_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

#define VEIL_LAYOUT_OVERLAY_MAX 8
#define VEIL_LAYOUT_OVERLAY_NAME_MAX 64

void veilLayoutOverlayInit(VeilState *state);
void veilLayoutOverlayDestroy(VeilState *state);
bool veilLayoutOverlayIsVisible(void);
void veilLayoutOverlayShow(VeilState *state, int selected);
void veilLayoutOverlayShowOrder(VeilState *state, const int *order, int count, int selected);
void veilLayoutOverlaySetSelected(VeilState *state, int selected);
void veilLayoutOverlayHide(VeilState *state);
bool veilLayoutOverlayUpdate(VeilState *state, double dt);
void veilLayoutOverlayRender(VeilState *state);
bool veilLayoutOverlayHandleEvent(VeilState *state, const XEvent *ev);

#endif
