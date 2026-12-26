#include "veilSettingsDisplays.h"
#include "state/veilState.h"
#include "veilSettingsDisplaysInternal.h"
#include "veilSettingsUiHelpers.h"

#include <stdio.h>
#include <string.h>

static VeilDispTabState gDisp;

VeilDispTabState *veilSettingsDisplaysState(void)
{
	return &gDisp;
}

double veilSettingsDisplaysMaxScroll(double winH)
{
	double viewH = winH - DISP_BODY_TOP - 12.0;
	if (viewH < 120.0)
	{
		viewH = 120.0;
	}

	double maxS = DISP_TOTAL_H - viewH;
	return maxS > 0.0 ? maxS : 0.0;
}

double veilSettingsDisplaysInnerWidth(double cw, double winH)
{
	return veilSettingsDisplaysMaxScroll(winH) > 0.0 ? (cw - 10.0) : cw;
}

static void clampScroll(double winH)
{
	veilScrollSetBounds(&gDisp.scroll, veilSettingsDisplaysMaxScroll(winH));
}

VeilDispMenuKind veilSettingsDisplaysHitTrigger(double cx, double innerW, double ly, double mx)
{
	double cy = DISP_CARD_Y;
	double ix = cx + 16.0;
	double iw = innerW - 32.0;
	double halfW = (iw - 12.0) * 0.5;
	if (ly < cy + 76.0 || ly > cy + 76.0 + DISP_DD_H)
	{
		return DISP_MENU_NONE;
	}
	if (mx >= ix && mx <= ix + halfW)
	{
		return DISP_MENU_RES;
	}
	if (mx >= ix + halfW + 12.0 && mx <= ix + iw)
	{
		return DISP_MENU_RATE;
	}
	return DISP_MENU_NONE;
}

int veilSettingsDisplaysHitButton(double cx, double innerW, bool enabled, double ly, double mx)
{
	double cy = DISP_CARD_Y;
	double ix = cx + 16.0;
	double iw = innerW - 32.0;
	double rotW = iw * 0.64;
	double priX = ix + rotW + 12.0;
	double priW = iw - rotW - 12.0;
	if (enabled && ly >= cy + 132.0 && ly <= cy + 164.0 && mx >= priX && mx <= priX + priW)
	{
		return 0;
	}

	double applyW = innerW < 420.0 ? 128.0 : 156.0;
	double resetW = 78.0;
	double resetX = ix + applyW + 10.0;
	if (ly >= cy + 178.0 && ly <= cy + 212.0)
	{
		if (mx >= ix && mx <= ix + applyW)
		{
			return 1;
		}
		if (mx >= resetX && mx <= resetX + resetW)
		{
			return 2;
		}
	}
	return -1;
}

int veilSettingsDisplaysHitBarToggle(double cx, double innerW, double ly, double mx)
{
	if (mx < cx || mx > cx + innerW)
	{
		return -1;
	}
	double ry = DISP_BAR_Y + 206.0;
	for (int i = 0; i < 4; i++)
	{
		double top = ry + (double)i * 46.0;
		if (ly >= top && ly < top + 44.0)
		{
			return i;
		}
	}
	return -1;
}

void veilSettingsDisplaysInit(void)
{
	memset(&gDisp.plan, 0, sizeof(gDisp.plan));
	veilDisplayCameraInit(&gDisp.cam);
	veilDispMenuInit(&gDisp.menu);
	veilScrollInit(&gDisp.scroll, 0.22);
	gDisp.dispDrag = DISP_DRAG_NONE;
	gDisp.hoveredBtn = -1;
	gDisp.hoveredBarToggle = -1;
	gDisp.dragBarToggleIdx = -1;
	gDisp.dragMoved = false;
	veilSpringInit(&gDisp.enableSpring, 1.0, 520.0, 29.0);
	veilSpringInit(&gDisp.rotSpring, 0.0, 460.0, 28.0);
	veilSpringInit(&gDisp.barPlaceSpring, 0.0, 460.0, 28.0);
	veilSpringInit(&gDisp.barLogoSpring, 0.0, 460.0, 28.0);
	for (int i = 0; i < 4; i++)
	{
		veilSpringInit(&gDisp.barToggleSpring[i], 0.0, 520.0, 29.0);
	}
}

