#include "veilSettingsDisplaysInternal.h"

#include <X11/keysym.h>
#include <stdio.h>
#include <string.h>

static int buildModeMenuData(
	const VeilDisplayOutput *out,
	VeilDispMenuKind kind,
	int *modeIndicesOut,
	char labelBufs[VEIL_DISPLAY_MAX_MODES][32],
	const char *labelsOut[VEIL_DISPLAY_MAX_MODES],
	int *selectedPosOut
)
{
	int count = 0;
	int curPos = 0;
	if (kind == DISP_MENU_RES)
	{
		count = veilDisplayUniqueResolutions(out, modeIndicesOut, VEIL_DISPLAY_MAX_MODES, &curPos);
		for (int i = 0; i < count; i++)
		{
			const VeilDisplayMode *m = &out->modes[modeIndicesOut[i]];
			snprintf(labelBufs[i], 32, "%d × %d", m->width, m->height);
			labelsOut[i] = labelBufs[i];
		}
	}
	else if (kind == DISP_MENU_RATE)
	{
		count = veilDisplayRefreshRatesForCurrentRes(out, modeIndicesOut, VEIL_DISPLAY_MAX_MODES, &curPos);
		for (int i = 0; i < count; i++)
		{
			const VeilDisplayMode *m = &out->modes[modeIndicesOut[i]];
			snprintf(labelBufs[i], 32, "%.1f Hz", m->refreshHz);
			labelsOut[i] = labelBufs[i];
		}
	}

	if (selectedPosOut != NULL)
	{
		*selectedPosOut = curPos;
	}
	return count;
}

static void computeMenuLayout(
	VeilDispMenuState *menu,
	double cx,
	double innerW,
	double winH,
	double pageScrollY,
	int totalCount,
	double *mxOut,
	double *myOut,
	double *mwOut,
	double *mhOut,
	int *visCountOut
)
{
	double pad = 16.0;
	double ix = cx + pad;
	double iw = innerW - pad * 2.0;
	double halfW = (iw - 12.0) * 0.5;
	double trigX = (menu->openMenu == DISP_MENU_RES) ? ix : (ix + halfW + 12.0);
	double trigY = DISP_BODY_TOP - pageScrollY + DISP_CARD_Y + 76.0;

	int vis = totalCount < DISP_DD_MAX_VISIBLE ? totalCount : DISP_DD_MAX_VISIBLE;
	if (vis < 1)
	{
		vis = 1;
	}
	int maxScroll = totalCount - vis;
	if (maxScroll < 0)
	{
		maxScroll = 0;
	}
	if (menu->scroll > maxScroll)
	{
		menu->scroll = maxScroll;
	}
	if (menu->scroll < 0)
	{
		menu->scroll = 0;
	}

	if (visCountOut != NULL)
	{
		*visCountOut = vis;
	}
	veilDropdownComputeMenuRect(trigX, trigY, halfW, DISP_DD_H, DISP_DD_ITEM_H, vis, winH - 10.0, mxOut, myOut, mwOut, mhOut);
}

void veilDispMenuInit(VeilDispMenuState *menu)
{
	memset(menu, 0, sizeof(*menu));
	menu->openMenu = DISP_MENU_NONE;
	menu->hoveredTrigger = DISP_MENU_NONE;
	menu->hoveredItem = -1;
	veilSpringInit(&menu->spring, 0.0, 420.0, 32.0);
}

void veilDispMenuClose(VeilDispMenuState *menu)
{
	menu->openMenu = DISP_MENU_NONE;
	menu->hoveredItem = -1;
	menu->scroll = 0;
	menu->spring.target = 0.0;
	menu->spring.value = 0.0;
	menu->spring.velocity = 0.0;
}

