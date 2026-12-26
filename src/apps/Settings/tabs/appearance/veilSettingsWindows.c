#include "veilSettingsInternal.h"
#include "state/veilState.h"
#include "veilSettingsTabs.h"
#include "veilSettingsUiHelpers.h"
#include "ui/veilUi.h"

#include <stdio.h>

#define WIN_BODY_TOP 82.0
#define WIN_SW_Y 0.0
#define WIN_SW_H 158.0
#define WIN_SNAP_Y 172.0
#define WIN_SNAP_H 152.0
#define WIN_NOTIF_Y 338.0
#define WIN_NOTIF_H 208.0
#define WIN_TOTAL_H 562.0

typedef struct
{
	double maxScroll;
	double innerW;
	double viewH;
	double ix;
	double iw;
	VeilRect viewport;
	VeilRect swCard;
	VeilRect swSeg;
	VeilRect swMinRow;
	VeilRect snapCard;
	VeilRect snapRoundRow;
	VeilRect snapGapRow;
	VeilRect snapGapSlider;
	VeilRect notifCard;
	VeilRect notifPosSeg;
	VeilRect notifTimeoutRow;
	VeilRect notifTimeoutSlider;
	VeilRect testBtn;
} WindowsLayout;

static int gHoveredRow = -1;
static bool gHoveredReset = false;
static bool gHoveredTestBtn = false;
static VeilRect gResetRect = { -1000.0, -1000.0, 0.0, 0.0 };

double veilSettingsWindowsMaxScroll(double ch)
{
	double viewH = ch - WIN_BODY_TOP - 12.0;
	if (viewH < 120.0)
	{
		viewH = 120.0;
	}
	double maxS = WIN_TOTAL_H - viewH;
	return maxS > 0.0 ? maxS : 0.0;
}

static WindowsLayout computeWindowsLayout(double cx, double cw, double ch, double scrollY)
{
	WindowsLayout lay;
	lay.maxScroll = veilSettingsWindowsMaxScroll(ch);
	lay.innerW = lay.maxScroll > 0.0 ? (cw - 10.0) : cw;
	lay.viewH = ch - WIN_BODY_TOP - 12.0;
	lay.ix = cx + 16.0;
	lay.iw = lay.innerW - 32.0;
	lay.viewport = (VeilRect){ cx, WIN_BODY_TOP, lay.innerW, lay.viewH };

	double baseY = WIN_BODY_TOP - scrollY;
	double swy = baseY + WIN_SW_Y;
	lay.swCard = (VeilRect){ cx, swy, lay.innerW, WIN_SW_H };
	lay.swSeg = (VeilRect){ lay.ix, swy + 62.0, lay.iw, 34.0 };
	lay.swMinRow = (VeilRect){ cx, swy + 102.0, lay.innerW, 50.0 };

	double sny = baseY + WIN_SNAP_Y;
	lay.snapCard = (VeilRect){ cx, sny, lay.innerW, WIN_SNAP_H };
	lay.snapRoundRow = (VeilRect){ cx, sny + 40.0, lay.innerW, 50.0 };
	lay.snapGapRow = (VeilRect){ cx, sny + 98.0, lay.innerW, 50.0 };
	lay.snapGapSlider = (VeilRect){ lay.ix, sny + 118.0, lay.iw, 30.0 };

	double ny = baseY + WIN_NOTIF_Y;
	lay.notifCard = (VeilRect){ cx, ny, lay.innerW, WIN_NOTIF_H };
	lay.notifPosSeg = (VeilRect){ lay.ix, ny + 62.0, lay.iw, 34.0 };
	lay.notifTimeoutRow = (VeilRect){ cx, ny + 108.0, lay.innerW, 50.0 };
	lay.notifTimeoutSlider = (VeilRect){ lay.ix, ny + 128.0, lay.iw, 30.0 };
	double btnW = lay.iw < 210.0 ? lay.iw : 196.0;
	lay.testBtn = (VeilRect){ lay.ix, ny + 162.0, btnW, 34.0 };

	return lay;
}

