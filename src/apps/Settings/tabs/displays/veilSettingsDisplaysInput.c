#include "veilSettingsDisplays.h"
#include "state/veilState.h"
#include "veilSettingsDisplaysInternal.h"

#include <math.h>
#include <stdio.h>

bool veilSettingsDisplaysMouseDown(VeilState *state, double cx, double cw, double winH, double mx, double my, unsigned int button, int *barHeightDragOut)
{
	VeilDispTabState *d = veilSettingsDisplaysState();
	if (barHeightDragOut != NULL)
	{
		*barHeightDragOut = 0;
	}
	if (!d->plan.loaded)
	{
		veilDisplayQuery(state, &d->plan);
	}

	double innerW = veilSettingsDisplaysInnerWidth(cw, winH);
	if (d->menu.openMenu != DISP_MENU_NONE)
	{
		return veilDispMenuMouseDown(&d->menu, &d->plan, cx, innerW, winH, d->scroll.position, mx, my, state->config.reducedMotion);
	}

	if (my < DISP_BODY_TOP || my > winH - 10.0 || mx < cx || mx > cx + cw)
	{
		return false;
	}

	double ly = (my - DISP_BODY_TOP) + d->scroll.position;
	if (ly >= DISP_CANVAS_Y && ly <= DISP_CANVAS_Y + DISP_CANVAS_H)
	{
		return veilDisplayCameraMouseDown(&d->cam, &d->plan, cx, DISP_BODY_TOP - d->scroll.position + DISP_CANVAS_Y, innerW, DISP_CANVAS_H, mx, my, button, state->config.reducedMotion);
	}

	if (button != 1)
	{
		return false;
	}

	if (ly >= DISP_CARD_Y && ly <= DISP_CARD_Y + DISP_CARD_H && d->plan.outputCount > 0 && d->plan.selectedIndex >= 0 && d->plan.selectedIndex < d->plan.outputCount)
	{
		double cy = DISP_CARD_Y;
		double pad = 16.0;
		double ix = cx + pad;
		double iw = innerW - pad * 2.0;
		int sel = d->plan.selectedIndex;
		const VeilDisplayOutput *out = &d->plan.outputs[sel];

		if (ly >= cy + 12.0 && ly <= cy + 48.0 && mx >= cx + innerW - pad - 100.0 && mx <= cx + innerW - pad)
		{
			d->dispDrag = DISP_DRAG_ENABLE;
			d->dragStartMouseX = mx;
			d->dragLastMouseX = mx;
			d->dragBaseVal = d->enableSpring.value;
			d->dragMoved = false;
			d->enableSpring.velocity = 6.5;
			return true;
		}

		VeilDispMenuKind trig = out->enabled ? veilSettingsDisplaysHitTrigger(cx, innerW, ly, mx) : DISP_MENU_NONE;
		if (trig != DISP_MENU_NONE)
		{
			veilDispMenuOpen(&d->menu, &d->plan, trig, state->config.reducedMotion);
			return true;
		}

		double row3Y = cy + 132.0;
		double rotW = iw * 0.64;
		if (out->enabled && ly >= row3Y && ly <= row3Y + 32.0 && mx >= ix && mx <= ix + rotW)
		{
			d->dispDrag = DISP_DRAG_ROT;
			d->dragStartMouseX = mx;
			d->dragLastMouseX = mx;
			d->dragBaseVal = d->rotSpring.value;
			d->dragMoved = false;
			return true;
		}

		int btn = veilSettingsDisplaysHitButton(cx, innerW, out->enabled, ly, mx);
		if (btn == 0)
		{
			veilDisplaySetPrimary(&d->plan, sel);
			return true;
		}
		if (btn == 1)
		{
			veilDisplayApply(state, &d->plan);
			return true;
		}
		if (btn == 2)
		{
			veilDisplayQuery(state, &d->plan);
			veilDisplayCameraFit(&d->cam, &d->plan, innerW, DISP_CANVAS_H, state->config.reducedMotion);
			snprintf(d->plan.statusMessage, sizeof(d->plan.statusMessage), "Reverted to live display state.");
			d->plan.statusIsError = false;
			return true;
		}
		return true;
	}

	if (ly >= DISP_BAR_Y && ly <= DISP_BAR_Y + DISP_BAR_H)
	{
		double ix = cx + 16.0;
		double iw = innerW - 32.0;
		double placeY = DISP_BAR_Y + 55.0;
		if (ly >= placeY && ly <= placeY + 34.0 && mx >= ix && mx <= ix + iw)
		{
			d->dispDrag = DISP_DRAG_BAR_PLACE;
			d->dragStartMouseX = mx;
			d->dragLastMouseX = mx;
			d->dragBaseVal = d->barPlaceSpring.value;
			d->dragMoved = false;
			return true;
		}
		double logoY = DISP_BAR_Y + 115.0;
		if (ly >= logoY && ly <= logoY + 34.0 && mx >= ix && mx <= ix + iw)
		{
			d->dispDrag = DISP_DRAG_BAR_LOGO;
			d->dragStartMouseX = mx;
			d->dragLastMouseX = mx;
			d->dragBaseVal = d->barLogoSpring.value;
			d->dragMoved = false;
			return true;
		}
		double sliderY = DISP_BAR_Y + 172.0;
		if (ly >= sliderY && ly <= sliderY + 28.0 && mx >= ix && mx <= ix + iw && barHeightDragOut != NULL)
		{
			*barHeightDragOut = 1;
			veilSettingsDisplaysApplyBarHeightDrag(state, cx, cw, winH, mx);
			return true;
		}
		int barToggle = veilSettingsDisplaysHitBarToggle(cx, innerW, ly, mx);
		if (barToggle >= 0 && barToggle < 4)
		{
			d->dispDrag = DISP_DRAG_BAR_TOGGLE;
			d->dragBarToggleIdx = barToggle;
			d->dragStartMouseX = mx;
			d->dragLastMouseX = mx;
			d->dragBaseVal = d->barToggleSpring[barToggle].value;
			d->barToggleSpring[barToggle].velocity = 6.5;
			d->dragMoved = false;
			return true;
		}
	}

	return false;
}