void veilDispMenuOpen(VeilDispMenuState *menu, const VeilDisplayPlan *plan, VeilDispMenuKind kind, bool reducedMotion)
{
	if (plan->outputCount <= 0 || plan->selectedIndex < 0 || plan->selectedIndex >= plan->outputCount)
	{
		return;
	}

	const VeilDisplayOutput *out = &plan->outputs[plan->selectedIndex];
	int modeIndices[VEIL_DISPLAY_MAX_MODES];
	char labelBufs[VEIL_DISPLAY_MAX_MODES][32];
	const char *labels[VEIL_DISPLAY_MAX_MODES];
	int curPos = 0;
	int count = buildModeMenuData(out, kind, modeIndices, labelBufs, labels, &curPos);
	if (count <= 0)
	{
		return;
	}

	menu->openMenu = kind;
	menu->hoveredItem = -1;
	menu->scroll = 0;
	if (curPos >= DISP_DD_MAX_VISIBLE)
	{
		menu->scroll = curPos - DISP_DD_MAX_VISIBLE + 1;
	}
	menu->spring.target = 1.0;
	menu->spring.value = reducedMotion ? 1.0 : 0.15;
	menu->spring.velocity = 0.0;
}

void veilDispMenuRender(VeilCanvas *c, const VeilTokens *t, const VeilDisplayPlan *plan, VeilDispMenuState *menu, double cx, double innerW, double winH, double pageScrollY)
{
	if (menu->openMenu == DISP_MENU_NONE || plan->outputCount <= 0 || plan->selectedIndex < 0 || plan->selectedIndex >= plan->outputCount)
	{
		return;
	}

	const VeilDisplayOutput *out = &plan->outputs[plan->selectedIndex];
	int modeIndices[VEIL_DISPLAY_MAX_MODES];
	char labelBufs[VEIL_DISPLAY_MAX_MODES][32];
	const char *labels[VEIL_DISPLAY_MAX_MODES];
	int curPos = 0;
	int count = buildModeMenuData(out, menu->openMenu, modeIndices, labelBufs, labels, &curPos);
	if (count <= 0)
	{
		return;
	}

	double mx = 0.0;
	double my = 0.0;
	double mw = 0.0;
	double mh = 0.0;
	int visCount = 0;
	computeMenuLayout(menu, cx, innerW, winH, pageScrollY, count, &mx, &my, &mw, &mh, &visCount);

	int selLocal = curPos - menu->scroll;
	if (selLocal < 0 || selLocal >= visCount)
	{
		selLocal = -1;
	}
	int hovLocal = menu->hoveredItem - menu->scroll;
	if (hovLocal < 0 || hovLocal >= visCount)
	{
		hovLocal = -1;
	}

	veilDrawDropdownMenu(c, t, mx, my, mw, DISP_DD_ITEM_H, labels + menu->scroll, visCount, selLocal, hovLocal, menu->spring.value);
}

