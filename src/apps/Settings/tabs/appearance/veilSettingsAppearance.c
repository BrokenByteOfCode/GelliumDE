#include "veilSettingsInternal.h"
#include "state/veilState.h"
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

typedef struct
{
	double maxScroll;
	double innerW;
	double viewH;
	double ix;
	double iw;
	VeilRect viewport;
	VeilRect previewCard;
	VeilRect themeCard;
	VeilRect themeSeg;
	VeilRect swatches[VEIL_ACCENT_COUNT];
	VeilRect surfCard;
	VeilRect cornerRow;
	VeilRect cornerSlider;
	VeilRect opacityRow;
	VeilRect opacitySlider;
	VeilRect blurRow;
	VeilRect shadowsRow;
	VeilRect motionCard;
	VeilRect reducedRow;
	VeilRect rendererSeg;
	VeilRect perfRow;
} AppearanceLayout;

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

static AppearanceLayout computeAppearanceLayout(double cx, double cw, double ch, double scrollY)
{
	AppearanceLayout lay;
	lay.maxScroll = veilSettingsAppearanceMaxScroll(ch);
	lay.innerW = lay.maxScroll > 0.0 ? (cw - 10.0) : cw;
	lay.viewH = ch - APP_BODY_TOP - 12.0;
	lay.ix = cx + 16.0;
	lay.iw = lay.innerW - 32.0;
	lay.viewport = (VeilRect){ cx, APP_BODY_TOP, lay.innerW, lay.viewH };

	double baseY = APP_BODY_TOP - scrollY;
	lay.previewCard = (VeilRect){ cx, baseY + APP_PREVIEW_Y, lay.innerW, APP_PREVIEW_H };

	double ty = baseY + APP_THEME_Y;
	lay.themeCard = (VeilRect){ cx, ty, lay.innerW, APP_THEME_H };
	lay.themeSeg = (VeilRect){ lay.ix, ty + 62.0, lay.iw, 34.0 };
	double gap = lay.iw < 320.0 ? 6.0 : 8.0;
	double swW = (lay.iw - gap * 3.0) / 4.0;
	for (int i = 0; i < VEIL_ACCENT_COUNT; i++)
	{
		int col = i % 4;
		int row = i / 4;
		lay.swatches[i] = (VeilRect){
			lay.ix + (double)col * (swW + gap),
			ty + 122.0 + (double)row * 38.0,
			swW,
			32.0
		};
	}

	double sy = baseY + APP_SURF_Y;
	lay.surfCard = (VeilRect){ cx, sy, lay.innerW, APP_SURF_H };
	lay.cornerRow = (VeilRect){ cx, sy + 48.0, lay.innerW, 50.0 };
	lay.cornerSlider = (VeilRect){ lay.ix, sy + 68.0, lay.iw, 30.0 };
	lay.opacityRow = (VeilRect){ cx, sy + 100.0, lay.innerW, 50.0 };
	lay.opacitySlider = (VeilRect){ lay.ix, sy + 120.0, lay.iw, 30.0 };
	lay.blurRow = (VeilRect){ cx, sy + 148.0, lay.innerW, 50.0 };
	lay.shadowsRow = (VeilRect){ cx, sy + 198.0, lay.innerW, 50.0 };

	double my = baseY + APP_MOTION_Y;
	lay.motionCard = (VeilRect){ cx, my, lay.innerW, APP_MOTION_H };
	lay.reducedRow = (VeilRect){ cx, my + 40.0, lay.innerW, 50.0 };
	lay.rendererSeg = (VeilRect){ lay.ix, my + 116.0, lay.iw, 34.0 };
	lay.perfRow = (VeilRect){ cx, my + 158.0, lay.innerW, 50.0 };

	return lay;
}

static int hitSwatch(const AppearanceLayout *lay, double mx, double my)
{
	for (int i = 0; i < VEIL_ACCENT_COUNT; i++)
	{
		if (veilUiRectContains(lay->swatches[i], mx, my))
		{
			return i;
		}
	}
	return -1;
}