void veilSettingsDisplaysReset(void)
{
	veilDispMenuClose(&gDisp.menu);
	gDisp.menu.hoveredTrigger = DISP_MENU_NONE;
	gDisp.dispDrag = DISP_DRAG_NONE;
	gDisp.hoveredBtn = -1;
	gDisp.hoveredBarToggle = -1;
	gDisp.cam.panning = false;
	gDisp.cam.draggingMonitor = false;
}

bool veilSettingsDisplaysHasOpenDropdown(void)
{
	return gDisp.menu.openMenu != DISP_MENU_NONE;
}

void veilSettingsDisplaysSyncAnim(const VeilState *state)
{
	double en = 1.0;
	double rot = 0.0;
	if (gDisp.plan.outputCount > 0 && gDisp.plan.selectedIndex >= 0 && gDisp.plan.selectedIndex < gDisp.plan.outputCount)
	{
		en = gDisp.plan.outputs[gDisp.plan.selectedIndex].enabled ? 1.0 : 0.0;
		rot = (double)gDisp.plan.outputs[gDisp.plan.selectedIndex].rotation;
	}
	veilSpringInit(&gDisp.enableSpring, en, 520.0, 29.0);
	veilSpringInit(&gDisp.rotSpring, rot, 460.0, 28.0);
	veilSpringInit(&gDisp.barPlaceSpring, (double)state->config.barPlacement, 460.0, 28.0);
	veilSpringInit(&gDisp.barLogoSpring, (double)state->config.barLogoSide, 460.0, 28.0);
	veilSpringInit(&gDisp.barToggleSpring[0], state->config.clock24Hour ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&gDisp.barToggleSpring[1], state->config.clockShowSeconds ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&gDisp.barToggleSpring[2], state->config.barShowDate ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&gDisp.barToggleSpring[3], state->config.barShowActiveApp ? 1.0 : 0.0, 520.0, 29.0);
}

bool veilSettingsDisplaysUpdate(const VeilState *state, double dt)
{
	if (gDisp.plan.outputCount > 0 && gDisp.plan.selectedIndex >= 0 && gDisp.plan.selectedIndex < gDisp.plan.outputCount)
	{
		gDisp.enableSpring.target = gDisp.plan.outputs[gDisp.plan.selectedIndex].enabled ? 1.0 : 0.0;
		gDisp.rotSpring.target = (double)gDisp.plan.outputs[gDisp.plan.selectedIndex].rotation;
	}
	gDisp.barPlaceSpring.target = (double)state->config.barPlacement;
	gDisp.barLogoSpring.target = (double)state->config.barLogoSide;
	gDisp.barToggleSpring[0].target = state->config.clock24Hour ? 1.0 : 0.0;
	gDisp.barToggleSpring[1].target = state->config.clockShowSeconds ? 1.0 : 0.0;
	gDisp.barToggleSpring[2].target = state->config.barShowDate ? 1.0 : 0.0;
	gDisp.barToggleSpring[3].target = state->config.barShowActiveApp ? 1.0 : 0.0;

	bool reduced = state->config.reducedMotion;
	bool active = false;
	if (gDisp.dispDrag != DISP_DRAG_ENABLE)
	{
		active |= veilSpringStep(&gDisp.enableSpring, dt, reduced);
	}
	if (gDisp.dispDrag != DISP_DRAG_ROT)
	{
		active |= veilSpringStep(&gDisp.rotSpring, dt, reduced);
	}
	if (gDisp.dispDrag != DISP_DRAG_BAR_PLACE)
	{
		active |= veilSpringStep(&gDisp.barPlaceSpring, dt, reduced);
	}
	if (gDisp.dispDrag != DISP_DRAG_BAR_LOGO)
	{
		active |= veilSpringStep(&gDisp.barLogoSpring, dt, reduced);
	}
	for (int i = 0; i < 4; i++)
	{
		if (!(gDisp.dispDrag == DISP_DRAG_BAR_TOGGLE && gDisp.dragBarToggleIdx == i))
		{
			active |= veilSpringStep(&gDisp.barToggleSpring[i], dt, reduced);
		}
	}
	if (gDisp.menu.openMenu != DISP_MENU_NONE)
	{
		active |= veilSpringStep(&gDisp.menu.spring, dt, reduced);
	}
	active |= veilDisplayCameraUpdate(&gDisp.cam, dt, reduced);
	active |= veilScrollUpdate(&gDisp.scroll, dt, reduced);
	return active;
}

