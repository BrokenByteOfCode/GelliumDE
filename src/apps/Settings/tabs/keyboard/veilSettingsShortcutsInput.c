#include "veilSettingsShortcutsInternal.h"
#include "state/veilState.h"
#include "veilSettingsKeyboard.h"
#include "services/theme/veilKeysSync.h"
#include "ui/x11/veilUiInputX11.h"

#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>

#define SC_ROW_H 42.0
#define SC_HDR_H 32.0

static bool pointIn(VeilRect r, double mx, double my)
{
	return mx >= r.x && mx <= r.x + r.w && my >= r.y && my <= r.y + r.h;
}

static VeilRect setShortcutModalRect(double cx, double cw, double ch)
{
	double fullW = cx + cw + 24.0;
	double mw = fullW < 460.0 ? (fullW - 24.0) : 440.0;
	double mh = 290.0;
	return (VeilRect){ (fullW - mw) * 0.5, (ch - mh) * 0.5, mw, mh };
}

static double computeTotalItemsHeight(const VeilShortcutDisplayItem *items, int count)
{
	double total = 0.0;
	for (int i = 0; i < count; i++)
	{
		total += (items[i].kind == VEIL_SC_ITEM_HEADER) ? SC_HDR_H : SC_ROW_H;
	}
	return total;
}