static void renderLivePreview(VeilCanvas *c, const VeilState *state, VeilRect rect)
{
	const VeilTokens *t = &state->tokens;
	double rad = t->radiusMedium > 0.0 ? t->radiusMedium : 0.0;
	double sRad = t->radiusSmall > 0.0 ? t->radiusSmall : 0.0;
	veilCanvasFillStrokeRect(c, rect.x, rect.y, rect.w, rect.h, rad, t->panelSurface, 1.0, t->border);

	veilCanvasFillRect(c, rect.x + 8.0, rect.y + 8.0, rect.w - 16.0, 18.0, sRad * 0.6, t->barSurface);
	veilDrawIcon(c, VEIL_ICON_LOGO, rect.x + 20.0, rect.y + 17.0, 9.5, t->accent);
	double midTextW = veilDrawMeasureText(c, t->fontFamily, 9.5, true, "12:00");
	veilDrawText(c, t->fontFamily, 9.5, true, t->textPrimary, rect.x + (rect.w - midTextW) * 0.5, rect.y + 20.5, "12:00");

	double winW = rect.w * 0.66;
	if (winW > 290.0)
	{
		winW = 290.0;
	}
	double winH = 68.0;
	double winX = rect.x + (rect.w - winW) * 0.5;
	double winY = rect.y + 36.0;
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

	AppearanceLayout lay = computeAppearanceLayout(cx, cw, ch, scrollY);
	veilCanvasPushClip(c, cx - 8.0, APP_BODY_TOP, cw + 16.0, lay.viewH);

	renderLivePreview(c, state, lay.previewCard);

	veilSettingsDrawSectionCard(c, t, lay.themeCard.x, lay.themeCard.y, lay.themeCard.w, lay.themeCard.h, "Theme & Color");
	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, lay.ix, lay.themeCard.y + 54.0, "Theme Mode");
	static const char *themeOpts[2] = { "Dark", "Light" };
	double themePress = anim->pressedSegKind == DRAG_SEG_THEME ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, lay.themeSeg.x, lay.themeSeg.y, lay.themeSeg.w, lay.themeSeg.h, themeOpts, 2, anim->themeMode.value, anim->themeMode.velocity, false, true, themePress);

	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, lay.ix, lay.themeCard.y + 114.0, "Accent Color");
	double swFont = lay.swatches[0].w < 64.0 ? 10.5 : 11.5;
	for (int i = 0; i < VEIL_ACCENT_COUNT; i++)
	{
		VeilRect sr = lay.swatches[i];
		bool sel = (state->config.accentId == (VeilAccentId)i);
		bool hov = (gHoveredSwatch == i);
		veilCanvasFillStrokeRect(
			c,
			sr.x,
			sr.y,
			sr.w,
			sr.h,
			t->radiusSmall,
			veilTokensAccentColor((VeilAccentId)i),
			sel ? 2.2 : (hov ? 1.5 : 1.0),
			sel ? t->textPrimary : (hov ? t->textSecondary : t->border)
		);
		const char *lbl = veilTokensAccentLabel((VeilAccentId)i);
		double lw = veilDrawMeasureText(c, t->fontFamily, swFont, sel, lbl);
		double lx = sr.x + (sr.w - lw) * 0.5 + (sel ? 6.0 : 0.0);
		if (sel && sr.w > 56.0)
		{
			veilDrawIcon(c, VEIL_ICON_CHECK, lx - 10.0, sr.y + 16.0, 11.0, t->accentText);
		}
		if (lx < sr.x + 4.0)
		{
			lx = sr.x + 4.0;
		}
		veilDrawTextEllipsized(c, t->fontFamily, swFont, sel, t->accentText, lx, sr.y + 20.5, sr.w - 8.0, lbl);
	}

	veilSettingsDrawSectionCard(c, t, lay.surfCard.x, lay.surfCard.y, lay.surfCard.w, lay.surfCard.h, "Surfaces & Effects");
	char radStr[24];
	snprintf(radStr, sizeof(radStr), "%d px", state->config.windowCornerRadius);
	veilSettingsDrawSliderRow(c, t, lay.cornerRow.x, lay.cornerRow.y, lay.cornerRow.w, "Corner Radius", radStr, (double)state->config.windowCornerRadius / 20.0, false);

	char opStr[24];
	snprintf(opStr, sizeof(opStr), "%d%%", (int)(state->config.glassOpacity * 100.0 + 0.5));
	veilSettingsDrawSliderRow(c, t, lay.opacityRow.x, lay.opacityRow.y, lay.opacityRow.w, "Surface Opacity", opStr, (state->config.glassOpacity - 0.45) / (0.98 - 0.45), false);

	veilSettingsDrawToggleRow(c, t, lay.blurRow.x, lay.blurRow.y, lay.blurRow.w, lay.blurRow.h, "Window Blur", "Blur desktop content behind translucent bars and panels.", anim->windowBlur.value, anim->windowBlur.velocity, gHoveredRow == 0, true);
	veilSettingsDrawToggleRow(c, t, lay.shadowsRow.x, lay.shadowsRow.y, lay.shadowsRow.w, lay.shadowsRow.h, "Window Shadows", "Draw drop shadows beneath floating windows and menus.", anim->windowShadows.value, anim->windowShadows.velocity, gHoveredRow == 1, false);

	veilSettingsDrawSectionCard(c, t, lay.motionCard.x, lay.motionCard.y, lay.motionCard.w, lay.motionCard.h, "Motion & Rendering");
	veilSettingsDrawToggleRow(c, t, lay.reducedRow.x, lay.reducedRow.y, lay.reducedRow.w, lay.reducedRow.h, "Reduced Motion", "Disable spring dock magnification and window animations.", anim->reducedMotion.value, anim->reducedMotion.velocity, gHoveredRow == 2, true);

	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, lay.ix, lay.motionCard.y + 108.0, "Renderer");
	char activeRenderer[160];
	snprintf(
		activeRenderer,
		sizeof(activeRenderer),
		corbanI18nGetCurrent("Active: %s · %s"),
		veilRendererBackendLabel(veilRendererGetBackend(state->renderer)),
		veilRendererGetDeviceName(state->renderer)
	);
	double rw = veilDrawMeasureText(c, t->fontFamily, 11.0, false, activeRenderer);
	double maxRw = lay.iw - 72.0;
	double rx = rw < maxRw ? (lay.ix + lay.iw - rw) : (lay.ix + 72.0);
	veilDrawTextEllipsized(c, t->fontFamily, 11.0, false, t->textSecondary, rx, lay.motionCard.y + 108.0, maxRw, activeRenderer);
	static const char *renderOpts[3] = { "Auto", "Vulkan", "Software" };
	double renderPress = anim->pressedSegKind == DRAG_SEG_RENDERER ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, lay.rendererSeg.x, lay.rendererSeg.y, lay.rendererSeg.w, lay.rendererSeg.h, renderOpts, 3, anim->renderMode.value, anim->renderMode.velocity, false, true, renderPress);

	veilSettingsDrawToggleRow(c, t, lay.perfRow.x, lay.perfRow.y, lay.perfRow.w, lay.perfRow.h, "Performance Overlay", "Show compositor frametime and rendering statistics.", anim->perfOverlay.value, anim->perfOverlay.velocity, gHoveredRow == 3, false);

	veilCanvasPopClip(c);
	if (lay.maxScroll > 0.0)
	{
		veilUiDrawScrollbar(c, t, cx + cw - 4.0, APP_BODY_TOP + 2.0, lay.viewH - 4.0, (int)lay.viewH, APP_TOTAL_H, scrollY);
	}
}

