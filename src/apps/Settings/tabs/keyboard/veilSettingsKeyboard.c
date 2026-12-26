#include "veilSettingsKeyboardInternal.h"
#include "state/veilState.h"
#include "renderer/veilRenderer.h"
#include "services/theme/veilKeysSync.h"
#include "utils/veilExec.h"

#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define KBD_ROW_H 38.0
#define KBD_HEADER_Y 38.0
#define KBD_CONTENT_TOP 54.0

static VeilKeyboardUiState gKbd;
static bool gInputsInitialized = false;

VeilKeyboardUiState *veilSettingsKeyboardUi(void)
{
	return &gKbd;
}

double veilSettingsKeyboardInputSourcesTop(void)
{
	return 36.0;
}

static double inputSourcesCardHeight(const VeilConfig *cfg)
{
	return (double)(cfg->keyboardLayoutCount + 1) * KBD_ROW_H;
}

static double switchingSectionTop(const VeilConfig *cfg)
{
	return veilSettingsKeyboardInputSourcesTop() + inputSourcesCardHeight(cfg) + 18.0;
}

double veilSettingsKeyboardSwitchingCardTop(const VeilConfig *cfg)
{
	return switchingSectionTop(cfg) + 38.0;
}

static double specialSectionTop(const VeilConfig *cfg)
{
	return veilSettingsKeyboardSwitchingCardTop(cfg) + KBD_ROW_H * 2.0 + 18.0;
}

double veilSettingsKeyboardSpecialCardTop(const VeilConfig *cfg)
{
	return specialSectionTop(cfg) + 34.0;
}

static double shortcutsSectionTop(const VeilConfig *cfg)
{
	return veilSettingsKeyboardSpecialCardTop(cfg) + KBD_ROW_H * 2.0 + 18.0;
}

double veilSettingsKeyboardShortcutsCardTop(const VeilConfig *cfg)
{
	return shortcutsSectionTop(cfg) + 14.0;
}

static double totalContentHeight(const VeilConfig *cfg)
{
	return veilSettingsKeyboardShortcutsCardTop(cfg) + KBD_ROW_H + 12.0;
}

double veilSettingsKeyboardMaxMainScroll(const VeilState *state, double ch)
{
	double viewH = ch - KBD_CONTENT_TOP - 16.0;
	if (viewH < 120.0)
	{
		viewH = 120.0;
	}
	double total = totalContentHeight(&state->config);
	return total > viewH ? (total - viewH) : 0.0;
}

VeilRect veilSettingsKeyboardRowMenuRect(const VeilConfig *cfg, double cx, double cw, int row, double scrollY)
{
	(void)cfg;
	double ry = KBD_CONTENT_TOP + veilSettingsKeyboardInputSourcesTop() + (double)row * KBD_ROW_H - scrollY;
	double menuW = 144.0;
	double menuH = 104.0;
	return (VeilRect){ cx + cw - menuW - 8.0, ry + KBD_ROW_H - 4.0, menuW, menuH };
}

static void ensureSprings(const VeilState *state)
{
	if (!gKbd.springsInit)
	{
		double swInit = (state != NULL && state->config.keyboardPerWindow) ? 1.0 : 0.0;
		veilSpringInit(&gKbd.modalSpring, 0.0, 420.0, 30.0);
		veilSpringInit(&gKbd.menuSpring, 0.0, 460.0, 32.0);
		veilSpringInit(&gKbd.drillSpring, 1.0, 420.0, 30.0);
		veilSpringInit(&gKbd.switchSpring, swInit, 420.0, 30.0);
		gKbd.springsInit = true;
	}
}

void veilSettingsKeyboardReset(void)
{
	gKbd.inShortcutsView = false;
	veilScrollInit(&gKbd.mainScroll, 0.20);
	veilScrollInit(&gKbd.modalScroll, 0.20);
	gKbd.menuRow = -1;
	gKbd.hoveredMenuIdx = -1;
	gKbd.dragRow = -1;
	gKbd.dragTargetRow = -1;
	gKbd.hoveredSourceRow = -1;
	gKbd.hoveredSourceDots = -1;
	gKbd.hoveredAddRow = false;
	gKbd.hoveredSwitchOpt = -1;
	gKbd.hoveredSpecialRow = -1;
	gKbd.hoveredShortcutsRow = false;
	gKbd.modal = VEIL_KBD_MODAL_NONE;
	gKbd.closingModal = VEIL_KBD_MODAL_NONE;
	veilSpringInit(&gKbd.modalSpring, 0.0, 420.0, 30.0);
	veilSpringInit(&gKbd.menuSpring, 0.0, 460.0, 32.0);
	veilSpringInit(&gKbd.drillSpring, 1.0, 420.0, 30.0);
	gKbd.drillLangIdx = -1;
	gKbd.selectedVariantIdx = -1;
	gKbd.hoveredModalItem = -1;
	gKbd.hoveredModalBtn = -1;
	gKbd.hoveredModalBack = false;
	gKbd.status[0] = '\0';
}

