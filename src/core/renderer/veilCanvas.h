#ifndef VEIL_CANVAS_H
#define VEIL_CANVAS_H

#include "renderer/veilFont.h"
#include "renderer/veilImage.h"
#include "state/veilTokens.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
	VEIL_CMD_RECT = 0,
	VEIL_CMD_CIRCLE = 1,
	VEIL_CMD_LINE = 2,
	VEIL_CMD_GLYPH = 3,
	VEIL_CMD_IMAGE = 4
} VeilCmdKind;

typedef struct
{
	float x;
	float y;
	float w;
	float h;
} VeilClipRect;

typedef struct
{
	VeilCmdKind kind;
	float x;
	float y;
	float w;
	float h;
	float radius;
	float strokeWidth;
	float u0;
	float v0;
	float u1;
	float v1;
	float angleRad;
	VeilColor color0;
	VeilColor color1;
	VeilClipRect clip;
	const VeilImage *image;
} VeilDrawCmd;

typedef struct
{
	int width;
	int height;
	VeilColor clearColor;
	VeilFont *font;
	VeilDrawCmd *cmds;
	int cmdCount;
	int cmdCapacity;
	VeilClipRect clipStack[16];
	int clipDepth;
	double alphaScale;
	double offsetX;
	double offsetY;
	double scale;
} VeilCanvas;

void veilCanvasInit(VeilCanvas *canvas, VeilFont *font);
void veilCanvasDestroy(VeilCanvas *canvas);
void veilCanvasReset(VeilCanvas *canvas, int width, int height);
void veilCanvasClear(VeilCanvas *canvas, VeilColor color);
void veilCanvasSetAlpha(VeilCanvas *canvas, double alpha);
void veilCanvasSetOffset(VeilCanvas *canvas, double ox, double oy);
void veilCanvasSetScale(VeilCanvas *canvas, double scale);
void veilCanvasPushClip(VeilCanvas *canvas, double x, double y, double w, double h);
void veilCanvasPopClip(VeilCanvas *canvas);

void veilCanvasFillRect(VeilCanvas *canvas, double x, double y, double w, double h, double radius, VeilColor fill);
void veilCanvasFillGradientRect(VeilCanvas *canvas, double x, double y, double w, double h, double radius, VeilColor c0, VeilColor c1, bool diagonal);
void veilCanvasStrokeRect(VeilCanvas *canvas, double x, double y, double w, double h, double radius, double lineWidth, VeilColor stroke);
void veilCanvasStrokeDashedRect(VeilCanvas *canvas, double x, double y, double w, double h, double radius, double lineWidth, double dashLen, VeilColor stroke);
void veilCanvasFillStrokeRect(VeilCanvas *canvas, double x, double y, double w, double h, double radius, VeilColor fill, double lineWidth, VeilColor stroke);
void veilCanvasFillCircle(VeilCanvas *canvas, double cx, double cy, double r, VeilColor fill);
void veilCanvasStrokeCircle(VeilCanvas *canvas, double cx, double cy, double r, double lineWidth, VeilColor stroke);
void veilCanvasStrokeArc(VeilCanvas *canvas, double cx, double cy, double r, double startAngle, double endAngle, double lineWidth, VeilColor stroke);
void veilCanvasLine(VeilCanvas *canvas, double x0, double y0, double x1, double y1, double lineWidth, VeilColor color);
void veilCanvasImage(VeilCanvas *canvas, const VeilImage *img, double x, double y, double w, double h, double radius, double alpha);
void veilCanvasImageRotated(VeilCanvas *canvas, const VeilImage *img, double x, double y, double w, double h, double radius, double alpha, double angleRad);
void veilCanvasImageSub(VeilCanvas *canvas, const VeilImage *img, double u0, double v0, double u1, double v1, double x, double y, double w, double h, double radius, double alpha);
void veilCanvasText(VeilCanvas *canvas, const char *family, double size, bool bold, VeilColor color, double x, double y, const char *text);
void veilCanvasTextEllipsized(VeilCanvas *canvas, const char *family, double size, bool bold, VeilColor color, double x, double y, double maxWidth, const char *text);
double veilCanvasMeasureText(VeilCanvas *canvas, const char *family, double size, bool bold, const char *text);

#endif
