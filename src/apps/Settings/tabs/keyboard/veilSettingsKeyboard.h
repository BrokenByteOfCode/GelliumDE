#ifndef VEIL_SETTINGS_KEYBOARD_H
#define VEIL_SETTINGS_KEYBOARD_H

#include "renderer/veilCanvas.h"
#include "services/x11/veilX11.h"
#include "state/veilStateFwd.h"
#include "ui/veilUiInput.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilSettingsKeyboardReset(void);
void veilSettingsKeyboardInitInputs(const VeilState *state);
bool veilSettingsKeyboardInShortcutsView(void);
void veilSettingsKeyboardSetShortcutsView(bool open);
bool veilSettingsKeyboardHasOpenPicker(void);
VeilInput *veilSettingsKeyboardActiveInput(void);
bool veilSettingsKeyboardUpdate(const VeilState *state, double dt);
void veilSettingsKeyboardRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch);
void veilSettingsKeyboardRenderPicker(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch);
bool veilSettingsKeyboardClick(VeilState *state, double cx, double cw, double ch, double mx, double my, bool shiftHeld);
bool veilSettingsKeyboardMouseMove(const VeilState *state, double cx, double cw, double ch, double mx, double my);
void veilSettingsKeyboardMouseUp(VeilState *state);
bool veilSettingsKeyboardScroll(const VeilState *state, double ch, int deltaSteps);
bool veilSettingsKeyboardKey(VeilState *state, const XKeyEvent *ev, KeySym sym);
VeilCursorKind veilSettingsKeyboardCursorAt(const VeilState *state, double cx, double cw, double ch, double mx, double my);

#endif
