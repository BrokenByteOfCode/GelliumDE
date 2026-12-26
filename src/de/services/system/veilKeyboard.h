#ifndef VEIL_KEYBOARD_H
#define VEIL_KEYBOARD_H

#include "state/veilStateFwd.h"

#include <stdbool.h>

void veilKeyboardLayoutInit(VeilState *state);
void veilKeyboardLayoutInvalidateCache(void);
void veilKeyboardLayoutSync(VeilState *state);
void veilKeyboardLayoutToggle(VeilState *state);
void veilKeyboardLayoutGestureStart(VeilState *state);
void veilKeyboardLayoutGestureNext(VeilState *state);
void veilKeyboardLayoutGestureEnd(VeilState *state);
bool veilKeyboardLayoutApplyConfig(VeilState *state);

#endif
