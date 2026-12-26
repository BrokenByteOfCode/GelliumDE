#include "veilSettingsInternal.h"
#include "state/veilState.h"
#include "veilSettingsTabs.h"
#include "ui/veilUi.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define MAX_SETTINGS_LANGS 64
#define LANG_LIST_TOP 116.0
#define LANG_ROW_H 44.0

static VeilLanguageInfo gLangs[MAX_SETTINGS_LANGS];
static int gLangCount = 0;
static int gHoveredLang = -1;
static VeilSmoothScroll gLangScroll;
static bool gLangInitialized = false;

static double listViewHeight(double winH)
{
	double h = winH - LANG_LIST_TOP - 24.0;
	return h < 120.0 ? 120.0 : h;
}

void veilSettingsLanguageRefresh(void)
{
	if (!gLangInitialized)
	{
		veilScrollInit(&gLangScroll, 0.22);
		gLangInitialized = true;
	}
	gLangCount = veilStateDiscoverLanguages(gLangs, MAX_SETTINGS_LANGS);
	gHoveredLang = -1;
}

void veilSettingsLanguageReset(void)
{
	gHoveredLang = -1;
}

bool veilSettingsLanguageUpdate(const VeilState *state, double dt)
{
	if (!gLangInitialized)
	{
		return false;
	}
	return veilScrollUpdate(&gLangScroll, dt, state->config.reducedMotion);
}

void veilSettingsRenderLanguage(VeilCanvas *c, const VeilState *state, double cx, double cw, double winH)
{
	if (!gLangInitialized || gLangCount == 0)
	{
		veilSettingsLanguageRefresh();
	}

	const VeilTokens *t = &state->tokens;
	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 46.0, corbanI18nGet(state->translations, "settings.language.title", "Language"));
	veilDrawTextEllipsized(c, t->fontFamily, 12.5, false, t->textSecondary, cx, 68.0, cw, corbanI18nGet(state->translations, "settings.language.label", "Interface language"));

	double viewH = listViewHeight(winH);
	double totalH = gLangCount > 0 ? ((double)gLangCount * LANG_ROW_H - 6.0) : 0.0;
	bool hasScroll = totalH > viewH;
	double rowW = hasScroll ? (cw - 10.0) : cw;

	veilScrollSetBounds(&gLangScroll, totalH > viewH ? (totalH - viewH) : 0.0);

	if (gLangCount == 0)
	{
		veilDrawText(c, t->fontFamily, 13.0, false, t->textSecondary, cx, LANG_LIST_TOP + 24.0, "No language files found.");
		return;
	}

	int firstIdx = (int)floor(gLangScroll.position / LANG_ROW_H);
	if (firstIdx < 0)
	{
		firstIdx = 0;
	}
	int lastIdx = (int)ceil((gLangScroll.position + viewH) / LANG_ROW_H);
	if (lastIdx > gLangCount)
	{
		lastIdx = gLangCount;
	}

	veilCanvasPushClip(c, cx - 2.0, LANG_LIST_TOP, cw + 4.0, viewH);

	for (int i = firstIdx; i < lastIdx; i++)
	{
		const VeilLanguageInfo *lang = &gLangs[i];
		double ry = LANG_LIST_TOP + (double)i * LANG_ROW_H - gLangScroll.position;
		bool sel = (strcmp(state->config.language, lang->id) == 0);
		bool hov = (gHoveredLang == i);

		VeilColor bg = hov ? t->hoverSurface : t->cardSurface;
		VeilColor border = sel ? t->accent : (hov ? t->textSecondary : t->border);
		double borderW = sel ? 1.8 : 1.0;

		veilCanvasFillStrokeRect(c, cx, ry, rowW, LANG_ROW_H - 6.0, t->radiusSmall, bg, borderW, border);

		veilUiDrawFlag(c, t, lang->code, cx + 10.0, ry + 10.0, 26.0, 18.0, 3.0);

		double checkSpace = sel ? 34.0 : 14.0;
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 13.0, sel, t->textPrimary, cx + 46.0, ry + 23.5, rowW - 46.0 - checkSpace, lang->name);

		if (sel)
		{
			veilDrawIcon(c, VEIL_ICON_CHECK, cx + rowW - 20.0, ry + (LANG_ROW_H - 6.0) * 0.5, 13.0, t->accent);
		}
	}

	veilCanvasPopClip(c);

	if (hasScroll)
	{
		veilUiDrawScrollbar(c, t, cx + cw - 4.0, LANG_LIST_TOP, viewH, (int)viewH, (int)ceil(totalH), gLangScroll.position);
	}
}

