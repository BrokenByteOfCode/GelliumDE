#ifndef VEIL_PERF_HUD_H
#define VEIL_PERF_HUD_H

#include "state/veilStateFwd.h"

void veilPerfHudInit(VeilState *state);
void veilPerfHudSync(VeilState *state, double nowSec);
void veilPerfHudRender(VeilState *state);
void veilPerfHudDestroy(VeilState *state);

#endif
