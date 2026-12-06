#include "ui/veilUiPrimitives.h"
#include "ui/corbanI18n.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

bool veilUiRectContains(VeilRect rect, double x, double y)
{
	return x >= rect.x && x <= rect.x + rect.w && y >= rect.y && y <= rect.y + rect.h;
}

VeilColor veilColorAlpha(VeilColor color, double alphaScale)
{
	VeilColor out = color;
	out.a *= alphaScale;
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

VeilColor veilColorLerp(VeilColor a, VeilColor b, double t)
{
	if (t < 0.0)
	{
		t = 0.0;
	}
	if (t > 1.0)
	{
		t = 1.0;
	}

	VeilColor out;
	out.r = a.r + (b.r - a.r) * t;
	out.g = a.g + (b.g - a.g) * t;
	out.b = a.b + (b.b - a.b) * t;
	out.a = a.a + (b.a - a.a) * t;
	return out;
}

void veilDrawGlassPanel(VeilCanvas *c, const VeilTokens *tokens, double x, double y, double w, double h, double radius, VeilColor fill)
{
	veilCanvasFillStrokeRect(c, x, y, w, h, radius, fill, 1.0, tokens->border);
	if (radius > 2.0 && w > radius * 2.5)
	{
		veilCanvasLine(c, x + radius, y + 1.0, x + w - radius, y + 1.0, 1.0, tokens->hairline);
	}
}

void veilDrawText(VeilCanvas *c, const char *family, double size, bool bold, VeilColor color, double x, double y, const char *text)
{
	veilCanvasText(c, family, size, bold, color, x, y, corbanI18nGetCurrent(text));
}

void veilDrawTextPlain(VeilCanvas *c, const char *family, double size, bool bold, VeilColor color, double x, double y, const char *text)
{
	veilCanvasText(c, family, size, bold, color, x, y, text);
}

double veilDrawMeasureText(VeilCanvas *c, const char *family, double size, bool bold, const char *text)
{
	return veilCanvasMeasureText(c, family, size, bold, corbanI18nGetCurrent(text));
}

void veilDrawTextEllipsized(VeilCanvas *c, const char *family, double size, bool bold, VeilColor color, double x, double y, double maxWidth, const char *text)
{
	veilCanvasTextEllipsized(c, family, size, bold, color, x, y, maxWidth, corbanI18nGetCurrent(text));
}

void veilDrawTextEllipsizedPlain(VeilCanvas *c, const char *family, double size, bool bold, VeilColor color, double x, double y, double maxWidth, const char *text)
{
	veilCanvasTextEllipsized(c, family, size, bold, color, x, y, maxWidth, text);
}

double veilDrawMeasureTextPlain(VeilCanvas *c, const char *family, double size, bool bold, const char *text)
{
	return veilCanvasMeasureText(c, family, size, bold, text);
}

void veilDrawImageScaled(VeilCanvas *c, const VeilImage *img, double x, double y, double size)
{
	if (img == NULL || img->width <= 0 || img->height <= 0)
	{
		return;
	}

	double scale = size / (double)(img->width > img->height ? img->width : img->height);
	double drawW = (double)img->width * scale;
	double drawH = (double)img->height * scale;
	veilCanvasImage(c, img, x + (size - drawW) * 0.5, y + (size - drawH) * 0.5, drawW, drawH, 0.0, 1.0);
}

void veilDrawFallbackAppIcon(VeilCanvas *c, const VeilTokens *tokens, const char *label, double x, double y, double size)
{
	unsigned int hash = 2166136261u;
	if (label != NULL)
	{
		for (const unsigned char *p = (const unsigned char *)label; *p != '\0'; p++)
		{
			hash ^= *p;
			hash *= 16777619u;
		}
	}

	static const double palette[6][3] = {
		{ 0.16, 0.42, 0.72 },
		{ 0.12, 0.52, 0.46 },
		{ 0.68, 0.39, 0.15 },
		{ 0.30, 0.40, 0.50 },
		{ 0.66, 0.25, 0.26 },
		{ 0.22, 0.48, 0.33 }
	};

	const double *rgb = palette[hash % 6];
	double radius = size * 0.24;
	VeilColor topCol = { rgb[0] + 0.09, rgb[1] + 0.09, rgb[2] + 0.09, 1.0 };
	VeilColor botCol = { rgb[0] * 0.82, rgb[1] * 0.82, rgb[2] * 0.82, 1.0 };
	veilCanvasFillGradientRect(c, x, y, size, size, radius, topCol, botCol, false);
	veilCanvasStrokeRect(c, x + 0.5, y + 0.5, size - 1.0, size - 1.0, radius, 1.0, (VeilColor){ 1.0, 1.0, 1.0, 0.22 });

	char letter[8] = { 'A', '\0' };
	if (label != NULL && label[0] != '\0')
	{
		unsigned char first = (unsigned char)label[0];
		if (first < 0x80u)
		{
			letter[0] = (char)toupper(first);
			letter[1] = '\0';
		}
		else
		{
			int seqLen = 1;
			if ((first & 0xE0u) == 0xC0u)
			{
				seqLen = 2;
			}
			else if ((first & 0xF0u) == 0xE0u)
			{
				seqLen = 3;
			}
			else if ((first & 0xF8u) == 0xF0u)
			{
				seqLen = 4;
			}
			int avail = (int)strlen(label);
			if (seqLen > avail)
			{
				seqLen = 1;
			}
			if (seqLen == 1)
			{
				letter[0] = 'A';
				letter[1] = '\0';
			}
			else
			{
				memcpy(letter, label, (size_t)seqLen);
				letter[seqLen] = '\0';
			}
		}
	}

	double fontSz = size * 0.46;
	double tw = veilCanvasMeasureText(c, tokens->fontFamily, fontSz, true, letter);
	veilCanvasText(c, tokens->fontFamily, fontSz, true, (VeilColor){ 1.0, 1.0, 1.0, 0.96 }, x + (size - tw) * 0.5, y + size * 0.5 + fontSz * 0.35, letter);
}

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
)
{
	if (c == NULL || tokens == NULL || w <= 0.0 || h <= 0.0)
	{
		return;
	}

	if (border.a > 0.001)
	{
		veilCanvasFillStrokeRect(c, x, y, w, h, radius, fill, 1.0, border);
	}
	else
	{
		veilCanvasFillRect(c, x, y, w, h, radius, fill);
	}

	if (text == NULL || text[0] == '\0' || w <= 10.0)
	{
		return;
	}

	const char *family = fontFamily != NULL ? fontFamily : tokens->fontFamily;
	double tw = veilDrawMeasureText(c, family, fontSize, bold, text);
	double maxW = w - 10.0;
	double tx = x + (w - (tw < maxW ? tw : maxW)) * 0.5;
	if (tx < x + 5.0)
	{
		tx = x + 5.0;
	}

	double ty = y + h * 0.5 + fontSize * 0.35;
	veilDrawTextEllipsized(c, family, fontSize, bold, textCol, tx, ty, maxW, text);
}

