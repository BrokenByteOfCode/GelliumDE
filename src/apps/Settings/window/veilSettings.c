#define _POSIX_C_SOURCE 200809L

#include "veilSettingsInternal.h"
#include "veilSettingsAbout.h"
#include "veilSettingsDisplays.h"
#include "veilSettingsKeyboard.h"
#include "veilSettingsPower.h"
#include "veilSettingsSound.h"
#include "services/x11/veilX11.h"
#include "utils/veilExec.h"
#include "utils/veilLog.h"

#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static VeilSettingsRuntime gSet;

VeilSettingsRuntime *veilSettingsRuntime(void)
{
	return &gSet;
}

bool veilSettingsIsMobileLayout(void)
{
	return gSet.winW < 540;
}

bool veilSettingsCanNavigateBack(void)
{
	if (gSet.tab == TAB_ABOUT && veilSettingsAboutIsEnvironment())
	{
		return true;
	}
	if (gSet.tab == TAB_SHORTCUTS && gSet.customForm.open)
	{
		return true;
	}
	if (veilSettingsIsMobileLayout() && !gSet.mobileShowNav)
	{
		return true;
	}
	return false;
}

bool veilSettingsNavigateBack(VeilState *state)
{
	if (gSet.tab == TAB_ABOUT && veilSettingsAboutGoBack())
	{
		veilSettingsUpdate(state, 0.008);
		return true;
	}
	if (gSet.tab == TAB_SHORTCUTS && gSet.customForm.open)
	{
		gSet.customForm.open = false;
		gSet.customForm.activeField = VEIL_CS_FIELD_NONE;
		return true;
	}
	if (veilSettingsIsMobileLayout() && !gSet.mobileShowNav)
	{
		gSet.mobileShowNav = true;
		gSet.hoveredMobileNavBtn = false;
		gSet.hoveredSidebarTab = -1;
		veilSettingsUpdate(state, 0.008);
		return true;
	}
	return false;
}

double veilSettingsSidebarWidth(void)
{
	if (veilSettingsIsMobileLayout())
	{
		return gSet.mobileShowNav ? (double)gSet.winW : 0.0;
	}
	return gSet.winW < 760 ? 176.0 : 244.0;
}

VeilRect veilSettingsMobileNavBtnRect(void)
{
	if (!veilSettingsIsMobileLayout() || gSet.mobileShowNav)
	{
		return (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };
	}
	return (VeilRect){ 8.0, 6.0, 36.0, 36.0 };
}

double veilSettingsContentOffsetY(void)
{
	return (veilSettingsIsMobileLayout() && !gSet.mobileShowNav) ? 34.0 : 0.0;
}

double veilSettingsContentHeight(void)
{
	return (double)gSet.winH - veilSettingsContentOffsetY();
}

double veilSettingsSidebarTabY(int tabIndex, int winH)
{
	if (tabIndex == TAB_ABOUT)
	{
		double minY = 74.0 + (double)(SETTINGS_TAB_COUNT - 1) * 44.0 + 10.0;
		double pinnedY = (double)winH - 48.0;
		return pinnedY > minY ? pinnedY : minY;
	}
	return 74.0 + (double)tabIndex * 44.0;
}

void veilSettingsComputeContentArea(double *cxOut, double *cwOut)
{
	if (veilSettingsIsMobileLayout())
	{
		*cxOut = 16.0;
		*cwOut = (double)gSet.winW - 32.0 > 200.0 ? (double)gSet.winW - 32.0 : 200.0;
		return;
	}
	double sb = veilSettingsSidebarWidth();
	double pad = gSet.winW < 760 ? 20.0 : 28.0;
	*cxOut = sb + pad;
	*cwOut = (double)gSet.winW - sb - pad * 2.0 > 200.0 ? (double)gSet.winW - sb - pad * 2.0 : 200.0;
}

