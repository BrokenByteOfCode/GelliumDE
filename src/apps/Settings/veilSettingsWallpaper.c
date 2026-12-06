#include "veilSettingsInternal.h"
#include "veilSettingsInternal.h"
#include "veilSettingsTabs.h"
#include "services/wallpaper/veilWallpaper.h"
#include "ui/veilUi.h"

#include <stdio.h>
#include <string.h>

static VeilImage *gPresetThumbs[4] = { NULL, NULL, NULL, NULL };
static VeilAccentId gThumbAccent = (VeilAccentId)-1;
static int gThumbW = 0;
static int gThumbH = 0;

static VeilImage *gCustomRaw = NULL;
static char gCustomPath[VEIL_PATH_MAX] = "";

static VeilImage *gDesktopPreview = NULL;
static VeilWallpaperPreset gPrevPreset = (VeilWallpaperPreset)-1;
static VeilWallpaperFit gPrevFit = (VeilWallpaperFit)-1;
static VeilAccentId gPrevAccent = (VeilAccentId)-1;
static char gPrevPath[VEIL_PATH_MAX] = "";

void veilSettingsWallpaperCleanup(void)
{
	for (int i = 0; i < 4; i++)
	{
		if (gPresetThumbs[i] != NULL)
		{
			veilImageDestroy(gPresetThumbs[i]);
			gPresetThumbs[i] = NULL;
		}
	}
	if (gCustomRaw != NULL)
	{
		veilImageDestroy(gCustomRaw);
		gCustomRaw = NULL;
	}
	if (gDesktopPreview != NULL)
	{
		veilImageDestroy(gDesktopPreview);
		gDesktopPreview = NULL;
	}
	gCustomPath[0] = '\0';
	gPrevPath[0] = '\0';
	gPrevPreset = (VeilWallpaperPreset)-1;
}

static void syncCustomImage(const VeilState *state)
{
	if (strcmp(gCustomPath, state->config.wallpaperPath) == 0)
	{
		return;
	}
	if (gCustomRaw != NULL)
	{
		veilImageDestroy(gCustomRaw);
		gCustomRaw = NULL;
	}
	snprintf(gCustomPath, sizeof(gCustomPath), "%s", state->config.wallpaperPath);
	if (gCustomPath[0] != '\0')
	{
		gCustomRaw = veilImageLoadFile(gCustomPath);
	}
}

static void syncDesktopPreview(const VeilState *state, int pw, int ph)
{
	bool dirty = (gDesktopPreview == NULL ||
		gPrevPreset != state->config.wallpaperPreset ||
		gPrevFit != state->config.wallpaperFit ||
		gPrevAccent != state->config.accentId ||
		strcmp(gPrevPath, state->config.wallpaperPath) != 0);
	if (!dirty)
	{
		return;
	}
	if (gDesktopPreview != NULL)
	{
		veilImageDestroy(gDesktopPreview);
		gDesktopPreview = NULL;
	}

	if (state->config.wallpaperPreset == VEIL_WALLPAPER_CUSTOM && gCustomRaw != NULL)
	{
		gDesktopPreview = veilWallpaperRenderCustomPreview(gCustomRaw, state->config.wallpaperFit, pw, ph);
	}
	else
	{
		VeilWallpaperPreset p = state->config.wallpaperPreset == VEIL_WALLPAPER_CUSTOM ? VEIL_WALLPAPER_DUSK : state->config.wallpaperPreset;
		gDesktopPreview = veilWallpaperRenderPreview(p, state->tokens.accent, pw, ph);
	}

	gPrevPreset = state->config.wallpaperPreset;
	gPrevFit = state->config.wallpaperFit;
	gPrevAccent = state->config.accentId;
	snprintf(gPrevPath, sizeof(gPrevPath), "%s", state->config.wallpaperPath);
}

static double displayModeY(const VeilState *state)
{
	return (state->config.wallpaperPath[0] != '\0') ? 430.0 : 350.0;
}