void veilSettingsDisplaysRefresh(VeilState *state)
{
	veilDisplayQuery(state, &gDisp.plan);
	gDisp.cam.initialized = false;
	veilSettingsDisplaysReset();
	veilSettingsDisplaysSyncAnim(state);
}

static void renderInspectorCard(VeilCanvas *c, const VeilTokens *t, double cx, double cy, double cw)
{
	veilCanvasFillStrokeRect(c, cx, cy, cw, DISP_CARD_H, t->radiusMedium, t->cardSurface, 1.0, t->border);

	if (gDisp.plan.outputCount <= 0 || gDisp.plan.selectedIndex < 0 || gDisp.plan.selectedIndex >= gDisp.plan.outputCount)
	{
		veilDrawText(c, t->fontFamily, 13.0, false, t->textSecondary, cx + 18.0, cy + 38.0, "No connected displays detected.");
		return;
	}

	const VeilDisplayOutput *out = &gDisp.plan.outputs[gDisp.plan.selectedIndex];
	bool dis = !out->enabled;
	double pad = 16.0;
	double ix = cx + pad;
	double iw = cw - pad * 2.0;

	veilDrawIcon(c, VEIL_ICON_MONITOR, ix + 12.0, cy + 27.0, 18.0, out->enabled ? t->accent : t->textSecondary);
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 14.5, true, t->textPrimary, ix + 30.0, cy + 23.0, iw - 150.0, out->name);

	char meta[128];
	if (out->enabled)
	{
		int ew = 0;
		int eh = 0;
		veilDisplayEffectiveSize(out, &ew, &eh);
		snprintf(meta, sizeof(meta), corbanI18nGetCurrent("%dx%d  ·  %.1f Hz  ·  Pos (%d, %d)"), ew, eh, out->refreshHz, out->x, out->y);
	}
	else
	{
		snprintf(meta, sizeof(meta), "%s", corbanI18nGetCurrent("Disabled  ·  Toggle to activate"));
	}
	veilDrawTextEllipsized(c, t->fontFamily, 11.5, false, t->textSecondary, ix + 30.0, cy + 40.0, iw - 140.0, meta);

	const char *enLabel = out->enabled ? "Active" : "Off";
	double enW = veilDrawMeasureText(c, t->fontFamily, 11.5, true, enLabel);
	veilDrawText(c, t->fontFamily, 11.5, true, out->enabled ? t->textPrimary : t->textSecondary, cx + cw - pad - 54.0 - enW, cy + 31.0, enLabel);
	veilDrawToggleSwitchSpring(c, t, cx + cw - pad - 44.0, cy + 15.0, 44.0, 24.0, gDisp.enableSpring.value, gDisp.enableSpring.velocity);

	double row2Y = cy + 68.0;
	double halfW = (iw - 12.0) * 0.5;
	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, ix, row2Y, "Resolution");
	char resStr[32];
	snprintf(resStr, sizeof(resStr), "%d × %d", out->width, out->height);
	veilDrawDropdownButton(c, t, ix, row2Y + 8.0, halfW, DISP_DD_H, resStr, gDisp.menu.openMenu == DISP_MENU_RES, gDisp.menu.hoveredTrigger == DISP_MENU_RES, dis);

	double rightColX = ix + halfW + 12.0;
	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, rightColX, row2Y, "Refresh Rate");
	char rateStr[32];
	snprintf(rateStr, sizeof(rateStr), "%.1f Hz", out->refreshHz);
	veilDrawDropdownButton(c, t, rightColX, row2Y + 8.0, halfW, DISP_DD_H, rateStr, gDisp.menu.openMenu == DISP_MENU_RATE, gDisp.menu.hoveredTrigger == DISP_MENU_RATE, dis);

	double row3Y = cy + 124.0;
	double rotW = iw * 0.64;
	double priW = iw - rotW - 12.0;
	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, ix, row3Y, "Orientation");
	static const char *rotLabels[4] = { "Normal", "90°", "180°", "270°" };
	veilDrawSegmentedControl(c, t, ix, row3Y + 8.0, rotW, 32.0, rotLabels, 4, gDisp.rotSpring.value, gDisp.rotSpring.velocity, dis, true);

	double priX = ix + rotW + 12.0;
	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, priX, row3Y, "Primary");
	const char *priTxt = (out->enabled && out->isPrimary) ? "Primary" : "Set Primary";
	veilUiDrawButton(
		c,
		t,
		(VeilRect){ priX, row3Y + 8.0, priW, 32.0 },
		priTxt,
		(out->enabled && out->isPrimary) ? VEIL_BTN_PRIMARY : VEIL_BTN_SUBTLE,
		false,
		VEIL_ICON_LOGO,
		gDisp.hoveredBtn == 0 && !dis,
		dis
	);

	double row4Y = cy + 178.0;
	double applyW = cw < 420.0 ? 128.0 : 156.0;
	double resetW = 78.0;
	veilUiDrawButton(
		c,
		t,
		(VeilRect){ ix, row4Y, applyW, 34.0 },
		"Apply Layout",
		gDisp.plan.dirty ? VEIL_BTN_PRIMARY : VEIL_BTN_SECONDARY,
		false,
		VEIL_ICON_LOGO,
		gDisp.hoveredBtn == 1,
		false
	);

	double resetX = ix + applyW + 10.0;
	veilUiDrawButton(c, t, (VeilRect){ resetX, row4Y, resetW, 34.0 }, "Revert", VEIL_BTN_SUBTLE, false, VEIL_ICON_LOGO, gDisp.hoveredBtn == 2, false);

	double msgX = resetX + resetW + 12.0;
	double msgW = (ix + iw) - msgX;
	if (msgW > 40.0)
	{
		if (gDisp.plan.statusMessage[0] != '\0')
		{
			VeilColor msgCol = gDisp.plan.statusIsError ? t->danger : t->success;
			veilDrawTextEllipsized(c, t->fontFamily, 11.5, true, msgCol, msgX, row4Y + 21.0, msgW, gDisp.plan.statusMessage);
		}
		else if (gDisp.plan.dirty)
		{
			veilDrawTextEllipsized(c, t->fontFamily, 11.5, false, t->textSecondary, msgX, row4Y + 21.0, msgW, "Pending changes");
		}
	}
}

