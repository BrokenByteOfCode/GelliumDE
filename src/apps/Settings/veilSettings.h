#ifndef VEIL_SETTINGS_H
#define VEIL_SETTINGS_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilSettingsInit(VeilState *state);
void veilSettingsOpen(VeilState *state, int monitorIndex);
void veilSettingsClose(VeilState *state);
bool veilSettingsIsOpen(void);
Window veilSettingsWindow(void);
bool veilSettingsUpdate(VeilState *state, double dt);
void veilSettingsRender(VeilState *state);
bool veilSettingsHandleEvent(VeilState *state, const XEvent *ev);
void veilSettingsDestroy(VeilState *state);

#endif
