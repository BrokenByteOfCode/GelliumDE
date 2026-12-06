#include "ui/veilUiControls.h"

#include <stddef.h>

void veilDrawDropdownButton(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double x,
	double y,
	double w,
	double h,
	const char *selectedLabel,
	bool isOpen,
	bool isHovered,
	bool isDisabled
)
{
	if (c == NULL || tokens == NULL || w <= 0.0 || h <= 0.0)
	{
		return;
	}

	VeilColor fill = isDisabled
		? veilColorAlpha(tokens->controlSurface, 0.55)
		: (isOpen ? tokens->hoverSurface : (isHovered ? tokens->hoverSurface : tokens->controlSurface));
	VeilColor border = isOpen ? tokens->accent : tokens->border;
	double borderW = isOpen ? 1.5 : 1.0;

	veilCanvasFillRect(c, x, y, w, h, tokens->radiusSmall, fill);
	veilCanvasStrokeRect(c, x + 0.5, y + 0.5, w - 1.0, h - 1.0, tokens->radiusSmall, borderW, border);

	VeilColor textCol = isDisabled ? tokens->textSecondary : tokens->textPrimary;
	const char *label = selectedLabel != NULL ? selectedLabel : "";
	double textMaxW = w - 36.0;
	if (textMaxW > 12.0)
	{
		veilDrawTextEllipsized(c, tokens->fontFamily, 12.5, false, textCol, x + 12.0, y + h * 0.5 + 4.5, textMaxW, label);
	}

	VeilColor chevCol = isOpen ? tokens->accent : tokens->textSecondary;
	veilDrawIcon(c, isOpen ? VEIL_ICON_CHEVRON_UP : VEIL_ICON_CHEVRON_DOWN, x + w - 16.0, y + h * 0.5, 11.0, chevCol);
}

void veilDropdownComputeMenuRect(
	double triggerX,
	double triggerY,
	double triggerW,
	double triggerH,
	double itemH,
	int count,
	double boundsBottom,
	double *menuXOut,
	double *menuYOut,
	double *menuWOut,
	double *menuHOut
)
{
	double pad = 5.0;
	double ih = itemH > 20.0 ? itemH : 32.0;
	int n = count > 0 ? count : 1;
	double mh = pad * 2.0 + (double)n * ih;
	double gap = 4.0;
	double my = triggerY + triggerH + gap;

	if (boundsBottom > 0.0 && my + mh > boundsBottom - 8.0)
	{
		double aboveY = triggerY - gap - mh;
		if (aboveY >= 8.0)
		{
			my = aboveY;
		}
		else
		{
			my = boundsBottom - 8.0 - mh;
			if (my < 8.0)
			{
				my = 8.0;
			}
		}
	}

	if (menuXOut != NULL)
	{
		*menuXOut = triggerX;
	}
	if (menuYOut != NULL)
	{
		*menuYOut = my;
	}
	if (menuWOut != NULL)
	{
		*menuWOut = triggerW;
	}
	if (menuHOut != NULL)
	{
		*menuHOut = mh;
	}
}

void veilDrawDropdownMenu(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double menuX,
	double menuY,
	double menuW,
	double itemH,
	const char **labels,
	int count,
	int selectedIndex,
	int hoveredIndex,
	double openProgress
)
{
	if (c == NULL || tokens == NULL || labels == NULL || count <= 0 || openProgress <= 0.01)
	{
		return;
	}

	double p = openProgress;
	if (p > 1.0)
	{
		p = 1.0;
	}

	double pad = 5.0;
	double ih = itemH > 20.0 ? itemH : 32.0;
	double fullH = pad * 2.0 + (double)count * ih;
	double drawH = fullH * (0.85 + 0.15 * p);

	VeilColor shadowCol = { 0.0, 0.0, 0.0, 0.28 * p };
	veilCanvasFillRect(c, menuX - 1.0, menuY + 3.0, menuW + 2.0, drawH + 2.0, tokens->radiusMedium + 1.0, shadowCol);

	VeilColor bg = tokens->panelSurface;
	bg.a = p;
	veilCanvasFillRect(c, menuX, menuY, menuW, drawH, tokens->radiusMedium, bg);
	veilCanvasStrokeRect(c, menuX + 0.5, menuY + 0.5, menuW - 1.0, drawH - 1.0, tokens->radiusMedium, 1.0, veilColorAlpha(tokens->border, p));

	if (p < 0.35)
	{
		return;
	}

	double contentAlpha = (p - 0.35) / 0.65;
	if (contentAlpha > 1.0)
	{
		contentAlpha = 1.0;
	}

	for (int i = 0; i < count; i++)
	{
		double iy = menuY + pad + (double)i * ih;
		if (iy + ih > menuY + drawH - 2.0)
		{
			break;
		}

		bool isSel = (i == selectedIndex);
		bool isHov = (i == hoveredIndex);

		if (isSel)
		{
			VeilColor selBg = veilColorAlpha(tokens->accent, (isHov ? 0.28 : 0.20) * contentAlpha);
			veilCanvasFillRect(c, menuX + pad, iy + 1.0, menuW - pad * 2.0, ih - 2.0, tokens->radiusSmall, selBg);
		}
		else if (isHov)
		{
			veilCanvasFillRect(c, menuX + pad, iy + 1.0, menuW - pad * 2.0, ih - 2.0, tokens->radiusSmall, veilColorAlpha(tokens->hoverSurface, contentAlpha));
		}

		VeilColor fg = isSel ? veilColorAlpha(tokens->accent, contentAlpha) : veilColorAlpha(tokens->textPrimary, contentAlpha);
		double textMaxW = menuW - pad * 2.0 - (isSel ? 34.0 : 18.0);
		if (textMaxW > 12.0 && labels[i] != NULL)
		{
			veilDrawTextEllipsized(c, tokens->fontFamily, 12.5, isSel, fg, menuX + pad + 10.0, iy + ih * 0.5 + 4.5, textMaxW, labels[i]);
		}

		if (isSel)
		{
			veilDrawIcon(c, VEIL_ICON_CHECK, menuX + menuW - pad - 14.0, iy + ih * 0.5, 11.0, fg);
		}
	}
}

int veilDropdownHitTestItem(
	double menuX,
	double menuY,
	double menuW,
	double itemH,
	int count,
	double mx,
	double my
)
{
	if (count <= 0)
	{
		return -1;
	}

	double pad = 5.0;
	double ih = itemH > 20.0 ? itemH : 32.0;
	if (mx < menuX || mx > menuX + menuW)
	{
		return -1;
	}

	double relY = my - (menuY + pad);
	if (relY < 0.0)
	{
		return -1;
	}

	int idx = (int)(relY / ih);
	if (idx < 0 || idx >= count)
	{
		return -1;
	}

	return idx;
}
