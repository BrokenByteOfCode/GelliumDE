#include "veilSettingsShortcutsInternal.h"
#include "state/veilState.h"
#include "veilSettingsKeyboard.h"
#include "renderer/veilRenderer.h"
#include "services/theme/veilKeysSync.h"
#include "ui/veilUi.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define SC_ROW_H 42.0
#define SC_HDR_H 32.0

static VeilShortcutUiState gSc;

VeilShortcutUiState *veilSettingsShortcutsState(void)
{
	return &gSc;
}

static bool containsIgnoreCase(const char *hay, const char *needle)
{
	if (needle == NULL || needle[0] == '\0')
	{
		return true;
	}
	if (hay == NULL)
	{
		return false;
	}
	size_t nLen = strlen(needle);
	size_t hLen = strlen(hay);
	if (nLen > hLen)
	{
		return false;
	}
	for (size_t i = 0; i <= hLen - nLen; i++)
	{
		bool ok = true;
		for (size_t j = 0; j < nLen; j++)
		{
			if (tolower((unsigned char)hay[i + j]) != tolower((unsigned char)needle[j]))
			{
				ok = false;
				break;
			}
		}
		if (ok)
		{
			return true;
		}
	}
	return false;
}

void veilSettingsShortcutsEnsureSearch(const VeilState *state)
{
	if (!gSc.searchInitialized)
	{
		veilInputInit(&gSc.searchInput, VEIL_INPUT_STYLE_FIELD, "Search shortcuts...");
		gSc.searchInput.insetSurface = true;
		gSc.searchInput.maxLength = 64;
		veilInputSetLeadingIcon(&gSc.searchInput, true, VEIL_ICON_SEARCH);
		gSc.searchInput.showClearButton = true;
		gSc.searchInitialized = true;
	}
	if (state != NULL && state->renderer != NULL)
	{
		VeilFont *font = veilRendererGetFont(state->renderer);
		veilInputSetFont(&gSc.searchInput, font, state->tokens.fontFamily);
	}
}

VeilInput *veilSettingsShortcutsSearchInput(void)
{
	if (!gSc.searchInitialized)
	{
		return NULL;
	}
	return &gSc.searchInput;
}

static void ensureScSprings(void)
{
	if (!gSc.springsInit)
	{
		veilSpringInit(&gSc.popupSpring, 0.0, 420.0, 30.0);
		veilSpringInit(&gSc.setModalSpring, 0.0, 420.0, 30.0);
		gSc.springsInit = true;
	}
}

void veilSettingsShortcutsReset(void)
{
	ensureScSprings();
	gSc.activeCategory = -1;
	gSc.hoveredRow = -1;
	gSc.hoveredDel = false;
	gSc.hoveredTopBtn = -1;
	gSc.hoveredModalBtn = -1;
	gSc.hoveredClearKey = false;
	gSc.hoveredFormBtn = -1;
	gSc.pendingCaptured = false;
	gSc.pendingBinding[0] = '\0';
	gSc.banner[0] = '\0';
	veilSpringInit(&gSc.popupSpring, 0.0, 420.0, 30.0);
	veilSpringInit(&gSc.setModalSpring, 0.0, 420.0, 30.0);
	if (gSc.searchInitialized)
	{
		veilInputSetText(&gSc.searchInput, "");
	}
}

void veilSettingsShortcutsOpenPopup(const VeilState *state)
{
	ensureScSprings();
	gSc.activeCategory = -1;
	gSc.hoveredRow = -1;
	gSc.hoveredTopBtn = -1;
	gSc.banner[0] = '\0';
	veilSettingsShortcutsEnsureSearch(state);
	veilInputSetText(&gSc.searchInput, "");
	if (state != NULL)
	{
		veilInputSetFocus(&gSc.searchInput, false, veilAnimNowSec(), state->config.reducedMotion);
	}
	veilSpringInit(&gSc.popupSpring, (state != NULL && state->config.reducedMotion) ? 1.0 : 0.0, 420.0, 30.0);
	gSc.popupSpring.target = 1.0;
}

bool veilSettingsShortcutsUpdate(const VeilState *state, double dt)
{
	if (state == NULL)
	{
		return false;
	}
	ensureScSprings();
	bool reduced = state->config.reducedMotion;
	bool active = false;
	gSc.popupSpring.target = veilSettingsKeyboardInShortcutsView() ? 1.0 : 0.0;
	active |= veilSpringStep(&gSc.popupSpring, dt, reduced);
	active |= veilSpringStep(&gSc.setModalSpring, dt, reduced);
	return active;
}

void veilSettingsTabsInitCustomForm(const VeilState *state, VeilCustomShortcutForm *form)
{
	if (form == NULL)
	{
		return;
	}

	memset(form, 0, sizeof(*form));
	veilInputInit(&form->labelInput, VEIL_INPUT_STYLE_FIELD, "e.g. Screenshot");
	form->labelInput.insetSurface = true;
	form->labelInput.maxLength = VEIL_NAME_MAX - 1;

	veilInputInit(&form->cmdInput, VEIL_INPUT_STYLE_FIELD, "e.g. flameshot gui");
	form->cmdInput.insetSurface = true;
	form->cmdInput.monospace = true;
	form->cmdInput.fontSize = 11.5;
	form->cmdInput.maxLength = VEIL_CMD_MAX - 1;
	veilInputSetLeadingIcon(&form->cmdInput, true, VEIL_ICON_TERMINAL);

	if (state != NULL && state->renderer != NULL)
	{
		VeilFont *font = veilRendererGetFont(state->renderer);
		veilInputSetFont(&form->labelInput, font, state->tokens.fontFamily);
		veilInputSetFont(&form->cmdInput, font, state->tokens.monoFamily);
	}
}