void veilSettingsRenderWindows(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw, double ch, double scrollY)
{
	const VeilTokens *t = &state->tokens;
	veilSettingsDrawPageHeader(
		c,
		t,
		cx,
		cw,
		"Windows & Notifications",
		"Configure Alt+Tab switcher, snapping geometry, and desktop notifications.",
		"Reset Defaults",
		gHoveredReset,
		&gResetRect
	);

	WindowsLayout lay = computeWindowsLayout(cx, cw, ch, scrollY);
	veilCanvasPushClip(c, cx - 8.0, WIN_BODY_TOP, cw + 16.0, lay.viewH);

	veilSettingsDrawSectionCard(c, t, lay.swCard.x, lay.swCard.y, lay.swCard.w, lay.swCard.h, "Alt+Tab Switcher");
	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, lay.ix, lay.swCard.y + 54.0, "Displays");
	static const char *swMonOpts[2] = { "All Displays", "Active Display" };
	double swMonPress = anim->pressedSegKind == DRAG_SEG_SW_MON ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, lay.swSeg.x, lay.swSeg.y, lay.swSeg.w, lay.swSeg.h, swMonOpts, 2, anim->switcherAllMonitors.value, anim->switcherAllMonitors.velocity, false, true, swMonPress);
	veilSettingsDrawToggleRow(c, t, lay.swMinRow.x, lay.swMinRow.y, lay.swMinRow.w, lay.swMinRow.h, "Include Minimized Windows", "Show minimized window cards in the switcher.", anim->switcherShowMinimized.value, anim->switcherShowMinimized.velocity, gHoveredRow == 0, false);

	veilSettingsDrawSectionCard(c, t, lay.snapCard.x, lay.snapCard.y, lay.snapCard.w, lay.snapCard.h, "Window Snapping");
	veilSettingsDrawToggleRow(c, t, lay.snapRoundRow.x, lay.snapRoundRow.y, lay.snapRoundRow.w, lay.snapRoundRow.h, "Round Snapped Windows", "Keep rounded corners when snapped to an edge or corner.", anim->snapRoundedCorners.value, anim->snapRoundedCorners.velocity, gHoveredRow == 1, true);
	char gapStr[24];
	snprintf(gapStr, sizeof(gapStr), "%d px", state->config.snapGap);
	veilSettingsDrawSliderRow(c, t, lay.snapGapRow.x, lay.snapGapRow.y, lay.snapGapRow.w, "Snap Gap", gapStr, (double)state->config.snapGap / 20.0, !state->config.snapRoundedCorners);

	veilSettingsDrawSectionCard(c, t, lay.notifCard.x, lay.notifCard.y, lay.notifCard.w, lay.notifCard.h, "Notifications");
	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, lay.ix, lay.notifCard.y + 54.0, "Position");
	static const char *posOpts[4] = { "Top Right", "Top Left", "Bottom Right", "Bottom Left" };
	double posPress = anim->pressedSegKind == DRAG_SEG_NOTIFY_POS ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, lay.notifPosSeg.x, lay.notifPosSeg.y, lay.notifPosSeg.w, lay.notifPosSeg.h, posOpts, 4, anim->notifyPosition.value, anim->notifyPosition.velocity, false, true, posPress);

	char durStr[24];
	snprintf(durStr, sizeof(durStr), "%d s", state->config.notifyTimeoutSec);
	veilSettingsDrawSliderRow(c, t, lay.notifTimeoutRow.x, lay.notifTimeoutRow.y, lay.notifTimeoutRow.w, "Auto-Dismiss Duration", durStr, (double)(state->config.notifyTimeoutSec - 2) / 13.0, false);

	veilUiDrawButton(c, t, lay.testBtn, "Send Test Notification", VEIL_BTN_SECONDARY, false, VEIL_ICON_LOGO, gHoveredTestBtn, false);

	veilCanvasPopClip(c);
	if (lay.maxScroll > 0.0)
	{
		veilUiDrawScrollbar(c, t, cx + cw - 4.0, WIN_BODY_TOP + 2.0, lay.viewH - 4.0, (int)lay.viewH, WIN_TOTAL_H, scrollY);
	}
}