bool veilDispMenuMouseDown(VeilDispMenuState *menu, VeilDisplayPlan *plan, double cx, double innerW, double winH, double pageScrollY, double mx, double my, bool reducedMotion)
{
	if (menu->openMenu == DISP_MENU_NONE || plan->outputCount <= 0 || plan->selectedIndex < 0 || plan->selectedIndex >= plan->outputCount)
	{
		return false;
	}

	const VeilDisplayOutput *out = &plan->outputs[plan->selectedIndex];
	int modeIndices[VEIL_DISPLAY_MAX_MODES];
	char labelBufs[VEIL_DISPLAY_MAX_MODES][32];
	const char *labels[VEIL_DISPLAY_MAX_MODES];
	int curPos = 0;
	int count = buildModeMenuData(out, menu->openMenu, modeIndices, labelBufs, labels, &curPos);

	double menuX = 0.0;
	double menuY = 0.0;
	double menuW = 0.0;
	double menuH = 0.0;
	int visCount = 0;
	computeMenuLayout(menu, cx, innerW, winH, pageScrollY, count, &menuX, &menuY, &menuW, &menuH, &visCount);
	int hit = veilDropdownHitTestItem(menuX, menuY, menuW, DISP_DD_ITEM_H, visCount, mx, my);
	if (hit >= 0 && menu->scroll + hit < count)
	{
		veilDisplaySelectMode(plan, plan->selectedIndex, modeIndices[menu->scroll + hit]);
		veilDispMenuClose(menu);
		return true;
	}

	VeilDispMenuKind prev = menu->openMenu;
	veilDispMenuClose(menu);

	double ly = (my - DISP_BODY_TOP) + pageScrollY;
	double ix = cx + 16.0;
	double iw = innerW - 32.0;
	double halfW = (iw - 12.0) * 0.5;
	double trigY = DISP_CARD_Y + 76.0;
	if (out->enabled && ly >= trigY && ly <= trigY + DISP_DD_H)
	{
		if (mx >= ix && mx <= ix + halfW && prev != DISP_MENU_RES)
		{
			veilDispMenuOpen(menu, plan, DISP_MENU_RES, reducedMotion);
		}
		else if (mx >= ix + halfW + 12.0 && mx <= ix + iw && prev != DISP_MENU_RATE)
		{
			veilDispMenuOpen(menu, plan, DISP_MENU_RATE, reducedMotion);
		}
	}
	return true;
}

bool veilDispMenuMouseMove(VeilDispMenuState *menu, const VeilDisplayPlan *plan, double cx, double innerW, double winH, double pageScrollY, double mx, double my)
{
	if (menu->openMenu == DISP_MENU_NONE || plan->outputCount <= 0 || plan->selectedIndex < 0 || plan->selectedIndex >= plan->outputCount)
	{
		return false;
	}

	const VeilDisplayOutput *out = &plan->outputs[plan->selectedIndex];
	int modeIndices[VEIL_DISPLAY_MAX_MODES];
	char labelBufs[VEIL_DISPLAY_MAX_MODES][32];
	const char *labels[VEIL_DISPLAY_MAX_MODES];
	int curPos = 0;
	int count = buildModeMenuData(out, menu->openMenu, modeIndices, labelBufs, labels, &curPos);

	double menuX = 0.0;
	double menuY = 0.0;
	double menuW = 0.0;
	double menuH = 0.0;
	int visCount = 0;
	computeMenuLayout(menu, cx, innerW, winH, pageScrollY, count, &menuX, &menuY, &menuW, &menuH, &visCount);
	int hit = veilDropdownHitTestItem(menuX, menuY, menuW, DISP_DD_ITEM_H, visCount, mx, my);
	int nextItem = hit >= 0 ? (menu->scroll + hit) : -1;
	if (nextItem != menu->hoveredItem)
	{
		menu->hoveredItem = nextItem;
		return true;
	}
	return false;
}

bool veilDispMenuScroll(VeilDispMenuState *menu, const VeilDisplayPlan *plan, int deltaSteps)
{
	if (menu->openMenu == DISP_MENU_NONE || plan->outputCount <= 0 || plan->selectedIndex < 0 || plan->selectedIndex >= plan->outputCount)
	{
		return false;
	}

	const VeilDisplayOutput *out = &plan->outputs[plan->selectedIndex];
	int modeIndices[VEIL_DISPLAY_MAX_MODES];
	char labelBufs[VEIL_DISPLAY_MAX_MODES][32];
	const char *labels[VEIL_DISPLAY_MAX_MODES];
	int curPos = 0;
	int count = buildModeMenuData(out, menu->openMenu, modeIndices, labelBufs, labels, &curPos);
	int maxScroll = count - DISP_DD_MAX_VISIBLE;
	if (maxScroll <= 0)
	{
		return false;
	}

	int next = menu->scroll + deltaSteps;
	if (next < 0)
	{
		next = 0;
	}
	if (next > maxScroll)
	{
		next = maxScroll;
	}
	if (next != menu->scroll)
	{
		menu->scroll = next;
		return true;
	}
	return false;
}

