#ifndef VEIL_SETTINGS_DISPLAYS_H
#define VEIL_SETTINGS_DISPLAYS_H

#include "renderer/veilCanvas.h"
#include "services/x11/veilX11.h"
#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilSettingsDisplaysInit(void);
void veilSettingsDisplaysReset(void);
void veilSettingsDisplaysRefresh(VeilState *state);
void veilSettingsDisplaysSyncAnim(const VeilState *state);
bool veilSettingsDisplaysHasOpenDropdown(void);
bool veilSettingsDisplaysUpdate(const VeilState *state, double dt);
void veilSettingsDisplaysRender(VeilCanvas *c, VeilState *state, double cx, double cw, double winH);
bool veilSettingsDisplaysMouseDown(VeilState *state, double cx, double cw, double winH, double mx, double my, unsigned int button, int *barHeightDragOut);
bool veilSettingsDisplaysMouseMove(VeilState *state, double cx, double cw, double winH, double mx, double my);
bool veilSettingsDisplaysMouseUp(VeilState *state, double cx, double cw, double winH, double mx);
void veilSettingsDisplaysApplyBarHeightDrag(VeilState *state, double cx, double cw, double winH, double mx);
bool veilSettingsDisplaysScroll(VeilState *state, double cx, double cw, double winH, double mx, double my, int deltaSteps);
bool veilSettingsDisplaysKey(VeilState *state, KeySym sym);
VeilCursorKind veilSettingsDisplaysCursorAt(const VeilState *state, double cx, double cw, double winH, double mx, double my);

#endif
