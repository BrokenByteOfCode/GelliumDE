#include "ui/veilUiRibbon.h"
#include "ui/corbanI18n.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t ribbonUtf8Len(const char *s)
{
	if (s == NULL)
	{
		return 0;
	}
	size_t n = 0;
	for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; p++)
	{
		if ((*p & 0xC0u) != 0x80u)
		{
			n++;
		}
	}
	return n;
}

typedef struct
{
	VeilRect quickRects[VEIL_RIBBON_MAX_QUICK];
	VeilRect tabRects[VEIL_RIBBON_MAX_TABS];
	VeilRect collapseRect;
	VeilRect titleRect;
} StripLayout;

typedef struct
{
	VeilRect itemRects[VEIL_RIBBON_MAX_ITEMS];
	bool compactItems;
} BandLayout;

static StripLayout computeStripLayout(
	const VeilUiRibbon *ribbon,
	double stripW,
	double stripH,
	double rightReserveW
)
{
	StripLayout lay;
	memset(&lay, 0, sizeof(lay));

	double btnY = (stripH - 26.0) * 0.5;
	if (btnY < 2.0) { btnY = 2.0; }

	double x = 8.0;
	for (int i = 0; i < ribbon->quickCount && i < VEIL_RIBBON_MAX_QUICK; i++)
	{
		lay.quickRects[i] = (VeilRect){ x, btnY, 26.0, 26.0 };
		x += 28.0;
	}
	if (ribbon->quickCount > 0)
	{
		x += 8.0;
	}

	double rightEdge = stripW - rightReserveW;
	if (rightEdge < x + 36.0)
	{
		rightEdge = x + 36.0;
	}
	lay.collapseRect = (VeilRect){ rightEdge - 30.0, btnY, 26.0, 26.0 };
	rightEdge = lay.collapseRect.x - 6.0;

	for (int i = 0; i < ribbon->tabCount && i < VEIL_RIBBON_MAX_TABS; i++)
	{
		const char *lbl = corbanI18nGetCurrent(ribbon->tabs[i].label);
		double tw = (double)ribbonUtf8Len(lbl) * 9.5 + 30.0;
		if (tw < 68.0) { tw = 68.0; }
		if (tw > 132.0) { tw = 132.0; }
		if (x + tw > rightEdge)
		{
			break;
		}
		lay.tabRects[i] = (VeilRect){ x, 5.0, tw, stripH - 5.0 };
		x += tw + 4.0;
	}

	lay.titleRect = (VeilRect){ x + 8.0, 0.0, rightEdge - (x + 8.0), stripH };
	return lay;
}

static BandLayout computeBandLayout(const VeilUiRibbon *ribbon, double winW, double bandY)
{
	BandLayout lay;
	memset(&lay, 0, sizeof(lay));

	if (ribbon->collapsed || ribbon->activeTab < 0 || ribbon->activeTab >= ribbon->tabCount)
	{
		return lay;
	}

	const VeilUiRibbonTab *tab = &ribbon->tabs[ribbon->activeTab];
	int count = tab->itemCount < VEIL_RIBBON_MAX_ITEMS ? tab->itemCount : VEIL_RIBBON_MAX_ITEMS;
	int sepCount = 0;
	for (int i = 1; i < count; i++)
	{
		if (tab->items[i].startGroup)
		{
			sepCount++;
		}
	}

	double avail = winW - 20.0 - (double)sepCount * 11.0;
	double itemW[VEIL_RIBBON_MAX_ITEMS];
	double sumW = 0.0;
	for (int i = 0; i < count; i++)
	{
		const char *lbl = corbanI18nGetCurrent(tab->items[i].label);
		double w = (double)ribbonUtf8Len(lbl) * 6.4 + 16.0;
		if (w < 62.0) { w = 62.0; }
		if (w > 108.0) { w = 108.0; }
		itemW[i] = w;
		sumW += w;
	}

	double totalW = sumW + (count > 1 ? (double)(count - 1) * 3.0 : 0.0);
	double minW = 108.0;
	if (count > 0 && totalW > avail && avail > 0.0)
	{
		double scale = (avail - (count > 1 ? (double)(count - 1) * 3.0 : 0.0)) / (sumW > 1.0 ? sumW : 1.0);
		for (int i = 0; i < count; i++)
		{
			itemW[i] *= scale;
			if (itemW[i] < 36.0) { itemW[i] = 36.0; }
			if (itemW[i] < minW) { minW = itemW[i]; }
		}
	}
	else if (count > 0)
	{
		for (int i = 0; i < count; i++)
		{
			if (itemW[i] < minW) { minW = itemW[i]; }
		}
	}
	lay.compactItems = (minW < 50.0);

	double ix = 10.0;
	for (int i = 0; i < count; i++)
	{
		if (i > 0 && tab->items[i].startGroup)
		{
			ix += 11.0;
		}
		lay.itemRects[i] = (VeilRect){ ix, bandY + 4.0, itemW[i], VEIL_RIBBON_BAND_H - 8.0 };
		ix += itemW[i] + 3.0;
	}

	return lay;
}