bool veilSettingsDisplaysMouseMove(VeilState *state, double cx, double cw, double winH, double mx, double my)
{
	VeilDispTabState *d = veilSettingsDisplaysState();
	double innerW = veilSettingsDisplaysInnerWidth(cw, winH);
	if (d->menu.openMenu != DISP_MENU_NONE)
	{
		return veilDispMenuMouseMove(&d->menu, &d->plan, cx, innerW, winH, d->scroll.position, mx, my);
	}

	if (d->dispDrag == DISP_DRAG_NONE)
	{
		bool camChanged = veilDisplayCameraMouseMove(&d->cam, &d->plan, cx, DISP_BODY_TOP - d->scroll.position + DISP_CANVAS_Y, innerW, DISP_CANVAS_H, mx, my);
		VeilDispMenuKind nextTrig = DISP_MENU_NONE;
		int nextBtn = -1;
		int nextBarToggle = -1;
		if (my >= DISP_BODY_TOP && my <= winH - 10.0)
		{
			double ly = (my - DISP_BODY_TOP) + d->scroll.position;
			if (d->plan.outputCount > 0 && d->plan.selectedIndex >= 0 && d->plan.selectedIndex < d->plan.outputCount)
			{
				const VeilDisplayOutput *out = &d->plan.outputs[d->plan.selectedIndex];
				if (out->enabled)
				{
					nextTrig = veilSettingsDisplaysHitTrigger(cx, innerW, ly, mx);
				}
				nextBtn = veilSettingsDisplaysHitButton(cx, innerW, out->enabled, ly, mx);
			}
			nextBarToggle = veilSettingsDisplaysHitBarToggle(cx, innerW, ly, mx);
		}

		bool uiChanged = (nextTrig != d->menu.hoveredTrigger) || (nextBtn != d->hoveredBtn) || (nextBarToggle != d->hoveredBarToggle);
		d->menu.hoveredTrigger = nextTrig;
		d->hoveredBtn = nextBtn;
		d->hoveredBarToggle = nextBarToggle;
		return camChanged || uiChanged;
	}

	if (fabs(mx - d->dragStartMouseX) > 3.0)
	{
		d->dragMoved = true;
	}

	double vel = mx - d->dragLastMouseX;
	d->dragLastMouseX = mx;

	if (d->dispDrag == DISP_DRAG_ENABLE)
	{
		double raw = d->dragBaseVal + (mx - d->dragStartMouseX) / 22.0;
		d->enableSpring.value = veilUiRubberBand(raw, 0.0, 1.0);
		double sv = veilClamp(vel * 0.85, -9.0, 9.0);
		d->enableSpring.velocity = fabs(sv) > 6.5 ? sv : (sv < 0.0 ? -6.5 : 6.5);
		return true;
	}

	if (d->dispDrag == DISP_DRAG_ROT)
	{
		double ix = cx + 16.0;
		double rotW = (innerW - 32.0) * 0.64;
		double segW = (rotW - 6.0) / 4.0;
		if (d->dragMoved && segW > 1.0)
		{
			double raw = (mx - ix - 3.0 - segW * 0.5) / segW;
			d->rotSpring.value = veilUiRubberBand(raw, 0.0, 3.0);
			d->rotSpring.velocity = veilClamp(vel * 0.6, -12.0, 12.0);
			return true;
		}
		return false;
	}

	if (d->dispDrag == DISP_DRAG_BAR_PLACE)
	{
		double ix = cx + 16.0;
		double iw = innerW - 32.0;
		double segW = (iw - 6.0) / 3.0;
		if (d->dragMoved && segW > 1.0)
		{
			double raw = (mx - ix - 3.0 - segW * 0.5) / segW;
			d->barPlaceSpring.value = veilUiRubberBand(raw, 0.0, 2.0);
			d->barPlaceSpring.velocity = veilClamp(vel * 0.6, -12.0, 12.0);
			return true;
		}
	}

	if (d->dispDrag == DISP_DRAG_BAR_LOGO)
	{
		double ix = cx + 16.0;
		double iw = innerW - 32.0;
		double segW = (iw - 6.0) / 2.0;
		if (d->dragMoved && segW > 1.0)
		{
			double raw = (mx - ix - 3.0 - segW * 0.5) / segW;
			d->barLogoSpring.value = veilUiRubberBand(raw, 0.0, 1.0);
			d->barLogoSpring.velocity = veilClamp(vel * 0.6, -12.0, 12.0);
			return true;
		}
	}

	if (d->dispDrag == DISP_DRAG_BAR_TOGGLE && d->dragBarToggleIdx >= 0 && d->dragBarToggleIdx < 4)
	{
		VeilSpring *sp = &d->barToggleSpring[d->dragBarToggleIdx];
		double raw = d->dragBaseVal + (mx - d->dragStartMouseX) / 22.0;
		sp->value = veilUiRubberBand(raw, 0.0, 1.0);
		double sv = veilClamp(vel * 0.85, -9.0, 9.0);
		sp->velocity = fabs(sv) > 6.5 ? sv : (sv < 0.0 ? -6.5 : 6.5);
		return true;
	}

	(void)state;
	return false;
}