VeilInput *veilSettingsTabsActiveCustomInput(VeilCustomShortcutForm *form)
{
	if (form == NULL || !form->open)
	{
		return NULL;
	}
	if (form->activeField == VEIL_CS_FIELD_LABEL)
	{
		return &form->labelInput;
	}
	if (form->activeField == VEIL_CS_FIELD_CMD)
	{
		return &form->cmdInput;
	}
	return NULL;
}

void veilSettingsShortcutsSyncFormFocus(VeilCustomShortcutForm *form, double nowSec, bool reducedMotion)
{
	veilInputSetFocus(&form->labelInput, form->activeField == VEIL_CS_FIELD_LABEL, nowSec, reducedMotion);
	veilInputSetFocus(&form->cmdInput, form->activeField == VEIL_CS_FIELD_CMD, nowSec, reducedMotion);
}

static void appendGroup(
	const VeilConfig *cfg,
	const char *query,
	const char *title,
	const VeilShortcutId *ids,
	int idCount,
	VeilShortcutDisplayItem *out,
	int *countOut,
	int maxOut
)
{
	int matched[VEIL_SHORTCUT_COUNT];
	int matchCount = 0;
	for (int i = 0; i < idCount; i++)
	{
		const char *lbl = veilConfigShortcutLabel(ids[i]);
		char disp[64];
		veilKeysFormatDisplay(cfg->shortcuts[ids[i]], disp, (int)sizeof(disp));
		if (containsIgnoreCase(lbl, query) || containsIgnoreCase(disp, query) || containsIgnoreCase(title, query))
		{
			matched[matchCount++] = (int)ids[i];
		}
	}
	if (matchCount == 0 || *countOut >= maxOut)
	{
		return;
	}
	out[(*countOut)++] = (VeilShortcutDisplayItem){ VEIL_SC_ITEM_HEADER, -1, title, false, false };
	for (int i = 0; i < matchCount && *countOut < maxOut; i++)
	{
		out[(*countOut)++] = (VeilShortcutDisplayItem){
			VEIL_SC_ITEM_SYS,
			matched[i],
			veilConfigShortcutLabel((VeilShortcutId)matched[i]),
			i == 0,
			i == matchCount - 1
		};
	}
}

int veilSettingsShortcutsBuildItems(const VeilConfig *cfg, int activeCategory, const char *query, VeilShortcutDisplayItem *out, int maxOut)
{
	int count = 0;
	static const VeilShortcutId navIds[] = { VEIL_KEY_INPUT_SOURCE, VEIL_KEY_MON_PREV, VEIL_KEY_MON_NEXT };
	static const VeilShortcutId winIds[] = { VEIL_KEY_SNAP_LEFT, VEIL_KEY_SNAP_RIGHT, VEIL_KEY_SNAP_MAX, VEIL_KEY_SNAP_DOWN, VEIL_KEY_CLOSE };
	static const VeilShortcutId sysIds[] = { VEIL_KEY_LAUNCHER, VEIL_KEY_CONTROL, VEIL_KEY_SETTINGS, VEIL_KEY_TERMINAL, VEIL_KEY_RUN, VEIL_KEY_RESTART };

	bool hasQuery = (query != NULL && query[0] != '\0');
	if (!hasQuery && activeCategory < 0)
	{
		static const char *catNames[4] = { "Navigation", "Windows", "System", "Custom Shortcuts" };
		for (int c = 0; c < 4 && count < maxOut; c++)
		{
			out[count++] = (VeilShortcutDisplayItem){
				VEIL_SC_ITEM_CATEGORY,
				c,
				catNames[c],
				c == 0,
				c == 3
			};
		}
		return count;
	}

	if (!hasQuery && activeCategory >= 0)
	{
		static const char *catNames[4] = { "Navigation", "Windows", "System", "Custom Shortcuts" };
		const VeilShortcutId *ids = NULL;
		int idCount = 0;
		if (activeCategory == 0)
		{
			ids = navIds;
			idCount = 3;
		}
		else if (activeCategory == 1)
		{
			ids = winIds;
			idCount = 5;
		}
		else if (activeCategory == 2)
		{
			ids = sysIds;
			idCount = 6;
		}

		if (activeCategory < 3 && ids != NULL)
		{
			out[count++] = (VeilShortcutDisplayItem){ VEIL_SC_ITEM_BACK, activeCategory, catNames[activeCategory], true, idCount == 0 };
			for (int i = 0; i < idCount && count < maxOut; i++)
			{
				out[count++] = (VeilShortcutDisplayItem){
					VEIL_SC_ITEM_SYS,
					(int)ids[i],
					veilConfigShortcutLabel(ids[i]),
					false,
					i == idCount - 1
				};
			}
			return count;
		}

		bool showAdd = cfg->customShortcutCount < VEIL_MAX_CUSTOM_SHORTCUTS;
		out[count++] = (VeilShortcutDisplayItem){ VEIL_SC_ITEM_BACK, 3, catNames[3], true, !showAdd && cfg->customShortcutCount == 0 };
		for (int i = 0; i < cfg->customShortcutCount && count < maxOut; i++)
		{
			const VeilCustomShortcut *cs = &cfg->customShortcuts[i];
			out[count++] = (VeilShortcutDisplayItem){
				VEIL_SC_ITEM_CUSTOM,
				i,
				cs->label[0] != '\0' ? cs->label : cs->command,
				false,
				!showAdd && (i == cfg->customShortcutCount - 1)
			};
		}
		if (showAdd && count < maxOut)
		{
			out[count++] = (VeilShortcutDisplayItem){ VEIL_SC_ITEM_ADD_CUSTOM, -1, "Add Custom Shortcut", false, true };
		}
		return count;
	}

	appendGroup(cfg, query, "Navigation", navIds, 3, out, &count, maxOut);
	appendGroup(cfg, query, "Windows", winIds, 5, out, &count, maxOut);
	appendGroup(cfg, query, "System", sysIds, 6, out, &count, maxOut);

	int customMatched[VEIL_MAX_CUSTOM_SHORTCUTS];
	int customMatchCount = 0;
	for (int i = 0; i < cfg->customShortcutCount; i++)
	{
		const VeilCustomShortcut *cs = &cfg->customShortcuts[i];
		const char *lbl = cs->label[0] != '\0' ? cs->label : cs->command;
		if (containsIgnoreCase(lbl, query) || containsIgnoreCase(cs->command, query) || containsIgnoreCase("Custom Shortcuts", query))
		{
			customMatched[customMatchCount++] = i;
		}
	}

	if (customMatchCount > 0 && count < maxOut)
	{
		out[count++] = (VeilShortcutDisplayItem){ VEIL_SC_ITEM_HEADER, -1, "Custom Shortcuts", false, false };
		for (int i = 0; i < customMatchCount && count < maxOut; i++)
		{
			int ci = customMatched[i];
			const VeilCustomShortcut *cs = &cfg->customShortcuts[ci];
			out[count++] = (VeilShortcutDisplayItem){
				VEIL_SC_ITEM_CUSTOM,
				ci,
				cs->label[0] != '\0' ? cs->label : cs->command,
				i == 0,
				i == customMatchCount - 1
			};
		}
	}

	return count;
}

