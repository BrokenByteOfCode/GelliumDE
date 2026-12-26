#ifndef VEIL_SETTINGS_POWER_H
#define VEIL_SETTINGS_POWER_H

#include "renderer/veilCanvas.h"
#include "services/x11/veilX11.h"
#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilSettingsPowerReset(void);
bool veilSettingsPowerHasOpenDropdown(void);
bool veilSettingsPowerUpdate(const VeilState *state, double dt);
void veilSettingsPowerRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch);
bool veilSettingsPowerMouseDown(VeilState *state, double cx, double cw, double ch, double mx, double my, int *startBrightnessDrag);
bool veilSettingsPowerMouseMove(VeilState *state, double cx, double cw, double ch, double mx, double my);
bool veilSettingsPowerKey(VeilState *state, KeySym sym);
void veilSettingsPowerApplyBrightnessDrag(VeilState *state, double cx, double cw, double mx);
VeilCursorKind veilSettingsPowerCursorAt(double cx, double cw, double ch, double mx, double my);

#endif