bool veilSettingsAppearanceClick(VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY)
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

	AppearanceLayout lay = computeAppearanceLayout(cx, cw, ch, scrollY);
	if (!veilUiRectContains(lay.viewport, mx, my))
	{
		return false;
	}

	if (veilUiRectContains(lay.themeSeg, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_SEG_THEME, mx);
		return true;
	}
	int swatch = hitSwatch(&lay, mx, my);
	if (swatch >= 0)
	{
		state->config.accentId = (VeilAccentId)swatch;
		veilSettingsAnimateTokensTo(state, state->config.reducedMotion);
		veilSettingsSaveConfig(state, "accent");
		state->needsThemeApply = true;
		state->needsRedraw = true;
		return true;
	}
	if (veilUiRectContains(lay.cornerSlider, mx, my))
	{
		veilSettingsRuntime()->drag = DRAG_CORNER_RADIUS;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (veilUiRectContains(lay.opacitySlider, mx, my))
	{
		veilSettingsRuntime()->drag = DRAG_OPACITY;
		veilSettingsApplyDrag(state, mx);
		return true;
	}
	if (veilUiRectContains(lay.blurRow, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_BLUR, mx);
		return true;
	}
	if (veilUiRectContains(lay.shadowsRow, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_SHADOWS, mx);
		return true;
	}
	if (veilUiRectContains(lay.reducedRow, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_REDUCED, mx);
		return true;
	}
	if (veilUiRectContains(lay.rendererSeg, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_SEG_RENDERER, mx);
		return true;
	}
	if (veilUiRectContains(lay.perfRow, mx, my))
	{
		veilSettingsBeginControlDrag(DRAG_TOGGLE_PERF_OVERLAY, mx);
		return true;
	}
	return false;
}

