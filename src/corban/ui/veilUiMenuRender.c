#include "ui/veilUiMenu.h"

#include <stddef.h>

#define MENU_PAD 6.0
#define MENU_ROW_H 32.0
#define MENU_SEP_H 9.0

static bool menuHasIconColumn(const VeilUiMenu *menu)
{
	for (int i = 0; i < menu->itemCount; i++)
	{
		if (!menu->items[i].separator && (menu->items[i].hasIcon || menu->items[i].checked))
		{
			return true;
		}
	}
	return false;
}

static double menuRowHeight(const VeilUiMenuItem *item)
{
	return item->separator ? MENU_SEP_H : MENU_ROW_H;
}

void veilUiMenuRender(VeilCanvas *c, const VeilTokens *tokens, const VeilUiMenu *menu)
{
	if (c == NULL || tokens == NULL || menu == NULL)
	{
		return;
	}
	double p = veilClamp(menu->openAnim.value, 0.0, 1.0);
	if (p <= 0.01 || menu->itemCount <= 0 || menu->w <= 0.0 || menu->h <= 0.0)
	{
		return;
	}

	double offY = (1.0 - p) * 6.0;
	double drawH = menu->h * (0.90 + 0.10 * p);
	double mx = menu->x;
	double my = menu->y + offY;

	VeilColor shadowCol = { 0.0, 0.0, 0.0, 0.28 * p };
	veilCanvasFillRect(c, mx - 1.0, my + 3.0, menu->w + 2.0, drawH + 2.0, tokens->radiusMedium + 1.0, shadowCol);

	VeilColor bg = veilColorAlpha(tokens->panelSurface, p);
	veilCanvasFillRect(c, mx, my, menu->w, drawH, tokens->radiusMedium, bg);
	veilCanvasStrokeRect(c, mx + 0.5, my + 0.5, menu->w - 1.0, drawH - 1.0, tokens->radiusMedium, 1.0, veilColorAlpha(tokens->border, p));

	if (p < 0.35)
	{
		return;
	}
	double contentAlpha = veilClamp((p - 0.35) / 0.65, 0.0, 1.0);
	bool hasIconCol = menuHasIconColumn(menu);
	double labelOffset = hasIconCol ? 32.0 : 12.0;
	double cy = my + MENU_PAD;

	veilCanvasPushClip(c, mx + 1.0, my + 1.0, menu->w - 2.0, drawH - 2.0);
	for (int i = 0; i < menu->itemCount; i++)
	{
		const VeilUiMenuItem *item = &menu->items[i];
		double rh = menuRowHeight(item);
		if (cy + rh > my + drawH + 1.0)
		{
			break;
		}
		if (item->separator)
		{
			veilCanvasLine(c, mx + 10.0, cy + rh * 0.5, mx + menu->w - 10.0, cy + rh * 0.5, 1.0, veilColorAlpha(tokens->border, 0.75 * contentAlpha));
			cy += rh;
			continue;
		}

		bool hov = (i == menu->hoveredIndex) && item->enabled;
		if (hov)
		{
			VeilColor rowBg = (item->style == VEIL_MENU_STYLE_DANGER) ? tokens->danger : tokens->accent;
			veilCanvasFillRect(c, mx + MENU_PAD, cy + 1.0, menu->w - MENU_PAD * 2.0, rh - 2.0, tokens->radiusSmall, veilColorAlpha(rowBg, contentAlpha));
		}

		VeilColor fg = tokens->textPrimary;
		if (!item->enabled)
		{
			fg = veilColorAlpha(tokens->textSecondary, 0.52);
		}
		else if (hov)
		{
			fg = tokens->accentText;
		}
		else if (item->style == VEIL_MENU_STYLE_DANGER)
		{
			fg = tokens->danger;
		}
		else if (item->style == VEIL_MENU_STYLE_ACCENT)
		{
			fg = tokens->accent;
		}
		fg = veilColorAlpha(fg, contentAlpha);

		if (hasIconCol)
		{
			double ix = mx + MENU_PAD + 14.0;
			double iy = cy + rh * 0.5;
			if (item->checked)
			{
				veilDrawIcon(c, VEIL_ICON_CHECK, ix, iy, 12.0, hov ? fg : veilColorAlpha(tokens->accent, contentAlpha));
			}
			else if (item->hasIcon)
			{
				veilDrawIcon(c, item->icon, ix, iy, 13.0, fg);
			}
		}

		double rightLimit = mx + menu->w - MENU_PAD - 10.0;
		if (item->shortcut[0] != '\0')
		{
			double sw = veilDrawMeasureTextPlain(c, tokens->monoFamily, 10.5, false, item->shortcut);
			VeilColor scCol = hov
				? veilColorAlpha(tokens->accentText, 0.85 * contentAlpha)
				: veilColorAlpha(tokens->textSecondary, (item->enabled ? 0.85 : 0.45) * contentAlpha);
			veilDrawTextPlain(c, tokens->monoFamily, 10.5, false, scCol, rightLimit - sw, cy + rh * 0.5 + 3.8, item->shortcut);
			rightLimit -= sw + 14.0;
		}

		double lx = mx + MENU_PAD + labelOffset;
		double maxLabelW = rightLimit - lx;
		if (maxLabelW > 10.0)
		{
			veilDrawTextEllipsized(c, tokens->fontFamily, 12.5, hov, fg, lx, cy + rh * 0.5 + 4.3, maxLabelW, item->label);
		}

		cy += rh;
	}
	veilCanvasPopClip(c);
}
