#include "veilSettingsInternal.h"
#include "veilSettingsTabs.h"
#include "veilSettingsUiHelpers.h"
#include "renderer/veilRenderer.h"
#include "ui/veilUi.h"

#include <stdio.h>

#define APP_BODY_TOP 82.0
#define APP_PREVIEW_Y 0.0
#define APP_PREVIEW_H 122.0
#define APP_THEME_Y 136.0
#define APP_THEME_H 206.0
#define APP_SURF_Y 356.0
#define APP_SURF_H 256.0
#define APP_MOTION_Y 626.0
#define APP_MOTION_H 214.0
#define APP_TOTAL_H 858.0

static int gHoveredRow = -1;
static bool gHoveredReset = false;
static int gHoveredSwatch = -1;
static VeilRect gResetRect = { -1000.0, -1000.0, 0.0, 0.0 };

double veilSettingsAppearanceMaxScroll(double ch)
{
	double viewH = ch - APP_BODY_TOP - 12.0;
	if (viewH < 120.0)
	{
		viewH = 120.0;
	}
	double maxS = APP_TOTAL_H - viewH;
	return maxS > 0.0 ? maxS : 0.0;
}

static void renderLivePreview(VeilCanvas *c, const VeilState *state, double x, double y, double w)
{
	const VeilTokens *t = &state->tokens;
	double rad = t->radiusMedium > 0.0 ? t->radiusMedium : 0.0;
	double sRad = t->radiusSmall > 0.0 ? t->radiusSmall : 0.0;
	veilCanvasFillStrokeRect(c, x, y, w, APP_PREVIEW_H, rad, t->panelSurface, 1.0, t->border);

	veilCanvasFillRect(c, x + 8.0, y + 8.0, w - 16.0, 18.0, sRad * 0.6, t->barSurface);
	veilDrawIcon(c, VEIL_ICON_LOGO, x + 20.0, y + 17.0, 9.5, t->accent);
	double midTextW = veilDrawMeasureText(c, t->fontFamily, 9.5, true, "12:00");
	veilDrawText(c, t->fontFamily, 9.5, true, t->textPrimary, x + (w - midTextW) * 0.5, y + 20.5, "12:00");

	double winW = w * 0.66;
	if (winW > 290.0)
	{
		winW = 290.0;
	}
	double winH = 68.0;
	double winX = x + (w - winW) * 0.5;
	double winY = y + 36.0;
	if (state->config.windowShadows)
	{
		veilCanvasFillRect(c, winX + 4.0, winY + 5.0, winW, winH, sRad, t->shadow);
	}
	VeilColor winBg = state->config.windowBlur ? veilColorAlpha(t->cardSurface, 0.88) : t->cardSurface;
	veilCanvasFillStrokeRect(c, winX, winY, winW, winH, sRad, winBg, 1.0, t->border);
	veilCanvasFillRect(c, winX, winY, winW, 18.0, sRad * 0.5, t->titleActiveSurface);
	veilDrawText(c, t->fontFamily, 9.5, true, t->textPrimary, winX + 10.0, winY + 12.5, "Live Preview");
	veilDrawText(c, t->fontFamily, 9.5, false, t->textSecondary, winX + 10.0, winY + 34.0, "Corners, accent, blur & shadows");
	veilCanvasFillRect(c, winX + 10.0, winY + 43.0, 68.0, 17.0, sRad * 0.5, t->accent);
	veilDrawText(c, t->fontFamily, 9.0, true, t->accentText, winX + 20.0, winY + 54.5, "Apply");
}