void veilSettingsKeyboardInitInputs(const VeilState *state)
{
	if (!gInputsInitialized)
	{
		veilInputInit(&gKbd.searchInput, VEIL_INPUT_STYLE_FIELD, "Search input sources...");
		gKbd.searchInput.insetSurface = true;
		gKbd.searchInput.maxLength = 64;
		veilInputSetLeadingIcon(&gKbd.searchInput, true, VEIL_ICON_SEARCH);
		gKbd.searchInput.showClearButton = true;
		veilScrollInit(&gKbd.mainScroll, 0.20);
		veilScrollInit(&gKbd.modalScroll, 0.20);
		gInputsInitialized = true;
	}
	if (state != NULL && state->renderer != NULL)
	{
		VeilFont *font = veilRendererGetFont(state->renderer);
		veilInputSetFont(&gKbd.searchInput, font, state->tokens.fontFamily);
	}
}

bool veilSettingsKeyboardInShortcutsView(void)
{
	return gKbd.inShortcutsView;
}

void veilSettingsKeyboardSetShortcutsView(bool open)
{
	gKbd.inShortcutsView = open;
	gKbd.menuRow = -1;
	gKbd.modal = VEIL_KBD_MODAL_NONE;
}

bool veilSettingsKeyboardHasOpenPicker(void)
{
	return gKbd.modal != VEIL_KBD_MODAL_NONE || gKbd.menuRow >= 0;
}

VeilInput *veilSettingsKeyboardActiveInput(void)
{
	if (gKbd.modal == VEIL_KBD_MODAL_ADD_SOURCE)
	{
		return &gKbd.searchInput;
	}
	return NULL;
}

void veilSettingsKeyboardSaveAndApply(VeilState *state)
{
	if (!veilConfigSave(&state->config))
	{
		snprintf(gKbd.status, sizeof(gKbd.status), "Failed to save keyboard settings.");
		state->needsRedraw = true;
		return;
	}
	gKbd.status[0] = '\0';
	veilIpcSend("apply-keyboard");
	state->needsRedraw = true;
}

void veilSettingsKeyboardSavePerWindow(VeilState *state, bool perWindow)
{
	if (state->config.keyboardPerWindow == perWindow)
	{
		return;
	}
	state->config.keyboardPerWindow = perWindow;
	if (!veilConfigSave(&state->config))
	{
		snprintf(gKbd.status, sizeof(gKbd.status), "Failed to save input switching mode.");
		state->needsRedraw = true;
		return;
	}
	gKbd.status[0] = '\0';
	veilKeysSyncWrite(&state->config);
	state->needsRedraw = true;
}

bool veilSettingsKeyboardUpdate(const VeilState *state, double dt)
{
	if (state == NULL)
	{
		return false;
	}
	ensureSprings(state);
	bool reduced = state->config.reducedMotion;
	bool active = false;
	active |= veilScrollUpdate(&gKbd.mainScroll, dt, reduced);
	active |= veilScrollUpdate(&gKbd.modalScroll, dt, reduced);

	gKbd.modalSpring.target = (gKbd.modal != VEIL_KBD_MODAL_NONE) ? 1.0 : 0.0;
	gKbd.menuSpring.target = (gKbd.menuRow >= 0) ? 1.0 : 0.0;
	gKbd.switchSpring.target = state->config.keyboardPerWindow ? 1.0 : 0.0;

	active |= veilSpringStep(&gKbd.modalSpring, dt, reduced);
	active |= veilSpringStep(&gKbd.menuSpring, dt, reduced);
	active |= veilSpringStep(&gKbd.drillSpring, dt, reduced);
	active |= veilSpringStep(&gKbd.switchSpring, dt, reduced);

	if (gKbd.modal == VEIL_KBD_MODAL_NONE && gKbd.modalSpring.value <= 0.01)
	{
		gKbd.closingModal = VEIL_KBD_MODAL_NONE;
	}
	return active;
}