bool veilSettingsShortcutsClick(VeilState *state, double cx, double cw, double ch, double mx, double my, bool shiftHeld, int *recordingIndex, VeilSmoothScroll *scroll, VeilCustomShortcutForm *form)
{
	if (!veilSettingsKeyboardInShortcutsView())
	{
		return false;
	}

	VeilShortcutUiState *sc = veilSettingsShortcutsState();
	veilSettingsShortcutsEnsureSearch(state);
	double nowSec = veilAnimNowSec();

	if (*recordingIndex >= 0)
	{
		VeilRect m = setShortcutModalRect(cx, cw, ch);
		VeilRect cancelRect = { m.x + 14.0, m.y + 12.0, 108.0, 30.0 };
		VeilRect setRect = { m.x + m.w - 104.0, m.y + 12.0, 90.0, 30.0 };
		if (!pointIn(m, mx, my) || pointIn(cancelRect, mx, my))
		{
			*recordingIndex = -1;
			sc->pendingCaptured = false;
			sc->pendingBinding[0] = '\0';
			return true;
		}
		if (pointIn(setRect, mx, my) && sc->pendingCaptured)
		{
			veilSettingsShortcutsApplyRecording(state, recordingIndex);
			return true;
		}
		return true;
	}

	VeilRect p = veilSettingsShortcutsPopupRect(cx, cw, ch);
	if (!pointIn(p, mx, my))
	{
		veilSettingsKeyboardSetShortcutsView(false);
		return true;
	}

	double innerX = p.x + 14.0;
	double innerW = p.w - 28.0;
	double listTop = veilSettingsShortcutsListTop(p);
	if (form->open)
	{
		double cardY = listTop;
		double fx = innerX;
		double fw = innerW;
		VeilRect lblRect = { fx, cardY + 58.0, fw, 34.0 };
		VeilRect cmdRect = { fx, cardY + 120.0, fw, 34.0 };

		bool cleared = false;
		if (veilInputMouseDown(&form->labelInput, lblRect, mx, my, shiftHeld, nowSec, state->config.reducedMotion, &cleared))
		{
			form->activeField = VEIL_CS_FIELD_LABEL;
			form->errorMessage[0] = '\0';
			veilSettingsShortcutsSyncFormFocus(form, nowSec, state->config.reducedMotion);
			return true;
		}
		if (veilInputMouseDown(&form->cmdInput, cmdRect, mx, my, shiftHeld, nowSec, state->config.reducedMotion, &cleared))
		{
			form->activeField = VEIL_CS_FIELD_CMD;
			form->errorMessage[0] = '\0';
			veilSettingsShortcutsSyncFormFocus(form, nowSec, state->config.reducedMotion);
			return true;
		}
		if (mx >= fx && mx <= fx + fw && my >= cardY + 182.0 && my <= cardY + 214.0)
		{
			form->activeField = VEIL_CS_FIELD_KEY;
			form->errorMessage[0] = '\0';
			veilSettingsShortcutsSyncFormFocus(form, nowSec, state->config.reducedMotion);
			return true;
		}

		double btnY = form->errorMessage[0] != '\0' ? (cardY + 246.0) : (cardY + 224.0);
		double saveW = 136.0;
		double cancelW = 86.0;
		if (my >= btnY && my <= btnY + 30.0)
		{
			if (mx >= fx && mx <= fx + saveW)
			{
				veilSettingsShortcutsSaveCustomForm(state, form);
				return true;
			}
			if (mx >= fx + saveW + 10.0 && mx <= fx + saveW + 10.0 + cancelW)
			{
				veilSettingsTabsInitCustomForm(state, form);
				return true;
			}
		}

		form->activeField = VEIL_CS_FIELD_NONE;
		veilSettingsShortcutsSyncFormFocus(form, nowSec, state->config.reducedMotion);
		return true;
	}

	VeilRect resetRect = { p.x + 12.0, p.y + 9.0, 130.0, 30.0 };
	if (pointIn(resetRect, mx, my))
	{
		*recordingIndex = -1;
		sc->banner[0] = '\0';
		veilConfigResetShortcuts(&state->config);
		veilConfigSave(&state->config);
		veilKeysSyncWrite(&state->config);
		return true;
	}

	VeilRect closeRect = { p.x + p.w - 42.0, p.y + 9.0, 30.0, 30.0 };
	if (pointIn(closeRect, mx, my))
	{
		*recordingIndex = -1;
		veilSettingsKeyboardSetShortcutsView(false);
		return true;
	}

	VeilRect searchRect = { innerX, p.y + 56.0, innerW, 32.0 };
	bool cleared = false;
	if (veilInputMouseDown(&sc->searchInput, searchRect, mx, my, shiftHeld, nowSec, state->config.reducedMotion, &cleared))
	{
		if (cleared)
		{
			veilScrollInit(scroll, 0.20);
		}
		return true;
	}
	veilInputSetFocus(&sc->searchInput, false, nowSec, state->config.reducedMotion);

	double viewH = veilSettingsShortcutsViewHeight(p);
	VeilShortcutDisplayItem items[VEIL_SC_MAX_ITEMS];
	int itemCount = veilSettingsShortcutsBuildItems(&state->config, sc->activeCategory, sc->searchInput.text, items, VEIL_SC_MAX_ITEMS);
	double totalH = computeTotalItemsHeight(items, itemCount);
	double rowW = totalH > viewH ? (innerW - 10.0) : innerW;

	if (my >= listTop && my < listTop + viewH && mx >= innerX && mx <= innerX + rowW)
	{
		double targetY = (my - listTop) + scroll->position;
		double y = 0.0;
		int customCount = state->config.customShortcutCount;
		for (int i = 0; i < itemCount; i++)
		{
			double h = (items[i].kind == VEIL_SC_ITEM_HEADER) ? SC_HDR_H : SC_ROW_H;
			if (targetY >= y && targetY < y + h)
			{
				if (items[i].kind == VEIL_SC_ITEM_HEADER)
				{
					return true;
				}
				if (items[i].kind == VEIL_SC_ITEM_BACK)
				{
					sc->activeCategory = -1;
					veilScrollInit(scroll, 0.20);
					return true;
				}
				if (items[i].kind == VEIL_SC_ITEM_CATEGORY)
				{
					sc->activeCategory = items[i].index;
					veilScrollInit(scroll, 0.20);
					return true;
				}
				if (items[i].kind == VEIL_SC_ITEM_ADD_CUSTOM)
				{
					*recordingIndex = -1;
					veilSettingsTabsInitCustomForm(state, form);
					form->open = true;
					form->activeField = VEIL_CS_FIELD_CMD;
					veilSettingsShortcutsSyncFormFocus(form, nowSec, state->config.reducedMotion);
					return true;
				}
				if (items[i].kind == VEIL_SC_ITEM_CUSTOM && mx >= innerX + rowW - 34.0)
				{
					*recordingIndex = -1;
					sc->banner[0] = '\0';
					veilConfigRemoveCustomShortcut(&state->config, items[i].index);
					veilConfigSave(&state->config);
					veilKeysSyncWrite(&state->config);
					return true;
				}
				int recIdx = (items[i].kind == VEIL_SC_ITEM_CUSTOM) ? items[i].index : (customCount + items[i].index);
				*recordingIndex = recIdx;
				sc->pendingCaptured = false;
				sc->pendingBinding[0] = '\0';
				sc->hoveredModalBtn = -1;
				veilSpringInit(&sc->setModalSpring, state->config.reducedMotion ? 1.0 : 0.0, 420.0, 30.0);
				sc->setModalSpring.target = 1.0;
				return true;
			}
			y += h;
		}
	}

	return true;
}

