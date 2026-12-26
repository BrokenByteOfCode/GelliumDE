#ifndef VEIL_TRAY_H
#define VEIL_TRAY_H

#include "renderer/veilCanvas.h"
#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>
#include <stdint.h>

void veilTrayInit(VeilState *state);
void veilTrayAttachToBar(VeilState *state, Window barWin, int rightEdgeX, int barHeight);
void veilTrayUpdateLayout(VeilState *state, int rightEdgeX, int topY, int barHeight);
int veilTrayGetWidth(void);
void veilTrayRender(VeilCanvas *c, VeilState *state);
bool veilTrayHandleEvent(VeilState *state, const XEvent *ev);
void veilTrayShutdown(VeilState *state);

#endif
