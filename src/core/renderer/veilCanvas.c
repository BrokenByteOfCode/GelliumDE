#include "renderer/veilCanvas.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static VeilColor scaleColorAlpha(VeilColor c, double scale)
{
	VeilColor out = c;
	out.a *= scale;
	if (out.a < 0.0)
	{
		out.a = 0.0;
	}
	if (out.a > 1.0)
	{
		out.a = 1.0;
	}
	return out;
}

static VeilDrawCmd *pushCmd(VeilCanvas *canvas, VeilCmdKind kind)
{
	if (canvas->cmdCount >= canvas->cmdCapacity)
	{
		int nextCap = canvas->cmdCapacity > 0 ? canvas->cmdCapacity * 2 : 256;
		VeilDrawCmd *next = realloc(canvas->cmds, (size_t)nextCap * sizeof(VeilDrawCmd));
		if (next == NULL)
		{
			return NULL;
		}
		canvas->cmds = next;
		canvas->cmdCapacity = nextCap;
	}

	VeilDrawCmd *cmd = &canvas->cmds[canvas->cmdCount++];
	memset(cmd, 0, sizeof(*cmd));
	cmd->kind = kind;
	cmd->clip = canvas->clipStack[canvas->clipDepth];
	return cmd;
}

void veilCanvasInit(VeilCanvas *canvas, VeilFont *font)
{
	memset(canvas, 0, sizeof(*canvas));
	canvas->font = font;
	canvas->alphaScale = 1.0;
	canvas->scale = 1.0;
}

void veilCanvasDestroy(VeilCanvas *canvas)
{
	if (canvas == NULL)
	{
		return;
	}

	free(canvas->cmds);
	canvas->cmds = NULL;
	canvas->cmdCount = 0;
	canvas->cmdCapacity = 0;
}

void veilCanvasReset(VeilCanvas *canvas, int width, int height)
{
	canvas->width = width > 1 ? width : 1;
	canvas->height = height > 1 ? height : 1;
	canvas->clearColor = (VeilColor){ 0.0, 0.0, 0.0, 0.0 };
	canvas->cmdCount = 0;
	canvas->clipDepth = 0;
	canvas->clipStack[0] = (VeilClipRect){ 0.0f, 0.0f, (float)canvas->width, (float)canvas->height };
	canvas->alphaScale = 1.0;
	canvas->offsetX = 0.0;
	canvas->offsetY = 0.0;
	canvas->scale = 1.0;
}

void veilCanvasClear(VeilCanvas *canvas, VeilColor color)
{
	canvas->clearColor = color;
}

void veilCanvasSetAlpha(VeilCanvas *canvas, double alpha)
{
	if (alpha < 0.0)
	{
		alpha = 0.0;
	}
	if (alpha > 1.0)
	{
		alpha = 1.0;
	}
	canvas->alphaScale = alpha;
}

void veilCanvasSetOffset(VeilCanvas *canvas, double ox, double oy)
{
	canvas->offsetX = ox;
	canvas->offsetY = oy;
}

void veilCanvasSetScale(VeilCanvas *canvas, double scale)
{
	canvas->scale = scale > 0.1 ? scale : 1.0;
}

void veilCanvasPushClip(VeilCanvas *canvas, double x, double y, double w, double h)
{
	if (canvas->clipDepth >= 15)
	{
		return;
	}

	double s = canvas->scale;
	VeilClipRect parent = canvas->clipStack[canvas->clipDepth];
	float nx0 = (float)((x + canvas->offsetX) * s);
	float ny0 = (float)((y + canvas->offsetY) * s);
	float nx1 = nx0 + (float)(w * s);
	float ny1 = ny0 + (float)(h * s);

	float px0 = parent.x;
	float py0 = parent.y;
	float px1 = parent.x + parent.w;
	float py1 = parent.y + parent.h;

	float ix0 = nx0 > px0 ? nx0 : px0;
	float iy0 = ny0 > py0 ? ny0 : py0;
	float ix1 = nx1 < px1 ? nx1 : px1;
	float iy1 = ny1 < py1 ? ny1 : py1;

	canvas->clipDepth++;
	canvas->clipStack[canvas->clipDepth].x = ix0;
	canvas->clipStack[canvas->clipDepth].y = iy0;
	canvas->clipStack[canvas->clipDepth].w = ix1 > ix0 ? (ix1 - ix0) : 0.0f;
	canvas->clipStack[canvas->clipDepth].h = iy1 > iy0 ? (iy1 - iy0) : 0.0f;
}