bool veilSettingsLanguageClick(VeilState *state, double cx, double cw, double winH, double mx, double my)
{
	double viewH = listViewHeight(winH);
	double totalH = gLangCount > 0 ? ((double)gLangCount * LANG_ROW_H - 6.0) : 0.0;
	double rowW = totalH > viewH ? (cw - 10.0) : cw;
	if (my < LANG_LIST_TOP || my >= LANG_LIST_TOP + viewH || mx < cx || mx > cx + rowW)
	{
		return false;
	}

	double contentY = (my - LANG_LIST_TOP) + gLangScroll.position;
	int idx = (int)floor(contentY / LANG_ROW_H);
	double inRowY = contentY - (double)idx * LANG_ROW_H;
	if (idx < 0 || idx >= gLangCount || inRowY > LANG_ROW_H - 6.0)
	{
		return false;
	}

	if (strcmp(state->config.language, gLangs[idx].id) != 0)
	{
		snprintf(state->config.language, sizeof(state->config.language), "%s", gLangs[idx].id);
		if (!veilStateLoadLanguage(state))
		{
			fprintf(stderr, "gellium-settings: failed to load selected language\n");
		}
		veilSettingsSaveConfig(state, "language");
		veilSettingsSendIpc("sync-config");
		state->needsRedraw = true;
	}
	return true;
}

bool veilSettingsLanguageMouseMove(double cx, double cw, double winH, double mx, double my)
{
	int prev = gHoveredLang;
	gHoveredLang = -1;

	double viewH = listViewHeight(winH);
	double totalH = gLangCount > 0 ? ((double)gLangCount * LANG_ROW_H - 6.0) : 0.0;
	double rowW = totalH > viewH ? (cw - 10.0) : cw;
	if (my >= LANG_LIST_TOP && my < LANG_LIST_TOP + viewH && mx >= cx && mx <= cx + rowW)
	{
		double contentY = (my - LANG_LIST_TOP) + gLangScroll.position;
		int idx = (int)floor(contentY / LANG_ROW_H);
		double inRowY = contentY - (double)idx * LANG_ROW_H;
		if (idx >= 0 && idx < gLangCount && inRowY <= LANG_ROW_H - 6.0)
		{
			gHoveredLang = idx;
		}
	}

	return prev != gHoveredLang;
}

bool veilSettingsLanguageScroll(const VeilState *state, double winH, int deltaSteps)
{
	double viewH = listViewHeight(winH);
	double totalH = gLangCount > 0 ? ((double)gLangCount * LANG_ROW_H - 6.0) : 0.0;
	double maxScroll = totalH - viewH;
	if (maxScroll <= 0.0)
	{
		return false;
	}
	veilScrollSetBounds(&gLangScroll, maxScroll);
	bool changed = veilScrollWheel(&gLangScroll, deltaSteps, 48.0, veilAnimNowSec());
	if (changed && state->config.reducedMotion)
	{
		veilScrollUpdate(&gLangScroll, 0.0, true);
	}
	return changed;
}

VeilCursorKind veilSettingsLanguageCursorAt(double cx, double cw, double winH, double mx, double my)
{
	double viewH = listViewHeight(winH);
	double totalH = gLangCount > 0 ? ((double)gLangCount * LANG_ROW_H - 6.0) : 0.0;
	double rowW = totalH > viewH ? (cw - 10.0) : cw;
	if (my >= LANG_LIST_TOP && my < LANG_LIST_TOP + viewH && mx >= cx && mx <= cx + rowW)
	{
		double contentY = (my - LANG_LIST_TOP) + gLangScroll.position;
		int idx = (int)floor(contentY / LANG_ROW_H);
		double inRowY = contentY - (double)idx * LANG_ROW_H;
		if (idx >= 0 && idx < gLangCount && inRowY <= LANG_ROW_H - 6.0)
		{
			return VEIL_CURSOR_HAND;
		}
	}
	return VEIL_CURSOR_DEFAULT;
}