void veilSettingsRenderAppearance(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw, double ch, double scrollY)
{
	const VeilTokens *t = &state->tokens;
	veilSettingsDrawPageHeader(
		c,
		t,
		cx,
		cw,
		"Appearance",
		"Configure theme mode, accent, window surfaces, blur, shadows, and motion.",
		"Reset Defaults",
		gHoveredReset,
		&gResetRect
	);

	double maxScroll = veilSettingsAppearanceMaxScroll(ch);
	double innerW = maxScroll > 0.0 ? (cw - 10.0) : cw;
	double viewH = ch - APP_BODY_TOP - 12.0;

	veilCanvasPushClip(c, cx - 8.0, APP_BODY_TOP, cw + 16.0, viewH);
	double baseY = APP_BODY_TOP - scrollY;

	renderLivePreview(c, state, cx, baseY + APP_PREVIEW_Y, innerW);

	double ty = baseY + APP_THEME_Y;
	veilSettingsDrawSectionCard(c, t, cx, ty, innerW, APP_THEME_H, "Theme & Color");
	double ix = cx + 16.0;
	double iw = innerW - 32.0;
	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, ix, ty + 54.0, "Theme Mode");
	static const char *themeOpts[2] = { "Dark", "Light" };
	double themePress = anim->pressedSegKind == DRAG_SEG_THEME ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, ix, ty + 62.0, iw, 34.0, themeOpts, 2, anim->themeMode.value, anim->themeMode.velocity, false, true, themePress);

	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, ix, ty + 114.0, "Accent Color");
	double gap = iw < 320.0 ? 6.0 : 8.0;
	double swW = (iw - gap * 3.0) / 4.0;
	double swFont = swW < 64.0 ? 10.5 : 11.5;
	for (int i = 0; i < VEIL_ACCENT_COUNT; i++)
	{
		int col = i % 4;
		int row = i / 4;
		double sx = ix + (double)col * (swW + gap);
		double sy = ty + 122.0 + (double)row * 38.0;
		bool sel = (state->config.accentId == (VeilAccentId)i);
		bool hov = (gHoveredSwatch == i);
		veilCanvasFillStrokeRect(
			c,
			sx,
			sy,
			swW,
			32.0,
			t->radiusSmall,
			veilTokensAccentColor((VeilAccentId)i),
			sel ? 2.2 : (hov ? 1.5 : 1.0),
			sel ? t->textPrimary : (hov ? t->textSecondary : t->border)
		);
		const char *lbl = veilTokensAccentLabel((VeilAccentId)i);
		double lw = veilDrawMeasureText(c, t->fontFamily, swFont, sel, lbl);
		double lx = sx + (swW - lw) * 0.5 + (sel ? 6.0 : 0.0);
		if (sel && swW > 56.0)
		{
			veilDrawIcon(c, VEIL_ICON_CHECK, lx - 10.0, sy + 16.0, 11.0, t->accentText);
		}
		if (lx < sx + 4.0)
		{
			lx = sx + 4.0;
		}
		veilDrawTextEllipsized(c, t->fontFamily, swFont, sel, t->accentText, lx, sy + 20.5, swW - 8.0, lbl);
	}

	double sy = baseY + APP_SURF_Y;
	veilSettingsDrawSectionCard(c, t, cx, sy, innerW, APP_SURF_H, "Surfaces & Effects");
	char radStr[24];
	snprintf(radStr, sizeof(radStr), "%d px", state->config.windowCornerRadius);
	veilSettingsDrawSliderRow(c, t, cx, sy + 48.0, innerW, "Corner Radius", radStr, (double)state->config.windowCornerRadius / 20.0, false);

	char opStr[24];
	snprintf(opStr, sizeof(opStr), "%d%%", (int)(state->config.glassOpacity * 100.0 + 0.5));
	veilSettingsDrawSliderRow(c, t, cx, sy + 100.0, innerW, "Surface Opacity", opStr, (state->config.glassOpacity - 0.45) / (0.98 - 0.45), false);

	veilSettingsDrawToggleRow(c, t, cx, sy + 148.0, innerW, 50.0, "Window Blur", "Blur desktop content behind translucent bars and panels.", anim->windowBlur.value, anim->windowBlur.velocity, gHoveredRow == 0, true);
	veilSettingsDrawToggleRow(c, t, cx, sy + 198.0, innerW, 50.0, "Window Shadows", "Draw drop shadows beneath floating windows and menus.", anim->windowShadows.value, anim->windowShadows.velocity, gHoveredRow == 1, false);

	double my = baseY + APP_MOTION_Y;
	veilSettingsDrawSectionCard(c, t, cx, my, innerW, APP_MOTION_H, "Motion & Rendering");
	veilSettingsDrawToggleRow(c, t, cx, my + 40.0, innerW, 50.0, "Reduced Motion", "Disable spring dock magnification and window animations.", anim->reducedMotion.value, anim->reducedMotion.velocity, gHoveredRow == 2, true);

	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, ix, my + 108.0, "Renderer");
	char activeRenderer[160];
	snprintf(
		activeRenderer,
		sizeof(activeRenderer),
		corbanI18nGetCurrent("Active: %s · %s"),
		veilRendererBackendLabel(veilRendererGetBackend(state->renderer)),
		veilRendererGetDeviceName(state->renderer)
	);
	double rw = veilDrawMeasureText(c, t->fontFamily, 11.0, false, activeRenderer);
	double maxRw = iw - 72.0;
	double rx = rw < maxRw ? (ix + iw - rw) : (ix + 72.0);
	veilDrawTextEllipsized(c, t->fontFamily, 11.0, false, t->textSecondary, rx, my + 108.0, maxRw, activeRenderer);
	static const char *renderOpts[3] = { "Auto", "Vulkan", "Software" };
	double renderPress = anim->pressedSegKind == DRAG_SEG_RENDERER ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, ix, my + 116.0, iw, 34.0, renderOpts, 3, anim->renderMode.value, anim->renderMode.velocity, false, true, renderPress);

	veilSettingsDrawToggleRow(c, t, cx, my + 158.0, innerW, 50.0, "Performance Overlay", "Show compositor frametime and rendering statistics.", anim->perfOverlay.value, anim->perfOverlay.velocity, gHoveredRow == 3, false);

	veilCanvasPopClip(c);
	if (maxScroll > 0.0)
	{
		veilUiDrawScrollbar(c, t, cx + cw - 4.0, APP_BODY_TOP + 2.0, viewH - 4.0, (int)viewH, APP_TOTAL_H, scrollY);
	}
}

