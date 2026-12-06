#ifndef CORBAN_COLOR_H
#define CORBAN_COLOR_H

#include "state/veilTokens.h"

#include <stdbool.h>
#include <stdint.h>

void corbanCol2Mono(const uint32_t *srcArgb, uint32_t *dstArgb, int width, int height, bool hasAlpha, VeilColor tint);

#endif
