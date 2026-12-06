#include "ui/veilUiControls.h"

#include <math.h>
#include <stddef.h>

double veilUiRubberBand(double v, double lo, double hi)
{
	if (v < lo)
	{
		return lo + (v - lo) * 0.18;
	}
	if (v > hi)
	{
		return hi + (v - hi) * 0.18;
	}
	return v;
}

void veilUiDrawButton(
	VeilCanvas *c,
	const VeilTokens *tokens,
	VeilRect rect,
	const char *label,
	VeilButtonVariant variant,
	bool hasIcon,
	VeilIconKind icon,
	bool hovered,
	bool disabled
)
{
	if (c == NULL || tokens == NULL || rect.w <= 0.0 || rect.h <= 0.0)
	{
		return;
	}

	VeilColor fill = tokens->controlSurface;
	VeilColor border = tokens->border;
	VeilColor fg = tokens->textPrimary;
	bool bold = true;

	if (variant == VEIL_BTN_PRIMARY)
	{
		fill = disabled ? tokens->controlSurface : (hovered ? veilColorLerp(tokens->accent, tokens->accentText, 0.12) : tokens->accent);
		border = disabled ? tokens->border : fill;
		fg = disabled ? tokens->textSecondary : tokens->accentText;
	}
	else if (variant == VEIL_BTN_DANGER)
	{
		fill = disabled ? tokens->controlSurface : (hovered ? veilColorLerp(tokens->danger, tokens->accentText, 0.10) : tokens->danger);
		border = disabled ? tokens->border : fill;
		fg = disabled ? tokens->textSecondary : tokens->accentText;
	}
	else if (variant == VEIL_BTN_SUBTLE)
	{
		fill = hovered && !disabled ? tokens->hoverSurface : tokens->panelSurface;
		border = veilColorAlpha(tokens->border, disabled ? 0.45 : 1.0);
		fg = disabled ? tokens->textSecondary : tokens->textPrimary;
		bold = false;
	}
	else
	{
		fill = disabled
			? veilColorAlpha(tokens->controlSurface, 0.55)
			: (hovered ? tokens->hoverSurface : tokens->controlSurface);
		border = veilColorAlpha(tokens->border, disabled ? 0.45 : 1.0);
		fg = disabled ? tokens->textSecondary : tokens->textPrimary;
	}

	veilCanvasFillRect(c, rect.x, rect.y, rect.w, rect.h, tokens->radiusSmall, fill);
	veilCanvasStrokeRect(c, rect.x + 0.5, rect.y + 0.5, rect.w - 1.0, rect.h - 1.0, tokens->radiusSmall, 1.0, border);

	const char *text = label != NULL ? label : "";
	double fontSize = rect.h <= 32.0 ? 12.0 : 12.5;
	double tw = veilDrawMeasureText(c, tokens->fontFamily, fontSize, bold, text);
	double iconSpan = hasIcon ? 20.0 : 0.0;
	double groupW = iconSpan + tw;
	double maxTextW = rect.w - (hasIcon ? 34.0 : 16.0);
	if (maxTextW < 8.0)
	{
		maxTextW = 8.0;
	}

	double startX = rect.x + (rect.w - groupW) * 0.5;
	if (startX < rect.x + 10.0)
	{
		startX = rect.x + 10.0;
	}

	double midY = rect.y + rect.h * 0.5;
	if (hasIcon)
	{
		veilDrawIcon(c, icon, startX + 7.0, midY, 13.5, fg);
	}

	if (text[0] != '\0')
	{
		double textX = hasIcon ? (startX + 20.0) : startX;
		veilDrawTextEllipsized(c, tokens->fontFamily, fontSize, bold, fg, textX, midY + 4.3, maxTextW, text);
	}
}

