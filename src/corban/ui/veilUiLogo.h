#ifndef VEIL_UI_LOGO_H
#define VEIL_UI_LOGO_H

#include "renderer/veilCanvas.h"

typedef struct
{
	double timeSec;
	double tailProgress;
	double fillProgress;
	double outerScale;
	double innerScale;
	double outerAlpha;
	double innerAlpha;
} VeilLogoAnimParams;

void veilUiDrawLogo(VeilCanvas *canvas, double cx, double cy, double size, VeilColor color);
void veilUiDrawLogoAnimated(VeilCanvas *canvas, double cx, double cy, double size, VeilLogoAnimParams params, VeilColor color);

#endif