void veilCanvasPopClip(VeilCanvas *canvas)
{
	if (canvas->clipDepth > 0)
	{
		canvas->clipDepth--;
	}
}

void veilCanvasFillRect(VeilCanvas *canvas, double x, double y, double w, double h, double radius, VeilColor fill)
{
	if (w <= 0.0 || h <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_RECT);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((x + canvas->offsetX) * s);
	cmd->y = (float)((y + canvas->offsetY) * s);
	cmd->w = (float)(w * s);
	cmd->h = (float)(h * s);
	cmd->radius = (float)((radius > 0.0 ? radius : 0.0) * s);
	cmd->color0 = scaleColorAlpha(fill, canvas->alphaScale);
}

void veilCanvasFillGradientRect(VeilCanvas *canvas, double x, double y, double w, double h, double radius, VeilColor c0, VeilColor c1, bool diagonal)
{
	if (w <= 0.0 || h <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_RECT);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((x + canvas->offsetX) * s);
	cmd->y = (float)((y + canvas->offsetY) * s);
	cmd->w = (float)(w * s);
	cmd->h = (float)(h * s);
	cmd->radius = (float)((radius > 0.0 ? radius : 0.0) * s);
	cmd->color0 = scaleColorAlpha(c0, canvas->alphaScale);
	cmd->color1 = scaleColorAlpha(c1, canvas->alphaScale);
	cmd->v1 = diagonal ? 2.0f : 1.0f;
}

void veilCanvasStrokeRect(VeilCanvas *canvas, double x, double y, double w, double h, double radius, double lineWidth, VeilColor stroke)
{
	if (w <= 0.0 || h <= 0.0 || lineWidth <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_RECT);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((x + canvas->offsetX) * s);
	cmd->y = (float)((y + canvas->offsetY) * s);
	cmd->w = (float)(w * s);
	cmd->h = (float)(h * s);
	cmd->radius = (float)((radius > 0.0 ? radius : 0.0) * s);
	cmd->strokeWidth = (float)(lineWidth * s);
	cmd->color1 = scaleColorAlpha(stroke, canvas->alphaScale);
}

void veilCanvasStrokeDashedRect(VeilCanvas *canvas, double x, double y, double w, double h, double radius, double lineWidth, double dashLen, VeilColor stroke)
{
	if (w <= 0.0 || h <= 0.0 || lineWidth <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_RECT);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((x + canvas->offsetX) * s);
	cmd->y = (float)((y + canvas->offsetY) * s);
	cmd->w = (float)(w * s);
	cmd->h = (float)(h * s);
	cmd->radius = (float)((radius > 0.0 ? radius : 0.0) * s);
	cmd->strokeWidth = (float)(lineWidth * s);
	cmd->u1 = (float)((dashLen > 1.0 ? dashLen : 5.0) * s);
	cmd->color1 = scaleColorAlpha(stroke, canvas->alphaScale);
}

void veilCanvasFillStrokeRect(VeilCanvas *canvas, double x, double y, double w, double h, double radius, VeilColor fill, double lineWidth, VeilColor stroke)
{
	if (w <= 0.0 || h <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_RECT);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((x + canvas->offsetX) * s);
	cmd->y = (float)((y + canvas->offsetY) * s);
	cmd->w = (float)(w * s);
	cmd->h = (float)(h * s);
	cmd->radius = (float)((radius > 0.0 ? radius : 0.0) * s);
	cmd->strokeWidth = (float)((lineWidth > 0.0 ? lineWidth : 0.0) * s);
	cmd->color0 = scaleColorAlpha(fill, canvas->alphaScale);
	cmd->color1 = scaleColorAlpha(stroke, canvas->alphaScale);
}

