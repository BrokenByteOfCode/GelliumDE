#ifndef VEIL_SOFTWARE_INTERNAL_H
#define VEIL_SOFTWARE_INTERNAL_H

#include "renderer/veilCanvas.h"
#include <stdint.h>

uint32_t veilSoftwarePackPremul(float r, float g, float b, float a);
void veilSoftwareRasterRect(uint32_t *pixels, int stridePx, int imgW, int imgH, const VeilDrawCmd *cmd);
void veilSoftwareRasterCircle(uint32_t *pixels, int stridePx, int imgW, int imgH, const VeilDrawCmd *cmd);
void veilSoftwareRasterLine(uint32_t *pixels, int stridePx, int imgW, int imgH, const VeilDrawCmd *cmd);
void veilSoftwareRasterGlyph(uint32_t *pixels, int stridePx, int imgW, int imgH, const VeilDrawCmd *cmd, const uint8_t *atlas, int atlasSize);
void veilSoftwareRasterImage(uint32_t *pixels, int stridePx, int imgW, int imgH, const VeilDrawCmd *cmd);

#endif
