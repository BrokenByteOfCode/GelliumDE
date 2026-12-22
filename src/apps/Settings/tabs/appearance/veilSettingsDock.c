#include "veilSettingsInternal.h"
#include "veilSettingsTabs.h"
#include "veilSettingsUiHelpers.h"
#include "services/theme/veilKeysSync.h"
#include "ui/veilUi.h"

#include <stdio.h>

#define DOCK_BODY_TOP 82.0
#define DOCK_SIZE_Y 0.0
#define DOCK_SIZE_H 206.0
#define DOCK_VIS_Y 220.0
#define DOCK_VIS_H 232.0
#define DOCK_SHORT_Y 466.0
#define DOCK_SHORT_H 94.0
#define DOCK_TOTAL_H 576.0

static int gHoveredRow = -1;
static bool gHoveredReset = false;
static VeilRect gResetRect = { -1000.0, -1000.0, 0.0, 0.0 };

double veilSettingsDockMaxScroll(double ch)
{
	double viewH = ch - DOCK_BODY_TOP - 12.0;
	if (viewH < 120.0)
	{
		viewH = 120.0;
	}
	double maxS = DOCK_TOTAL_H - viewH;
	return maxS > 0.0 ? maxS : 0.0;
}

void veilSettingsRenderDock(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw, double ch, double scrollY)
{
	const VeilTokens *t = &state->tokens;
	veilSettingsDrawPageHeader(
		c,
		t,
		cx,
		cw,
		"Dock",
		"Customize icon sizing, magnification, visibility, and display placement.",
		"Reset Defaults",
		gHoveredReset,
		&gResetRect
	);

	double maxScroll = veilSettingsDockMaxScroll(ch);
	double innerW = maxScroll > 0.0 ? (cw - 10.0) : cw;
	double viewH = ch - DOCK_BODY_TOP - 12.0;

	veilCanvasPushClip(c, cx - 8.0, DOCK_BODY_TOP, cw + 16.0, viewH);
	double baseY = DOCK_BODY_TOP - scrollY;
	double ix = cx + 16.0;
	double iw = innerW - 32.0;

	double sy = baseY + DOCK_SIZE_Y;
	veilSettingsDrawSectionCard(c, t, cx, sy, innerW, DOCK_SIZE_H, "Sizing & Magnification");
	veilSettingsDrawToggleRow(c, t, cx, sy + 40.0, innerW, 50.0, "Icon Magnification", "Scale dock items smoothly near the pointer.", anim->dockMagnify.value, anim->dockMagnify.velocity, gHoveredRow == 0, true);

	char magStr[32];
	snprintf(magStr, sizeof(magStr), "%.2fx", state->config.dockMagnifyScale);
	veilSettingsDrawSliderRow(c, t, cx, sy + 98.0, innerW, "Magnification Scale", magStr, (state->config.dockMagnifyScale - 1.0) / 0.75, !state->config.dockMagnify);

	char szStr[32];
	snprintf(szStr, sizeof(szStr), corbanI18nGetCurrent("%d px"), state->config.dockIconSize);
	veilSettingsDrawSliderRow(c, t, cx, sy + 150.0, innerW, "Base Icon Size", szStr, (double)(state->config.dockIconSize - 34) / 30.0, false);

	double vy = baseY + DOCK_VIS_Y;
	veilSettingsDrawSectionCard(c, t, cx, vy, innerW, DOCK_VIS_H, "Visibility & Displays");
	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, ix, vy + 54.0, "Dock Visibility");
	static const char *visOpts[3] = { "Always", "Intelligent", "Auto-Hide" };
	double visPress = anim->pressedSegKind == DRAG_SEG_DOCK_VIS ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, ix, vy + 62.0, iw, 34.0, visOpts, 3, anim->dockVisibility.value, anim->dockVisibility.velocity, false, true, visPress);

	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, ix, vy + 116.0, "Multi-Monitor Placement");
	static const char *dockOpts[3] = { "Follow Cursor", "Primary Only", "All Monitors" };
	double placePress = anim->pressedSegKind == DRAG_SEG_DOCK_PLACE ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, ix, vy + 124.0, iw, 34.0, dockOpts, 3, anim->dockPlacement.value, anim->dockPlacement.velocity, false, true, placePress);

	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, ix, vy + 178.0, "Running Windows Scope");
	static const char *dockMonOpts[2] = { "All Displays", "This Display Only" };
	double dockMonPress = anim->pressedSegKind == DRAG_SEG_DOCK_MON ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, ix, vy + 186.0, iw, 34.0, dockMonOpts, 2, anim->dockAllMonitors.value, anim->dockAllMonitors.velocity, false, true, dockMonPress);

	double ky = baseY + DOCK_SHORT_Y;
	veilSettingsDrawSectionCard(c, t, cx, ky, innerW, DOCK_SHORT_H, "Shortcuts");
	veilSettingsDrawToggleRow(c, t, cx, ky + 40.0, innerW, 50.0, "React to Super + Number", "Launch or focus dock apps using Super + 1 through 0.", anim->dockSuperNumbers.value, anim->dockSuperNumbers.velocity, gHoveredRow == 1, false);

	veilCanvasPopClip(c);
	if (maxScroll > 0.0)
	{
		veilUiDrawScrollbar(c, t, cx + cw - 4.0, DOCK_BODY_TOP + 2.0, viewH - 4.0, (int)viewH, DOCK_TOTAL_H, scrollY);
	}
}