bool veilSettingsDisplaysMouseUp(VeilState *state, double cx, double cw, double winH, double mx)
{
	VeilDispTabState *d = veilSettingsDisplaysState();
	if (veilDisplayCameraMouseUp(&d->cam, &d->plan))
	{
		return true;
	}
	if (d->dispDrag == DISP_DRAG_NONE)
	{
		return false;
	}

	DispDragKind kind = d->dispDrag;
	bool moved = d->dragMoved;
	d->dispDrag = DISP_DRAG_NONE;
	d->dragMoved = false;

	double innerW = veilSettingsDisplaysInnerWidth(cw, winH);

	if (kind == DISP_DRAG_ENABLE && d->plan.outputCount > 0 && d->plan.selectedIndex >= 0 && d->plan.selectedIndex < d->plan.outputCount)
	{
		int sel = d->plan.selectedIndex;
		bool cur = d->plan.outputs[sel].enabled;
		bool next = moved ? (d->enableSpring.value >= 0.5) : !cur;
		d->enableSpring.velocity = 0.0;
		if (next != cur)
		{
			veilDisplayToggleEnabled(&d->plan, sel);
			veilDisplayCameraFit(&d->cam, &d->plan, innerW, DISP_CANVAS_H, state->config.reducedMotion);
		}
		return true;
	}

	if (kind == DISP_DRAG_ROT && d->plan.outputCount > 0 && d->plan.selectedIndex >= 0 && d->plan.selectedIndex < d->plan.outputCount)
	{
		int sel = d->plan.selectedIndex;
		double ix = cx + 16.0;
		double rotW = (innerW - 32.0) * 0.64;
		int idx = moved
			? (int)veilClamp(floor(d->rotSpring.value + 0.5), 0.0, 3.0)
			: veilUiSegmentedIndexFromX(ix, rotW, 4, mx);
		veilDisplaySetRotation(&d->plan, sel, (VeilDisplayRotation)idx);
		return true;
	}

	if (kind == DISP_DRAG_BAR_PLACE)
	{
		double ix = cx + 16.0;
		double iw = innerW - 32.0;
		int idx = moved
			? (int)veilClamp(floor(d->barPlaceSpring.value + 0.5), 0.0, 2.0)
			: veilUiSegmentedIndexFromX(ix, iw, 3, mx);
		if ((VeilBarPlacement)idx != state->config.barPlacement)
		{
			state->config.barPlacement = (VeilBarPlacement)idx;
			if (!veilConfigSave(&state->config))
			{
				fprintf(stderr, "gellium-settings: failed to save bar placement\n");
			}
			state->needsLayoutRebuild = true;
			state->needsRedraw = true;
		}
		return true;
	}

	if (kind == DISP_DRAG_BAR_LOGO)
	{
		double ix = cx + 16.0;
		double iw = innerW - 32.0;
		int idx = moved
			? (int)veilClamp(floor(d->barLogoSpring.value + 0.5), 0.0, 1.0)
			: veilUiSegmentedIndexFromX(ix, iw, 2, mx);
		if ((VeilBarLogoSide)idx != state->config.barLogoSide)
		{
			state->config.barLogoSide = (VeilBarLogoSide)idx;
			if (!veilConfigSave(&state->config))
			{
				fprintf(stderr, "gellium-settings: failed to save bar logo side\n");
			}
			state->needsTopBarRebuild = true;
			state->needsRedraw = true;
		}
		return true;
	}

	if (kind == DISP_DRAG_BAR_TOGGLE && d->dragBarToggleIdx >= 0 && d->dragBarToggleIdx < 4)
	{
		int ti = d->dragBarToggleIdx;
		d->dragBarToggleIdx = -1;
		VeilSpring *sp = &d->barToggleSpring[ti];
		bool cur = (ti == 0) ? state->config.clock24Hour
			: (ti == 1) ? state->config.clockShowSeconds
			: (ti == 2) ? state->config.barShowDate
			: state->config.barShowActiveApp;
		bool next = moved ? (sp->value >= 0.5) : !cur;
		sp->velocity = 0.0;
		if (next != cur)
		{
			if (ti == 0)
			{
				state->config.clock24Hour = next;
			}
			else if (ti == 1)
			{
				state->config.clockShowSeconds = next;
			}
			else if (ti == 2)
			{
				state->config.barShowDate = next;
			}
			else
			{
				state->config.barShowActiveApp = next;
			}
			if (!veilConfigSave(&state->config))
			{
				fprintf(stderr, "gellium-settings: failed to save top bar toggle\n");
			}
			state->needsTopBarRebuild = true;
			state->needsRedraw = true;
		}
		return true;
	}

	return true;
}