int veilSettingsShortcutsFindConflict(const VeilConfig *cfg, const char *binding, int selfRecIdx, char *conflictNameOut, int outSize)
{
	if (cfg == NULL || binding == NULL || binding[0] == '\0')
	{
		return -1;
	}

	int customCount = cfg->customShortcutCount;
	for (int i = 0; i < customCount; i++)
	{
		if (i == selfRecIdx)
		{
			continue;
		}
		if (strcasecmp(binding, cfg->customShortcuts[i].binding) == 0)
		{
			if (conflictNameOut != NULL && outSize > 0)
			{
				snprintf(conflictNameOut, (size_t)outSize, "%s", cfg->customShortcuts[i].label);
			}
			return i;
		}
	}

	for (int i = 0; i < VEIL_SHORTCUT_COUNT; i++)
	{
		int recIdx = customCount + i;
		if (recIdx == selfRecIdx)
		{
			continue;
		}
		if (strcasecmp(binding, cfg->shortcuts[i]) == 0)
		{
			if (conflictNameOut != NULL && outSize > 0)
			{
				snprintf(conflictNameOut, (size_t)outSize, "%s", veilConfigShortcutLabel((VeilShortcutId)i));
			}
			return recIdx;
		}
	}

	return -1;
}

VeilRect veilSettingsShortcutsPopupRect(double cx, double cw, double ch)
{
	double fullW = cx + cw + 24.0;
	double mw = fullW < 560.0 ? (fullW - 24.0) : 520.0;
	double mh = ch < 520.0 ? (ch - 48.0) : 470.0;
	if (mw < 290.0)
	{
		mw = 290.0;
	}
	if (mh < 280.0)
	{
		mh = 280.0;
	}
	return (VeilRect){ (fullW - mw) * 0.5, (ch - mh) * 0.5, mw, mh };
}

double veilSettingsShortcutsListTop(VeilRect popup)
{
	double top = popup.y + 98.0;
	if (gSc.banner[0] != '\0')
	{
		top += 34.0;
	}
	return top;
}

double veilSettingsShortcutsViewHeight(VeilRect popup)
{
	double listTop = veilSettingsShortcutsListTop(popup);
	double viewH = (popup.y + popup.h - 14.0) - listTop;
	return viewH < 100.0 ? 100.0 : viewH;
}

void veilSettingsShortcutsSaveCustomForm(VeilState *state, VeilCustomShortcutForm *form)
{
	if (form->cmdInput.length == 0 && form->binding[0] == '\0')
	{
		snprintf(form->errorMessage, sizeof(form->errorMessage), "Enter a command and record a key combination.");
		return;
	}
	if (form->cmdInput.length == 0)
	{
		snprintf(form->errorMessage, sizeof(form->errorMessage), "Enter a command to run (e.g. alacritty).");
		return;
	}
	if (form->binding[0] == '\0')
	{
		snprintf(form->errorMessage, sizeof(form->errorMessage), "Click Key Combination and press a shortcut.");
		return;
	}

	char conflictName[VEIL_NAME_MAX] = "";
	if (veilSettingsShortcutsFindConflict(&state->config, form->binding, -1, conflictName, (int)sizeof(conflictName)) >= 0)
	{
		char disp[64];
		veilKeysFormatDisplay(form->binding, disp, (int)sizeof(disp));
		snprintf(gSc.banner, sizeof(gSc.banner), "Conflict: %s is already used by %s.", disp, conflictName);
	}
	else
	{
		gSc.banner[0] = '\0';
	}

	if (veilConfigAddCustomShortcut(&state->config, form->labelInput.text, form->binding, form->cmdInput.text))
	{
		veilConfigSave(&state->config);
		veilKeysSyncWrite(&state->config);
		veilSettingsTabsInitCustomForm(state, form);
	}
	else
	{
		snprintf(form->errorMessage, sizeof(form->errorMessage), "Custom shortcut limit reached.");
	}
}