bool veilDispMenuKey(VeilDispMenuState *menu, VeilDisplayPlan *plan, KeySym sym)
{
	if (menu->openMenu == DISP_MENU_NONE || plan->outputCount <= 0 || plan->selectedIndex < 0 || plan->selectedIndex >= plan->outputCount)
	{
		return false;
	}

	const VeilDisplayOutput *out = &plan->outputs[plan->selectedIndex];
	int modeIndices[VEIL_DISPLAY_MAX_MODES];
	char labelBufs[VEIL_DISPLAY_MAX_MODES][32];
	const char *labels[VEIL_DISPLAY_MAX_MODES];
	int curPos = 0;
	int count = buildModeMenuData(out, menu->openMenu, modeIndices, labelBufs, labels, &curPos);
	if (count <= 0)
	{
		veilDispMenuClose(menu);
		return true;
	}

	if (sym == XK_Escape)
	{
		veilDispMenuClose(menu);
		return true;
	}
	if (sym == XK_Down)
	{
		int base = menu->hoveredItem >= 0 ? menu->hoveredItem : curPos;
		menu->hoveredItem = (base + 1) % count;
		if (menu->hoveredItem < menu->scroll)
		{
			menu->scroll = menu->hoveredItem;
		}
		else if (menu->hoveredItem >= menu->scroll + DISP_DD_MAX_VISIBLE)
		{
			menu->scroll = menu->hoveredItem - DISP_DD_MAX_VISIBLE + 1;
		}
		return true;
	}
	if (sym == XK_Up)
	{
		int base = menu->hoveredItem >= 0 ? menu->hoveredItem : curPos;
		menu->hoveredItem = (base - 1 + count) % count;
		if (menu->hoveredItem < menu->scroll)
		{
			menu->scroll = menu->hoveredItem;
		}
		else if (menu->hoveredItem >= menu->scroll + DISP_DD_MAX_VISIBLE)
		{
			menu->scroll = menu->hoveredItem - DISP_DD_MAX_VISIBLE + 1;
		}
		return true;
	}
	if (sym == XK_Return || sym == XK_KP_Enter)
	{
		int pick = menu->hoveredItem >= 0 ? menu->hoveredItem : curPos;
		if (pick >= 0 && pick < count)
		{
			veilDisplaySelectMode(plan, plan->selectedIndex, modeIndices[pick]);
		}
		veilDispMenuClose(menu);
		return true;
	}

	return false;
}

VeilCursorKind veilDispMenuCursorAt(VeilDispMenuState *menu, const VeilDisplayPlan *plan, double cx, double innerW, double winH, double pageScrollY, double mx, double my)
{
	if (menu->openMenu == DISP_MENU_NONE || plan->outputCount <= 0 || plan->selectedIndex < 0 || plan->selectedIndex >= plan->outputCount)
	{
		return VEIL_CURSOR_DEFAULT;
	}

	const VeilDisplayOutput *out = &plan->outputs[plan->selectedIndex];
	int modeIndices[VEIL_DISPLAY_MAX_MODES];
	char labelBufs[VEIL_DISPLAY_MAX_MODES][32];
	const char *labels[VEIL_DISPLAY_MAX_MODES];
	int curPos = 0;
	int count = buildModeMenuData(out, menu->openMenu, modeIndices, labelBufs, labels, &curPos);
	double menuX = 0.0;
	double menuY = 0.0;
	double menuW = 0.0;
	double menuH = 0.0;
	int visCount = 0;
	computeMenuLayout(menu, cx, innerW, winH, pageScrollY, count, &menuX, &menuY, &menuW, &menuH, &visCount);
	if (veilDropdownHitTestItem(menuX, menuY, menuW, DISP_DD_ITEM_H, visCount, mx, my) >= 0)
	{
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_DEFAULT;
}