void veilUiRibbonInit(VeilUiRibbon *ribbon, const char *title)
{
	if (ribbon == NULL)
	{
		return;
	}
	memset(ribbon, 0, sizeof(*ribbon));
	ribbon->hoveredKind = VEIL_RIBBON_HIT_NONE;
	ribbon->hoveredIndex = -1;
	veilSpringInit(&ribbon->expandAnim, 1.0, 340.0, 28.0);
	veilSpringInit(&ribbon->tabIndicatorX, 0.0, 380.0, 30.0);
	veilSpringInit(&ribbon->tabIndicatorW, 0.0, 380.0, 30.0);
	veilSpringInit(&ribbon->tabContentAnim, 1.0, 380.0, 30.0);
	ribbon->tabIndicatorInit = false;
	ribbon->tabSwitchDir = 1;
	if (title != NULL)
	{
		snprintf(ribbon->title, sizeof(ribbon->title), "%s", title);
	}
}

void veilUiRibbonSetActiveTab(VeilUiRibbon *ribbon, int tabIndex, bool reducedMotion)
{
	if (ribbon == NULL || ribbon->tabCount <= 0)
	{
		return;
	}
	if (tabIndex < 0)
	{
		tabIndex = 0;
	}
	if (tabIndex >= ribbon->tabCount)
	{
		tabIndex = ribbon->tabCount - 1;
	}
	if (tabIndex != ribbon->activeTab)
	{
		ribbon->tabSwitchDir = (tabIndex > ribbon->activeTab) ? 1 : -1;
		ribbon->activeTab = tabIndex;
		ribbon->tabContentAnim.value = reducedMotion ? 1.0 : 0.0;
		ribbon->tabContentAnim.velocity = 0.0;
		ribbon->tabContentAnim.target = 1.0;
	}
	ribbon->collapsed = false;
	ribbon->expandAnim.target = 1.0;
	if (reducedMotion)
	{
		ribbon->expandAnim.value = 1.0;
		ribbon->expandAnim.velocity = 0.0;
	}
}

void veilUiRibbonSetCollapsed(VeilUiRibbon *ribbon, bool collapsed, bool reducedMotion)
{
	if (ribbon == NULL)
	{
		return;
	}
	ribbon->collapsed = collapsed;
	ribbon->expandAnim.target = collapsed ? 0.0 : 1.0;
	if (reducedMotion)
	{
		ribbon->expandAnim.value = ribbon->expandAnim.target;
		ribbon->expandAnim.velocity = 0.0;
	}
}