static void renderTopBarCard(VeilCanvas *c, const VeilState *state, double cx, double cy, double cw)
{
	const VeilTokens *t = &state->tokens;
	veilCanvasFillStrokeRect(c, cx, cy, cw, DISP_BAR_H, t->radiusMedium, t->cardSurface, 1.0, t->border);

	double pad = 16.0;
	double ix = cx + pad;
	double iw = cw - pad * 2.0;

	veilDrawText(c, t->fontFamily, 14.5, true, t->textPrimary, ix, cy + 25.0, "Top Bar");
	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, ix, cy + 47.0, "Placement");
	static const char *barOpts[3] = { "All Monitors", "Primary Only", "Active Monitor" };
	veilDrawSegmentedControl(c, t, ix, cy + 55.0, iw, 34.0, barOpts, 3, gDisp.barPlaceSpring.value, gDisp.barPlaceSpring.velocity, false, true);

	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, ix, cy + 107.0, "Logo Position");
	static const char *logoOpts[2] = { "Left", "Right" };
	veilDrawSegmentedControl(c, t, ix, cy + 115.0, iw, 34.0, logoOpts, 2, gDisp.barLogoSpring.value, gDisp.barLogoSpring.velocity, false, true);

	char bhStr[32];
	snprintf(bhStr, sizeof(bhStr), "%d px", state->config.barHeight);
	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, ix, cy + 167.0, "Bar Height");
	double bw = veilDrawMeasureText(c, t->fontFamily, 12.0, true, bhStr);
	veilDrawText(c, t->fontFamily, 12.0, true, t->textPrimary, ix + iw - bw, cy + 167.0, bhStr);
	veilDrawSlider(c, t, ix, cy + 174.0, iw, 22.0, (double)(state->config.barHeight - 26) / 18.0);

	double ry = cy + 204.0;
	veilUiDrawDivider(c, t, ix, ry, iw);
	veilSettingsDrawToggleRow(c, t, cx, ry + 2.0, cw, 44.0, "24-Hour Clock", NULL, gDisp.barToggleSpring[0].value, gDisp.barToggleSpring[0].velocity, gDisp.hoveredBarToggle == 0, true);
	veilSettingsDrawToggleRow(c, t, cx, ry + 48.0, cw, 44.0, "Show Seconds", NULL, gDisp.barToggleSpring[1].value, gDisp.barToggleSpring[1].velocity, gDisp.hoveredBarToggle == 1, true);
	veilSettingsDrawToggleRow(c, t, cx, ry + 94.0, cw, 44.0, "Show Date", NULL, gDisp.barToggleSpring[2].value, gDisp.barToggleSpring[2].velocity, gDisp.hoveredBarToggle == 2, true);
	veilSettingsDrawToggleRow(c, t, cx, ry + 140.0, cw, 44.0, "Show Active App Title", NULL, gDisp.barToggleSpring[3].value, gDisp.barToggleSpring[3].velocity, gDisp.hoveredBarToggle == 3, false);
}

