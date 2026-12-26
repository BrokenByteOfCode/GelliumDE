#include "veilSettingsInternal.h"
#include "state/veilState.h"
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

typedef struct
{
	double maxScroll;
	double innerW;
	double viewH;
	double ix;
	double iw;
	VeilRect viewport;
	VeilRect sizeCard;
	VeilRect magToggleRow;
	VeilRect magScaleRow;
	VeilRect magScaleSlider;
	VeilRect iconSizeRow;
	VeilRect iconSizeSlider;
	VeilRect visCard;
	VeilRect visSeg;
	VeilRect placeSeg;
	VeilRect scopeSeg;
	VeilRect shortCard;
	VeilRect superNumRow;
} DockLayout;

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

static DockLayout computeDockLayout(double cx, double cw, double ch, double scrollY)
{
	DockLayout lay;
	lay.maxScroll = veilSettingsDockMaxScroll(ch);
	lay.innerW = lay.maxScroll > 0.0 ? (cw - 10.0) : cw;
	lay.viewH = ch - DOCK_BODY_TOP - 12.0;
	lay.ix = cx + 16.0;
	lay.iw = lay.innerW - 32.0;
	lay.viewport = (VeilRect){ cx, DOCK_BODY_TOP, lay.innerW, lay.viewH };

	double baseY = DOCK_BODY_TOP - scrollY;
	double sy = baseY + DOCK_SIZE_Y;
	lay.sizeCard = (VeilRect){ cx, sy, lay.innerW, DOCK_SIZE_H };
	lay.magToggleRow = (VeilRect){ cx, sy + 40.0, lay.innerW, 50.0 };
	lay.magScaleRow = (VeilRect){ cx, sy + 98.0, lay.innerW, 50.0 };
	lay.magScaleSlider = (VeilRect){ lay.ix, sy + 118.0, lay.iw, 30.0 };
	lay.iconSizeRow = (VeilRect){ cx, sy + 150.0, lay.innerW, 50.0 };
	lay.iconSizeSlider = (VeilRect){ lay.ix, sy + 170.0, lay.iw, 30.0 };

	double vy = baseY + DOCK_VIS_Y;
	lay.visCard = (VeilRect){ cx, vy, lay.innerW, DOCK_VIS_H };
	lay.visSeg = (VeilRect){ lay.ix, vy + 62.0, lay.iw, 34.0 };
	lay.placeSeg = (VeilRect){ lay.ix, vy + 124.0, lay.iw, 34.0 };
	lay.scopeSeg = (VeilRect){ lay.ix, vy + 186.0, lay.iw, 34.0 };

	double ky = baseY + DOCK_SHORT_Y;
	lay.shortCard = (VeilRect){ cx, ky, lay.innerW, DOCK_SHORT_H };
	lay.superNumRow = (VeilRect){ cx, ky + 40.0, lay.innerW, 50.0 };

	return lay;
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

	DockLayout lay = computeDockLayout(cx, cw, ch, scrollY);
	veilCanvasPushClip(c, cx - 8.0, DOCK_BODY_TOP, cw + 16.0, lay.viewH);

	veilSettingsDrawSectionCard(c, t, lay.sizeCard.x, lay.sizeCard.y, lay.sizeCard.w, lay.sizeCard.h, "Sizing & Magnification");
	veilSettingsDrawToggleRow(c, t, lay.magToggleRow.x, lay.magToggleRow.y, lay.magToggleRow.w, lay.magToggleRow.h, "Icon Magnification", "Scale dock items smoothly near the pointer.", anim->dockMagnify.value, anim->dockMagnify.velocity, gHoveredRow == 0, true);

	char magStr[32];
	snprintf(magStr, sizeof(magStr), "%.2fx", state->config.dockMagnifyScale);
	veilSettingsDrawSliderRow(c, t, lay.magScaleRow.x, lay.magScaleRow.y, lay.magScaleRow.w, "Magnification Scale", magStr, (state->config.dockMagnifyScale - 1.0) / 0.75, !state->config.dockMagnify);

	char szStr[32];
	snprintf(szStr, sizeof(szStr), corbanI18nGetCurrent("%d px"), state->config.dockIconSize);
	veilSettingsDrawSliderRow(c, t, lay.iconSizeRow.x, lay.iconSizeRow.y, lay.iconSizeRow.w, "Base Icon Size", szStr, (double)(state->config.dockIconSize - 34) / 30.0, false);

	veilSettingsDrawSectionCard(c, t, lay.visCard.x, lay.visCard.y, lay.visCard.w, lay.visCard.h, "Visibility & Displays");
	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, lay.ix, lay.visCard.y + 54.0, "Dock Visibility");
	static const char *visOpts[3] = { "Always", "Intelligent", "Auto-Hide" };
	double visPress = anim->pressedSegKind == DRAG_SEG_DOCK_VIS ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, lay.visSeg.x, lay.visSeg.y, lay.visSeg.w, lay.visSeg.h, visOpts, 3, anim->dockVisibility.value, anim->dockVisibility.velocity, false, true, visPress);

	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, lay.ix, lay.visCard.y + 116.0, "Multi-Monitor Placement");
	static const char *dockOpts[3] = { "Follow Cursor", "Primary Only", "All Monitors" };
	double placePress = anim->pressedSegKind == DRAG_SEG_DOCK_PLACE ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, lay.placeSeg.x, lay.placeSeg.y, lay.placeSeg.w, lay.placeSeg.h, dockOpts, 3, anim->dockPlacement.value, anim->dockPlacement.velocity, false, true, placePress);

	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, lay.ix, lay.visCard.y + 178.0, "Running Windows Scope");
	static const char *dockMonOpts[2] = { "All Displays", "This Display Only" };
	double dockMonPress = anim->pressedSegKind == DRAG_SEG_DOCK_MON ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, lay.scopeSeg.x, lay.scopeSeg.y, lay.scopeSeg.w, lay.scopeSeg.h, dockMonOpts, 2, anim->dockAllMonitors.value, anim->dockAllMonitors.velocity, false, true, dockMonPress);

	veilSettingsDrawSectionCard(c, t, lay.shortCard.x, lay.shortCard.y, lay.shortCard.w, lay.shortCard.h, "Shortcuts");
	veilSettingsDrawToggleRow(c, t, lay.superNumRow.x, lay.superNumRow.y, lay.superNumRow.w, lay.superNumRow.h, "React to Super + Number", "Launch or focus dock apps using Super + 1 through 0.", anim->dockSuperNumbers.value, anim->dockSuperNumbers.velocity, gHoveredRow == 1, false);

	veilCanvasPopClip(c);
	if (lay.maxScroll > 0.0)
	{
		veilUiDrawScrollbar(c, t, cx + cw - 4.0, DOCK_BODY_TOP + 2.0, lay.viewH - 4.0, (int)lay.viewH, DOCK_TOTAL_H, scrollY);
	}
}

