#ifndef VEIL_BOOT_H
#define VEIL_BOOT_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilBootInit(VeilState *state);
void veilBootDestroy(VeilState *state);
bool veilBootStart(VeilState *state, bool force);
void veilBootRaise(VeilState *state);
bool veilBootUpdate(VeilState *state, double dt);
void veilBootRender(VeilState *state);
bool veilBootHandleEvent(VeilState *state, const XEvent *ev);
bool veilBootIsActive(void);
void veilBootLog(const char *fmt, ...);

#endif