void veilUiRibbonSyncStripAnimTargets(
	VeilUiRibbon *ribbon,
	double stripW,
	double stripH,
	double rightReserveW,
	bool reducedMotion
)
{
	if (ribbon == NULL || ribbon->tabCount <= 0)
	{
		return;
	}
	StripLayout lay = computeStripLayout(ribbon, stripW, stripH, rightReserveW);
	if (ribbon->activeTab >= 0 && ribbon->activeTab < ribbon->tabCount && lay.tabRects[ribbon->activeTab].w > 0.0)
	{
		VeilRect tr = lay.tabRects[ribbon->activeTab];
		if (!ribbon->tabIndicatorInit || reducedMotion)
		{
			ribbon->tabIndicatorX.value = tr.x;
			ribbon->tabIndicatorX.target = tr.x;
			ribbon->tabIndicatorX.velocity = 0.0;
			ribbon->tabIndicatorW.value = tr.w;
			ribbon->tabIndicatorW.target = tr.w;
			ribbon->tabIndicatorW.velocity = 0.0;
			ribbon->tabIndicatorInit = true;
		}
		else
		{
			ribbon->tabIndicatorX.target = tr.x;
			ribbon->tabIndicatorW.target = tr.w;
		}
	}
}

bool veilUiRibbonUpdate(VeilUiRibbon *ribbon, double dt, bool reducedMotion)
{
	if (ribbon == NULL)
	{
		return false;
	}
	ribbon->expandAnim.target = ribbon->collapsed ? 0.0 : 1.0;
	bool active = veilSpringStep(&ribbon->expandAnim, dt, reducedMotion);
	active |= veilSpringStep(&ribbon->tabContentAnim, dt, reducedMotion);
	if (ribbon->tabIndicatorInit)
	{
		active |= veilSpringStep(&ribbon->tabIndicatorX, dt, reducedMotion);
		active |= veilSpringStep(&ribbon->tabIndicatorW, dt, reducedMotion);
	}
	return active;
}

void veilUiRibbonClearQuick(VeilUiRibbon *ribbon)
{
	if (ribbon != NULL)
	{
		ribbon->quickCount = 0;
	}
}

void veilUiRibbonAddQuick(
	VeilUiRibbon *ribbon,
	int id,
	VeilIconKind icon,
	const char *tooltip,
	bool enabled,
	bool active
)
{
	if (ribbon == NULL || ribbon->quickCount >= VEIL_RIBBON_MAX_QUICK)
	{
		return;
	}
	VeilUiRibbonQuickItem *q = &ribbon->quick[ribbon->quickCount++];
	memset(q, 0, sizeof(*q));
	q->id = id;
	q->icon = icon;
	q->enabled = enabled;
	q->active = active;
	if (tooltip != NULL)
	{
		snprintf(q->tooltip, sizeof(q->tooltip), "%s", tooltip);
	}
}

int veilUiRibbonAddTab(VeilUiRibbon *ribbon, const char *label)
{
	if (ribbon == NULL || ribbon->tabCount >= VEIL_RIBBON_MAX_TABS)
	{
		return -1;
	}
	int idx = ribbon->tabCount++;
	memset(&ribbon->tabs[idx], 0, sizeof(ribbon->tabs[idx]));
	if (label != NULL)
	{
		snprintf(ribbon->tabs[idx].label, sizeof(ribbon->tabs[idx].label), "%s", label);
	}
	return idx;
}

void veilUiRibbonClearTabItems(VeilUiRibbon *ribbon, int tabIndex)
{
	if (ribbon == NULL || tabIndex < 0 || tabIndex >= ribbon->tabCount)
	{
		return;
	}
	ribbon->tabs[tabIndex].itemCount = 0;
}

