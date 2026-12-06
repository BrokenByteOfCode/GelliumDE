#ifndef VEIL_UI_FLAGS_H
#define VEIL_UI_FLAGS_H

#include "renderer/veilCanvas.h"
#include "state/veilTokens.h"

#include <stdbool.h>

bool veilUiDrawFlag(VeilCanvas *c, const VeilTokens *t, const char *code, double x, double y, double w, double h, double radius);

#endif
