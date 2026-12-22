#ifndef VEIL_SETTINGS_SEARCH_H
#define VEIL_SETTINGS_SEARCH_H

#include "veilSettingsInternal.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilSettingsSearchInit(const VeilState *state);
void veilSettingsSearchReset(const VeilState *state);
void veilSettingsSearchFocus(const VeilState *state);
bool veilSettingsSearchIsFocused(void);
bool veilSettingsSearchHasQuery(void);
VeilInput *veilSettingsSearchActiveInput(void);
bool veilSettingsSearchUpdate(const VeilState *state, double dt);
void veilSettingsSearchRenderInput(VeilCanvas *c, const VeilState *state, double x, double y, double w);
void veilSettingsSearchRenderResults(VeilCanvas *c, const VeilState *state, double x, double y, double w, double h);
bool veilSettingsSearchMouseDown(const VeilState *state, double x, double y, double w, double h, double mx, double my, bool shiftHeld, SettingsTab *outTab);
bool veilSettingsSearchMouseMove(const VeilState *state, double x, double y, double w, double h, double mx, double my);
void veilSettingsSearchMouseUp(void);
bool veilSettingsSearchKey(const VeilState *state, Window win, const XKeyEvent *ev, KeySym sym, SettingsTab *outTab);
VeilCursorKind veilSettingsSearchCursorAt(double x, double y, double w, double h, double mx, double my);

#endif