void veilSettingsShortcutsApplyRecording(VeilState *state, int *recordingIndex)
{
	if (state == NULL || recordingIndex == NULL || *recordingIndex < 0 || !gSc.pendingCaptured)
	{
		return;
	}
	int customCount = state->config.customShortcutCount;
	char conflictName[VEIL_NAME_MAX] = "";
	if (gSc.pendingBinding[0] != '\0' &&
		veilSettingsShortcutsFindConflict(&state->config, gSc.pendingBinding, *recordingIndex, conflictName, (int)sizeof(conflictName)) >= 0)
	{
		char disp[64];
		veilKeysFormatDisplay(gSc.pendingBinding, disp, (int)sizeof(disp));
		snprintf(gSc.banner, sizeof(gSc.banner), "Conflict: %s is also used by %s.", disp, conflictName);
	}
	else
	{
		gSc.banner[0] = '\0';
	}

	if (*recordingIndex < customCount)
	{
		snprintf(state->config.customShortcuts[*recordingIndex].binding, VEIL_BIND_MAX, "%s", gSc.pendingBinding);
	}
	else
	{
		int sysIdx = *recordingIndex - customCount;
		if (sysIdx >= 0 && sysIdx < VEIL_SHORTCUT_COUNT)
		{
			snprintf(state->config.shortcuts[sysIdx], VEIL_BIND_MAX, "%s", gSc.pendingBinding);
		}
	}
	veilConfigSave(&state->config);
	veilKeysSyncWrite(&state->config);
	*recordingIndex = -1;
	gSc.pendingCaptured = false;
	gSc.pendingBinding[0] = '\0';
}

static void renderKeyboardIllustration(VeilCanvas *c, const VeilTokens *t, double cx, double topY)
{
	const int rowCounts[3] = { 7, 7, 6 };
	double keyW = 24.0;
	double keyH = 14.0;
	double gap = 4.0;
	for (int r = 0; r < 3; r++)
	{
		int cols = rowCounts[r];
		double rowW = (double)cols * keyW + (double)(cols - 1) * gap;
		double x0 = cx - rowW * 0.5 + (r == 1 ? 6.0 : (r == 2 ? 12.0 : 0.0));
		double y0 = topY + (double)r * (keyH + 4.0);
		for (int col = 0; col < cols; col++)
		{
			double kx = x0 + (double)col * (keyW + gap);
			veilCanvasFillStrokeRect(c, kx, y0, keyW, keyH, 3.0, t->textPrimary, 1.0, t->border);
		}
	}
	double arrowX[3] = { cx - 72.0, cx - 8.0, cx + 68.0 };
	for (int i = 0; i < 3; i++)
	{
		double ax = arrowX[i];
		double ay = topY - 22.0 + (i == 1 ? 6.0 : 0.0);
		veilCanvasLine(c, ax, ay, ax, ay + 14.0, 2.0, t->textSecondary);
		veilCanvasLine(c, ax - 4.0, ay + 10.0, ax, ay + 14.0, 2.0, t->textSecondary);
		veilCanvasLine(c, ax + 4.0, ay + 10.0, ax, ay + 14.0, 2.0, t->textSecondary);
	}
}

static void renderKeycapPreview(VeilCanvas *c, const VeilTokens *t, const char *binding, double cx, double cy, VeilRect *clearRectOut)
{
	if (binding[0] == '\0')
	{
		double bw = 90.0;
		veilUiDrawBadge(c, t, cx - bw * 0.5, cy - 16.0, bw, 32.0, 6.0, t->controlSurface, t->border, t->textSecondary, t->fontFamily, 13.0, true, "Disabled");
		if (clearRectOut != NULL)
		{
			*clearRectOut = (VeilRect){ 0, 0, 0, 0 };
		}
		return;
	}

	char copy[VEIL_BIND_MAX];
	snprintf(copy, sizeof(copy), "%s", binding);
	const char *tokens[8];
	int tokCount = 0;
	char *savePtr = NULL;
	char *tok = strtok_r(copy, " ", &savePtr);
	while (tok != NULL && tokCount < 8)
	{
		if (strcmp(tok, "Mod4") == 0)
		{
			tokens[tokCount++] = "Super";
		}
		else if (strcmp(tok, "Mod1") == 0)
		{
			tokens[tokCount++] = "Alt";
		}
		else if (strcmp(tok, "Control") == 0)
		{
			tokens[tokCount++] = "Ctrl";
		}
		else if (strcmp(tok, "space") == 0)
		{
			tokens[tokCount++] = "Space";
		}
		else
		{
			tokens[tokCount++] = tok;
		}
		tok = strtok_r(NULL, " ", &savePtr);
	}

	double widths[8];
	double totalW = 0.0;
	for (int i = 0; i < tokCount; i++)
	{
		widths[i] = veilDrawMeasureText(c, t->fontFamily, 13.0, true, tokens[i]) + 22.0;
		if (widths[i] < 36.0)
		{
			widths[i] = 36.0;
		}
		totalW += widths[i];
		if (i > 0)
		{
			totalW += 18.0;
		}
	}

	double x = cx - totalW * 0.5;
	for (int i = 0; i < tokCount; i++)
	{
		if (i > 0)
		{
			veilDrawText(c, t->fontFamily, 13.0, false, t->textSecondary, x + 4.0, cy + 4.5, "+");
			x += 18.0;
		}
		veilUiDrawBadge(c, t, x, cy - 17.0, widths[i], 34.0, 6.0, t->controlSurface, t->border, t->textPrimary, t->fontFamily, 13.0, true, tokens[i]);
		x += widths[i];
	}

	if (clearRectOut != NULL)
	{
		*clearRectOut = (VeilRect){ x + 14.0, cy - 14.0, 28.0, 28.0 };
		veilUiDrawIconButton(c, t, *clearRectOut, VEIL_ICON_CLOSE, 10.0, gSc.hoveredClearKey, true, true);
	}
}

