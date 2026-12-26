#ifndef VEIL_THUMB_H
#define VEIL_THUMB_H

#include "renderer/veilImage.h"
#include "state/veilStateFwd.h"

#include <X11/Xlib.h>

VeilImage *veilThumbCaptureWindow(VeilState *state, Window clientWin, int thumbW, int thumbH);
bool veilThumbClientPassesSwitcherFilter(const VeilState *state, const VeilClientWindow *client, int monitorIndex);

#endif