static void drawDragGrip(VeilCanvas *c, double x, double cy, VeilColor col)
{
	for (int row = -1; row <= 1; row++)
	{
		double py = cy + (double)row * 4.5 - 1.5;
		veilCanvasFillRect(c, x, py, 2.5, 2.5, 1.0, col);
		veilCanvasFillRect(c, x + 5.0, py, 2.5, 2.5, 1.0, col);
	}
}

static void drawThreeDots(VeilCanvas *c, double cx, double cy, VeilColor col)
{
	for (int i = -1; i <= 1; i++)
	{
		veilCanvasFillRect(c, cx - 1.5, cy + (double)i * 5.0 - 1.5, 3.0, 3.0, 1.5, col);
	}
}

static void drawChevronRight(VeilCanvas *c, double cx, double cy, double r, VeilColor col)
{
	double x0 = cx - r * 0.35;
	double x1 = cx + r * 0.45;
	veilCanvasLine(c, x0, cy - r, x1, cy, 1.8, col);
	veilCanvasLine(c, x1, cy, x0, cy + r, 1.8, col);
}

static void drawRadioCircle(VeilCanvas *c, const VeilTokens *t, double cx, double cy, bool selected)
{
	if (selected)
	{
		veilCanvasFillStrokeRect(c, cx - 9.0, cy - 9.0, 18.0, 18.0, 9.0, t->accent, 0.0, t->accent);
		veilCanvasFillRect(c, cx - 3.5, cy - 3.5, 7.0, 7.0, 3.5, t->accentText);
	}
	else
	{
		veilCanvasFillStrokeRect(c, cx - 9.0, cy - 9.0, 18.0, 18.0, 9.0, t->panelSurface, 1.5, t->border);
	}
}

static void drawCardRowFill(VeilCanvas *c, double x, double y, double w, double h, double radius, bool isFirst, bool isLast, VeilColor fill)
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

static void renderSourceRow(VeilCanvas *c, const VeilTokens *t, const VeilConfig *cfg, int idx, int totalRows, double rx, double rw, double ry)
{
	bool isDragging = (gKbd.dragRow == idx);
	bool rowHov = (gKbd.dragRow < 0 && gKbd.hoveredSourceRow == idx && gKbd.hoveredSourceDots != idx && gKbd.modal == VEIL_KBD_MODAL_NONE);
	if (isDragging)
	{
		veilCanvasFillStrokeRect(c, rx + 2.0, ry + 1.0, rw - 4.0, KBD_ROW_H - 2.0, t->radiusSmall, t->hoverSurface, 1.5, t->accent);
	}
	else if (rowHov)
	{
		drawCardRowFill(c, rx, ry, rw, KBD_ROW_H, t->radiusMedium, idx == 0, idx == totalRows - 1, t->hoverSurface);
	}

	double cy = ry + KBD_ROW_H * 0.5;
	drawDragGrip(c, rx + 14.0, cy, t->textSecondary);

	char baseCode[VEIL_LAYOUT_CODE_MAX];
	veilKeyboardLayoutBaseCode(cfg->keyboardLayouts[idx], baseCode, (int)sizeof(baseCode));
	veilUiDrawFlag(c, t, baseCode, rx + 34.0, cy - 7.5, 22.0, 15.0, 2.5);

	const char *label = veilKeyboardLayoutLabel(cfg->keyboardLayouts[idx]);
	double textMaxW = rw - 110.0;
	if (textMaxW < 60.0)
	{
		textMaxW = 60.0;
	}
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 13.5, idx == 0, t->textPrimary, rx + 66.0, cy + 4.5, textMaxW, label);

	VeilRect dotsRect = { rx + rw - 40.0, ry + 7.0, 32.0, 32.0 };
	bool dotsHov = (gKbd.hoveredSourceDots == idx || gKbd.menuRow == idx);
	if (dotsHov)
	{
		veilCanvasFillRect(c, dotsRect.x, dotsRect.y, dotsRect.w, dotsRect.h, t->radiusSmall, t->controlSurface);
	}
	drawThreeDots(c, dotsRect.x + dotsRect.w * 0.5, dotsRect.y + dotsRect.h * 0.5, dotsHov ? t->textPrimary : t->textSecondary);
}

void veilSettingsKeyboardRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch)
{
	ensureSprings(state);
	const VeilTokens *t = &state->tokens;
	const VeilConfig *cfg = &state->config;
	double viewH = ch - KBD_CONTENT_TOP - 12.0;
	double maxS = veilSettingsKeyboardMaxMainScroll(state, ch);
	double cardW = maxS > 0.0 ? (cw - 12.0) : cw;
	double s = gKbd.mainScroll.position;
	double baseY = KBD_CONTENT_TOP - s;

	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, KBD_HEADER_Y, "Keyboard");

	veilCanvasPushClip(c, cx - 2.0, KBD_CONTENT_TOP, cw + 4.0, viewH);

	double srcSecY = baseY + 12.0;
	veilDrawText(c, t->fontFamily, 14.0, true, t->textPrimary, cx, srcSecY, "Input Sources");
	veilDrawTextEllipsized(c, t->fontFamily, 11.5, false, t->textSecondary, cx, srcSecY + 16.0, cardW, "Includes keyboard layouts and input methods.");

	double srcCardY = baseY + veilSettingsKeyboardInputSourcesTop();
	double srcCardH = inputSourcesCardHeight(cfg);
	veilCanvasFillStrokeRect(c, cx, srcCardY, cardW, srcCardH, t->radiusMedium, t->cardSurface, 1.0, t->border);

	for (int i = 0; i < cfg->keyboardLayoutCount; i++)
	{
		if (gKbd.dragRow == i)
		{
			continue;
		}
		int visualSlot = i;
		if (gKbd.dragRow >= 0 && gKbd.dragTargetRow >= 0)
		{
			if (gKbd.dragRow < gKbd.dragTargetRow && i > gKbd.dragRow && i <= gKbd.dragTargetRow)
			{
				visualSlot = i - 1;
			}
			else if (gKbd.dragRow > gKbd.dragTargetRow && i >= gKbd.dragTargetRow && i < gKbd.dragRow)
			{
				visualSlot = i + 1;
			}
		}
		double ry = srcCardY + (double)visualSlot * KBD_ROW_H;
		renderSourceRow(c, t, cfg, i, cfg->keyboardLayoutCount + 1, cx, cardW, ry);
		veilCanvasLine(c, cx + 1.0, srcCardY + (double)(i + 1) * KBD_ROW_H, cx + cardW - 1.0, srcCardY + (double)(i + 1) * KBD_ROW_H, 1.0, t->border);
	}

	double addY = srcCardY + (double)cfg->keyboardLayoutCount * KBD_ROW_H;
	bool canAdd = cfg->keyboardLayoutCount < VEIL_MAX_LAYOUTS;
	if (gKbd.hoveredAddRow && canAdd && gKbd.modal == VEIL_KBD_MODAL_NONE)
	{
		drawCardRowFill(c, cx, addY, cardW, KBD_ROW_H, t->radiusMedium, cfg->keyboardLayoutCount == 0, true, t->hoverSurface);
	}
	veilDrawIcon(c, VEIL_ICON_PLUS, cx + cardW * 0.5, addY + KBD_ROW_H * 0.5, 16.0, canAdd ? t->textPrimary : t->textSecondary);

	if (gKbd.dragRow >= 0 && gKbd.dragRow < cfg->keyboardLayoutCount)
	{
		double minY = srcCardY;
		double maxY = srcCardY + (double)(cfg->keyboardLayoutCount - 1) * KBD_ROW_H;
		double dragY = srcCardY + (double)gKbd.dragRow * KBD_ROW_H + (gKbd.dragCurY - gKbd.dragStartY);
		if (dragY < minY)
		{
			dragY = minY;
		}
		if (dragY > maxY)
		{
			dragY = maxY;
		}
		renderSourceRow(c, t, cfg, gKbd.dragRow, cfg->keyboardLayoutCount + 1, cx, cardW, dragY);
	}

	double swSecY = baseY + switchingSectionTop(cfg);
	veilDrawText(c, t->fontFamily, 14.0, true, t->textPrimary, cx, swSecY, "Input Source Switching");

	char bindDisp[64];
	veilKeysFormatDisplay(cfg->shortcuts[VEIL_KEY_INPUT_SOURCE], bindDisp, (int)sizeof(bindDisp));
	char swSub[256];
	const char *swFmt = corbanI18nGetCurrent("Input sources can be switched using the %s keyboard shortcut. This can be changed in the keyboard shortcut settings.");
	snprintf(swSub, sizeof(swSub), swFmt, bindDisp);
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, false, t->textSecondary, cx, swSecY + 16.0, cardW, swSub);

	double swCardY = baseY + veilSettingsKeyboardSwitchingCardTop(cfg);
	veilCanvasFillStrokeRect(c, cx, swCardY, cardW, KBD_ROW_H * 2.0, t->radiusMedium, t->cardSurface, 1.0, t->border);
	const char *swLabels[2] = {
		"Use the same source for all windows",
		"Switch input sources individually for each window"
	};
	for (int i = 0; i < 2; i++)
	{
		double ry = swCardY + (double)i * KBD_ROW_H;
		if (gKbd.hoveredSwitchOpt == i && gKbd.modal == VEIL_KBD_MODAL_NONE)
		{
			drawCardRowFill(c, cx, ry, cardW, KBD_ROW_H, t->radiusMedium, i == 0, i == 1, t->hoverSurface);
		}
		double swProgress = veilClamp(gKbd.switchSpring.value, 0.0, 1.0);
		double selAmount = (i == 0) ? (1.0 - swProgress) : swProgress;
		if (selAmount > 0.02)
		{
			veilCanvasFillStrokeRect(c, cx + 24.0 - 9.0, ry + KBD_ROW_H * 0.5 - 9.0, 18.0, 18.0, 9.0, t->panelSurface, 1.5, t->border);
			VeilColor fill = veilColorLerp(t->panelSurface, t->accent, selAmount);
			veilCanvasFillRect(c, cx + 24.0 - 9.0, ry + KBD_ROW_H * 0.5 - 9.0, 18.0, 18.0, 9.0, fill);
			double dotR = 3.5 * selAmount;
			veilCanvasFillRect(c, cx + 24.0 - dotR, ry + KBD_ROW_H * 0.5 - dotR, dotR * 2.0, dotR * 2.0, dotR, t->accentText);
		}
		else
		{
			drawRadioCircle(c, t, cx + 24.0, ry + KBD_ROW_H * 0.5, false);
		}
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 13.0, false, t->textPrimary, cx + 46.0, ry + KBD_ROW_H * 0.5 + 4.5, cardW - 60.0, swLabels[i]);
	}
	veilCanvasLine(c, cx + 1.0, swCardY + KBD_ROW_H, cx + cardW - 1.0, swCardY + KBD_ROW_H, 1.0, t->border);

	double spSecY = baseY + specialSectionTop(cfg);
	veilDrawText(c, t->fontFamily, 14.0, true, t->textPrimary, cx, spSecY, "Special Character Entry");
	veilDrawTextEllipsized(c, t->fontFamily, 11.5, false, t->textSecondary, cx, spSecY + 16.0, cardW, "Methods for entering symbols and letter variants using the keyboard.");

	double spCardY = baseY + veilSettingsKeyboardSpecialCardTop(cfg);
	veilCanvasFillStrokeRect(c, cx, spCardY, cardW, KBD_ROW_H * 2.0, t->radiusMedium, t->cardSurface, 1.0, t->border);
	const char *spTitles[2] = { "Alternate Characters Key", "Compose Key" };
	const char *spVals[2] = {
		veilKeyboardAltCharLabel(cfg->keyboardAltCharKey),
		veilKeyboardComposeLabel(cfg->keyboardComposeKey)
	};
	for (int i = 0; i < 2; i++)
	{
		double ry = spCardY + (double)i * KBD_ROW_H;
		if (gKbd.hoveredSpecialRow == i && gKbd.modal == VEIL_KBD_MODAL_NONE)
		{
			drawCardRowFill(c, cx, ry, cardW, KBD_ROW_H, t->radiusMedium, i == 0, i == 1, t->hoverSurface);
		}
		double cy = ry + KBD_ROW_H * 0.5;
		veilDrawText(c, t->fontFamily, 13.0, false, t->textPrimary, cx + 16.0, cy + 4.5, spTitles[i]);
		double valW = veilDrawMeasureText(c, t->fontFamily, 12.5, false, spVals[i]);
		veilDrawText(c, t->fontFamily, 12.5, false, t->textSecondary, cx + cardW - 34.0 - valW, cy + 4.5, spVals[i]);
		drawChevronRight(c, cx + cardW - 18.0, cy, 4.5, t->textSecondary);
	}
	veilCanvasLine(c, cx + 1.0, spCardY + KBD_ROW_H, cx + cardW - 1.0, spCardY + KBD_ROW_H, 1.0, t->border);

	double scSecY = baseY + shortcutsSectionTop(cfg);
	veilDrawText(c, t->fontFamily, 14.0, true, t->textPrimary, cx, scSecY, "Keyboard Shortcuts");

	double scCardY = baseY + veilSettingsKeyboardShortcutsCardTop(cfg);
	veilCanvasFillStrokeRect(c, cx, scCardY, cardW, KBD_ROW_H, t->radiusMedium, t->cardSurface, 1.0, gKbd.hoveredShortcutsRow ? t->accent : t->border);
	if (gKbd.hoveredShortcutsRow && gKbd.modal == VEIL_KBD_MODAL_NONE)
	{
		drawCardRowFill(c, cx, scCardY, cardW, KBD_ROW_H, t->radiusMedium, true, true, t->hoverSurface);
	}
	veilDrawText(c, t->fontFamily, 13.0, false, t->textPrimary, cx + 16.0, scCardY + KBD_ROW_H * 0.5 + 4.5, "View and Customize Shortcuts");
	drawChevronRight(c, cx + cardW - 18.0, scCardY + KBD_ROW_H * 0.5, 4.5, t->textSecondary);

	if (gKbd.status[0] != '\0')
	{
		veilDrawTextEllipsized(c, t->fontFamily, 11.5, true, t->danger, cx, scCardY + KBD_ROW_H + 18.0, cardW, gKbd.status);
	}

	if (maxS > 0.0)
	{
		double totalH = totalContentHeight(cfg);
		double thumbH = (viewH / totalH) * viewH;
		if (thumbH < 24.0)
		{
			thumbH = 24.0;
		}
		double thumbY = KBD_CONTENT_TOP + (s / maxS) * (viewH - thumbH);
		veilCanvasFillRect(c, cx + cw - 4.0, thumbY, 3.0, thumbH, 1.5, t->textSecondary);
	}

	veilCanvasPopClip(c);
}