void veilCanvasFillCircle(VeilCanvas *canvas, double cx, double cy, double r, VeilColor fill)
{
	if (r <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_CIRCLE);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((cx - r + canvas->offsetX) * s);
	cmd->y = (float)((cy - r + canvas->offsetY) * s);
	cmd->w = (float)(r * 2.0 * s);
	cmd->h = (float)(r * 2.0 * s);
	cmd->radius = (float)(r * s);
	cmd->color0 = scaleColorAlpha(fill, canvas->alphaScale);
}

void veilCanvasStrokeCircle(VeilCanvas *canvas, double cx, double cy, double r, double lineWidth, VeilColor stroke)
{
	if (r <= 0.0 || lineWidth <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_CIRCLE);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((cx - r + canvas->offsetX) * s);
	cmd->y = (float)((cy - r + canvas->offsetY) * s);
	cmd->w = (float)(r * 2.0 * s);
	cmd->h = (float)(r * 2.0 * s);
	cmd->radius = (float)(r * s);
	cmd->strokeWidth = (float)(lineWidth * s);
	cmd->color0 = scaleColorAlpha(stroke, canvas->alphaScale);
}

void veilCanvasStrokeArc(VeilCanvas *canvas, double cx, double cy, double r, double startAngle, double endAngle, double lineWidth, VeilColor stroke)
{
	if (r <= 0.0 || lineWidth <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_CIRCLE);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((cx - r + canvas->offsetX) * s);
	cmd->y = (float)((cy - r + canvas->offsetY) * s);
	cmd->w = (float)(r * 2.0 * s);
	cmd->h = (float)(r * 2.0 * s);
	cmd->radius = (float)(r * s);
	cmd->strokeWidth = (float)(lineWidth * s);
	cmd->u0 = (float)startAngle;
	cmd->v0 = (float)endAngle;
	cmd->color0 = scaleColorAlpha(stroke, canvas->alphaScale);
}

void veilCanvasLine(VeilCanvas *canvas, double x0, double y0, double x1, double y1, double lineWidth, VeilColor color)
{
	if (lineWidth <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_LINE);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((x0 + canvas->offsetX) * s);
	cmd->y = (float)((y0 + canvas->offsetY) * s);
	cmd->w = (float)((x1 + canvas->offsetX) * s);
	cmd->h = (float)((y1 + canvas->offsetY) * s);
	cmd->strokeWidth = (float)(lineWidth * s);
	cmd->color0 = scaleColorAlpha(color, canvas->alphaScale);
}

void veilCanvasImageSub(VeilCanvas *canvas, const VeilImage *img, double u0, double v0, double u1, double v1, double x, double y, double w, double h, double radius, double alpha)
{
	if (img == NULL || img->pixels == NULL || w <= 0.0 || h <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_IMAGE);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((x + canvas->offsetX) * s);
	cmd->y = (float)((y + canvas->offsetY) * s);
	cmd->w = (float)(w * s);
	cmd->h = (float)(h * s);
	cmd->radius = (float)((radius > 0.0 ? radius : 0.0) * s);
	cmd->u0 = (float)u0;
	cmd->v0 = (float)v0;
	cmd->u1 = (float)u1;
	cmd->v1 = (float)v1;
	cmd->color0 = (VeilColor){ 1.0, 1.0, 1.0, alpha * canvas->alphaScale };
	cmd->image = img;
}

void veilCanvasImage(VeilCanvas *canvas, const VeilImage *img, double x, double y, double w, double h, double radius, double alpha)
{
	veilCanvasImageSub(canvas, img, 0.0, 0.0, 1.0, 1.0, x, y, w, h, radius, alpha);
}