bool veilSettingsWindowsClick(VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY)
{
	if (veilUiRectContains(gResetRect, mx, my))
	{
		state->config.switcherAllMonitors = true;
		state->config.switcherShowMinimized = true;
		state->config.snapRoundedCorners = false;
		state->config.snapGap = 6;
		state->config.notifyPosition = VEIL_NOTIFY_TOP_RIGHT;
		state->config.notifyTimeoutSec = 5;
		veilSettingsSaveConfig(state, "reset windows");
		state->needsThemeApply = true;
		state->needsRedraw = true;
		return true;
	}

	WindowsLayout lay = computeWindowsLayout(cx, cw, ch, scrollY);
	if (!veilUiRectContains(lay.viewport, mx, my))
	{
		return false;
	}

	if (veilUiRectContains(lay.swSeg, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_SEG_SW_MON, mx);
		return true;
	}
	if (veilUiRectContains(lay.swMinRow, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_SW_MIN, mx);
		return true;
	}
	if (veilUiRectContains(lay.snapRoundRow, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_SNAP_ROUND, mx);
		return true;
	}
	if (state->config.snapRoundedCorners && veilUiRectContains(lay.snapGapSlider, mx, my))
	{
		veilSettingsRuntime()->drag = DRAG_SNAP_GAP;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (veilUiRectContains(lay.notifPosSeg, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_SEG_NOTIFY_POS, mx);
		return true;
	}
	if (veilUiRectContains(lay.notifTimeoutSlider, mx, my))
	{
		veilSettingsRuntime()->drag = DRAG_NOTIFY_TIMEOUT;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (veilUiRectContains(lay.testBtn, mx, my))
	{
		veilSettingsSendIpc("notify-test");
		return true;
	}
	return false;
}

bool veilSettingsWindowsMouseMove(double cx, double cw, double ch, double mx, double my, double scrollY)
{
	bool nextReset = veilUiRectContains(gResetRect, mx, my);
	int nextRow = -1;
	bool nextTest = false;
	WindowsLayout lay = computeWindowsLayout(cx, cw, ch, scrollY);
	if (veilUiRectContains(lay.viewport, mx, my))
	{
		if (veilUiRectContains(lay.swMinRow, mx, my))
		{
			nextRow = 0;
		}
		else if (veilUiRectContains(lay.snapRoundRow, mx, my))
		{
			nextRow = 1;
		}
		else if (veilUiRectContains(lay.testBtn, mx, my))
		{
			nextTest = true;
		}
	}
	bool changed = (nextReset != gHoveredReset || nextRow != gHoveredRow || nextTest != gHoveredTestBtn);
	gHoveredReset = nextReset;
	gHoveredRow = nextRow;
	gHoveredTestBtn = nextTest;
	return changed;
}

VeilCursorKind veilSettingsWindowsCursorAt(const VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY)
{
	if (veilUiRectContains(gResetRect, mx, my))
	{
		return VEIL_CURSOR_HAND;
	}
	WindowsLayout lay = computeWindowsLayout(cx, cw, ch, scrollY);
	if (!veilUiRectContains(lay.viewport, mx, my))
	{
		return VEIL_CURSOR_DEFAULT;
	}
	if (veilUiRectContains(lay.swSeg, mx, my) ||
		veilUiRectContains(lay.swMinRow, mx, my) ||
		veilUiRectContains(lay.snapRoundRow, mx, my) ||
		(state->config.snapRoundedCorners && veilUiRectContains(lay.snapGapSlider, mx, my)) ||
		veilUiRectContains(lay.notifPosSeg, mx, my) ||
		veilUiRectContains(lay.notifTimeoutSlider, mx, my) ||
		veilUiRectContains(lay.testBtn, mx, my))
	{
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_DEFAULT;
}