void veilSettingsUpdateCursor(VeilState *state, double mx, double my)
{
	if (gSet.win == None)
	{
		return;
	}

	VeilCursorKind next = VEIL_CURSOR_DEFAULT;
	if (gSet.drag != DRAG_NONE)
	{
		next = VEIL_CURSOR_GRABBING;
	}
	else if (gSet.customForm.labelInput.dragging || gSet.customForm.cmdInput.dragging)
	{
		next = VEIL_CURSOR_TEXT;
	}
	else
	{
		bool kbdOverlay = (gSet.tab == TAB_SHORTCUTS && (veilSettingsKeyboardHasOpenPicker() || veilSettingsKeyboardInShortcutsView()));
		double sbW = veilSettingsSidebarWidth();
		if (veilSettingsIsMobileLayout() && !gSet.mobileShowNav && my < 48.0)
		{
			next = veilUiRectContains(veilSettingsMobileNavBtnRect(), mx, my) ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT;
		}
		else if (!kbdOverlay && mx < sbW)
		{
			for (int i = 0; i < SETTINGS_TAB_COUNT; i++)
			{
				double ty = veilSettingsSidebarTabY(i, gSet.winH);
				if (mx >= 10.0 && mx <= sbW - 10.0 && my >= ty && my <= ty + 36.0)
				{
					next = VEIL_CURSOR_HAND;
					break;
				}
			}
		}
		else
		{
			double cx = 0.0;
			double cw = 0.0;
			double offY = veilSettingsContentOffsetY();
			double ch = veilSettingsContentHeight();
			double localY = my - offY;
			veilSettingsComputeContentArea(&cx, &cw);
			if (gSet.tab == TAB_DISPLAYS)
			{
				next = veilSettingsDisplaysCursorAt(state, cx, cw, ch, mx, localY);
			}
			else if (gSet.tab == TAB_POWER)
			{
				next = veilSettingsPowerCursorAt(cx, cw, ch, mx, localY);
			}
			else if (gSet.tab == TAB_SOUND)
			{
				next = veilSettingsSoundCursorAt(cx, cw, ch, mx, localY);
			}
			else if (gSet.tab == TAB_ABOUT)
			{
				next = veilSettingsAboutCursorAt(mx, localY);
			}
			else if (gSet.tab == TAB_LANGUAGE)
			{
				next = veilSettingsLanguageCursorAt(cx, cw, ch, mx, localY);
			}
			else
			{
				next = veilSettingsTabsCursorAt(state, (int)gSet.tab, cx, cw, ch, mx, localY, gSet.shortcutScroll.position, &gSet.customForm);
			}
		}
	}

	if (next != gSet.lastCursor)
	{
		gSet.lastCursor = next;
		veilX11SetWindowCursor(state, gSet.win, next);
	}
}

bool veilSettingsSaveConfig(VeilState *state, const char *context)
{
	if (state == NULL)
	{
		return false;
	}
	if (!veilConfigSave(&state->config))
	{
		fprintf(stderr, "gellium-settings: failed to save config (%s)\n", context != NULL ? context : "update");
		return false;
	}
	return true;
}

bool veilSettingsSendIpc(const char *cmd)
{
	if (!veilIpcSend(cmd))
	{
		fprintf(stderr, "gellium-settings: failed to send IPC command (%s)\n", cmd != NULL ? cmd : "unknown");
		return false;
	}
	return true;
}

void veilSettingsInit(VeilState *state)
{
	memset(&gSet, 0, sizeof(gSet));
	gSet.win = None;
	gSet.syncCounter = None;
	gSet.winW = SET_DEFAULT_W;
	gSet.winH = SET_DEFAULT_H;
	gSet.tab = TAB_APPEARANCE;
	gSet.drag = DRAG_NONE;
	gSet.recordingShortcut = -1;
	gSet.lastCursor = VEIL_CURSOR_DEFAULT;
	gSet.hoveredSidebarTab = -1;
	gSet.hoveredWallpaperItem = -1;
	veilScrollInit(&gSet.shortcutScroll, 0.22);
	veilSettingsTabsInitCustomForm(state, &gSet.customForm);
	veilSettingsSyncAnimImmediate(state);
	veilSettingsDisplaysInit();
	veilSettingsSoundInit();
	veilSettingsKeyboardReset();
	veilSettingsShortcutsReset();
	veilSettingsAboutReset();
}