bool veilSettingsAppearanceMouseMove(double cx, double cw, double ch, double mx, double my, double scrollY)
{
	bool nextReset = veilUiRectContains(gResetRect, mx, my);
	int nextRow = -1;
	int nextSwatch = -1;
	AppearanceLayout lay = computeAppearanceLayout(cx, cw, ch, scrollY);
	if (veilUiRectContains(lay.viewport, mx, my))
	{
		nextSwatch = hitSwatch(&lay, mx, my);
		if (nextSwatch < 0)
		{
			if (veilUiRectContains(lay.blurRow, mx, my))
			{
				nextRow = 0;
			}
			else if (veilUiRectContains(lay.shadowsRow, mx, my))
			{
				nextRow = 1;
			}
			else if (veilUiRectContains(lay.reducedRow, mx, my))
			{
				nextRow = 2;
			}
			else if (veilUiRectContains(lay.perfRow, mx, my))
			{
				nextRow = 3;
			}
		}
	}
	bool changed = (nextReset != gHoveredReset || nextRow != gHoveredRow || nextSwatch != gHoveredSwatch);
	gHoveredReset = nextReset;
	gHoveredRow = nextRow;
	gHoveredSwatch = nextSwatch;
	return changed;
}

VeilCursorKind veilSettingsAppearanceCursorAt(const VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY)
{
	(void)state;
	if (veilUiRectContains(gResetRect, mx, my))
	{
		return VEIL_CURSOR_HAND;
	}
	AppearanceLayout lay = computeAppearanceLayout(cx, cw, ch, scrollY);
	if (!veilUiRectContains(lay.viewport, mx, my))
	{
		return VEIL_CURSOR_DEFAULT;
	}
	if (veilUiRectContains(lay.themeSeg, mx, my) ||
		hitSwatch(&lay, mx, my) >= 0 ||
		veilUiRectContains(lay.cornerSlider, mx, my) ||
		veilUiRectContains(lay.opacitySlider, mx, my) ||
		veilUiRectContains(lay.blurRow, mx, my) ||
		veilUiRectContains(lay.shadowsRow, mx, my) ||
		veilUiRectContains(lay.reducedRow, mx, my) ||
		veilUiRectContains(lay.rendererSeg, mx, my) ||
		veilUiRectContains(lay.perfRow, mx, my))
	{
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_DEFAULT;
}
