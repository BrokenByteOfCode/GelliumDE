#ifndef VEIL_SNAP_PREVIEW_H
#define VEIL_SNAP_PREVIEW_H

#include "state/veilStateFwd.h"

#include <stdbool.h>

void veilSnapPreviewInit(void);
void veilSnapPreviewShow(VeilState *state, int x, int y, int w, int h);
void veilSnapPreviewHide(VeilState *state);
bool veilSnapPreviewStep(const VeilState *state, double dt, bool active);
void veilSnapPreviewRender(VeilState *state);
void veilSnapPreviewDestroy(VeilState *state);

#endif
