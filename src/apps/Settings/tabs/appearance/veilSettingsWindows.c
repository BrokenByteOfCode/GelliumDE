#include "veilSettingsInternal.h"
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

	double maxScroll = veilSettingsWindowsMaxScroll(ch);
	double innerW = maxScroll > 0.0 ? (cw - 10.0) : cw;
	double viewH = ch - WIN_BODY_TOP - 12.0;

	veilCanvasPushClip(c, cx - 8.0, WIN_BODY_TOP, cw + 16.0, viewH);
	double baseY = WIN_BODY_TOP - scrollY;
	double ix = cx + 16.0;
	double iw = innerW - 32.0;

	double swy = baseY + WIN_SW_Y;
	veilSettingsDrawSectionCard(c, t, cx, swy, innerW, WIN_SW_H, "Alt+Tab Switcher");
	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, ix, swy + 54.0, "Displays");
	static const char *swMonOpts[2] = { "All Displays", "Active Display" };
	double swMonPress = anim->pressedSegKind == DRAG_SEG_SW_MON ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, ix, swy + 62.0, iw, 34.0, swMonOpts, 2, anim->switcherAllMonitors.value, anim->switcherAllMonitors.velocity, false, true, swMonPress);
	veilSettingsDrawToggleRow(c, t, cx, swy + 102.0, innerW, 50.0, "Include Minimized Windows", "Show minimized window cards in the switcher.", anim->switcherShowMinimized.value, anim->switcherShowMinimized.velocity, gHoveredRow == 0, false);

	double sny = baseY + WIN_SNAP_Y;
	veilSettingsDrawSectionCard(c, t, cx, sny, innerW, WIN_SNAP_H, "Window Snapping");
	veilSettingsDrawToggleRow(c, t, cx, sny + 40.0, innerW, 50.0, "Round Snapped Windows", "Keep rounded corners when snapped to an edge or corner.", anim->snapRoundedCorners.value, anim->snapRoundedCorners.velocity, gHoveredRow == 1, true);
	char gapStr[24];
	snprintf(gapStr, sizeof(gapStr), "%d px", state->config.snapGap);
	veilSettingsDrawSliderRow(c, t, cx, sny + 98.0, innerW, "Snap Gap", gapStr, (double)state->config.snapGap / 20.0, !state->config.snapRoundedCorners);

	double ny = baseY + WIN_NOTIF_Y;
	veilSettingsDrawSectionCard(c, t, cx, ny, innerW, WIN_NOTIF_H, "Notifications");
	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, ix, ny + 54.0, "Position");
	static const char *posOpts[4] = { "Top Right", "Top Left", "Bottom Right", "Bottom Left" };
	double posPress = anim->pressedSegKind == DRAG_SEG_NOTIFY_POS ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, ix, ny + 62.0, iw, 34.0, posOpts, 4, anim->notifyPosition.value, anim->notifyPosition.velocity, false, true, posPress);

	char durStr[24];
	snprintf(durStr, sizeof(durStr), "%d s", state->config.notifyTimeoutSec);
	veilSettingsDrawSliderRow(c, t, cx, ny + 108.0, innerW, "Auto-Dismiss Duration", durStr, (double)(state->config.notifyTimeoutSec - 2) / 13.0, false);

	double btnW = iw < 210.0 ? iw : 196.0;
	veilUiDrawButton(c, t, (VeilRect){ ix, ny + 162.0, btnW, 34.0 }, "Send Test Notification", VEIL_BTN_SECONDARY, false, VEIL_ICON_LOGO, gHoveredTestBtn, false);

	veilCanvasPopClip(c);
	if (maxScroll > 0.0)
	{
		veilUiDrawScrollbar(c, t, cx + cw - 4.0, WIN_BODY_TOP + 2.0, viewH - 4.0, (int)viewH, WIN_TOTAL_H, scrollY);
	}
}