void veilSettingsRender(VeilState *state)
{
	if (!gSet.open || gSet.target == NULL)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(gSet.target);
	if (c == NULL)
	{
		return;
	}

	veilCanvasSetScale(c, state->uiScale > 0.1 ? state->uiScale : 1.0);
	const VeilTokens *t = &state->tokens;
	bool mobile = veilSettingsIsMobileLayout();
	double sbW = veilSettingsSidebarWidth();

	veilCanvasClear(c, t->panelSurface);

	const char *tabLabels[SETTINGS_TAB_COUNT] = { "Appearance", "Dock", "Displays & Bar", "Wallpaper", "Keyboard", "Windows", "Power", NULL, NULL, "About System" };
	tabLabels[TAB_SOUND] = corbanI18nGet(state->translations, "settings.sound.tab", "Sound");
	tabLabels[TAB_LANGUAGE] = corbanI18nGet(state->translations, "settings.language.tab", "Language");

	double slide = mobile ? veilClamp(gSet.anim.mobileNavSlide.value, 0.0, 1.0) : 1.0;

	if (!mobile || slide > 0.001)
	{
		if (mobile)
		{
			veilCanvasSetOffset(c, -(1.0 - slide) * (double)gSet.winW, 0.0);
		}
		veilCanvasFillRect(c, 0.0, 0.0, sbW > 0.0 ? sbW : (double)gSet.winW, (double)gSet.winH, 0.0, t->cardSurface);
		double navW = mobile ? (double)gSet.winW : sbW;
		if (!mobile)
		{
			veilCanvasFillRect(c, navW, 0.0, 1.0, (double)gSet.winH, 0.0, t->border);
		}
		else
		{
			veilCanvasFillRect(c, 0.0, 56.0, navW, 1.0, 0.0, t->border);
		}

		veilDrawIcon(c, VEIL_ICON_LOGO, 26.0, 32.0, 18.0, t->accent);
		veilDrawTextEllipsized(c, t->fontFamily, navW < 190.0 ? 13.5 : 15.0, true, t->textPrimary, 44.0, 37.0, navW - 56.0, "Gellium Settings");

		static const VeilIconKind tabIcons[SETTINGS_TAB_COUNT] = { VEIL_ICON_PALETTE, VEIL_ICON_DOCK, VEIL_ICON_MONITOR, VEIL_ICON_IMAGE, VEIL_ICON_KEYBOARD, VEIL_ICON_SLIDERS, VEIL_ICON_BOLT, VEIL_ICON_VOLUME_HIGH, VEIL_ICON_GLOBE, VEIL_ICON_INFO };

		double tabPos = veilClamp(gSet.anim.sidebarTab.value, -0.05, (double)(SETTINGS_TAB_COUNT - 1) + 0.05);
		if (gSet.tab != TAB_ABOUT && tabPos > (double)(TAB_ABOUT - 1))
		{
			tabPos = (double)(TAB_ABOUT - 1);
		}
		double indY = 74.0 + tabPos * 44.0;
		if (tabPos > (double)(TAB_ABOUT - 1))
		{
			double yPrev = veilSettingsSidebarTabY(TAB_ABOUT - 1, gSet.winH);
			double yAbout = veilSettingsSidebarTabY(TAB_ABOUT, gSet.winH);
			indY = yPrev + (yAbout - yPrev) * (tabPos - (double)(TAB_ABOUT - 1));
		}
		veilCanvasFillRect(c, 12.0, veilSettingsSidebarTabY(TAB_ABOUT, gSet.winH) - 9.0, navW - 24.0, 1.0, 0.0, t->border);
		if (!mobile)
		{
			veilCanvasFillRect(c, 10.0, indY, navW - 20.0, 36.0, t->radiusSmall, t->accent);
		}

		for (int i = 0; i < SETTINGS_TAB_COUNT; i++)
		{
			double ty = veilSettingsSidebarTabY(i, gSet.winH);
			double dist = fabs((double)i - tabPos);
			double focus = mobile ? 0.0 : veilClamp(1.0 - dist, 0.0, 1.0);
			bool sel = !mobile && focus > 0.5;
			if (!sel && gSet.hoveredSidebarTab == i)
			{
				veilCanvasFillRect(c, 10.0, ty, navW - 20.0, 36.0, t->radiusSmall, t->hoverSurface);
			}
			VeilColor fg = veilColorLerp(t->textPrimary, t->accentText, focus);
			veilDrawIcon(c, tabIcons[i], 28.0, ty + 18.0, 15.0, fg);
			veilDrawTextEllipsized(c, t->fontFamily, 12.5, sel, fg, 44.0, ty + 22.5, navW - 56.0, tabLabels[i]);
		}

		if (mobile)
		{
			veilCanvasSetOffset(c, 0.0, 0.0);
			if (slide >= 0.999)
			{
				veilRenderTargetEnd(gSet.target, c);
				return;
			}
		}
	}

	double contentOffsetX = mobile ? slide * (double)gSet.winW : 0.0;
	double offY = veilSettingsContentOffsetY();
	double ch = veilSettingsContentHeight();
	if (mobile)
	{
		veilCanvasSetOffset(c, contentOffsetX, 0.0);
		veilCanvasFillRect(c, 0.0, 0.0, (double)gSet.winW, 48.0, 0.0, t->cardSurface);
		veilCanvasFillRect(c, 0.0, 48.0, (double)gSet.winW, 1.0, 0.0, t->border);
		VeilRect navBtn = veilSettingsMobileNavBtnRect();
		if (gSet.hoveredMobileNavBtn)
		{
			veilCanvasFillRect(c, navBtn.x, navBtn.y, navBtn.w, navBtn.h, t->radiusSmall, t->hoverSurface);
		}
		const char *barTitle = (gSet.tab == TAB_ABOUT && veilSettingsAboutIsEnvironment()) ? "About Environment" : tabLabels[gSet.tab];
		veilDrawIcon(c, VEIL_ICON_ARROW_LEFT, navBtn.x + navBtn.w * 0.5, navBtn.y + navBtn.h * 0.5, 16.0, t->textPrimary);
		veilDrawTextEllipsized(c, t->fontFamily, 15.0, true, t->textPrimary, 52.0, 29.0, (double)gSet.winW - 68.0, barTitle);

		veilCanvasSetOffset(c, contentOffsetX, offY);
		veilCanvasPushClip(c, 0.0, 49.0 - offY, (double)gSet.winW, (double)gSet.winH - 49.0);
	}

	double cx = 0.0;
	double cw = 0.0;
	veilSettingsComputeContentArea(&cx, &cw);

	if (gSet.tab == TAB_APPEARANCE)
	{
		veilSettingsRenderAppearance(c, state, &gSet.anim, cx, cw);
	}
	else if (gSet.tab == TAB_DOCK)
	{
		veilSettingsRenderDock(c, state, &gSet.anim, cx, cw);
	}
	else if (gSet.tab == TAB_DISPLAYS)
	{
		veilSettingsDisplaysRender(c, state, cx, cw, ch);
	}
	else if (gSet.tab == TAB_WALLPAPER)
	{
		veilSettingsRenderWallpaper(c, state, &gSet.anim, cx, cw, gSet.hoveredWallpaperItem, veilSettingsIsWallpaperPickerRunning(), veilSettingsWallpaperPickerError());
	}
	else if (gSet.tab == TAB_SHORTCUTS)
	{
		veilSettingsRenderShortcuts(c, state, cx, cw, ch, gSet.recordingShortcut, gSet.shortcutScroll.position, &gSet.customForm);
	}
	else if (gSet.tab == TAB_POWER)
	{
		veilSettingsPowerRender(c, state, cx, cw, ch);
	}
	else if (gSet.tab == TAB_SOUND)
	{
		veilSettingsSoundRender(c, state, cx, cw, ch);
	}
	else if (gSet.tab == TAB_ABOUT)
	{
		veilSettingsAboutRender(c, state, cx, cw, ch);
	}
	else if (gSet.tab == TAB_LANGUAGE)
	{
		veilSettingsRenderLanguage(c, state, cx, cw, ch);
	}
	else
	{
		veilSettingsRenderWindows(c, state, &gSet.anim, cx, cw);
	}

	if (mobile)
	{
		veilCanvasPopClip(c);
		veilCanvasSetOffset(c, 0.0, 0.0);
	}

	if (gSet.backGestureActive && gSet.backGestureProgress > 0.02)
	{
		double p = veilClamp(gSet.backGestureProgress, 0.0, 1.0);
		bool ready = p >= 0.75;
		double pillW = 14.0 + p * 26.0;
		double pillH = 44.0;
		double py = veilClamp(gSet.backGestureStartY - pillH * 0.5, 56.0, (double)gSet.winH - pillH - 12.0);
		double px = gSet.backGestureEdge < 0 ? (-10.0 + p * 12.0) : ((double)gSet.winW - pillW + 10.0 - p * 12.0);
		VeilColor bg = ready ? t->accent : t->cardSurface;
		VeilColor fg = ready ? t->accentText : t->textPrimary;
		VeilColor border = ready ? t->accent : t->border;
		veilCanvasFillStrokeRect(c, px, py, pillW, pillH, pillH * 0.5, bg, 1.2, border);
		veilDrawIcon(c, VEIL_ICON_ARROW_LEFT, px + pillW * 0.5, py + pillH * 0.5, 14.0, fg);
	}

	veilRenderTargetEnd(gSet.target, c);
}