static void renderSetShortcutModal(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch, int recordingIndex)
{
	const VeilTokens *t = &state->tokens;
	double sp = veilClamp(gSc.setModalSpring.value, 0.0, 1.0);
	if (sp <= 0.01)
	{
		return;
	}
	double fullW = cx + cw + 24.0;
	double mw = fullW < 460.0 ? (fullW - 24.0) : 440.0;
	double mh = 290.0;
	double mx = (fullW - mw) * 0.5;
	double my = (ch - mh) * 0.5 + (1.0 - sp) * 16.0;

	veilCanvasFillRect(c, 0.0, 0.0, cx + cw + 40.0, ch + 40.0, 0.0, (VeilColor){ 0.0, 0.0, 0.0, 0.55 * sp });
	veilCanvasSetAlpha(c, sp);
	VeilColor modalBg = { t->panelSurface.r, t->panelSurface.g, t->panelSurface.b, 0.99 };
	veilCanvasFillStrokeRect(c, mx, my, mw, mh, t->radiusMedium, modalBg, 1.0, t->border);
	veilCanvasLine(c, mx + 1.0, my + 48.0, mx + mw - 1.0, my + 48.0, 1.0, t->border);

	double cancelW = veilDrawMeasureText(c, t->fontFamily, 12.0, true, "Cancel") + 24.0;
	if (cancelW < 84.0)
	{
		cancelW = 84.0;
	}
	double setW = veilDrawMeasureText(c, t->fontFamily, 12.0, true, "Set") + 24.0;
	if (setW < 72.0)
	{
		setW = 72.0;
	}
	VeilRect cancelRect = { mx + 14.0, my + 12.0, cancelW, 30.0 };
	VeilRect setRect = { mx + mw - setW - 14.0, my + 12.0, setW, 30.0 };
	veilUiDrawButton(c, t, cancelRect, "Cancel", VEIL_BTN_SECONDARY, false, VEIL_ICON_LOGO, gSc.hoveredModalBtn == 0, false);
	veilUiDrawButton(c, t, setRect, "Set", VEIL_BTN_PRIMARY, false, VEIL_ICON_LOGO, gSc.hoveredModalBtn == 1 && gSc.pendingCaptured, !gSc.pendingCaptured);

	const char *mTitle = "Set Shortcut";
	double tw = veilDrawMeasureText(c, t->fontFamily, 14.0, true, mTitle);
	veilDrawText(c, t->fontFamily, 14.0, true, t->textPrimary, mx + (mw - tw) * 0.5, my + 32.0, mTitle);

	int customCount = state->config.customShortcutCount;
	const char *actName = "Shortcut";
	if (recordingIndex < customCount)
	{
		const VeilCustomShortcut *cs = &state->config.customShortcuts[recordingIndex];
		actName = cs->label[0] != '\0' ? cs->label : cs->command;
	}
	else
	{
		actName = veilConfigShortcutLabel((VeilShortcutId)(recordingIndex - customCount));
	}

	char prompt[192];
	const char *pFmt = corbanI18nGetCurrent("Enter new shortcut to change %s");
	snprintf(prompt, sizeof(prompt), pFmt, corbanI18nGetCurrent(actName));
	double pw = veilDrawMeasureTextPlain(c, t->fontFamily, 13.0, false, prompt);
	double px = pw < mw - 32.0 ? mx + (mw - pw) * 0.5 : mx + 16.0;
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 13.0, false, t->textPrimary, px, my + 78.0, mw - 32.0, prompt);

	if (!gSc.pendingCaptured)
	{
		renderKeyboardIllustration(c, t, mx + mw * 0.5, my + 142.0);
		const char *hint = "Press Esc to cancel or Backspace to disable the keyboard shortcut.";
		double hw = veilDrawMeasureText(c, t->fontFamily, 11.5, false, hint);
		double hx = hw < mw - 32.0 ? mx + (mw - hw) * 0.5 : mx + 16.0;
		veilDrawTextEllipsized(c, t->fontFamily, 11.5, false, t->textSecondary, hx, my + mh - 28.0, mw - 32.0, hint);
	}
	else
	{
		renderKeycapPreview(c, t, gSc.pendingBinding, mx + mw * 0.5, my + 160.0, NULL);
		if (gSc.pendingBinding[0] != '\0')
		{
			char conflictName[VEIL_NAME_MAX] = "";
			if (veilSettingsShortcutsFindConflict(&state->config, gSc.pendingBinding, recordingIndex, conflictName, (int)sizeof(conflictName)) >= 0)
			{
				char warn[192];
				const char *wFmt = corbanI18nGetCurrent("Already assigned to %s.");
				snprintf(warn, sizeof(warn), wFmt, corbanI18nGetCurrent(conflictName));
				double ww = veilDrawMeasureTextPlain(c, t->fontFamily, 11.5, true, warn);
				double wx = ww < mw - 32.0 ? mx + (mw - ww) * 0.5 : mx + 16.0;
				veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, true, t->danger, wx, my + mh - 28.0, mw - 32.0, warn);
			}
		}
	}
	veilCanvasSetAlpha(c, 1.0);
}