void veilUiDrawIconButton(
	VeilCanvas *c,
	const VeilTokens *tokens,
	VeilRect rect,
	VeilIconKind icon,
	double iconSize,
	bool hovered,
	bool active,
	bool circular
)
{
	if (c == NULL || tokens == NULL || rect.w <= 0.0 || rect.h <= 0.0)
	{
		return;
	}

	double radius = circular ? (fmin(rect.w, rect.h) * 0.5) : tokens->radiusSmall;
	if (hovered || active)
	{
		VeilColor bg = hovered
			? veilColorAlpha(tokens->accent, active ? 0.32 : 0.18)
			: veilColorAlpha(tokens->cardSurface, 0.85);
		veilCanvasFillRect(c, rect.x, rect.y, rect.w, rect.h, radius, bg);
	}

	VeilColor ic = (active || hovered) ? tokens->textPrimary : tokens->textSecondary;
	veilDrawIcon(c, icon, rect.x + rect.w * 0.5, rect.y + rect.h * 0.5, iconSize, ic);
}

void veilDrawToggleSwitchSpring(VeilCanvas *c, const VeilTokens *tokens, double x, double y, double w, double h, double progress, double velocity)
{
	double colorT = progress;
	if (colorT < 0.0)
	{
		colorT = 0.0;
	}
	if (colorT > 1.0)
	{
		colorT = 1.0;
	}

	double posT = progress;
	if (posT < -0.06)
	{
		posT = -0.06;
	}
	if (posT > 1.06)
	{
		posT = 1.06;
	}

	VeilColor trackFill = veilColorLerp(tokens->controlSurface, tokens->accent, colorT);
	VeilColor trackBorder = veilColorLerp(tokens->border, tokens->accent, colorT);
	veilCanvasFillStrokeRect(c, x, y, w, h, h * 0.5, trackFill, 1.0, trackBorder);

	double pad = 3.0;
	double knobD = h - pad * 2.0;
	double stretch = fabs(velocity) / 10.0;
	if (stretch > 1.0)
	{
		stretch = 1.0;
	}

	double extraW = stretch * 5.0;
	double knobW = knobD + extraW;
	double knobH = knobD - stretch * 0.8;
	double travel = w - pad * 2.0 - knobW;
	if (travel < 0.0)
	{
		travel = 0.0;
	}

	double knobX = x + pad + posT * travel;
	if (knobX < x + 1.5)
	{
		knobX = x + 1.5;
	}
	if (knobX + knobW > x + w - 1.5)
	{
		knobX = x + w - 1.5 - knobW;
	}

	double knobY = y + (h - knobH) * 0.5;
	VeilColor knobShadow = { 0.0, 0.0, 0.0, 0.16 };
	veilCanvasFillRect(c, knobX, knobY + 1.0, knobW, knobH, knobH * 0.5, knobShadow);
	veilCanvasFillStrokeRect(c, knobX, knobY, knobW, knobH, knobH * 0.5, (VeilColor){ 1.0, 1.0, 1.0, 0.98 }, 0.8, tokens->border);
}

void veilDrawToggleSwitch(VeilCanvas *c, const VeilTokens *tokens, double x, double y, double w, double h, bool active)
{
	veilDrawToggleSwitchSpring(c, tokens, x, y, w, h, active ? 1.0 : 0.0, 0.0);
}

void veilUiDrawToggleCard(
	VeilCanvas *c,
	const VeilTokens *tokens,
	VeilRect rect,
	const char *title,
	const char *subtitle,
	double progress,
	double velocity
)
{
	if (c == NULL || tokens == NULL || rect.w <= 0.0 || rect.h <= 0.0)
	{
		return;
	}

	veilCanvasFillStrokeRect(c, rect.x, rect.y, rect.w, rect.h, tokens->radiusMedium, tokens->cardSurface, 1.0, tokens->border);
	double titleY = rect.y + rect.h * 0.42;
	double subY = rect.y + rect.h * 0.74;
	if (title != NULL)
	{
		veilDrawTextEllipsized(c, tokens->fontFamily, 13.0, true, tokens->textPrimary, rect.x + 16.0, titleY, rect.w - 86.0, title);
	}
	if (subtitle != NULL)
	{
		veilDrawTextEllipsized(c, tokens->fontFamily, 11.5, false, tokens->textSecondary, rect.x + 16.0, subY, rect.w - 86.0, subtitle);
	}
	veilDrawToggleSwitchSpring(c, tokens, rect.x + rect.w - 60.0, rect.y + (rect.h - 24.0) * 0.5, 44.0, 24.0, progress, velocity);
}