void veilSettingsKeyboardRenderPicker(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch)
{
	if (gKbd.menuRow >= 0 && gKbd.menuRow < state->config.keyboardLayoutCount)
	{
		const VeilTokens *t = &state->tokens;
		const VeilConfig *cfg = &state->config;
		double mp = veilClamp(gKbd.menuSpring.value, 0.0, 1.0);
		VeilRect menu = veilSettingsKeyboardRowMenuRect(cfg, cx, cw, gKbd.menuRow, gKbd.mainScroll.position);
		menu.y -= (1.0 - mp) * 6.0;
		veilCanvasSetAlpha(c, mp);
		veilCanvasFillStrokeRect(c, menu.x, menu.y, menu.w, menu.h, t->radiusSmall, t->panelSurface, 1.2, t->border);

		const char *items[3] = { "Move Up", "Move Down", "Remove" };
		bool enabled[3] = {
			gKbd.menuRow > 0,
			gKbd.menuRow < cfg->keyboardLayoutCount - 1,
			cfg->keyboardLayoutCount > 1
		};
		for (int i = 0; i < 3; i++)
		{
			double iy = menu.y + 4.0 + (double)i * 32.0;
			bool hov = (gKbd.hoveredMenuIdx == i && enabled[i]);
			if (hov)
			{
				veilCanvasFillRect(c, menu.x + 4.0, iy, menu.w - 8.0, 30.0, t->radiusSmall, t->accent);
			}
			VeilColor fg = !enabled[i] ? t->textSecondary : (hov ? t->accentText : t->textPrimary);
			if (i == 2 && enabled[i] && !hov)
			{
				fg = t->danger;
			}
			veilDrawText(c, t->fontFamily, 12.5, hov, fg, menu.x + 12.0, iy + 19.5, items[i]);
		}
		veilCanvasSetAlpha(c, 1.0);
	}

	if (veilSettingsKeyboardModalIsVisible())
	{
		veilSettingsKeyboardModalRender(c, state, cx, cw, ch);
	}
}