static void renderCustomFormCard(VeilCanvas *c, const VeilTokens *t, double cx, double cw, double cardY, VeilCustomShortcutForm *form)
{
	double cardH = form->errorMessage[0] != '\0' ? 286.0 : 264.0;
	double fx = cx + 16.0;
	double fw = cw - 32.0;

	veilCanvasFillStrokeRect(c, cx, cardY, cw, cardH, t->radiusMedium, t->cardSurface, 1.0, t->border);
	veilDrawText(c, t->fontFamily, 14.0, true, t->textPrimary, fx, cardY + 26.0, "New Custom Shortcut");

	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, fx, cardY + 50.0, "Name (optional)");
	veilInputRender(c, t, &form->labelInput, (VeilRect){ fx, cardY + 58.0, fw, 34.0 });

	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, fx, cardY + 112.0, "Command");
	veilInputRender(c, t, &form->cmdInput, (VeilRect){ fx, cardY + 120.0, fw, 34.0 });

	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, fx, cardY + 174.0, "Key Combination");
	bool fKey = (form->activeField == VEIL_CS_FIELD_KEY);
	veilCanvasFillStrokeRect(c, fx, cardY + 182.0, fw, 32.0, t->radiusSmall, fKey ? t->accent : t->panelSurface, fKey ? 1.8 : 1.0, fKey ? t->accent : t->border);
	char keyDisp[96];
	if (fKey)
	{
		snprintf(keyDisp, sizeof(keyDisp), "Press key combination (Esc to cancel)...");
	}
	else if (form->binding[0] != '\0')
	{
		veilKeysFormatDisplay(form->binding, keyDisp, (int)sizeof(keyDisp));
	}
	else
	{
		snprintf(keyDisp, sizeof(keyDisp), "Click to record shortcut");
	}
	VeilColor keyFg = fKey ? t->accentText : (form->binding[0] != '\0' ? t->textPrimary : t->textSecondary);
	veilDrawTextEllipsized(c, t->monoFamily, 11.5, fKey || form->binding[0] != '\0', keyFg, fx + 10.0, cardY + 202.5, fw - 20.0, keyDisp);

	double btnY = cardY + 224.0;
	if (form->errorMessage[0] != '\0')
	{
		veilDrawTextEllipsized(c, t->fontFamily, 11.5, true, t->danger, fx, cardY + 232.0, fw, form->errorMessage);
		btnY = cardY + 246.0;
	}

	bool canSave = (form->cmdInput.length > 0 && form->binding[0] != '\0');
	double saveW = 136.0;
	double cancelW = 86.0;
	veilUiDrawButton(c, t, (VeilRect){ fx, btnY, saveW, 30.0 }, "Save Shortcut", VEIL_BTN_PRIMARY, false, VEIL_ICON_LOGO, gSc.hoveredFormBtn == 0 && canSave, !canSave);
	veilUiDrawButton(c, t, (VeilRect){ fx + saveW + 10.0, btnY, cancelW, 30.0 }, "Cancel", VEIL_BTN_SUBTLE, false, VEIL_ICON_LOGO, gSc.hoveredFormBtn == 1, false);
}

static void drawShortcutRowFill(VeilCanvas *c, double x, double y, double w, double h, double radius, bool isFirst, bool isLast, VeilColor fill)
{
	double r = radius > 1.0 ? (radius - 1.0) : 0.0;
	if (isFirst && isLast)
	{
		veilCanvasFillRect(c, x + 1.0, y + 1.0, w - 2.0, h - 2.0, r, fill);
		return;
	}
	if (isFirst)
	{
		veilCanvasPushClip(c, x + 1.0, y + 1.0, w - 2.0, h - 1.0);
		veilCanvasFillRect(c, x + 1.0, y + 1.0, w - 2.0, (h - 1.0) + r, r, fill);
		veilCanvasPopClip(c);
		return;
	}
	if (isLast)
	{
		veilCanvasPushClip(c, x + 1.0, y, w - 2.0, h - 1.0);
		veilCanvasFillRect(c, x + 1.0, y - r, w - 2.0, (h - 1.0) + r, r, fill);
		veilCanvasPopClip(c);
		return;
	}
	veilCanvasFillRect(c, x + 1.0, y, w - 2.0, h, 0.0, fill);
}

static void drawChevronRight(VeilCanvas *c, double cx, double cy, double r, VeilColor col)
{
	double x0 = cx - r * 0.35;
	double x1 = cx + r * 0.45;
	veilCanvasLine(c, x0, cy - r, x1, cy, 1.8, col);
	veilCanvasLine(c, x1, cy, x0, cy + r, 1.8, col);
}