bool veilSettingsDockClick(VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY)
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

	DockLayout lay = computeDockLayout(cx, cw, ch, scrollY);
	if (!veilUiRectContains(lay.viewport, mx, my))
	{
		return false;
	}

	if (veilUiRectContains(lay.magToggleRow, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_DOCK_MAG, mx);
		return true;
	}
	if (state->config.dockMagnify && veilUiRectContains(lay.magScaleSlider, mx, my))
	{
		veilSettingsRuntime()->drag = DRAG_MAG_SCALE;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (veilUiRectContains(lay.iconSizeSlider, mx, my))
	{
		veilSettingsRuntime()->drag = DRAG_ICON_SIZE;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (veilUiRectContains(lay.visSeg, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_SEG_DOCK_VIS, mx);
		return true;
	}
	if (veilUiRectContains(lay.placeSeg, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_SEG_DOCK_PLACE, mx);
		return true;
	}
	if (veilUiRectContains(lay.scopeSeg, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_SEG_DOCK_MON, mx);
		return true;
	}
	if (veilUiRectContains(lay.superNumRow, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_DOCK_SUPER_NUMBERS, mx);
		return true;
	}
	return false;
}

bool veilSettingsDockMouseMove(double cx, double cw, double ch, double mx, double my, double scrollY)
{
	bool nextReset = veilUiRectContains(gResetRect, mx, my);
	int nextRow = -1;
	DockLayout lay = computeDockLayout(cx, cw, ch, scrollY);
	if (veilUiRectContains(lay.viewport, mx, my))
	{
		if (veilUiRectContains(lay.magToggleRow, mx, my))
		{
			nextRow = 0;
		}
		else if (veilUiRectContains(lay.superNumRow, mx, my))
		{
			nextRow = 1;
		}
	}
	bool changed = (nextReset != gHoveredReset || nextRow != gHoveredRow);
	gHoveredReset = nextReset;
	gHoveredRow = nextRow;
	return changed;
}

VeilCursorKind veilSettingsDockCursorAt(const VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY)
{
	if (veilUiRectContains(gResetRect, mx, my))
	{
		return VEIL_CURSOR_HAND;
	}
	DockLayout lay = computeDockLayout(cx, cw, ch, scrollY);
	if (!veilUiRectContains(lay.viewport, mx, my))
	{
		return VEIL_CURSOR_DEFAULT;
	}
	if (veilUiRectContains(lay.magToggleRow, mx, my) ||
		(state->config.dockMagnify && veilUiRectContains(lay.magScaleSlider, mx, my)) ||
		veilUiRectContains(lay.iconSizeSlider, mx, my) ||
		veilUiRectContains(lay.visSeg, mx, my) ||
		veilUiRectContains(lay.placeSeg, mx, my) ||
		veilUiRectContains(lay.scopeSeg, mx, my) ||
		veilUiRectContains(lay.superNumRow, mx, my))
	{
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_DEFAULT;
}