void veilSettingsHandleContentClick(VeilState *state, double mx, double my, bool shiftHeld)
{
	double cx = 0.0;
	double cw = 0.0;
	double ch = veilSettingsContentHeight();
	my -= veilSettingsContentOffsetY();
	veilSettingsComputeContentArea(&cx, &cw);
	if (gSet.tab != TAB_SHORTCUTS)
	{
		gSet.recordingShortcut = -1;
	}

	if (gSet.tab == TAB_APPEARANCE)
	{
		if (my >= 118.0 && my <= 156.0 && mx >= cx && mx <= cx + cw)
		{
			veilSettingsBeginControlDrag(DRAG_SEG_THEME, mx);
		}
		else if (((my >= 198.0 && my <= 236.0) || (my >= 242.0 && my <= 280.0)) && mx >= cx && mx <= cx + cw)
		{
			double gap = cw < 340.0 ? 6.0 : 8.0;
			double swW = (cw - gap * 3.0) / 4.0;
			int row = my >= 242.0 ? 1 : 0;
			for (int column = 0; column < 4; column++)
			{
				double sx = cx + (double)column * (swW + gap);
				if (mx >= sx && mx <= sx + swW)
				{
					int accentIndex = row * 4 + column;
					if (accentIndex >= VEIL_ACCENT_COUNT)
					{
						break;
					}
					state->config.accentId = (VeilAccentId)accentIndex;
					veilTokensResolve(&state->config, &state->tokens);
					veilSettingsSaveConfig(state, "accent");
					state->needsWallpaperApply = true;
					state->needsThemeApply = true;
					state->needsRedraw = true;
					break;
				}
			}
		}
		else if (my >= 312.0 && my <= 346.0 && mx >= cx && mx <= cx + cw)
		{
			gSet.drag = DRAG_OPACITY;
			veilSettingsApplyDrag(state, mx);
		}
		else if (my >= 360.0 && my <= 418.0 && mx >= cx && mx <= cx + cw)
		{
			veilSettingsBeginControlDrag(DRAG_TOGGLE_REDUCED, mx);
		}
		else if (my >= 452.0 && my <= 488.0 && mx >= cx && mx <= cx + cw)
		{
			veilSettingsBeginControlDrag(DRAG_SEG_RENDERER, mx);
		}
		else if (my >= 502.0 && my <= 556.0 && mx >= cx && mx <= cx + cw)
		{
			state->config.perfOverlay = !state->config.perfOverlay;
			veilSettingsSaveConfig(state, "perf overlay");
			state->needsRedraw = true;
		}
	}
	else if (gSet.tab == TAB_DOCK)
	{
		if (my >= 94.0 && my <= 150.0 && mx >= cx && mx <= cx + cw)
		{
			veilSettingsBeginControlDrag(DRAG_TOGGLE_DOCK_MAG, mx);
		}
		else if (my >= 188.0 && my <= 220.0 && mx >= cx && mx <= cx + cw)
		{
			gSet.drag = DRAG_MAG_SCALE;
			veilSettingsApplyDrag(state, mx);
		}
		else if (my >= 256.0 && my <= 288.0 && mx >= cx && mx <= cx + cw)
		{
			gSet.drag = DRAG_ICON_SIZE;
			veilSettingsApplyDrag(state, mx);
		}
		else if (my >= 326.0 && my <= 364.0 && mx >= cx && mx <= cx + cw)
		{
			veilSettingsBeginControlDrag(DRAG_SEG_DOCK_VIS, mx);
		}
		else if (my >= 408.0 && my <= 446.0 && mx >= cx && mx <= cx + cw)
		{
			veilSettingsBeginControlDrag(DRAG_SEG_DOCK_PLACE, mx);
		}
		else if (my >= 464.0 && my <= 520.0 && mx >= cx && mx <= cx + cw)
		{
			veilSettingsBeginControlDrag(DRAG_TOGGLE_DOCK_SUPER_NUMBERS, mx);
		}
	}
	else if (gSet.tab == TAB_DISPLAYS)
	{
		int startBarDrag = 0;
		veilSettingsDisplaysMouseDown(state, cx, cw, ch, mx, my, 1, &startBarDrag);
		if (startBarDrag)
		{
			gSet.drag = DRAG_BAR_HEIGHT;
		}
	}
	else if (gSet.tab == TAB_WALLPAPER)
	{
		veilSettingsWallpaperClick(state, cx, cw, mx, my);
	}
	else if (gSet.tab == TAB_SHORTCUTS)
	{
		if (!veilSettingsKeyboardInShortcutsView() && veilSettingsKeyboardClick(state, cx, cw, ch, mx, my, shiftHeld))
		{
			gSet.recordingShortcut = -1;
		}
		else
		{
			veilSettingsShortcutsClick(state, cx, cw, ch, mx, my, shiftHeld, &gSet.recordingShortcut, &gSet.shortcutScroll, &gSet.customForm);
		}
	}
	else if (gSet.tab == TAB_POWER)
	{
		int startBrightness = 0;
		veilSettingsPowerMouseDown(state, cx, cw, ch, mx, my, &startBrightness);
		if (startBrightness)
		{
			gSet.drag = DRAG_BRIGHTNESS;
		}
	}
	else if (gSet.tab == TAB_SOUND)
	{
		veilSettingsSoundMouseDown(state, cx, cw, ch, mx, my);
	}
	else if (gSet.tab == TAB_ABOUT)
	{
		veilSettingsAboutClick(mx, my);
	}
	else if (gSet.tab == TAB_WINDOWS)
	{
		if (mx >= cx && mx <= cx + cw)
		{
			if (my >= 114.0 && my <= 150.0)
			{
				veilSettingsBeginControlDrag(DRAG_SEG_SW_MON, mx);
			}
			else if (my >= 168.0 && my <= 220.0)
			{
				veilSettingsBeginControlDrag(DRAG_TOGGLE_SW_MIN, mx);
			}
			else if (my >= 262.0 && my <= 298.0)
			{
				veilSettingsBeginControlDrag(DRAG_SEG_DOCK_MON, mx);
			}
			else if (my >= 316.0 && my <= 370.0)
			{
				veilSettingsBeginControlDrag(DRAG_TOGGLE_SNAP_ROUND, mx);
			}
		}
	}
	else if (gSet.tab == TAB_LANGUAGE)
	{
		veilSettingsLanguageClick(state, cx, cw, ch, mx, my);
	}
}