bool veilSettingsDockClick(VeilState *state, double cx, double cw, double mx, double my, double scrollY)
{
	if (veilUiRectContains(gResetRect, mx, my))
	{
		state->config.dockMagnify = true;
		state->config.dockMagnifyScale = 1.48;
		state->config.dockIconSize = 46;
		state->config.dockVisibility = VEIL_DOCK_VIS_INTELLIGENT;
		state->config.dockPlacement = VEIL_DOCK_FOLLOW_CURSOR;
		state->config.dockAllMonitors = true;
		state->config.dockSuperNumbers = true;
		veilSettingsSaveConfig(state, "reset dock");
		veilKeysSyncWrite(&state->config);
		state->needsDockRebuild = true;
		state->needsRedraw = true;
		return true;
	}
	if (my < DOCK_BODY_TOP || mx < cx || mx > cx + cw)
	{
		return false;
	}

	double ly = (my - DOCK_BODY_TOP) + scrollY;
	double ix = cx + 16.0;
	double iw = cw - 32.0;

	if (ly >= DOCK_SIZE_Y + 40.0 && ly <= DOCK_SIZE_Y + 90.0)
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_DOCK_MAG, mx);
		return true;
	}
	if (state->config.dockMagnify && ly >= DOCK_SIZE_Y + 118.0 && ly <= DOCK_SIZE_Y + 148.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsRuntime()->drag = DRAG_MAG_SCALE;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (ly >= DOCK_SIZE_Y + 170.0 && ly <= DOCK_SIZE_Y + 200.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsRuntime()->drag = DRAG_ICON_SIZE;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (ly >= DOCK_VIS_Y + 62.0 && ly <= DOCK_VIS_Y + 96.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsBeginControlDrag(DRAG_SEG_DOCK_VIS, mx);
		return true;
	}
	if (ly >= DOCK_VIS_Y + 124.0 && ly <= DOCK_VIS_Y + 158.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsBeginControlDrag(DRAG_SEG_DOCK_PLACE, mx);
		return true;
	}
	if (ly >= DOCK_VIS_Y + 186.0 && ly <= DOCK_VIS_Y + 220.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsBeginControlDrag(DRAG_SEG_DOCK_MON, mx);
		return true;
	}
	if (ly >= DOCK_SHORT_Y + 40.0 && ly <= DOCK_SHORT_Y + 90.0)
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_DOCK_SUPER_NUMBERS, mx);
		return true;
	}
	return false;
}

bool veilSettingsDockMouseMove(double cx, double cw, double mx, double my, double scrollY)
{
	bool nextReset = veilUiRectContains(gResetRect, mx, my);
	int nextRow = -1;
	if (my >= DOCK_BODY_TOP && mx >= cx && mx <= cx + cw)
	{
		double ly = (my - DOCK_BODY_TOP) + scrollY;
		if (ly >= DOCK_SIZE_Y + 40.0 && ly <= DOCK_SIZE_Y + 90.0)
		{
			nextRow = 0;
		}
		else if (ly >= DOCK_SHORT_Y + 40.0 && ly <= DOCK_SHORT_Y + 90.0)
		{
			nextRow = 1;
		}
	}
	bool changed = (nextReset != gHoveredReset || nextRow != gHoveredRow);
	gHoveredReset = nextReset;
	gHoveredRow = nextRow;
	return changed;
}

VeilCursorKind veilSettingsDockCursorAt(const VeilState *state, double cx, double cw, double mx, double my, double scrollY)
{
	if (veilUiRectContains(gResetRect, mx, my))
	{
		return VEIL_CURSOR_HAND;
	}
	if (my < DOCK_BODY_TOP || mx < cx || mx > cx + cw)
	{
		return VEIL_CURSOR_DEFAULT;
	}
	double ly = (my - DOCK_BODY_TOP) + scrollY;
	if ((ly >= DOCK_SIZE_Y + 40.0 && ly <= DOCK_SIZE_Y + 90.0) ||
		(state->config.dockMagnify && ly >= DOCK_SIZE_Y + 118.0 && ly <= DOCK_SIZE_Y + 148.0) ||
		(ly >= DOCK_SIZE_Y + 170.0 && ly <= DOCK_SIZE_Y + 200.0) ||
		(ly >= DOCK_VIS_Y + 62.0 && ly <= DOCK_VIS_Y + 96.0) ||
		(ly >= DOCK_VIS_Y + 124.0 && ly <= DOCK_VIS_Y + 158.0) ||
		(ly >= DOCK_VIS_Y + 186.0 && ly <= DOCK_VIS_Y + 220.0) ||
		(ly >= DOCK_SHORT_Y + 40.0 && ly <= DOCK_SHORT_Y + 90.0))
	{
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_DEFAULT;
}