void veilUiDrawTile(
	VeilCanvas *c,
	const VeilTokens *tokens,
	VeilRect rect,
	VeilIconKind icon,
	const char *title,
	const char *subtitle,
	bool active,
	bool hovered
)
{
	if (c == NULL || tokens == NULL || rect.w <= 0.0 || rect.h <= 0.0)
	{
		return;
	}

	VeilColor fill = active
		? (hovered ? veilColorLerp(tokens->accent, tokens->accentText, 0.08) : tokens->accent)
		: (hovered ? tokens->hoverSurface : tokens->cardSurface);
	veilCanvasFillStrokeRect(c, rect.x, rect.y, rect.w, rect.h, tokens->radiusMedium, fill, 1.0, tokens->border);

	VeilColor fg = active ? tokens->accentText : tokens->textPrimary;
	VeilColor sub = active ? tokens->accentText : tokens->textSecondary;
	veilDrawIcon(c, icon, rect.x + 22.0, rect.y + rect.h * 0.5, 16.0, fg);
	if (title != NULL)
	{
		veilDrawTextEllipsized(c, tokens->fontFamily, 12.5, true, fg, rect.x + 40.0, rect.y + rect.h * 0.5 - 1.0, rect.w - 48.0, title);
	}
	if (subtitle != NULL)
	{
		veilDrawTextEllipsized(c, tokens->fontFamily, 11.0, false, sub, rect.x + 40.0, rect.y + rect.h * 0.5 + 15.0, rect.w - 48.0, subtitle);
	}
}

