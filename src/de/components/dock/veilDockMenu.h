#ifndef VEIL_DOCK_MENU_H
#define VEIL_DOCK_MENU_H

#include "components/dock/veilDockInternal.h"

void veilDockMenuInit(VeilState *state);
void veilDockMenuDestroy(VeilState *state);
bool veilDockMenuIsOpen(void);
bool veilDockMenuTarget(Window *dockWinOut, int *itemIndexOut);
void veilDockMenuOpen(VeilState *state, const DockInstance *dock, int itemIndex);
void veilDockMenuClose(VeilState *state);
bool veilDockMenuUpdate(VeilState *state, double dt);
void veilDockMenuRender(VeilState *state);
bool veilDockMenuHandleEvent(VeilState *state, const XEvent *ev);

#endif