void veilUiRibbonAddItem(
	VeilUiRibbon *ribbon,
	int tabIndex,
	int id,
	VeilIconKind icon,
	const char *label,
	bool enabled,
	bool active,
	bool danger,
	bool startGroup
)
{
	if (ribbon == NULL || tabIndex < 0 || tabIndex >= ribbon->tabCount)
	{
		return;
	}
	VeilUiRibbonTab *tab = &ribbon->tabs[tabIndex];
	if (tab->itemCount >= VEIL_RIBBON_MAX_ITEMS)
	{
		return;
	}
	VeilUiRibbonItem *it = &tab->items[tab->itemCount++];
	memset(it, 0, sizeof(*it));
	it->id = id;
	it->icon = icon;
	it->enabled = enabled;
	it->active = active;
	it->danger = danger;
	it->startGroup = startGroup;
	if (label != NULL)
	{
		snprintf(it->label, sizeof(it->label), "%s", label);
	}
}

double veilUiRibbonHeight(const VeilUiRibbon *ribbon)
{
	if (ribbon == NULL)
	{
		return 0.0;
	}
	double bandFactor = (ribbon->tabCount > 0) ? veilClamp(ribbon->expandAnim.value, 0.0, 1.0) : 0.0;
	if (bandFactor < 0.005 && ribbon->collapsed)
	{
		bandFactor = 0.0;
	}
	double bandH = VEIL_RIBBON_BAND_H * bandFactor;
	if (ribbon->wmManagedStrip)
	{
		return bandH;
	}
	return VEIL_RIBBON_STRIP_H + bandH;
}

VeilUiRibbonHitKind veilUiRibbonHitTestStrip(
	const VeilUiRibbon *ribbon,
	double stripW,
	double stripH,
	double rightReserveW,
	double mx,
	double my,
	int *outIndex,
	int *outActionId
)
{
	if (outIndex != NULL) { *outIndex = -1; }
	if (outActionId != NULL) { *outActionId = -1; }
	if (ribbon == NULL || mx < 0.0 || mx > stripW || my < 0.0 || my > stripH)
	{
		return VEIL_RIBBON_HIT_NONE;
	}

	StripLayout lay = computeStripLayout(ribbon, stripW, stripH, rightReserveW);

	if (veilUiRectContains(lay.collapseRect, mx, my))
	{
		return VEIL_RIBBON_HIT_COLLAPSE;
	}
	for (int i = 0; i < ribbon->quickCount; i++)
	{
		if (veilUiRectContains(lay.quickRects[i], mx, my))
		{
			if (outIndex != NULL) { *outIndex = i; }
			if (outActionId != NULL) { *outActionId = ribbon->quick[i].id; }
			return VEIL_RIBBON_HIT_QUICK;
		}
	}
	for (int i = 0; i < ribbon->tabCount; i++)
	{
		if (lay.tabRects[i].w > 0.0 && veilUiRectContains(lay.tabRects[i], mx, my))
		{
			if (outIndex != NULL) { *outIndex = i; }
			return VEIL_RIBBON_HIT_TAB;
		}
	}
	return VEIL_RIBBON_HIT_DRAG;
}

bool veilUiRibbonUpdateStripHover(
	VeilUiRibbon *ribbon,
	double stripW,
	double stripH,
	double rightReserveW,
	double mx,
	double my
)
{
	if (ribbon == NULL)
	{
		return false;
	}
	int idx = -1;
	VeilUiRibbonHitKind kind = veilUiRibbonHitTestStrip(ribbon, stripW, stripH, rightReserveW, mx, my, &idx, NULL);
	bool changed = (kind != ribbon->hoveredKind || idx != ribbon->hoveredIndex);
	ribbon->hoveredKind = kind;
	ribbon->hoveredIndex = idx;
	return changed;
}