bool veilSettingsAppearanceClick(VeilState *state, double cx, double cw, double mx, double my, double scrollY)
{
	if (veilUiRectContains(gResetRect, mx, my))
	{
		VeilRenderMode prevRender = state->config.renderMode;
		state->config.themeMode = VEIL_THEME_DARK;
		state->config.accentId = VEIL_ACCENT_OCEAN;
		state->config.windowCornerRadius = 12;
		state->config.glassOpacity = 0.78;
		state->config.windowBlur = true;
		state->config.windowShadows = true;
		state->config.reducedMotion = false;
		state->config.renderMode = VEIL_RENDER_AUTO;
		state->config.perfOverlay = false;
		veilSettingsAnimateTokensTo(state, state->config.reducedMotion);
		veilSettingsSaveConfig(state, "reset appearance");
		state->needsThemeApply = true;
		if (prevRender != VEIL_RENDER_AUTO)
		{
			state->needsRendererRebuild = true;
		}
		state->needsRedraw = true;
		return true;
	}

	if (my < APP_BODY_TOP || mx < cx || mx > cx + cw)
	{
		return false;
	}

	double ly = (my - APP_BODY_TOP) + scrollY;
	double ix = cx + 16.0;
	double iw = cw - 32.0;

	if (ly >= APP_THEME_Y + 62.0 && ly <= APP_THEME_Y + 96.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsBeginControlDrag(DRAG_SEG_THEME, mx);
		return true;
	}
	if (ly >= APP_THEME_Y + 122.0 && ly <= APP_THEME_Y + 192.0 && mx >= ix && mx <= ix + iw)
	{
		double gap = iw < 320.0 ? 6.0 : 8.0;
		double swW = (iw - gap * 3.0) / 4.0;
		int row = ly >= APP_THEME_Y + 158.0 ? 1 : 0;
		for (int col = 0; col < 4; col++)
		{
			double sx = ix + (double)col * (swW + gap);
			if (mx >= sx && mx <= sx + swW)
			{
				int idx = row * 4 + col;
				if (idx < VEIL_ACCENT_COUNT)
				{
					state->config.accentId = (VeilAccentId)idx;
					veilSettingsAnimateTokensTo(state, state->config.reducedMotion);
					veilSettingsSaveConfig(state, "accent");
					state->needsThemeApply = true;
					state->needsRedraw = true;
				}
				return true;
			}
		}
	}
	if (ly >= APP_SURF_Y + 68.0 && ly <= APP_SURF_Y + 98.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsRuntime()->drag = DRAG_CORNER_RADIUS;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (ly >= APP_SURF_Y + 120.0 && ly <= APP_SURF_Y + 150.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsRuntime()->drag = DRAG_OPACITY;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (ly >= APP_SURF_Y + 148.0 && ly <= APP_SURF_Y + 198.0)
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_BLUR, mx);
		return true;
	}
	if (ly >= APP_SURF_Y + 198.0 && ly <= APP_SURF_Y + 248.0)
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_SHADOWS, mx);
		return true;
	}
	if (ly >= APP_MOTION_Y + 40.0 && ly <= APP_MOTION_Y + 90.0)
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_REDUCED, mx);
		return true;
	}
	if (ly >= APP_MOTION_Y + 116.0 && ly <= APP_MOTION_Y + 150.0 && mx >= ix && mx <= ix + iw)
	{
		veilSettingsBeginControlDrag(DRAG_SEG_RENDERER, mx);
		return true;
	}
	if (ly >= APP_MOTION_Y + 158.0 && ly <= APP_MOTION_Y + 208.0)
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_PERF_OVERLAY, mx);
		return true;
	}
	return false;
}