bool veilSettingsShortcutsMouseMove(const VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY, VeilCustomShortcutForm *form)
{
	if (!veilSettingsKeyboardInShortcutsView())
	{
		return false;
	}

	VeilShortcutUiState *sc = veilSettingsShortcutsState();
	veilSettingsShortcutsEnsureSearch(state);

	VeilRect p = veilSettingsShortcutsPopupRect(cx, cw, ch);
	double innerX = p.x + 14.0;
	double innerW = p.w - 28.0;

	if (form != NULL && form->open)
	{
		double listTop = veilSettingsShortcutsListTop(p);
		double cardY = listTop;
		double fx = innerX;
		double fw = innerW;
		bool changed = false;
		changed |= veilInputMouseMove(&form->labelInput, (VeilRect){ fx, cardY + 58.0, fw, 34.0 }, mx, my);
		changed |= veilInputMouseMove(&form->cmdInput, (VeilRect){ fx, cardY + 120.0, fw, 34.0 }, mx, my);

		int prevFormBtn = sc->hoveredFormBtn;
		sc->hoveredFormBtn = -1;
		double btnY = form->errorMessage[0] != '\0' ? (cardY + 246.0) : (cardY + 224.0);
		if (my >= btnY && my <= btnY + 30.0)
		{
			if (mx >= fx && mx <= fx + 136.0)
			{
				sc->hoveredFormBtn = 0;
			}
			else if (mx >= fx + 146.0 && mx <= fx + 232.0)
			{
				sc->hoveredFormBtn = 1;
			}
		}
		return changed || prevFormBtn != sc->hoveredFormBtn;
	}

	bool changed = veilInputMouseMove(&sc->searchInput, (VeilRect){ innerX, p.y + 56.0, innerW, 32.0 }, mx, my);

	int prevRow = sc->hoveredRow;
	bool prevDel = sc->hoveredDel;
	int prevTop = sc->hoveredTopBtn;
	int prevModal = sc->hoveredModalBtn;

	sc->hoveredRow = -1;
	sc->hoveredDel = false;
	sc->hoveredTopBtn = -1;
	sc->hoveredModalBtn = -1;

	VeilRect m = setShortcutModalRect(cx, cw, ch);
	VeilRect modalCancel = { m.x + 14.0, m.y + 12.0, 108.0, 30.0 };
	VeilRect modalSet = { m.x + m.w - 104.0, m.y + 12.0, 90.0, 30.0 };
	if (pointIn(modalCancel, mx, my))
	{
		sc->hoveredModalBtn = 0;
	}
	else if (pointIn(modalSet, mx, my))
	{
		sc->hoveredModalBtn = 1;
	}

	VeilRect resetRect = { p.x + 12.0, p.y + 9.0, 130.0, 30.0 };
	VeilRect closeRect = { p.x + p.w - 42.0, p.y + 9.0, 30.0, 30.0 };
	if (pointIn(resetRect, mx, my))
	{
		sc->hoveredTopBtn = 0;
	}
	else if (pointIn(closeRect, mx, my))
	{
		sc->hoveredTopBtn = 1;
	}

	double listTop = veilSettingsShortcutsListTop(p);
	double viewH = veilSettingsShortcutsViewHeight(p);
	if (my >= listTop && my < listTop + viewH && mx >= innerX && mx <= innerX + innerW)
	{
		VeilShortcutDisplayItem items[VEIL_SC_MAX_ITEMS];
		int itemCount = veilSettingsShortcutsBuildItems(&state->config, sc->activeCategory, sc->searchInput.text, items, VEIL_SC_MAX_ITEMS);
		double totalH = computeTotalItemsHeight(items, itemCount);
		double rowW = totalH > viewH ? (innerW - 10.0) : innerW;
		if (mx <= innerX + rowW)
		{
			double targetY = (my - listTop) + scrollY;
			double y = 0.0;
			int customCount = state->config.customShortcutCount;
			for (int i = 0; i < itemCount; i++)
			{
				double h = (items[i].kind == VEIL_SC_ITEM_HEADER) ? SC_HDR_H : SC_ROW_H;
				if (targetY >= y && targetY < y + h)
				{
					if (items[i].kind == VEIL_SC_ITEM_BACK)
					{
						sc->hoveredRow = -3;
					}
					else if (items[i].kind == VEIL_SC_ITEM_CATEGORY)
					{
						sc->hoveredRow = 1000 + items[i].index;
					}
					else if (items[i].kind == VEIL_SC_ITEM_ADD_CUSTOM)
					{
						sc->hoveredRow = -2;
					}
					else if (items[i].kind == VEIL_SC_ITEM_CUSTOM)
					{
						sc->hoveredRow = items[i].index;
						sc->hoveredDel = (mx >= innerX + rowW - 34.0);
					}
					else if (items[i].kind == VEIL_SC_ITEM_SYS)
					{
						sc->hoveredRow = customCount + items[i].index;
					}
					break;
				}
				y += h;
			}
		}
	}

	return changed || prevRow != sc->hoveredRow || prevDel != sc->hoveredDel || prevTop != sc->hoveredTopBtn || prevModal != sc->hoveredModalBtn;
}

