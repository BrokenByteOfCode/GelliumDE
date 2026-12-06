#include "veilSettingsInternal.h"
#include "veilSettingsTabs.h"
#include "ui/veilUi.h"

#include <stdio.h>

void veilSettingsRenderDock(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw)
{
	const VeilTokens *t = &state->tokens;
	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 46.0, "Dock");
	veilDrawTextEllipsized(c, t->fontFamily, 12.5, false, t->textSecondary, cx, 68.0, cw, "Customize icon sizing, magnification, visibility, and display placement.");

	veilUiDrawToggleCard(
		c,
		t,
		(VeilRect){ cx, 94.0, cw, 56.0 },
		"Icon Magnification",
		"Scale dock items smoothly near the pointer.",
		anim->dockMagnify.value,
		anim->dockMagnify.velocity
	);

	char magStr[32];
	snprintf(magStr, sizeof(magStr), "%.2fx", state->config.dockMagnifyScale);
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, 180.0, "Magnification Scale");
	double mw = veilDrawMeasureText(c, t->fontFamily, 12.5, false, magStr);
	veilDrawText(c, t->fontFamily, 12.5, false, t->textSecondary, cx + cw - mw, 180.0, magStr);
	veilDrawSlider(c, t, cx, 192.0, cw, 24.0, (state->config.dockMagnifyScale - 1.0) / 0.75);

	char szStr[32];
	snprintf(szStr, sizeof(szStr), corbanI18nGetCurrent("%d px"), state->config.dockIconSize);
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, 248.0, "Base Icon Size");
	double sw = veilDrawMeasureText(c, t->fontFamily, 12.5, false, szStr);
	veilDrawText(c, t->fontFamily, 12.5, false, t->textSecondary, cx + cw - sw, 248.0, szStr);
	veilDrawSlider(c, t, cx, 260.0, cw, 24.0, (double)(state->config.dockIconSize - 34) / 30.0);

	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, 314.0, "Dock Visibility");
	static const char *visOpts[3] = { "Always", "Intelligent", "Auto-Hide" };
	double visPress = anim->pressedSegKind == DRAG_SEG_DOCK_VIS ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, cx, 326.0, cw, 38.0, visOpts, 3, anim->dockVisibility.value, anim->dockVisibility.velocity, false, false, visPress);

	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, 396.0, "Multi-Monitor Placement");
	static const char *dockOpts[3] = { "Follow Cursor", "Primary Only", "All Monitors" };
	double placePress = anim->pressedSegKind == DRAG_SEG_DOCK_PLACE ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, cx, 408.0, cw, 38.0, dockOpts, 3, anim->dockPlacement.value, anim->dockPlacement.velocity, false, false, placePress);

	veilUiDrawToggleCard(
		c,
		t,
		(VeilRect){ cx, 464.0, cw, 56.0 },
		"React to Super + <number>",
		"Opens app from dock in number order from 1 to 0",
		anim->dockSuperNumbers.value,
		anim->dockSuperNumbers.velocity
	);
}

void veilSettingsRenderWindows(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw)
{
	const VeilTokens *t = &state->tokens;
	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 46.0, "Windows & Switcher");
	veilDrawTextEllipsized(c, t->fontFamily, 12.5, false, t->textSecondary, cx, 68.0, cw, "Choose which displays and windows appear in Alt+Tab and the Dock.");

	veilDrawText(c, t->fontFamily, 13.5, true, t->textPrimary, cx, 104.0, "Alt+Tab Switcher — Displays");
	static const char *swMonOpts[2] = { "All Displays", "Active Display" };
	double swMonPress = anim->pressedSegKind == DRAG_SEG_SW_MON ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, cx, 114.0, cw, 36.0, swMonOpts, 2, anim->switcherAllMonitors.value, anim->switcherAllMonitors.velocity, false, false, swMonPress);

	veilUiDrawToggleCard(
		c,
		t,
		(VeilRect){ cx, 168.0, cw, 52.0 },
		"Include Minimized in Alt+Tab",
		"Show minimized window cards in the switcher.",
		anim->switcherShowMinimized.value,
		anim->switcherShowMinimized.velocity
	);

	veilDrawText(c, t->fontFamily, 13.5, true, t->textPrimary, cx, 252.0, "Dock Running Windows — Displays");
	static const char *dockMonOpts[2] = { "All Displays", "This Display Only" };
	double dockMonPress = anim->pressedSegKind == DRAG_SEG_DOCK_MON ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, cx, 262.0, cw, 36.0, dockMonOpts, 2, anim->dockAllMonitors.value, anim->dockAllMonitors.velocity, false, false, dockMonPress);

	veilUiDrawToggleCard(
		c,
		t,
		(VeilRect){ cx, 316.0, cw, 54.0 },
		"Round Snapped Windows",
		corbanI18nGetCurrent("Keep rounded corners when a window is snapped to an edge or corner."),
		anim->snapRoundedCorners.value,
		anim->snapRoundedCorners.velocity
	);
}
