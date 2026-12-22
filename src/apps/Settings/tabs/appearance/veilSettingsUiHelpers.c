#include "veilSettingsUiHelpers.h"

void veilSettingsDrawPageHeader(
	VeilCanvas *c,
	const VeilTokens *t,
	double cx,
	double cw,
	const char *title,
	const char *subtitle,
	const char *resetLabel,
	bool resetHovered,
	VeilRect *resetRectOut
)
{
	double titleMaxW = cw;
	if (resetLabel != NULL && resetLabel[0] != '\0')
	{
		double btnW = veilDrawMeasureText(c, t->fontFamily, 11.5, true, resetLabel) + 28.0;
		if (btnW < 104.0)
		{
			btnW = 104.0;
		}
		if (btnW > 168.0)
		{
			btnW = 168.0;
		}
		VeilRect br = { cx + cw - btnW, 24.0, btnW, 32.0 };
		if (resetRectOut != NULL)
		{
			*resetRectOut = br;
		}
		veilUiDrawButton(c, t, br, resetLabel, VEIL_BTN_SUBTLE, true, VEIL_ICON_REFRESH, resetHovered, false);
		titleMaxW = cw - btnW - 12.0;
	}
	else if (resetRectOut != NULL)
	{
		*resetRectOut = (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };
	}

	veilDrawTextEllipsized(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 45.0, titleMaxW, title);
	if (subtitle != NULL && subtitle[0] != '\0')
	{
		veilDrawTextEllipsized(c, t->fontFamily, 12.5, false, t->textSecondary, cx, 67.0, cw, subtitle);
	}
}

void veilSettingsDrawSectionCard(
	VeilCanvas *c,
	const VeilTokens *t,
	double x,
	double y,
	double w,
	double h,
	const char *sectionTitle
)
{
	double rad = t->radiusMedium > 0.0 ? t->radiusMedium : 0.0;
	veilCanvasFillStrokeRect(c, x, y, w, h, rad, t->cardSurface, 1.0, t->border);
	if (sectionTitle != NULL && sectionTitle[0] != '\0')
	{
		veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, x + 16.0, y + 25.0, sectionTitle);
		veilUiDrawDivider(c, t, x + 16.0, y + 36.0, w - 32.0);
	}
}

void veilSettingsDrawToggleRow(
	VeilCanvas *c,
	const VeilTokens *t,
	double x,
	double y,
	double w,
	double h,
	const char *title,
	const char *subtitle,
	double progress,
	double velocity,
	bool hovered,
	bool dividerBelow
)
{
	if (hovered)
	{
		veilCanvasFillRect(c, x + 6.0, y + 2.0, w - 12.0, h - 4.0, t->radiusSmall, t->hoverSurface);
	}

	double textX = x + 16.0;
	double textMaxW = w - 88.0;
	if (subtitle != NULL && subtitle[0] != '\0')
	{
		veilDrawTextEllipsized(c, t->fontFamily, 12.5, true, t->textPrimary, textX, y + h * 0.5 - 4.0, textMaxW, title);
		veilDrawTextEllipsized(c, t->fontFamily, 11.2, false, t->textSecondary, textX, y + h * 0.5 + 13.0, textMaxW, subtitle);
	}
	else
	{
		veilDrawTextEllipsized(c, t->fontFamily, 12.5, true, t->textPrimary, textX, y + h * 0.5 + 4.5, textMaxW, title);
	}

	veilDrawToggleSwitchSpring(c, t, x + w - 60.0, y + (h - 24.0) * 0.5, 44.0, 24.0, progress, velocity);

	if (dividerBelow)
	{
		veilUiDrawDivider(c, t, x + 16.0, y + h, w - 32.0);
	}
}

void veilSettingsDrawSliderRow(
	VeilCanvas *c,
	const VeilTokens *t,
	double x,
	double y,
	double w,
	const char *title,
	const char *valueText,
	double fraction,
	bool disabled
)
{
	VeilColor lblCol = disabled ? t->textSecondary : t->textPrimary;
	double ix = x + 16.0;
	double iw = w - 32.0;
	veilDrawText(c, t->fontFamily, 12.5, true, lblCol, ix, y + 14.0, title);
	if (valueText != NULL && valueText[0] != '\0')
	{
		double vw = veilDrawMeasureText(c, t->fontFamily, 12.0, false, valueText);
		veilDrawText(c, t->fontFamily, 12.0, false, t->textSecondary, ix + iw - vw, y + 14.0, valueText);
	}
	veilDrawSlider(c, t, ix, y + 22.0, iw, 24.0, disabled ? 0.0 : fraction);
}