bool veilSettingsWindowsClick(VeilState *state, double cx, double cw, double mx, double my, double scrollY)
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
	if (my < WIN_BODY_TOP || mx < cx || mx > cx + cw)
	{
		return false;
	}

	double ly = (my - WIN_BODY_TOP) + scrollY;
	double ix = cx + 16.0;
	double iw = cw - 32.0;

	if (ly >= WIN_SW_Y + 62.0 && ly <= WIN_SW_Y + 96.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsBeginControlDrag(DRAG_SEG_SW_MON, mx);
		return true;
	}
	if (ly >= WIN_SW_Y + 102.0 && ly <= WIN_SW_Y + 152.0)
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_SW_MIN, mx);
		return true;
	}
	if (ly >= WIN_SNAP_Y + 40.0 && ly <= WIN_SNAP_Y + 90.0)
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_SNAP_ROUND, mx);
		return true;
	}
	if (state->config.snapRoundedCorners && ly >= WIN_SNAP_Y + 118.0 && ly <= WIN_SNAP_Y + 148.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsRuntime()->drag = DRAG_SNAP_GAP;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (ly >= WIN_NOTIF_Y + 62.0 && ly <= WIN_NOTIF_Y + 96.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsBeginControlDrag(DRAG_SEG_NOTIFY_POS, mx);
		return true;
	}
	if (ly >= WIN_NOTIF_Y + 128.0 && ly <= WIN_NOTIF_Y + 158.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsRuntime()->drag = DRAG_NOTIFY_TIMEOUT;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	double btnW = iw < 210.0 ? iw : 196.0;
	if (ly >= WIN_NOTIF_Y + 162.0 && ly <= WIN_NOTIF_Y + 196.0 && mx >= ix && mx <= ix + btnW)
	{
		veilSettingsSendIpc("notify-test");
		return true;
	}
	return false;
}

bool veilSettingsWindowsMouseMove(double cx, double cw, double mx, double my, double scrollY)
{
	bool nextReset = veilUiRectContains(gResetRect, mx, my);
	int nextRow = -1;
	bool nextTest = false;
	if (my >= WIN_BODY_TOP && mx >= cx && mx <= cx + cw)
	{
		double ly = (my - WIN_BODY_TOP) + scrollY;
		double ix = cx + 16.0;
		double iw = cw - 32.0;
		double btnW = iw < 210.0 ? iw : 196.0;
		if (ly >= WIN_SW_Y + 102.0 && ly <= WIN_SW_Y + 152.0)
		{
			nextRow = 0;
		}
		else if (ly >= WIN_SNAP_Y + 40.0 && ly <= WIN_SNAP_Y + 90.0)
		{
			nextRow = 1;
		}
		else if (ly >= WIN_NOTIF_Y + 162.0 && ly <= WIN_NOTIF_Y + 196.0 && mx >= ix && mx <= ix + btnW)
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

VeilCursorKind veilSettingsWindowsCursorAt(const VeilState *state, double cx, double cw, double mx, double my, double scrollY)
{
	if (veilUiRectContains(gResetRect, mx, my))
	{
		return VEIL_CURSOR_HAND;
	}
	if (my < WIN_BODY_TOP || mx < cx || mx > cx + cw)
	{
		return VEIL_CURSOR_DEFAULT;
	}
	double ly = (my - WIN_BODY_TOP) + scrollY;
	if ((ly >= WIN_SW_Y + 62.0 && ly <= WIN_SW_Y + 96.0) ||
		(ly >= WIN_SW_Y + 102.0 && ly <= WIN_SW_Y + 152.0) ||
		(ly >= WIN_SNAP_Y + 40.0 && ly <= WIN_SNAP_Y + 90.0) ||
		(state->config.snapRoundedCorners && ly >= WIN_SNAP_Y + 118.0 && ly <= WIN_SNAP_Y + 148.0) ||
		(ly >= WIN_NOTIF_Y + 62.0 && ly <= WIN_NOTIF_Y + 96.0) ||
		(ly >= WIN_NOTIF_Y + 128.0 && ly <= WIN_NOTIF_Y + 158.0) ||
		(ly >= WIN_NOTIF_Y + 162.0 && ly <= WIN_NOTIF_Y + 196.0))
	{
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_DEFAULT;
}
