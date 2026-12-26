#ifndef VEIL_CONTROL_H
#define VEIL_CONTROL_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

typedef struct
{
	void (*onOpenSettings)(VeilState *state, int monitorIndex);
} VeilControlCallbacks;

void veilControlInit(VeilState *state, VeilControlCallbacks callbacks);
void veilControlToggle(VeilState *state, int monitorIndex);
void veilControlClose(VeilState *state);
bool veilControlIsOpen(void);
void veilControlRender(VeilState *state);
bool veilControlHandleEvent(VeilState *state, const XEvent *ev);
void veilControlDestroy(VeilState *state);

#endif
