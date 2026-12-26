#ifndef VEIL_SETTINGS_NETWORK_H
#define VEIL_SETTINGS_NETWORK_H

#include "renderer/veilCanvas.h"
#include "services/x11/veilX11.h"
#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilSettingsNetworkInit(void);
void veilSettingsNetworkReset(void);
void veilSettingsNetworkShutdown(void);
void veilSettingsNetworkRefresh(const VeilState *state);
bool veilSettingsNetworkHasModal(void);
bool veilSettingsNetworkUpdate(const VeilState *state, double dt);
void veilSettingsNetworkRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch);
bool veilSettingsNetworkMouseDown(VeilState *state, double cx, double cw, double ch, double mx, double my);
bool veilSettingsNetworkMouseMove(VeilState *state, double cx, double cw, double ch, double mx, double my);
void veilSettingsNetworkMouseUp(VeilState *state);
bool veilSettingsNetworkScroll(const VeilState *state, double ch, int deltaSteps);
bool veilSettingsNetworkKey(VeilState *state, Window win, const XKeyEvent *ev, KeySym sym);
VeilCursorKind veilSettingsNetworkCursorAt(double cx, double cw, double ch, double mx, double my);

#endif
