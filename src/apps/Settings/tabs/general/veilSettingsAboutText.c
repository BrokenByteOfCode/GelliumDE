#include "veilSettingsAbout.h"
#include "veilAboutInfo.h"
#include "ui/veilUi.h"

#include <stdio.h>
#include <string.h>

typedef struct
{
	VeilCanvas *c;
	const char *family;
	double size;
	bool bold;
	VeilColor color;
	double x;
	double firstBaseline;
	double lineHeight;
	int firstVisible;
	int visibleCount;
	bool draw;
	int lineIndex;
} AboutTextLayout;

static void aboutEmitLine(AboutTextLayout *layout, const char *line)
{
	if (layout->draw && line != NULL &&
		layout->lineIndex >= layout->firstVisible &&
		layout->lineIndex < layout->firstVisible + layout->visibleCount)
	{
		double y = layout->firstBaseline + (double)(layout->lineIndex - layout->firstVisible) * layout->lineHeight;
		veilDrawText(layout->c, layout->family, layout->size, layout->bold, layout->color, layout->x, y, line);
	}
	layout->lineIndex++;
}

int veilSettingsAboutLayoutText(
	VeilCanvas *c,
	const char *family,
	double size,
	bool bold,
	const char *text,
	double maxWidth,
	double x,
	double firstBaseline,
	double lineHeight,
	VeilColor color,
	int firstVisible,
	int visibleCount,
	bool draw
)
{
	AboutTextLayout layout = {
		c,
		family,
		size,
		bold,
		color,
		x,
		firstBaseline,
		lineHeight,
		firstVisible,
		visibleCount,
		draw,
		0
	};

	char line[2048];
	char word[512];
	int lineLen = 0;
	bool hasText = false;
	double lineWidth = 0.0;
	double spaceWidth = veilDrawMeasureText(c, family, size, bold, " ");
	const char *p = text;

	line[0] = '\0';
	while (*p != '\0')
	{
		int newlines = 0;
		while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
		{
			if (*p == '\n')
			{
				newlines++;
			}
			p++;
		}
		if (*p == '\0')
		{
			break;
		}

		const char *wordStart = p;
		while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n')
		{
			p++;
		}
		int wordLen = (int)(p - wordStart);
		int copyLen = wordLen < (int)sizeof(word) - 1 ? wordLen : (int)sizeof(word) - 1;
		memcpy(word, wordStart, (size_t)copyLen);
		word[copyLen] = '\0';
		double wordWidth = veilDrawMeasureText(c, family, size, bold, word);

		if (hasText && newlines >= 2)
		{
			aboutEmitLine(&layout, line);
			aboutEmitLine(&layout, NULL);
			hasText = false;
			lineLen = 0;
			line[0] = '\0';
			lineWidth = 0.0;
		}

		if (hasText && lineWidth + spaceWidth + wordWidth > maxWidth)
		{
			aboutEmitLine(&layout, line);
			hasText = false;
			lineLen = 0;
			line[0] = '\0';
			lineWidth = 0.0;
		}

		if (hasText)
		{
			if (lineLen + 1 + copyLen < (int)sizeof(line))
			{
				line[lineLen++] = ' ';
				memcpy(line + lineLen, word, (size_t)copyLen);
				lineLen += copyLen;
				line[lineLen] = '\0';
			}
			lineWidth += spaceWidth + wordWidth;
		}
		else
		{
			memcpy(line, word, (size_t)copyLen);
			lineLen = copyLen;
			line[lineLen] = '\0';
			lineWidth = wordWidth;
			hasText = true;
		}
	}

	if (hasText)
	{
		aboutEmitLine(&layout, line);
	}

	return layout.lineIndex;
}

void veilSettingsAboutDrawInfoRow(VeilCanvas *c, const VeilTokens *t, double x, double y, double w, const char *label, const char *value)
{
	veilDrawText(c, t->fontFamily, 11.5, false, t->textSecondary, x, y, label);
	double valueW = veilDrawMeasureText(c, t->monoFamily, 11.5, false, value);
	double valueX = x + w - valueW;
	double minX = x + 136.0;
	if (valueX < minX)
	{
		valueX = minX;
	}
	veilDrawTextEllipsizedPlain(c, t->monoFamily, 11.5, false, t->textPrimary, valueX, y, x + w - valueX, value);
}

void veilSettingsAboutDrawProduct(VeilCanvas *c, const VeilTokens *t, double cx, double y)
{
	veilDrawIcon(c, VEIL_ICON_LOGO, cx + 18.0, y + 24.0, 32.0, t->accent);
	veilDrawText(c, t->fontFamily, 24.0, true, t->textPrimary, cx + 48.0, y + 32.0, kAboutLicenses[0].name);

	char version[64];
	snprintf(version, sizeof(version), corbanI18nGetCurrent("Version %s"), kAboutVersion);
	veilDrawText(c, t->fontFamily, 12.5, false, t->textSecondary, cx + 48.0, y + 54.0, version);

	const char *projectLicense = kAboutLicenses[0].spdx;
	double versionW = veilDrawMeasureText(c, t->fontFamily, 12.5, false, version);
	double badgeW = veilDrawMeasureText(c, t->monoFamily, 10.5, true, projectLicense) + 18.0;
	veilUiDrawBadge(
		c,
		t,
		cx + 48.0 + versionW + 10.0,
		y + 40.0,
		badgeW,
		20.0,
		6.0,
		t->controlSurface,
		(VeilColor){ 0.0, 0.0, 0.0, 0.0 },
		t->textSecondary,
		t->monoFamily,
		10.5,
		true,
		projectLicense
	);
}

void veilSettingsAboutDrawBuildCard(VeilCanvas *c, const VeilTokens *t, double cx, double cw, double y, double cardH)
{
	veilCanvasFillStrokeRect(c, cx, y, cw, cardH, t->radiusMedium, t->cardSurface, 1.0, t->border);
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx + 16.0, y + 26.0, "Build Information");

	double rowY = y + 48.0;
	double rowW = cw - 32.0;
	veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Build type", kAboutBuildType);
	rowY += 24.0;
	veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Compiler", kAboutCompiler);
	rowY += 24.0;
	veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Built", kAboutBuildDate);
	if (kAboutCommit[0] != '\0')
	{
		rowY += 24.0;
		veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Commit", kAboutCommit);
	}
}