void veilSettingsShortcutsMouseUp(VeilCustomShortcutForm *form)
{
	VeilShortcutUiState *sc = veilSettingsShortcutsState();
	if (sc->searchInitialized)
	{
		veilInputMouseUp(&sc->searchInput);
	}
	if (form == NULL)
	{
		return;
	}
	veilInputMouseUp(&form->labelInput);
	veilInputMouseUp(&form->cmdInput);
}

bool veilSettingsShortcutsScroll(const VeilState *state, double ch, int deltaSteps, VeilSmoothScroll *scroll)
{
	if (state == NULL || scroll == NULL)
	{
		return false;
	}
	if (!veilSettingsKeyboardInShortcutsView())
	{
		return veilSettingsKeyboardScroll(state, ch, deltaSteps);
	}
	VeilShortcutUiState *sc = veilSettingsShortcutsState();
	VeilRect p = veilSettingsShortcutsPopupRect(0.0, 800.0, ch);
	double viewH = veilSettingsShortcutsViewHeight(p);
	VeilShortcutDisplayItem items[VEIL_SC_MAX_ITEMS];
	int itemCount = veilSettingsShortcutsBuildItems(&state->config, sc->activeCategory, sc->searchInitialized ? sc->searchInput.text : "", items, VEIL_SC_MAX_ITEMS);
	double totalH = computeTotalItemsHeight(items, itemCount);
	double maxScroll = totalH - viewH;
	veilScrollSetBounds(scroll, maxScroll > 0.0 ? maxScroll : 0.0);
	bool changed = veilScrollWheel(scroll, deltaSteps, 48.0, veilAnimNowSec());
	if (changed && state->config.reducedMotion)
	{
		veilScrollUpdate(scroll, 0.0, true);
	}
	return changed;
}