void veilDrawSegmentedControlInteractive(
	VeilCanvas *c,
	const VeilTokens *t,
	double x,
	double y,
	double w,
	double h,
	const char **labels,
	int count,
	double animIndex,
	double velocity,
	bool disabled,
	bool insetSurface,
	double pressAmount
)
{
	if (c == NULL || t == NULL || labels == NULL || count <= 0 || w <= 0.0 || h <= 0.0)
	{
		return;
	}

	double press = pressAmount < 0.0 ? 0.0 : (pressAmount > 1.0 ? 1.0 : pressAmount);
	if (disabled)
	{
		press = 0.0;
	}

	VeilColor trackBg = insetSurface
		? veilColorAlpha(t->panelSurface, disabled ? 0.55 : 0.92)
		: t->cardSurface;
	VeilColor trackBorder = disabled ? veilColorAlpha(t->border, 0.45) : t->border;
	veilCanvasFillStrokeRect(c, x, y, w, h, t->radiusSmall + 2.0, trackBg, 1.0, trackBorder);

	double segW = (w - 6.0) / (double)count;
	double minPos = -0.04;
	double maxPos = (double)(count - 1) + 0.04;
	double pos = animIndex;
	if (pos < minPos)
	{
		pos = minPos;
	}
	if (pos > maxPos)
	{
		pos = maxPos;
	}

	double speedNorm = fabs(velocity) / 14.0;
	if (speedNorm > 1.0)
	{
		speedNorm = 1.0;
	}

	double expandX = press * 5.0;
	double liftY = press * 3.5;
	double stretchX = speedNorm * 4.5 + expandX;
	double squishY = speedNorm * 1.4;
	double pillW = segW + stretchX;
	double pillH = h - 6.0 - squishY * 2.0 + liftY * 2.0;
	double pillX = x + 3.0 + pos * segW - stretchX * 0.5;
	if (pillX < x + 1.0 - expandX * 0.5)
	{
		pillX = x + 1.0 - expandX * 0.5;
	}
	if (pillX + pillW > x + w - 1.0 + expandX * 0.5)
	{
		pillX = x + w - 1.0 + expandX * 0.5 - pillW;
	}
	double pillY = y + 3.0 + squishY - liftY;

	if (press > 0.01)
	{
		VeilColor shCol = veilColorAlpha(t->shadow, 0.30 * press);
		veilCanvasFillRect(c, pillX + 1.0, pillY + 3.0 * press, pillW, pillH + 1.0 * press, t->radiusSmall + press * 1.5, shCol);
	}

	VeilColor pillFill = disabled ? veilColorAlpha(t->controlSurface, 0.7) : t->accent;
	if (press > 0.01)
	{
		pillFill = veilColorLerp(pillFill, t->accentText, 0.14 * press);
		VeilColor rim = veilColorAlpha(t->accentText, 0.45 * press);
		veilCanvasFillStrokeRect(c, pillX, pillY, pillW, pillH, t->radiusSmall + press * 1.5, pillFill, 1.2, rim);
	}
	else
	{
		veilCanvasFillRect(c, pillX, pillY, pillW, pillH, t->radiusSmall, pillFill);
	}

	double baseFontSize = insetSurface
		? (segW < 76.0 ? 10.5 : 12.0)
		: (segW < 92.0 ? 11.0 : 12.5);

	for (int i = 0; i < count; i++)
	{
		if (labels[i] == NULL)
		{
			continue;
		}
		double sx = x + 3.0 + (double)i * segW;
		double dist = fabs((double)i - animIndex);
		double focus = 1.0 - dist;
		if (focus < 0.0)
		{
			focus = 0.0;
		}
		if (focus > 1.0)
		{
			focus = 1.0;
		}

		bool bold = focus > 0.5;
		double fontSize = baseFontSize + focus * press * 1.4;
		VeilColor baseFg = disabled ? t->textSecondary : t->textPrimary;
		VeilColor activeFg = disabled ? t->textSecondary : t->accentText;
		VeilColor fg = veilColorLerp(baseFg, activeFg, focus);

		double tw = veilDrawMeasureText(c, t->fontFamily, fontSize, bold, labels[i]);
		double drawX = sx + (segW - tw) * 0.5;
		if (drawX < sx + 4.0)
		{
			drawX = sx + 4.0;
		}

		veilDrawTextEllipsized(c, t->fontFamily, fontSize, bold, fg, drawX, y + h * 0.5 + 4.0, segW - 8.0, labels[i]);
	}
}

void veilDrawSegmentedControl(
	VeilCanvas *c,
	const VeilTokens *t,
	double x,
	double y,
	double w,
	double h,
	const char **labels,
	int count,
	double animIndex,
	double velocity,
	bool disabled,
	bool insetSurface
)
{
	veilDrawSegmentedControlInteractive(c, t, x, y, w, h, labels, count, animIndex, velocity, disabled, insetSurface, 0.0);
}

int veilUiSegmentedIndexFromX(double x, double w, int count, double mx)
{
	if (count <= 0 || w <= 6.0)
	{
		return 0;
	}

	double segW = (w - 6.0) / (double)count;
	int idx = (int)((mx - (x + 3.0)) / segW);
	if (idx < 0)
	{
		return 0;
	}
	if (idx >= count)
	{
		return count - 1;
	}
	return idx;
}