void veilUiRibbonRenderStrip(
	VeilCanvas *c,
	const VeilTokens *t,
	const VeilUiRibbon *ribbon,
	double stripW,
	double stripH,
	double rightReserveW,
	bool windowActive,
	bool drawBackground,
	const char *titleOverride
)
{
	if (c == NULL || t == NULL || ribbon == NULL)
	{
		return;
	}
	StripLayout lay = computeStripLayout(ribbon, stripW, stripH, rightReserveW);

	if (drawBackground)
	{
		veilCanvasFillRect(c, 0.0, 0.0, stripW, stripH, 0.0, t->cardSurface);
		veilCanvasFillRect(c, 0.0, stripH - 1.0, stripW, 1.0, 0.0, t->border);
	}

	for (int i = 0; i < ribbon->quickCount; i++)
	{
		const VeilUiRibbonQuickItem *q = &ribbon->quick[i];
		VeilRect r = lay.quickRects[i];
		bool hov = (ribbon->hoveredKind == VEIL_RIBBON_HIT_QUICK && ribbon->hoveredIndex == i && q->enabled);
		if (q->active || hov)
		{
			veilCanvasFillRect(c, r.x, r.y, r.w, r.h, t->radiusSmall, q->active ? veilColorAlpha(t->accent, 0.18) : t->hoverSurface);
		}
		VeilColor fg = !q->enabled ? veilColorAlpha(t->textSecondary, 0.42) : (q->active ? t->accent : t->textPrimary);
		veilDrawIcon(c, q->icon, r.x + r.w * 0.5, r.y + r.h * 0.5, 13.0, fg);
	}

	if (ribbon->quickCount > 0)
	{
		double sx = lay.quickRects[ribbon->quickCount - 1].x + 30.0;
		veilCanvasFillRect(c, sx, (stripH - 20.0) * 0.5, 1.0, 20.0, 0.0, t->border);
	}

	double expandAlpha = veilClamp(ribbon->expandAnim.value, 0.0, 1.0);
	if (expandAlpha > 0.02 && ribbon->activeTab >= 0 && ribbon->activeTab < ribbon->tabCount)
	{
		VeilRect ind = ribbon->tabIndicatorInit
			? (VeilRect){ ribbon->tabIndicatorX.value, 5.0, ribbon->tabIndicatorW.value, stripH - 5.0 }
			: lay.tabRects[ribbon->activeTab];
		if (ind.w > 8.0)
		{
			veilCanvasFillRect(c, ind.x, ind.y, ind.w, ind.h, t->radiusSmall, veilColorAlpha(t->panelSurface, expandAlpha));
			veilCanvasFillRect(c, ind.x + 8.0, stripH - 2.0, ind.w - 16.0, 2.0, 1.0, veilColorAlpha(t->accent, expandAlpha));
		}
	}

	for (int i = 0; i < ribbon->tabCount; i++)
	{
		VeilRect r = lay.tabRects[i];
		if (r.w <= 0.0)
		{
			continue;
		}
		bool active = (i == ribbon->activeTab && !ribbon->collapsed);
		bool hov = (ribbon->hoveredKind == VEIL_RIBBON_HIT_TAB && ribbon->hoveredIndex == i);
		if (!active && hov)
		{
			veilCanvasFillRect(c, r.x, r.y, r.w, r.h - 4.0, t->radiusSmall, t->hoverSurface);
		}
		VeilColor fg = active ? t->textPrimary : t->textSecondary;
		const char *lbl = corbanI18nGetCurrent(ribbon->tabs[i].label);
		double labelW = veilDrawMeasureText(c, t->fontFamily, 12.0, active, lbl);
		double lx = r.x + (r.w - labelW) * 0.5;
		if (lx < r.x + 6.0)
		{
			lx = r.x + 6.0;
		}
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, active, fg, lx, r.y + r.h * 0.5 + 3.0, r.w - 12.0, lbl);
	}

	const char *rawTitle = (titleOverride != NULL && titleOverride[0] != '\0') ? titleOverride : ribbon->title;
	if (lay.titleRect.w >= 80.0 && rawTitle != NULL && rawTitle[0] != '\0')
	{
		const char *title = corbanI18nGetCurrent(rawTitle);
		double tw = veilDrawMeasureText(c, t->fontFamily, 12.0, windowActive, title);
		double tx = lay.titleRect.x + (lay.titleRect.w - tw) * 0.5;
		if (tx < lay.titleRect.x) { tx = lay.titleRect.x; }
		VeilColor titleCol = windowActive ? t->textSecondary : veilColorAlpha(t->textSecondary, 0.65);
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, windowActive, titleCol, tx, stripH * 0.5 + 4.0, lay.titleRect.w, title);
	}

	bool colHov = (ribbon->hoveredKind == VEIL_RIBBON_HIT_COLLAPSE);
	if (colHov)
	{
		veilCanvasFillRect(c, lay.collapseRect.x, lay.collapseRect.y, lay.collapseRect.w, lay.collapseRect.h, t->radiusSmall, t->hoverSurface);
	}
	veilDrawIcon(c, ribbon->collapsed ? VEIL_ICON_CHEVRON_DOWN : VEIL_ICON_CHEVRON_UP, lay.collapseRect.x + 13.0, lay.collapseRect.y + 13.0, 10.0, t->textSecondary);
}