void veilSettingsDisplaysRender(VeilCanvas *c, VeilState *state, double cx, double cw, double winH)
{
	if (!gDisp.plan.loaded)
	{
		veilDisplayQuery(state, &gDisp.plan);
	}

	clampScroll(winH);
	double innerW = veilSettingsDisplaysInnerWidth(cw, winH);
	if (!gDisp.cam.initialized)
	{
		veilDisplayCameraFit(&gDisp.cam, &gDisp.plan, innerW, DISP_CANVAS_H, true);
	}

	const VeilTokens *t = &state->tokens;
	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 46.0, "Displays & Top Bar");
	veilDrawTextEllipsized(c, t->fontFamily, 12.5, false, t->textSecondary, cx, 68.0, cw, "Pan & zoom the 2D canvas, drag monitors to align, and choose modes.");

	double viewH = winH - DISP_BODY_TOP - 12.0;
	double maxScroll = veilSettingsDisplaysMaxScroll(winH);

	veilCanvasPushClip(c, cx - 8.0, DISP_BODY_TOP, cw + 16.0, viewH);

	double baseY = DISP_BODY_TOP - gDisp.scroll.position;
	veilDisplayCameraRender(c, t, &gDisp.plan, &gDisp.cam, cx, baseY + DISP_CANVAS_Y, innerW, DISP_CANVAS_H);
	renderInspectorCard(c, t, cx, baseY + DISP_CARD_Y, innerW);
	renderTopBarCard(c, state, cx, baseY + DISP_BAR_Y, innerW);

	veilCanvasPopClip(c);

	if (maxScroll > 0.0)
	{
		veilUiDrawScrollbar(c, t, cx + cw - 4.0, DISP_BODY_TOP + 2.0, viewH - 4.0, (int)viewH, DISP_TOTAL_H, gDisp.scroll.position);
	}

	veilDispMenuRender(c, t, &gDisp.plan, &gDisp.menu, cx, innerW, winH, gDisp.scroll.position);
}

void veilSettingsDisplaysApplyBarHeightDrag(VeilState *state, double cx, double cw, double winH, double mx)
{
	double innerW = veilSettingsDisplaysInnerWidth(cw, winH);
	double ix = cx + 16.0;
	double iw = innerW - 32.0;
	double f = veilUiSliderFractionFromX(ix, iw, mx);
	state->config.barHeight = 26 + (int)(f * 18.0 + 0.5);
}