void veilUiDrawTooltip(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double anchorX,
	double anchorW,
	double anchorTopY,
	double boundsW,
	const char *text
)
{
	if (c == NULL || tokens == NULL || text == NULL || text[0] == '\0')
	{
		return;
	}

	double tipTextW = veilDrawMeasureTextPlain(c, tokens->fontFamily, 12.0, false, text);
	double tipW = tipTextW + 20.0;
	double tipH = 26.0;
	double tipX = anchorX + (anchorW - tipW) * 0.5;
	double tipY = anchorTopY - tipH - 8.0;

	if (tipX < 8.0)
	{
		tipX = 8.0;
	}
	if (boundsW > 0.0 && tipX + tipW > boundsW - 8.0)
	{
		tipX = boundsW - tipW - 8.0;
	}
	if (tipY < 4.0)
	{
		tipY = 4.0;
	}

	veilDrawGlassPanel(c, tokens, tipX, tipY, tipW, tipH, 8.0, tokens->panelSurface);
	veilDrawTextPlain(c, tokens->fontFamily, 12.0, false, tokens->textPrimary, tipX + 10.0, tipY + 17.0, text);
}

void veilUiDrawScrollbar(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double x,
	double y,
	double trackH,
	int visibleCount,
	int totalCount,
	double scrollOffset
)
{
	if (c == NULL || tokens == NULL || totalCount <= visibleCount || visibleCount <= 0 || trackH <= 8.0)
	{
		return;
	}

	double thumbH = trackH * ((double)visibleCount / (double)totalCount);
	if (thumbH < 24.0)
	{
		thumbH = 24.0;
	}
	if (thumbH > trackH)
	{
		thumbH = trackH;
	}

	double maxScroll = (double)(totalCount - visibleCount);
	double frac = maxScroll > 0.0 ? (scrollOffset / maxScroll) : 0.0;
	if (frac < 0.0)
	{
		frac = 0.0;
	}
	if (frac > 1.0)
	{
		frac = 1.0;
	}

	double thumbY = y + (trackH - thumbH) * frac;
	veilCanvasFillRect(c, x, thumbY, 4.0, thumbH, 2.0, veilColorAlpha(tokens->accent, 0.55));
}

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
)
{
	if (c == NULL || tokens == NULL || w <= 0.0)
	{
		return;
	}

	if (label != NULL)
	{
		veilDrawText(c, tokens->fontFamily, 10.5, false, tokens->textSecondary, x, y + 9.0, label);
	}
	if (rightText != NULL)
	{
		double rw = veilDrawMeasureText(c, tokens->fontFamily, 10.5, false, rightText);
		veilDrawText(c, tokens->fontFamily, 10.5, false, tokens->textPrimary, x + w - rw, y + 9.0, rightText);
	}

	double trackY = y + 13.0;
	double trackH = 4.0;
	veilCanvasFillRect(c, x, trackY, w, trackH, 2.0, (VeilColor){ 1.0, 1.0, 1.0, 0.10 });

	double f = fraction;
	if (f < 0.0)
	{
		f = 0.0;
	}
	if (f > 1.0)
	{
		f = 1.0;
	}
	if (f > 0.01)
	{
		veilCanvasFillRect(c, x, trackY, w * f, trackH, 2.0, barColor);
	}
}

void veilUiDrawDivider(VeilCanvas *c, const VeilTokens *tokens, double x, double y, double w)
{
	if (c == NULL || tokens == NULL || w <= 0.0)
	{
		return;
	}

	veilCanvasLine(c, x, y, x + w, y, 1.0, veilColorAlpha(tokens->border, 0.75));
}