bool veilSettingsDisplaysScroll(VeilState *state, double cx, double cw, double winH, double mx, double my, int deltaSteps)
{
	VeilDispTabState *d = veilSettingsDisplaysState();
	double innerW = veilSettingsDisplaysInnerWidth(cw, winH);
	if (d->menu.openMenu != DISP_MENU_NONE)
	{
		return veilDispMenuScroll(&d->menu, &d->plan, deltaSteps);
	}

	double ly = (my - DISP_BODY_TOP) + d->scroll.position;
	if (mx >= cx && mx <= cx + innerW && my >= DISP_BODY_TOP && ly >= DISP_CANVAS_Y && ly <= DISP_CANVAS_Y + DISP_CANVAS_H)
	{
		veilDisplayCameraZoomAt(&d->cam, cx, DISP_BODY_TOP - d->scroll.position + DISP_CANVAS_Y, innerW, DISP_CANVAS_H, mx, my, deltaSteps);
		return true;
	}

	double maxS = veilSettingsDisplaysMaxScroll(winH);
	if (maxS <= 0.0)
	{
		return false;
	}

	veilScrollSetBounds(&d->scroll, maxS);
	bool changed = veilScrollWheel(&d->scroll, deltaSteps, 56.0, veilAnimNowSec());
	if (changed && state != NULL && state->config.reducedMotion)
	{
		veilScrollUpdate(&d->scroll, 0.0, true);
	}
	return changed;
}