void veilSettingsRenderShortcuts(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch, int recordingIndex, double scrollY, VeilCustomShortcutForm *form)
{
	ensureScSprings();
	veilSettingsKeyboardRender(c, state, cx, cw, ch);
	veilSettingsKeyboardRenderPicker(c, state, cx, cw, ch);

	if (!veilSettingsKeyboardInShortcutsView() && gSc.popupSpring.value <= 0.01)
	{
		return;
	}

	double pp = veilClamp(gSc.popupSpring.value, 0.0, 1.0);
	if (pp <= 0.01)
	{
		return;
	}

	veilSettingsShortcutsEnsureSearch(state);
	const VeilTokens *t = &state->tokens;
	VeilRect p = veilSettingsShortcutsPopupRect(cx, cw, ch);
	p.y += (1.0 - pp) * 16.0;

	veilCanvasFillRect(c, 0.0, 0.0, cx + cw + 40.0, ch + 40.0, 0.0, (VeilColor){ 0.0, 0.0, 0.0, 0.68 * pp });
	veilCanvasSetAlpha(c, pp);

	VeilColor modalBg = { t->panelSurface.r, t->panelSurface.g, t->panelSurface.b, 0.99 };
	veilCanvasFillStrokeRect(c, p.x, p.y, p.w, p.h, t->radiusMedium, modalBg, 1.0, t->border);
	veilCanvasLine(c, p.x + 1.0, p.y + 48.0, p.x + p.w - 1.0, p.y + 48.0, 1.0, t->border);

	double resetW = veilDrawMeasureText(c, t->fontFamily, 12.0, true, "Reset All...") + 22.0;
	if (resetW < 96.0)
	{
		resetW = 96.0;
	}
	VeilRect resetRect = { p.x + 12.0, p.y + 9.0, resetW, 30.0 };
	veilUiDrawButton(c, t, resetRect, "Reset All...", VEIL_BTN_SECONDARY, false, VEIL_ICON_LOGO, gSc.hoveredTopBtn == 0, false);

	VeilRect closeRect = { p.x + p.w - 42.0, p.y + 9.0, 30.0, 30.0 };
	veilUiDrawIconButton(c, t, closeRect, VEIL_ICON_CLOSE, 11.0, gSc.hoveredTopBtn == 1, true, true);

	const char *title = "Keyboard Shortcuts";
	double availLeft = resetRect.x + resetRect.w + 8.0;
	double availRight = closeRect.x - 8.0;
	double titleW = veilDrawMeasureText(c, t->fontFamily, 14.0, true, title);
	double tx = availLeft + (availRight - availLeft - titleW) * 0.5;
	if (tx < availLeft)
	{
		tx = availLeft;
	}
	veilDrawTextEllipsized(c, t->fontFamily, 14.0, true, t->textPrimary, tx, p.y + 29.0, availRight - availLeft, title);

	double innerX = p.x + 14.0;
	double innerW = p.w - 28.0;
	veilInputRender(c, t, &gSc.searchInput, (VeilRect){ innerX, p.y + 56.0, innerW, 32.0 });

	if (gSc.banner[0] != '\0')
	{
		veilCanvasFillStrokeRect(c, innerX, p.y + 96.0, innerW, 28.0, t->radiusSmall, t->controlSurface, 1.0, t->danger);
		veilDrawTextEllipsized(c, t->fontFamily, 11.5, true, t->danger, innerX + 10.0, p.y + 114.0, innerW - 20.0, gSc.banner);
	}

	double listTop = veilSettingsShortcutsListTop(p);
	double viewH = veilSettingsShortcutsViewHeight(p);

	if (form->open)
	{
		renderCustomFormCard(c, t, innerX, innerW, listTop, form);
		veilCanvasSetAlpha(c, 1.0);
		return;
	}

	VeilShortcutDisplayItem items[VEIL_SC_MAX_ITEMS];
	int itemCount = veilSettingsShortcutsBuildItems(&state->config, gSc.activeCategory, gSc.searchInput.text, items, VEIL_SC_MAX_ITEMS);

	double totalH = 0.0;
	for (int i = 0; i < itemCount; i++)
	{
		totalH += (items[i].kind == VEIL_SC_ITEM_HEADER) ? SC_HDR_H : SC_ROW_H;
	}
	double rowW = totalH > viewH ? (innerW - 10.0) : innerW;

	veilCanvasPushClip(c, innerX - 2.0, listTop, innerW + 4.0, viewH);

	double y = listTop - scrollY;
	int customCount = state->config.customShortcutCount;
	if (itemCount > 0 && items[0].kind != VEIL_SC_ITEM_HEADER)
	{
		double cardH = (double)itemCount * SC_ROW_H;
		veilCanvasFillStrokeRect(c, innerX, y, rowW, cardH, t->radiusMedium, t->cardSurface, 1.0, t->border);
	}

	for (int i = 0; i < itemCount; i++)
	{
		const VeilShortcutDisplayItem *it = &items[i];
		if (it->kind == VEIL_SC_ITEM_HEADER)
		{
			if (y + SC_HDR_H >= listTop && y <= listTop + viewH)
			{
				veilDrawText(c, t->fontFamily, 13.5, true, t->textPrimary, innerX + 2.0, y + 22.0, it->label);
			}
			y += SC_HDR_H;

			int groupCount = 0;
			for (int k = i + 1; k < itemCount && items[k].kind != VEIL_SC_ITEM_HEADER; k++)
			{
				groupCount++;
			}
			if (groupCount > 0)
			{
				double groupH = (double)groupCount * SC_ROW_H;
				if (y + groupH >= listTop && y <= listTop + viewH)
				{
					veilCanvasFillStrokeRect(c, innerX, y, rowW, groupH, t->radiusMedium, t->cardSurface, 1.0, t->border);
				}
			}
			continue;
		}

		double h = SC_ROW_H;
		if (y + h >= listTop && y <= listTop + viewH)
		{
			if (it->kind == VEIL_SC_ITEM_BACK)
			{
				bool hov = (gSc.hoveredRow == -3);
				drawShortcutRowFill(c, innerX, y, rowW, h, t->radiusMedium, it->groupFirst, it->groupLast, hov ? t->hoverSurface : t->controlSurface);
				veilDrawIcon(c, VEIL_ICON_ARROW_LEFT, innerX + 20.0, y + h * 0.5, 13.0, t->textPrimary);
				double lw = veilDrawMeasureText(c, t->fontFamily, 13.5, true, it->label);
				veilDrawText(c, t->fontFamily, 13.5, true, t->textPrimary, innerX + (rowW - lw) * 0.5, y + 25.5, it->label);
			}
			else if (it->kind == VEIL_SC_ITEM_CATEGORY)
			{
				bool hov = (gSc.hoveredRow == (1000 + it->index));
				if (hov)
				{
					drawShortcutRowFill(c, innerX, y, rowW, h, t->radiusMedium, it->groupFirst, it->groupLast, t->hoverSurface);
				}
				veilDrawText(c, t->fontFamily, 13.0, false, t->textPrimary, innerX + 14.0, y + 25.5, it->label);
				drawChevronRight(c, innerX + rowW - 18.0, y + h * 0.5, 4.5, t->textSecondary);
			}
			else if (it->kind == VEIL_SC_ITEM_ADD_CUSTOM)
			{
				bool hov = (gSc.hoveredRow == -2);
				if (hov)
				{
					drawShortcutRowFill(c, innerX, y, rowW, h, t->radiusMedium, it->groupFirst, it->groupLast, t->hoverSurface);
				}
				veilDrawIcon(c, VEIL_ICON_PLUS, innerX + rowW * 0.5, y + SC_ROW_H * 0.5, 14.0, t->textPrimary);
			}
			else
			{
				int recIdx = (it->kind == VEIL_SC_ITEM_CUSTOM) ? it->index : (customCount + it->index);
				bool hov = (gSc.hoveredRow == recIdx);
				if (hov)
				{
					drawShortcutRowFill(c, innerX, y, rowW, h, t->radiusMedium, it->groupFirst, it->groupLast, t->hoverSurface);
				}

				const char *rawBind = (it->kind == VEIL_SC_ITEM_CUSTOM)
					? state->config.customShortcuts[it->index].binding
					: state->config.shortcuts[it->index];
				char disp[64];
				if (rawBind[0] == '\0')
				{
					snprintf(disp, sizeof(disp), "Disabled");
				}
				else
				{
					veilKeysFormatDisplay(rawBind, disp, (int)sizeof(disp));
				}

				bool hasConflict = (rawBind[0] != '\0' && veilSettingsShortcutsFindConflict(&state->config, rawBind, recIdx, NULL, 0) >= 0);
				double delSpace = (it->kind == VEIL_SC_ITEM_CUSTOM) ? 34.0 : 0.0;
				double bindW = veilDrawMeasureText(c, t->fontFamily, 12.5, false, disp);
				double lblMaxW = rowW - 32.0 - bindW - delSpace - 16.0;
				if (lblMaxW < 60.0)
				{
					lblMaxW = 60.0;
				}

				veilDrawTextEllipsized(c, t->fontFamily, 13.0, false, t->textPrimary, innerX + 14.0, y + 25.5, lblMaxW, it->label);
				VeilColor bindFg = hasConflict ? t->danger : t->textSecondary;
				veilDrawText(c, t->fontFamily, 12.5, hasConflict, bindFg, innerX + rowW - delSpace - bindW - 14.0, y + 25.5, disp);

				if (it->kind == VEIL_SC_ITEM_CUSTOM)
				{
					VeilRect delRect = { innerX + rowW - 32.0, y + 8.0, 24.0, 24.0 };
					veilUiDrawIconButton(c, t, delRect, VEIL_ICON_CLOSE, 9.0, hov && gSc.hoveredDel, true, true);
				}
			}

			if (!it->groupLast)
			{
				veilCanvasLine(c, innerX + 1.0, y + h, innerX + rowW - 1.0, y + h, 1.0, t->border);
			}
		}
		y += h;
	}

	if (itemCount == 0)
	{
		veilDrawText(c, t->fontFamily, 12.5, false, t->textSecondary, innerX + 14.0, listTop + 26.0, "No shortcuts match your search.");
	}

	if (totalH > viewH)
	{
		double maxS = totalH - viewH;
		double thumbH = (viewH / totalH) * viewH;
		if (thumbH < 24.0)
		{
			thumbH = 24.0;
		}
		double thumbY = listTop + (scrollY / maxS) * (viewH - thumbH);
		veilCanvasFillRect(c, innerX + innerW - 4.0, thumbY, 3.0, thumbH, 1.5, t->textSecondary);
	}

	veilCanvasPopClip(c);
	veilCanvasSetAlpha(c, 1.0);

	if (recordingIndex >= 0)
	{
		renderSetShortcutModal(c, state, cx, cw, ch, recordingIndex);
	}
}
