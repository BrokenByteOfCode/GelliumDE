#ifndef VEIL_SETTINGS_SOUND_H
#define VEIL_SETTINGS_SOUND_H

#include "renderer/veilCanvas.h"
#include "services/x11/veilX11.h"
#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilSettingsSoundInit(void);
void veilSettingsSoundReset(void);
void veilSettingsSoundShutdown(void);
void veilSettingsSoundRefresh(const VeilState *state);
bool veilSettingsSoundHasOpenDropdown(void);
bool veilSettingsSoundUpdate(const VeilState *state, double dt);
void veilSettingsSoundRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch);
bool veilSettingsSoundMouseDown(VeilState *state, double cx, double cw, double ch, double mx, double my);
bool veilSettingsSoundMouseMove(VeilState *state, double cx, double cw, double ch, double mx, double my);
void veilSettingsSoundMouseUp(VeilState *state);
bool veilSettingsSoundScroll(const VeilState *state, double ch, int deltaSteps);
bool veilSettingsSoundKey(VeilState *state, KeySym sym);
VeilCursorKind veilSettingsSoundCursorAt(double cx, double cw, double ch, double mx, double my);

#endif