void veilCanvasImageRotated(VeilCanvas *canvas, const VeilImage *img, double x, double y, double w, double h, double radius, double alpha, double angleRad)
{
	if (img == NULL || img->pixels == NULL || w <= 0.0 || h <= 0.0)
	{
		return;
	}

	VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_IMAGE);
	if (cmd == NULL)
	{
		return;
	}

	double s = canvas->scale;
	cmd->x = (float)((x + canvas->offsetX) * s);
	cmd->y = (float)((y + canvas->offsetY) * s);
	cmd->w = (float)(w * s);
	cmd->h = (float)(h * s);
	cmd->radius = (float)(radius * s);
	cmd->u0 = 0.0f;
	cmd->v0 = 0.0f;
	cmd->u1 = 1.0f;
	cmd->v1 = 1.0f;
	cmd->angleRad = (float)angleRad;
	cmd->color0 = scaleColorAlpha((VeilColor){ 1.0, 1.0, 1.0, alpha }, canvas->alphaScale);
	cmd->image = img;
}

void veilCanvasText(VeilCanvas *canvas, const char *family, double size, bool bold, VeilColor color, double x, double y, const char *text)
{
	if (canvas == NULL || canvas->font == NULL || text == NULL || text[0] == '\0')
	{
		return;
	}

	double s = canvas->scale;
	VeilColor col = scaleColorAlpha(color, canvas->alphaScale);
	double penX = (x + canvas->offsetX) * s;
	double baseY = (y + canvas->offsetY) * s;
	double scaledSize = size * s;
	float invAtlas = 1.0f / (float)VEIL_FONT_ATLAS_SIZE;

	const char *cursor = text;
	while (*cursor != '\0')
	{
		uint32_t cp = veilUtf8Decode(&cursor);
		if (cp == 0)
		{
			break;
		}

		const VeilGlyphInfo *g = veilFontGetGlyph(canvas->font, family, scaledSize, bold, cp);
		if (g == NULL)
		{
			continue;
		}

		if (g->width > 0 && g->height > 0)
		{
			VeilDrawCmd *cmd = pushCmd(canvas, VEIL_CMD_GLYPH);
			if (cmd != NULL)
			{
				cmd->x = (float)(floor(penX + 0.5) + (double)g->bearingX);
				cmd->y = (float)(floor(baseY + 0.5) - (double)g->bearingY);
				cmd->w = (float)g->width;
				cmd->h = (float)g->height;
				cmd->u0 = (float)g->atlasX * invAtlas;
				cmd->v0 = (float)g->atlasY * invAtlas;
				cmd->u1 = (float)(g->atlasX + g->width) * invAtlas;
				cmd->v1 = (float)(g->atlasY + g->height) * invAtlas;
				cmd->color0 = col;
			}
		}

		penX += (double)g->advance;
	}
}

double veilCanvasMeasureText(VeilCanvas *canvas, const char *family, double size, bool bold, const char *text)
{
	if (canvas == NULL || canvas->font == NULL)
	{
		return 0.0;
	}

	double s = canvas->scale;
	return veilFontMeasureText(canvas->font, family, size * s, bold, text) / s;
}

void veilCanvasTextEllipsized(VeilCanvas *canvas, const char *family, double size, bool bold, VeilColor color, double x, double y, double maxWidth, const char *text)
{
	if (canvas == NULL || text == NULL || text[0] == '\0' || maxWidth <= 8.0)
	{
		return;
	}

	double fullWidth = veilCanvasMeasureText(canvas, family, size, bold, text);
	if (fullWidth <= maxWidth)
	{
		veilCanvasText(canvas, family, size, bold, color, x, y, text);
		return;
	}

	char buffer[256];
	snprintf(buffer, sizeof(buffer), "%s", text);
	size_t len = strlen(buffer);
	while (len > 1)
	{
		len--;
		while (len > 1 && ((unsigned char)buffer[len] & 0xC0) == 0x80)
		{
			len--;
		}

		buffer[len] = '\0';
		char candidate[264];
		snprintf(candidate, sizeof(candidate), "%s...", buffer);
		if (veilCanvasMeasureText(canvas, family, size, bold, candidate) <= maxWidth)
		{
			veilCanvasText(canvas, family, size, bold, color, x, y, candidate);
			return;
		}
	}
}