void veilSettingsRenderWallpaper(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw, int hoveredItem, bool pickerRunning, const char *errorMsg)
{
	const VeilTokens *t = &state->tokens;
	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 44.0, "Wallpaper");
	veilDrawTextEllipsized(c, t->fontFamily, 12.0, false, t->textSecondary, cx, 66.0, cw - 148.0, "Choose a desktop background and display mode.");

	double addW = 136.0;
	const char *addLbl = pickerRunning ? "Opening..." : "Add Picture...";
	veilUiDrawButton(c, t, (VeilRect){ cx + cw - addW, 24.0, addW, 34.0 }, addLbl, VEIL_BTN_PRIMARY, false, VEIL_ICON_PLUS, hoveredItem == 5 && !pickerRunning, pickerRunning);

	syncCustomImage(state);

	double monW = 248.0;
	double monH = 146.0;
	double monX = cx + (cw - monW) * 0.5;
	double monY = 80.0;
	syncDesktopPreview(state, (int)monW, (int)monH);

	veilCanvasFillStrokeRect(c, monX - 2.0, monY - 2.0, monW + 4.0, monH + 4.0, t->radiusMedium, t->cardSurface, 1.5, t->border);
	if (gDesktopPreview != NULL)
	{
		veilCanvasImage(c, gDesktopPreview, monX, monY, monW, monH, t->radiusSmall, 1.0);
	}
	else
	{
		veilCanvasFillRect(c, monX, monY, monW, monH, t->radiusSmall, t->panelSurface);
	}

	veilCanvasFillRect(c, monX + 4.0, monY + 4.0, monW - 8.0, 10.0, 3.0, t->barSurface);
	veilCanvasFillRect(c, monX + (monW - 76.0) * 0.5, monY + monH - 18.0, 76.0, 12.0, 5.0, t->dockSurface);

	char cap[560];
	static const char *fitNames[5] = { "Fill", "Fit", "Stretch", "Center", "Tile" };
	if (state->config.wallpaperPreset == VEIL_WALLPAPER_CUSTOM && state->config.wallpaperPath[0] != '\0')
	{
		const char *base = strrchr(state->config.wallpaperPath, '/');
		base = base != NULL ? base + 1 : state->config.wallpaperPath;
		int fitIdx = (int)state->config.wallpaperFit;
		if (fitIdx < 0 || fitIdx > 4)
		{
			fitIdx = 0;
		}
		snprintf(cap, sizeof(cap), "%s  ·  %s", base, fitNames[fitIdx]);
	}
	else
	{
		snprintf(cap, sizeof(cap), "%s", veilWallpaperPresetLabel(state->config.wallpaperPreset));
	}
	double capW = veilDrawMeasureText(c, t->fontFamily, 11.5, false, cap);
	double capX = cx + (cw - capW) * 0.5;
	if (capX < cx)
	{
		capX = cx;
	}
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, false, t->textSecondary, capX, monY + monH + 20.0, cw, cap);

	double gap = 10.0;
	double cardW = (cw - gap * 3.0) / 4.0;
	double cardH = 68.0;
	int tw = (int)(cardW + 0.5);
	int th = (int)(cardH + 0.5);
	if (gThumbAccent != state->config.accentId || gThumbW != tw || gThumbH != th)
	{
		for (int i = 0; i < 4; i++)
		{
			if (gPresetThumbs[i] != NULL)
			{
				veilImageDestroy(gPresetThumbs[i]);
				gPresetThumbs[i] = NULL;
			}
			gPresetThumbs[i] = veilWallpaperRenderPreview((VeilWallpaperPreset)i, t->accent, tw, th);
		}
		gThumbAccent = state->config.accentId;
		gThumbW = tw;
		gThumbH = th;
	}

	double gridY = 260.0;
	for (int i = 0; i < 4; i++)
	{
		double px = cx + (double)i * (cardW + gap);
		bool sel = (state->config.wallpaperPreset == (VeilWallpaperPreset)i);
		bool hov = (hoveredItem == i);
		if (gPresetThumbs[i] != NULL)
		{
			veilCanvasImage(c, gPresetThumbs[i], px, gridY, cardW, cardH, t->radiusSmall, 1.0);
		}
		else
		{
			veilCanvasFillRect(c, px, gridY, cardW, cardH, t->radiusSmall, t->barSurface);
		}
		veilCanvasStrokeRect(c, px, gridY, cardW, cardH, t->radiusSmall, sel ? 2.4 : (hov ? 1.6 : 1.0), sel ? t->accent : (hov ? t->textPrimary : t->border));
	}

	if (state->config.wallpaperPath[0] != '\0')
	{
		double row2Y = gridY + cardH + 10.0;
		bool sel = (state->config.wallpaperPreset == VEIL_WALLPAPER_CUSTOM);
		bool hov = (hoveredItem == 4);
		if (gCustomRaw != NULL)
		{
			veilCanvasImage(c, gCustomRaw, cx, row2Y, cardW, cardH, t->radiusSmall, 1.0);
		}
		else
		{
			veilCanvasFillRect(c, cx, row2Y, cardW, cardH, t->radiusSmall, t->cardSurface);
		}
		veilCanvasStrokeRect(c, cx, row2Y, cardW, cardH, t->radiusSmall, sel ? 2.4 : (hov ? 1.6 : 1.0), sel ? t->accent : (hov ? t->textPrimary : t->border));
	}

	if (errorMsg != NULL && errorMsg[0] != '\0')
	{
		veilDrawTextEllipsized(c, t->fontFamily, 11.5, true, t->danger, cx, displayModeY(state) - 18.0, cw, errorMsg);
	}

	double modeY = displayModeY(state);
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, modeY, "Display Mode");
	static const char *fitOpts[5] = { "Fill", "Fit", "Stretch", "Center", "Tile" };
	double fitPress = anim->pressedSegKind == DRAG_SEG_WALLPAPER_FIT ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, cx, modeY + 10.0, cw, 36.0, fitOpts, 5, anim->wallpaperFit.value, anim->wallpaperFit.velocity, false, false, fitPress);

	double testBtnW = cw < 220.0 ? cw : 200.0;
	veilUiDrawButton(c, t, (VeilRect){ cx, modeY + 66.0, testBtnW, 36.0 }, "Send Test Notification", VEIL_BTN_SECONDARY, false, VEIL_ICON_LOGO, hoveredItem == 6, false);
}

