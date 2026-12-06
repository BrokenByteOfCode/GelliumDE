#include "veilSettingsInternal.h"
#include "veilSettingsTabs.h"
#include "renderer/veilRenderer.h"
#include "ui/veilUi.h"

#include <stdio.h>
#include <string.h>

void veilSettingsRenderAppearance(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw)
{
	const VeilTokens *t = &state->tokens;
	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 46.0, "Appearance");
	veilDrawTextEllipsized(c, t->fontFamily, 12.5, false, t->textSecondary, cx, 68.0, cw, "Configure color mode, accent, translucency, and motion.");

	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, 108.0, "Theme Mode");
	static const char *themeOpts[2] = { "Dark", "Light" };
	double themePress = anim->pressedSegKind == DRAG_SEG_THEME ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, cx, 118.0, cw, 38.0, themeOpts, 2, anim->themeMode.value, anim->themeMode.velocity, false, false, themePress);

	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, 188.0, "Accent Color");
	double gap = cw < 340.0 ? 6.0 : 8.0;
	double swW = (cw - gap * 3.0) / 4.0;
	double swFont = swW < 64.0 ? 10.5 : 12.0;
	for (int i = 0; i < VEIL_ACCENT_COUNT; i++)
	{
		int column = i % 4;
		int row = i / 4;
		double sx = cx + (double)column * (swW + gap);
		double sy = 198.0 + (double)row * 44.0;
		bool sel = (state->config.accentId == (VeilAccentId)i);
		veilCanvasFillStrokeRect(
			c,
			sx,
			sy,
			swW,
			38.0,
			t->radiusSmall,
			veilTokensAccentColor((VeilAccentId)i),
			sel ? 2.2 : 1.0,
			sel ? t->textPrimary : t->border
		);

		const char *lbl = veilTokensAccentLabel((VeilAccentId)i);
		double lw = veilDrawMeasureText(c, t->fontFamily, swFont, sel, lbl);
		double lx = sx + (swW - lw) * 0.5;
		if (lx < sx + 3.0)
		{
			lx = sx + 3.0;
		}

		veilDrawTextEllipsized(c, t->fontFamily, swFont, sel, t->accentText, lx, sy + 25.0, swW - 6.0, lbl);
	}

	char opStr[32];
	snprintf(opStr, sizeof(opStr), "%d%%", (int)(state->config.glassOpacity * 100.0 + 0.5));
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, 304.0, "Surface Opacity");
	double ow = veilDrawMeasureText(c, t->fontFamily, 12.5, false, opStr);
	veilDrawText(c, t->fontFamily, 12.5, false, t->textSecondary, cx + cw - ow, 304.0, opStr);
	double opFrac = (state->config.glassOpacity - 0.45) / (0.98 - 0.45);
	veilDrawSlider(c, t, cx, 316.0, cw, 24.0, opFrac);

	veilUiDrawToggleCard(
		c,
		t,
		(VeilRect){ cx, 360.0, cw, 58.0 },
		"Reduced Motion",
		"Disable spring dock magnification and compositor window animations.",
		anim->reducedMotion.value,
		anim->reducedMotion.velocity
	);

	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, 442.0, "Renderer");
	char activeRenderer[160];
	snprintf(
		activeRenderer,
		sizeof(activeRenderer),
		corbanI18nGetCurrent("Active: %s · %s"),
		veilRendererBackendLabel(veilRendererGetBackend(state->renderer)),
		veilRendererGetDeviceName(state->renderer)
	);
	double rw = veilDrawMeasureText(c, t->fontFamily, 11.5, false, activeRenderer);
	double maxRw = cw - 92.0;
	double rx = rw < maxRw ? (cx + cw - rw) : (cx + 92.0);
	veilDrawTextEllipsized(c, t->fontFamily, 11.5, false, t->textSecondary, rx, 442.0, maxRw, activeRenderer);
	static const char *renderOpts[3] = { "Auto", "Vulkan", "Software" };
	double renderPress = anim->pressedSegKind == DRAG_SEG_RENDERER ? anim->segPress.value : 0.0;
	veilDrawSegmentedControlInteractive(c, t, cx, 452.0, cw, 36.0, renderOpts, 3, anim->renderMode.value, anim->renderMode.velocity, false, false, renderPress);

	veilUiDrawToggleCard(
		c,
		t,
		(VeilRect){ cx, 502.0, cw, 54.0 },
		"Performance Overlay",
		"Show compositor frametime, texture upload, and bottleneck stats.",
		state->config.perfOverlay ? 1.0 : 0.0,
		0.0
	);
}