bool veilSettingsShortcutsKey(VeilState *state, Window win, const XKeyEvent *ev, KeySym sym, int *recordingIndex, VeilCustomShortcutForm *form)
{
	if (!veilSettingsKeyboardInShortcutsView())
	{
		return veilSettingsKeyboardKey(state, ev, sym);
	}

	VeilShortcutUiState *sc = veilSettingsShortcutsState();
	veilSettingsShortcutsEnsureSearch(state);
	double nowSec = veilAnimNowSec();

	if (form->open)
	{
		if (form->activeField == VEIL_CS_FIELD_KEY)
		{
			if (sym == XK_Escape)
			{
				form->activeField = VEIL_CS_FIELD_NONE;
				veilSettingsShortcutsSyncFormFocus(form, nowSec, state->config.reducedMotion);
				return true;
			}
			char formatted[VEIL_BIND_MAX];
			if (veilKeysFormatEvent(ev, formatted, (int)sizeof(formatted)))
			{
				snprintf(form->binding, sizeof(form->binding), "%s", formatted);
				form->errorMessage[0] = '\0';
				form->activeField = VEIL_CS_FIELD_NONE;
				veilSettingsShortcutsSyncFormFocus(form, nowSec, state->config.reducedMotion);
			}
			return true;
		}

		if (sym == XK_Escape)
		{
			veilSettingsTabsInitCustomForm(state, form);
			return true;
		}

		if (sym == XK_Tab)
		{
			if (form->activeField == VEIL_CS_FIELD_LABEL)
			{
				form->activeField = VEIL_CS_FIELD_CMD;
			}
			else if (form->activeField == VEIL_CS_FIELD_CMD)
			{
				form->activeField = VEIL_CS_FIELD_KEY;
			}
			else
			{
				form->activeField = VEIL_CS_FIELD_LABEL;
			}
			veilSettingsShortcutsSyncFormFocus(form, nowSec, state->config.reducedMotion);
			return true;
		}

		VeilInput *activeIn = veilSettingsTabsActiveCustomInput(form);
		if (activeIn != NULL)
		{
			VeilInputAction act = veilInputX11HandleKeyEvent(state->display, win, activeIn, ev, nowSec);
			if (act == VEIL_INPUT_ACTION_SUBMIT)
			{
				if (form->cmdInput.length > 0 && form->binding[0] != '\0')
				{
					veilSettingsShortcutsSaveCustomForm(state, form);
				}
				else if (form->activeField == VEIL_CS_FIELD_LABEL)
				{
					form->activeField = VEIL_CS_FIELD_CMD;
					veilSettingsShortcutsSyncFormFocus(form, nowSec, state->config.reducedMotion);
				}
				else if (form->activeField == VEIL_CS_FIELD_CMD)
				{
					form->activeField = VEIL_CS_FIELD_KEY;
					veilSettingsShortcutsSyncFormFocus(form, nowSec, state->config.reducedMotion);
				}
			}
			return true;
		}

		if (sym == XK_Return || sym == XK_KP_Enter)
		{
			veilSettingsShortcutsSaveCustomForm(state, form);
		}
		return true;
	}

	if (*recordingIndex >= 0)
	{
		unsigned int mods = ev->state & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);
		if (sym == XK_Escape && mods == 0)
		{
			*recordingIndex = -1;
			sc->pendingCaptured = false;
			sc->pendingBinding[0] = '\0';
			return true;
		}
		if (sym == XK_BackSpace && mods == 0)
		{
			sc->pendingCaptured = true;
			sc->pendingBinding[0] = '\0';
			return true;
		}

		char formatted[VEIL_BIND_MAX];
		if (veilKeysFormatEvent(ev, formatted, (int)sizeof(formatted)))
		{
			snprintf(sc->pendingBinding, sizeof(sc->pendingBinding), "%s", formatted);
			sc->pendingCaptured = true;
		}
		return true;
	}

	if (sc->searchInput.focused)
	{
		if (sym == XK_Escape)
		{
			veilInputSetFocus(&sc->searchInput, false, nowSec, state->config.reducedMotion);
			return true;
		}
		veilInputX11HandleKeyEvent(state->display, win, &sc->searchInput, ev, nowSec);
		return true;
	}

	if (sym == XK_Escape)
	{
		if (sc->activeCategory >= 0)
		{
			sc->activeCategory = -1;
			return true;
		}
		veilSettingsKeyboardSetShortcutsView(false);
		return true;
	}

	return false;
}