int veilSettingsWallpaperHoverAt(const VeilState *state, double cx, double cw, double mx, double my)
{
	if (my >= 24.0 && my <= 58.0 && mx >= cx + cw - 136.0 && mx <= cx + cw)
	{
		return 5;
	}
	double gap = 10.0;
	double cardW = (cw - gap * 3.0) / 4.0;
	double cardH = 68.0;
	double gridY = 260.0;
	for (int i = 0; i < 4; i++)
	{
		double px = cx + (double)i * (cardW + gap);
		if (mx >= px && mx <= px + cardW && my >= gridY && my <= gridY + cardH)
		{
			return i;
		}
	}
	if (state->config.wallpaperPath[0] != '\0')
	{
		double row2Y = gridY + cardH + 10.0;
		if (mx >= cx && mx <= cx + cardW && my >= row2Y && my <= row2Y + cardH)
		{
			return 4;
		}
	}
	double modeY = displayModeY(state);
	double testBtnW = cw < 220.0 ? cw : 200.0;
	if (my >= modeY + 66.0 && my <= modeY + 102.0 && mx >= cx && mx <= cx + testBtnW)
	{
		return 6;
	}
	return -1;
}

bool veilSettingsWallpaperClick(VeilState *state, double cx, double cw, double mx, double my)
{
	if (my >= 24.0 && my <= 58.0 && mx >= cx + cw - 136.0 && mx <= cx + cw)
	{
		veilSettingsLaunchWallpaperPicker(state);
		return true;
	}
	double gap = 10.0;
	double cardW = (cw - gap * 3.0) / 4.0;
	double cardH = 68.0;
	double gridY = 260.0;
	for (int i = 0; i < 4; i++)
	{
		double px = cx + (double)i * (cardW + gap);
		if (mx >= px && mx <= px + cardW && my >= gridY && my <= gridY + cardH)
		{
			state->config.wallpaperPreset = (VeilWallpaperPreset)i;
			veilSettingsSaveConfig(state, "wallpaper preset");
			state->needsWallpaperApply = true;
			return true;
		}
	}
	if (state->config.wallpaperPath[0] != '\0')
	{
		double row2Y = gridY + cardH + 10.0;
		if (mx >= cx && mx <= cx + cardW && my >= row2Y && my <= row2Y + cardH)
		{
			state->config.wallpaperPreset = VEIL_WALLPAPER_CUSTOM;
			veilSettingsSaveConfig(state, "wallpaper custom");
			state->needsWallpaperApply = true;
			return true;
		}
	}
	double modeY = displayModeY(state);
	if (my >= modeY + 10.0 && my <= modeY + 46.0 && mx >= cx && mx <= cx + cw)
	{
		veilSettingsBeginControlDrag(DRAG_SEG_WALLPAPER_FIT, mx);
		return true;
	}
	double testBtnW = cw < 220.0 ? cw : 200.0;
	if (my >= modeY + 66.0 && my <= modeY + 102.0 && mx >= cx && mx <= cx + testBtnW)
	{
		veilSettingsSendIpc("notify-test");
		return true;
	}
	return false;
}

VeilCursorKind veilSettingsWallpaperCursorAt(const VeilState *state, double cx, double cw, double mx, double my)
{
	if (veilSettingsWallpaperHoverAt(state, cx, cw, mx, my) >= 0)
	{
		return VEIL_CURSOR_HAND;
	}
	double modeY = displayModeY(state);
	if (my >= modeY + 10.0 && my <= modeY + 46.0 && mx >= cx && mx <= cx + cw)
	{
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_DEFAULT;
}