bool veilSettingsAppearanceMouseMove(double cx, double cw, double mx, double my, double scrollY)
{
	bool nextReset = veilUiRectContains(gResetRect, mx, my);
	int nextRow = -1;
	int nextSwatch = -1;
	if (my >= APP_BODY_TOP && mx >= cx && mx <= cx + cw)
	{
		double ly = (my - APP_BODY_TOP) + scrollY;
		double ix = cx + 16.0;
		double iw = cw - 32.0;
		if (ly >= APP_THEME_Y + 122.0 && ly <= APP_THEME_Y + 192.0 && mx >= ix && mx <= ix + iw)
		{
			double gap = iw < 320.0 ? 6.0 : 8.0;
			double swW = (iw - gap * 3.0) / 4.0;
			int row = ly >= APP_THEME_Y + 158.0 ? 1 : 0;
			for (int col = 0; col < 4; col++)
			{
				double sx = ix + (double)col * (swW + gap);
				if (mx >= sx && mx <= sx + swW)
				{
					nextSwatch = row * 4 + col;
					break;
				}
			}
		}
		else if (ly >= APP_SURF_Y + 148.0 && ly < APP_SURF_Y + 198.0)
		{
			nextRow = 0;
		}
		else if (ly >= APP_SURF_Y + 198.0 && ly < APP_SURF_Y + 248.0)
		{
			nextRow = 1;
		}
		else if (ly >= APP_MOTION_Y + 40.0 && ly < APP_MOTION_Y + 90.0)
		{
			nextRow = 2;
		}
		else if (ly >= APP_MOTION_Y + 158.0 && ly < APP_MOTION_Y + 208.0)
		{
			nextRow = 3;
		}
	}
	bool changed = (nextReset != gHoveredReset || nextRow != gHoveredRow || nextSwatch != gHoveredSwatch);
	gHoveredReset = nextReset;
	gHoveredRow = nextRow;
	gHoveredSwatch = nextSwatch;
	return changed;
}

VeilCursorKind veilSettingsAppearanceCursorAt(const VeilState *state, double cx, double cw, double mx, double my, double scrollY)
{
	(void)state;
	if (veilUiRectContains(gResetRect, mx, my))
	{
		return VEIL_CURSOR_HAND;
	}
	if (my < APP_BODY_TOP || mx < cx || mx > cx + cw)
	{
		return VEIL_CURSOR_DEFAULT;
	}
	double ly = (my - APP_BODY_TOP) + scrollY;
	if ((ly >= APP_THEME_Y + 62.0 && ly <= APP_THEME_Y + 96.0) ||
		(ly >= APP_THEME_Y + 122.0 && ly <= APP_THEME_Y + 192.0) ||
		(ly >= APP_SURF_Y + 68.0 && ly <= APP_SURF_Y + 98.0) ||
		(ly >= APP_SURF_Y + 120.0 && ly <= APP_SURF_Y + 150.0) ||
		(ly >= APP_SURF_Y + 148.0 && ly <= APP_SURF_Y + 248.0) ||
		(ly >= APP_MOTION_Y + 40.0 && ly <= APP_MOTION_Y + 90.0) ||
		(ly >= APP_MOTION_Y + 116.0 && ly <= APP_MOTION_Y + 150.0) ||
		(ly >= APP_MOTION_Y + 158.0 && ly <= APP_MOTION_Y + 208.0))
	{
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_DEFAULT;
}