void veilDrawSlider(VeilCanvas *c, const VeilTokens *tokens, double x, double y, double w, double h, double fraction)
{
	double f = fraction;
	if (f < 0.0)
	{
		f = 0.0;
	}
	if (f > 1.0)
	{
		f = 1.0;
	}

	double trackH = 6.0;
	double trackY = y + (h - trackH) * 0.5;
	veilCanvasFillRect(c, x, trackY, w, trackH, trackH * 0.5, tokens->controlSurface);

	double fillW = w * f;
	if (fillW > 2.0)
	{
		veilCanvasFillRect(c, x, trackY, fillW, trackH, trackH * 0.5, tokens->accent);
	}

	double knobX = x + fillW;
	veilCanvasFillCircle(c, knobX, y + h * 0.5, 7.5, (VeilColor){ 1.0, 1.0, 1.0, 0.98 });
	veilCanvasStrokeCircle(c, knobX, y + h * 0.5, 7.5, 1.2, tokens->border);
}

double veilUiSliderFractionFromX(double x, double w, double mx)
{
	if (w <= 1.0)
	{
		return 0.0;
	}

	double f = (mx - x) / w;
	if (f < 0.0)
	{
		return 0.0;
	}
	if (f > 1.0)
	{
		return 1.0;
	}
	return f;
}

void veilUiDrawStepper(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double x,
	double y,
	double w,
	double h,
	const char *valueText,
	bool disabled
)
{
	if (c == NULL || tokens == NULL || w <= 0.0 || h <= 0.0)
	{
		return;
	}

	double btnW = 28.0;
	veilCanvasFillStrokeRect(
		c,
		x,
		y,
		w,
		h,
		tokens->radiusSmall,
		veilColorAlpha(tokens->panelSurface, disabled ? 0.55 : 0.92),
		1.0,
		veilColorAlpha(tokens->border, disabled ? 0.45 : 1.0)
	);

	VeilColor arrowCol = veilColorAlpha(disabled ? tokens->textSecondary : tokens->textPrimary, disabled ? 0.45 : 0.9);
	double midY = y + h * 0.5;

	double lx = x + btnW * 0.5;
	veilCanvasLine(c, lx + 2.5, midY - 4.0, lx - 2.5, midY, 1.6, arrowCol);
	veilCanvasLine(c, lx - 2.5, midY, lx + 2.5, midY + 4.0, 1.6, arrowCol);

	double rx = x + w - btnW * 0.5;
	veilCanvasLine(c, rx - 2.5, midY - 4.0, rx + 2.5, midY, 1.6, arrowCol);
	veilCanvasLine(c, rx + 2.5, midY, rx - 2.5, midY + 4.0, 1.6, arrowCol);

	VeilColor divCol = veilColorAlpha(tokens->border, disabled ? 0.35 : 0.7);
	veilCanvasLine(c, x + btnW, y + 6.0, x + btnW, y + h - 6.0, 1.0, divCol);
	veilCanvasLine(c, x + w - btnW, y + 6.0, x + w - btnW, y + h - 6.0, 1.0, divCol);

	if (valueText != NULL)
	{
		double maxTextW = w - btnW * 2.0 - 10.0;
		double tw = veilDrawMeasureText(c, tokens->fontFamily, 12.0, true, valueText);
		double tx = x + btnW + (maxTextW - tw) * 0.5 + 5.0;
		if (tx < x + btnW + 5.0)
		{
			tx = x + btnW + 5.0;
		}

		VeilColor valCol = disabled ? tokens->textSecondary : tokens->textPrimary;
		veilDrawTextEllipsized(c, tokens->fontFamily, 12.0, true, valCol, tx, midY + 4.2, maxTextW, valueText);
	}
}

int veilUiStepperHitTest(double x, double y, double w, double h, double mx, double my)
{
	if (w <= 0.0 || h <= 0.0 || mx < x || mx > x + w || my < y || my > y + h)
	{
		return 0;
	}

	double btnW = 28.0;
	if (btnW * 2.0 > w)
	{
		btnW = w * 0.5;
	}
	if (mx <= x + btnW)
	{
		return -1;
	}
	if (mx >= x + w - btnW)
	{
		return 1;
	}
	return 0;
}
