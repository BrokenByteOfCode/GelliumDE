#ifndef VEIL_UI_PRIMITIVES_H
#define VEIL_UI_PRIMITIVES_H

#include "renderer/veilCanvas.h"
#include "state/veilTokens.h"

#include <stdbool.h>

typedef struct
{
	double x;
	double y;
	double w;
	double h;
} VeilRect;

bool veilUiRectContains(VeilRect rect, double x, double y);
VeilColor veilColorAlpha(VeilColor color, double alphaScale);
VeilColor veilColorLerp(VeilColor a, VeilColor b, double t);

void veilDrawGlassPanel(VeilCanvas *c, const VeilTokens *tokens, double x, double y, double w, double h, double radius, VeilColor fill);
void veilDrawText(VeilCanvas *c, const char *family, double size, bool bold, VeilColor color, double x, double y, const char *text);
void veilDrawTextPlain(VeilCanvas *c, const char *family, double size, bool bold, VeilColor color, double x, double y, const char *text);
void veilDrawTextEllipsized(VeilCanvas *c, const char *family, double size, bool bold, VeilColor color, double x, double y, double maxWidth, const char *text);
void veilDrawTextEllipsizedPlain(VeilCanvas *c, const char *family, double size, bool bold, VeilColor color, double x, double y, double maxWidth, const char *text);
double veilDrawMeasureText(VeilCanvas *c, const char *family, double size, bool bold, const char *text);
double veilDrawMeasureTextPlain(VeilCanvas *c, const char *family, double size, bool bold, const char *text);
void veilDrawImageScaled(VeilCanvas *c, const VeilImage *img, double x, double y, double size);
void veilDrawFallbackAppIcon(VeilCanvas *c, const VeilTokens *tokens, const char *label, double x, double y, double size);

void veilUiDrawBadge(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double x,
	double y,
	double w,
	double h,
	double radius,
	VeilColor fill,
	VeilColor border,
	VeilColor textCol,
	const char *fontFamily,
	double fontSize,
	bool bold,
	const char *text
);

void veilUiDrawTooltip(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double anchorX,
	double anchorW,
	double anchorTopY,
	double boundsW,
	const char *text
);

void veilUiDrawScrollbar(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double x,
	double y,
	double trackH,
	int visibleCount,
	int totalCount,
	double scrollOffset
);

void veilUiDrawProgressBar(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double x,
	double y,
	double w,
	const char *label,
	const char *rightText,
	double fraction,
	VeilColor barColor
);

void veilUiDrawDivider(VeilCanvas *c, const VeilTokens *tokens, double x, double y, double w);

#endif