VeilUiRibbonHitKind veilUiRibbonHitTest(
	const VeilUiRibbon *ribbon,
	double winW,
	double mx,
	double my,
	int *outIndex,
	int *outActionId
)
{
	if (outIndex != NULL) { *outIndex = -1; }
	if (outActionId != NULL) { *outActionId = -1; }
	double totalH = veilUiRibbonHeight(ribbon);
	if (ribbon == NULL || mx < 0.0 || mx > winW || my < 0.0 || my > totalH)
	{
		return VEIL_RIBBON_HIT_NONE;
	}

	double bandY = ribbon->wmManagedStrip ? 0.0 : VEIL_RIBBON_STRIP_H;
	if (!ribbon->wmManagedStrip && my < VEIL_RIBBON_STRIP_H)
	{
		return veilUiRibbonHitTestStrip(ribbon, winW, VEIL_RIBBON_STRIP_H, 0.0, mx, my, outIndex, outActionId);
	}

	if (!ribbon->collapsed && ribbon->activeTab >= 0 && ribbon->activeTab < ribbon->tabCount)
	{
		BandLayout lay = computeBandLayout(ribbon, winW, bandY);
		const VeilUiRibbonTab *tab = &ribbon->tabs[ribbon->activeTab];
		for (int i = 0; i < tab->itemCount; i++)
		{
			if (veilUiRectContains(lay.itemRects[i], mx, my))
			{
				if (outIndex != NULL) { *outIndex = i; }
				if (outActionId != NULL) { *outActionId = tab->items[i].id; }
				return VEIL_RIBBON_HIT_ITEM;
			}
		}
	}

	return VEIL_RIBBON_HIT_NONE;
}

bool veilUiRibbonUpdateHover(VeilUiRibbon *ribbon, double winW, double mx, double my)
{
	if (ribbon == NULL)
	{
		return false;
	}
	int idx = -1;
	VeilUiRibbonHitKind kind = veilUiRibbonHitTest(ribbon, winW, mx, my, &idx, NULL);
	bool changed = (kind != ribbon->hoveredKind || idx != ribbon->hoveredIndex);
	ribbon->hoveredKind = kind;
	ribbon->hoveredIndex = idx;
	return changed;
}

const char *veilUiRibbonHoveredTooltip(const VeilUiRibbon *ribbon)
{
	if (ribbon == NULL)
	{
		return NULL;
	}
	if (ribbon->hoveredKind == VEIL_RIBBON_HIT_QUICK &&
		ribbon->hoveredIndex >= 0 && ribbon->hoveredIndex < ribbon->quickCount)
	{
		return ribbon->quick[ribbon->hoveredIndex].tooltip;
	}
	if (ribbon->hoveredKind == VEIL_RIBBON_HIT_COLLAPSE)
	{
		return ribbon->collapsed ? "Expand Ribbon" : "Collapse Ribbon";
	}
	return NULL;
}