bool veilSettingsDisplaysKey(VeilState *state, KeySym sym)
{
	VeilDispTabState *d = veilSettingsDisplaysState();
	(void)state;
	return veilDispMenuKey(&d->menu, &d->plan, sym);
}

VeilCursorKind veilSettingsDisplaysCursorAt(const VeilState *state, double cx, double cw, double winH, double mx, double my)
{
	VeilDispTabState *d = veilSettingsDisplaysState();
	(void)state;
	double innerW = veilSettingsDisplaysInnerWidth(cw, winH);
	if (d->menu.openMenu != DISP_MENU_NONE)
	{
		return veilDispMenuCursorAt(&d->menu, &d->plan, cx, innerW, winH, d->scroll.position, mx, my);
	}

	if (d->cam.panning || d->cam.draggingMonitor)
	{
		return VEIL_CURSOR_GRABBING;
	}
	if (my < DISP_BODY_TOP || my > winH - 10.0 || mx < cx || mx > cx + cw)
	{
		return VEIL_CURSOR_DEFAULT;
	}

	double ly = (my - DISP_BODY_TOP) + d->scroll.position;
	if (ly >= DISP_CANVAS_Y && ly <= DISP_CANVAS_Y + DISP_CANVAS_H)
	{
		return veilDisplayCameraCursorAt(&d->plan, &d->cam, cx, DISP_BODY_TOP - d->scroll.position + DISP_CANVAS_Y, innerW, DISP_CANVAS_H, mx, my);
	}

	if (ly >= DISP_CARD_Y && ly <= DISP_CARD_Y + DISP_CARD_H && d->plan.outputCount > 0 && d->plan.selectedIndex >= 0 && d->plan.selectedIndex < d->plan.outputCount)
	{
		double cy = DISP_CARD_Y;
		double ix = cx + 16.0;
		double iw = innerW - 32.0;
		const VeilDisplayOutput *out = &d->plan.outputs[d->plan.selectedIndex];

		if (ly >= cy + 12.0 && ly <= cy + 48.0 && mx >= cx + innerW - 116.0 && mx <= cx + innerW - 16.0)
		{
			return VEIL_CURSOR_HAND;
		}
		if (out->enabled && veilSettingsDisplaysHitTrigger(cx, innerW, ly, mx) != DISP_MENU_NONE)
		{
			return VEIL_CURSOR_HAND;
		}
		double rotW = iw * 0.64;
		if (out->enabled && ly >= cy + 132.0 && ly <= cy + 164.0 && mx >= ix && mx <= ix + rotW)
		{
			return VEIL_CURSOR_HAND;
		}
		if (veilSettingsDisplaysHitButton(cx, innerW, out->enabled, ly, mx) >= 0)
		{
			return VEIL_CURSOR_HAND;
		}
		return VEIL_CURSOR_DEFAULT;
	}

	if (ly >= DISP_BAR_Y && ly <= DISP_BAR_Y + DISP_BAR_H)
	{
		double ix = cx + 16.0;
		double iw = innerW - 32.0;
		if ((ly >= DISP_BAR_Y + 55.0 && ly <= DISP_BAR_Y + 89.0 && mx >= ix && mx <= ix + iw) ||
			(ly >= DISP_BAR_Y + 114.0 && ly <= DISP_BAR_Y + 142.0 && mx >= ix && mx <= ix + iw) ||
			veilSettingsDisplaysHitBarToggle(cx, innerW, ly, mx) >= 0)
		{
			return VEIL_CURSOR_HAND;
		}
	}

	return VEIL_CURSOR_DEFAULT;
}