void veilUiRibbonRender(VeilCanvas *c, const VeilTokens *t, const VeilUiRibbon *ribbon, double winW)
{
	if (c == NULL || t == NULL || ribbon == NULL)
	{
		return;
	}
	if (!ribbon->wmManagedStrip)
	{
		veilUiRibbonRenderStrip(c, t, ribbon, winW, VEIL_RIBBON_STRIP_H, 0.0, true, true, NULL);
	}

	double expandT = veilClamp(ribbon->expandAnim.value, 0.0, 1.0);
	double bandH = VEIL_RIBBON_BAND_H * expandT;
	if (bandH > 0.5 && ribbon->activeTab >= 0 && ribbon->activeTab < ribbon->tabCount)
	{
		double bandY = ribbon->wmManagedStrip ? 0.0 : VEIL_RIBBON_STRIP_H;
		BandLayout lay = computeBandLayout(ribbon, winW, bandY);
		veilCanvasPushClip(c, 0.0, bandY, winW, bandH);
		veilCanvasFillRect(c, 0.0, bandY, winW, bandH, 0.0, t->panelSurface);
		veilCanvasFillRect(c, 0.0, bandY + bandH - 1.0, winW, 1.0, 0.0, t->border);

		double contentT = veilClamp(ribbon->tabContentAnim.value, 0.0, 1.0);
		double slideX = (1.0 - contentT) * 10.0 * (double)ribbon->tabSwitchDir;
		double itemAlpha = veilClamp(expandT * (0.35 + 0.65 * contentT), 0.0, 1.0);
		veilCanvasSetAlpha(c, itemAlpha);

		const VeilUiRibbonTab *tab = &ribbon->tabs[ribbon->activeTab];
		for (int i = 0; i < tab->itemCount; i++)
		{
			const VeilUiRibbonItem *it = &tab->items[i];
			VeilRect r = lay.itemRects[i];
			r.x += slideX;
			if (i > 0 && it->startGroup)
			{
				veilCanvasFillRect(c, r.x - 6.0, bandY + 10.0, 1.0, VEIL_RIBBON_BAND_H - 20.0, 0.0, t->border);
			}
			bool hov = (ribbon->hoveredKind == VEIL_RIBBON_HIT_ITEM && ribbon->hoveredIndex == i && it->enabled);
			if (it->active)
			{
				veilCanvasFillStrokeRect(c, r.x, r.y, r.w, r.h, t->radiusSmall, veilColorAlpha(t->accent, 0.16), 1.0, veilColorAlpha(t->accent, 0.45));
			}
			else if (hov)
			{
				VeilColor hbg = it->danger ? veilColorAlpha(t->danger, 0.18) : t->hoverSurface;
				veilCanvasFillRect(c, r.x, r.y, r.w, r.h, t->radiusSmall, hbg);
			}
			VeilColor fg = !it->enabled
				? veilColorAlpha(t->textSecondary, 0.40)
				: (it->danger ? t->danger : (it->active ? t->accent : t->textPrimary));
			if (lay.compactItems)
			{
				veilDrawIcon(c, it->icon, r.x + r.w * 0.5, r.y + r.h * 0.5, 16.0, fg);
			}
			else
			{
				veilDrawIcon(c, it->icon, r.x + r.w * 0.5, r.y + 15.0, 15.0, fg);
				const char *lbl = corbanI18nGetCurrent(it->label);
				double lw = veilDrawMeasureText(c, t->fontFamily, 10.0, it->active, lbl);
				double lx = r.x + (r.w - lw) * 0.5;
				if (lx < r.x + 3.0) { lx = r.x + 3.0; }
				veilDrawTextEllipsizedPlain(c, t->fontFamily, 10.0, it->active, fg, lx, r.y + 38.0, r.w - 6.0, lbl);
			}
		}

		veilCanvasSetAlpha(c, 1.0);
		veilCanvasPopClip(c);
	}
}
