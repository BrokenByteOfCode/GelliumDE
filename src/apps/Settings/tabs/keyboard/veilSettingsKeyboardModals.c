#include "veilSettingsKeyboardInternal.h"
#include "state/veilState.h"
#include "ui/x11/veilUiInputX11.h"

#include <X11/keysym.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define MODAL_ROW_H 38.0

static bool pointIn(VeilRect r, double mx, double my)
{
	return mx >= r.x && mx <= r.x + r.w && my >= r.y && my <= r.y + r.h;
}

static bool strContainsCaseInsensitive(const char *haystack, const char *needle)
{
	if (needle == NULL || needle[0] == '\0')
	{
		return true;
	}
	if (haystack == NULL)
	{
		return false;
	}
	size_t nLen = strlen(needle);
	size_t hLen = strlen(haystack);
	if (nLen > hLen)
	{
		return false;
	}
	for (size_t i = 0; i <= hLen - nLen; i++)
	{
		bool match = true;
		for (size_t j = 0; j < nLen; j++)
		{
			if (tolower((unsigned char)haystack[i + j]) != tolower((unsigned char)needle[j]))
			{
				match = false;
				break;
			}
		}
		if (match)
		{
			return true;
		}
	}
	return false;
}

VeilRect veilSettingsKeyboardModalRect(double cx, double cw, double ch)
{
	double fullW = cx + cw + 24.0;
	double mw = fullW < 420.0 ? (fullW - 24.0) : 390.0;
	double mh = ch < 460.0 ? (ch - 48.0) : 410.0;
	if (mw < 280.0)
	{
		mw = 280.0;
	}
	if (mh < 260.0)
	{
		mh = 260.0;
	}
	double mx = (fullW - mw) * 0.5;
	double my = (ch - mh) * 0.5;
	return (VeilRect){ mx, my, mw, mh };
}

static int collectFilteredVariants(const char *query, int *outIndices, int maxOut)
{
	int count = 0;
	int total = veilKeyboardVariantCount();
	for (int i = 0; i < total && count < maxOut; i++)
	{
		const VeilKeyboardVariant *v = veilKeyboardVariantAt(i);
		if (v == NULL)
		{
			continue;
		}
		if (strContainsCaseInsensitive(v->label, query) ||
			strContainsCaseInsensitive(v->langName, query) ||
			strContainsCaseInsensitive(v->code, query))
		{
			outIndices[count++] = i;
		}
	}
	return count;
}

static int modalItemCount(const VeilKeyboardUiState *ui)
{
	if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE)
	{
		if (ui->searchInput.length > 0)
		{
			int tmp[64];
			return collectFilteredVariants(ui->searchInput.text, tmp, 64);
		}
		if (ui->drillLangIdx >= 0)
		{
			const VeilKeyboardLanguage *lang = veilKeyboardLanguageAt(ui->drillLangIdx);
			return lang != NULL ? lang->count : 0;
		}
		return veilKeyboardLanguageCount();
	}
	if (ui->modal == VEIL_KBD_MODAL_ALT_CHAR)
	{
		return veilKeyboardAltCharOptionCount();
	}
	if (ui->modal == VEIL_KBD_MODAL_COMPOSE)
	{
		return veilKeyboardComposeOptionCount();
	}
	return 0;
}

static VeilRect modalSearchRect(VeilRect m)
{
	return (VeilRect){ m.x + 14.0, m.y + 56.0, m.w - 28.0, 32.0 };
}

static VeilRect modalCardRect(const VeilKeyboardUiState *ui, VeilRect m)
{
	double top = (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE) ? (m.y + 98.0) : (m.y + 58.0);
	double maxH = (m.y + m.h - 14.0) - top;
	int count = modalItemCount(ui);
	double headerH = (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE && ui->searchInput.length == 0 && ui->drillLangIdx >= 0) ? MODAL_ROW_H : 0.0;
	double contentH = headerH + (count > 0 ? (double)count * MODAL_ROW_H : MODAL_ROW_H);
	double h = contentH < maxH ? contentH : maxH;
	return (VeilRect){ m.x + 14.0, top, m.w - 28.0, h };
}

static VeilRect modalDrillHeaderRect(VeilRect card)
{
	return (VeilRect){ card.x, card.y, card.w, MODAL_ROW_H };
}

static VeilRect modalListRect(const VeilKeyboardUiState *ui, VeilRect m)
{
	VeilRect card = modalCardRect(ui, m);
	if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE && ui->searchInput.length == 0 && ui->drillLangIdx >= 0)
	{
		return (VeilRect){ card.x, card.y + MODAL_ROW_H, card.w, card.h - MODAL_ROW_H };
	}
	return card;
}

bool veilSettingsKeyboardModalIsVisible(void)
{
	const VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	return ui->modal != VEIL_KBD_MODAL_NONE || (ui->closingModal != VEIL_KBD_MODAL_NONE && ui->modalSpring.value > 0.01);
}

void veilSettingsKeyboardOpenModal(const VeilState *state, VeilKeyboardModalKind kind)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	veilSettingsKeyboardInitInputs(state);
	ui->modal = kind;
	ui->closingModal = kind;
	ui->menuRow = -1;
	ui->drillLangIdx = -1;
	ui->selectedVariantIdx = -1;
	ui->hoveredModalItem = -1;
	ui->hoveredModalBtn = -1;
	ui->hoveredModalBack = false;
	veilSpringInit(&ui->modalSpring, (state != NULL && state->config.reducedMotion) ? 1.0 : 0.0, 420.0, 30.0);
	ui->modalSpring.target = 1.0;
	veilSpringInit(&ui->drillSpring, 1.0, 420.0, 30.0);
	veilScrollInit(&ui->modalScroll, 0.20);
	veilInputSetText(&ui->searchInput, "");
	if (state != NULL)
	{
		veilInputSetFocus(&ui->searchInput, false, veilAnimNowSec(), state->config.reducedMotion);
	}
}

void veilSettingsKeyboardCloseModal(void)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	if (ui->modal != VEIL_KBD_MODAL_NONE)
	{
		ui->closingModal = ui->modal;
	}
	ui->modal = VEIL_KBD_MODAL_NONE;
	ui->modalSpring.target = 0.0;
	ui->drillLangIdx = -1;
	ui->selectedVariantIdx = -1;
	ui->hoveredModalItem = -1;
	ui->hoveredModalBtn = -1;
	ui->hoveredModalBack = false;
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
		veilCanvasFillStrokeRect(c, cx - 8.5, cy - 8.5, 17.0, 17.0, 8.5, t->accent, 0.0, t->accent);
		veilCanvasFillRect(c, cx - 3.0, cy - 3.0, 6.0, 6.0, 3.0, t->accentText);
	}
	else
	{
		veilCanvasFillStrokeRect(c, cx - 8.5, cy - 8.5, 17.0, 17.0, 8.5, t->panelSurface, 1.5, t->border);
	}
}

void veilSettingsKeyboardModalRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch)
{
	const VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	VeilKeyboardModalKind activeModal = (ui->modal != VEIL_KBD_MODAL_NONE) ? ui->modal : ui->closingModal;
	if (activeModal == VEIL_KBD_MODAL_NONE)
	{
		return;
	}
	double p = veilClamp(ui->modalSpring.value, 0.0, 1.0);
	if (p <= 0.01)
	{
		return;
	}
	const VeilTokens *t = &state->tokens;
	const VeilConfig *cfg = &state->config;
	VeilRect m = veilSettingsKeyboardModalRect(cx, cw, ch);
	m.y += (1.0 - p) * 16.0;

	veilCanvasFillRect(c, 0.0, 0.0, cx + cw + 40.0, ch + 40.0, 0.0, (VeilColor){ 0.0, 0.0, 0.0, 0.68 * p });
	veilCanvasSetAlpha(c, p);
	VeilColor modalBg = { t->panelSurface.r, t->panelSurface.g, t->panelSurface.b, 0.99 };
	veilCanvasFillStrokeRect(c, m.x, m.y, m.w, m.h, t->radiusMedium, modalBg, 1.0, t->border);
	veilCanvasLine(c, m.x + 1.0, m.y + 48.0, m.x + m.w - 1.0, m.y + 48.0, 1.0, t->border);

	double cancelW = veilDrawMeasureText(c, t->fontFamily, 12.0, true, "Cancel") + 22.0;
	if (cancelW < 76.0)
	{
		cancelW = 76.0;
	}
	VeilRect cancelRect = { m.x + 12.0, m.y + 9.0, cancelW, 30.0 };
	veilUiDrawButton(c, t, cancelRect, "Cancel", VEIL_BTN_SECONDARY, false, VEIL_ICON_LOGO, ui->hoveredModalBtn == 0, false);

	const char *title = "Add an Input Source";
	if (activeModal == VEIL_KBD_MODAL_ALT_CHAR)
	{
		title = "Alternate Characters Key";
	}
	else if (activeModal == VEIL_KBD_MODAL_COMPOSE)
	{
		title = "Compose Key";
	}

	if (activeModal == VEIL_KBD_MODAL_ADD_SOURCE)
	{
		bool canAdd = (ui->selectedVariantIdx >= 0);
		double addW = veilDrawMeasureText(c, t->fontFamily, 12.0, true, "Add") + 22.0;
		if (addW < 68.0)
		{
			addW = 68.0;
		}
		VeilRect addRect = { m.x + m.w - addW - 12.0, m.y + 9.0, addW, 30.0 };
		veilUiDrawButton(c, t, addRect, "Add", VEIL_BTN_PRIMARY, false, VEIL_ICON_LOGO, ui->hoveredModalBtn == 1 && canAdd, !canAdd);

		double availLeft = cancelRect.x + cancelRect.w + 8.0;
		double availRight = addRect.x - 8.0;
		double titleW = veilDrawMeasureText(c, t->fontFamily, 13.5, true, title);
		double tx = availLeft + (availRight - availLeft - titleW) * 0.5;
		if (tx < availLeft)
		{
			tx = availLeft;
		}
		veilDrawTextEllipsized(c, t->fontFamily, 13.5, true, t->textPrimary, tx, m.y + 29.0, availRight - availLeft, title);

		veilInputRender(c, t, &ui->searchInput, modalSearchRect(m));
	}
	else
	{
		double titleW = veilDrawMeasureText(c, t->fontFamily, 13.5, true, title);
		veilDrawText(c, t->fontFamily, 13.5, true, t->textPrimary, m.x + (m.w - titleW) * 0.5, m.y + 29.0, title);
	}

	VeilRect card = modalCardRect(ui, m);
	veilCanvasFillStrokeRect(c, card.x, card.y, card.w, card.h, t->radiusSmall, t->cardSurface, 1.0, t->border);

	if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE && ui->searchInput.length == 0 && ui->drillLangIdx >= 0)
	{
		const VeilKeyboardLanguage *lang = veilKeyboardLanguageAt(ui->drillLangIdx);
		VeilRect hdr = modalDrillHeaderRect(card);
		VeilColor hdrBg = ui->hoveredModalBack ? t->hoverSurface : t->controlSurface;
		veilCanvasFillRect(c, hdr.x + 1.0, hdr.y + 1.0, hdr.w - 2.0, hdr.h - 1.0, t->radiusSmall, hdrBg);
		veilCanvasLine(c, hdr.x + 1.0, hdr.y + hdr.h, hdr.x + hdr.w - 1.0, hdr.y + hdr.h, 1.0, t->border);
		veilDrawIcon(c, VEIL_ICON_ARROW_LEFT, hdr.x + 18.0, hdr.y + hdr.h * 0.5, 13.0, t->textPrimary);
		if (lang != NULL)
		{
			double lw = veilDrawMeasureText(c, t->fontFamily, 13.0, true, lang->name);
			veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, hdr.x + (hdr.w - lw) * 0.5, hdr.y + 23.5, lang->name);
		}
	}

	VeilRect list = modalListRect(ui, m);
	veilCanvasPushClip(c, list.x + 1.0, list.y + 1.0, list.w - 2.0, list.h - 2.0);

	int count = modalItemCount(ui);
	int filtered[64];
	if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE && ui->searchInput.length > 0)
	{
		count = collectFilteredVariants(ui->searchInput.text, filtered, 64);
	}

	double s = ui->modalScroll.position;
	for (int i = 0; i < count; i++)
	{
		double ry = list.y + (double)i * MODAL_ROW_H - s;
		if (ry + MODAL_ROW_H < list.y || ry > list.y + list.h)
		{
			continue;
		}
		bool hov = (ui->hoveredModalItem == i);

		if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE)
		{
			if (ui->searchInput.length == 0 && ui->drillLangIdx < 0)
			{
				const VeilKeyboardLanguage *lang = veilKeyboardLanguageAt(i);
				if (lang == NULL)
				{
					continue;
				}
				if (hov)
				{
					veilCanvasFillRect(c, list.x + 1.0, ry + 1.0, list.w - 2.0, MODAL_ROW_H - 2.0, 0.0, t->hoverSurface);
				}
				veilDrawText(c, t->fontFamily, 13.0, false, t->textPrimary, list.x + 14.0, ry + 23.5, lang->name);
				drawChevronRight(c, list.x + list.w - 18.0, ry + MODAL_ROW_H * 0.5, 4.5, t->textSecondary);
			}
			else
			{
				int vIdx = (ui->searchInput.length > 0) ? filtered[i] : (veilKeyboardLanguageAt(ui->drillLangIdx)->startIdx + i);
				const VeilKeyboardVariant *v = veilKeyboardVariantAt(vIdx);
				if (v == NULL)
				{
					continue;
				}
				bool alreadyAdded = veilConfigKeyboardLayoutIndexOf(cfg, v->code) >= 0;
				bool selected = (ui->selectedVariantIdx == vIdx);
				if (selected)
				{
					veilCanvasFillRect(c, list.x + 1.0, ry + 1.0, list.w - 2.0, MODAL_ROW_H - 2.0, 0.0, t->accent);
				}
				else if (hov && !alreadyAdded)
				{
					veilCanvasFillRect(c, list.x + 1.0, ry + 1.0, list.w - 2.0, MODAL_ROW_H - 2.0, 0.0, t->hoverSurface);
				}
				VeilColor fg = selected ? t->accentText : (alreadyAdded ? t->textSecondary : t->textPrimary);
				char baseCode[VEIL_LAYOUT_CODE_MAX];
				veilKeyboardLayoutBaseCode(v->code, baseCode, (int)sizeof(baseCode));
				veilUiDrawFlag(c, t, baseCode, list.x + 12.0, ry + 12.0, 20.0, 14.0, 2.0);
				veilDrawTextEllipsizedPlain(c, t->fontFamily, 13.0, selected, fg, list.x + 40.0, ry + 23.5, list.w - 108.0, v->label);
				if (alreadyAdded)
				{
					veilDrawText(c, t->fontFamily, 11.0, false, t->textSecondary, list.x + list.w - 52.0, ry + 23.0, "Added");
				}
			}
		}
		else
		{
			const VeilXkbOptionItem *opt = (ui->modal == VEIL_KBD_MODAL_ALT_CHAR)
				? veilKeyboardAltCharOptionAt(i)
				: veilKeyboardComposeOptionAt(i);
			if (opt == NULL)
			{
				continue;
			}
			const char *curOpt = (ui->modal == VEIL_KBD_MODAL_ALT_CHAR) ? cfg->keyboardAltCharKey : cfg->keyboardComposeKey;
			bool selected = (strcmp(curOpt, opt->option) == 0);
			if (hov)
			{
				veilCanvasFillRect(c, list.x + 1.0, ry + 1.0, list.w - 2.0, MODAL_ROW_H - 2.0, 0.0, t->hoverSurface);
			}
			drawRadioCircle(c, t, list.x + 22.0, ry + MODAL_ROW_H * 0.5, selected);
			veilDrawText(c, t->fontFamily, 13.0, selected, t->textPrimary, list.x + 42.0, ry + 23.5, opt->label);
		}

		if (i + 1 < count)
		{
			veilCanvasLine(c, list.x + 1.0, ry + MODAL_ROW_H, list.x + list.w - 1.0, ry + MODAL_ROW_H, 1.0, t->border);
		}
	}

	if (count == 0)
	{
		veilDrawText(c, t->fontFamily, 12.5, false, t->textSecondary, list.x + 14.0, list.y + 28.0, "No matching input sources.");
	}

	double totalH = (double)count * MODAL_ROW_H;
	if (totalH > list.h)
	{
		double maxS = totalH - list.h;
		double thumbH = (list.h / totalH) * list.h;
		if (thumbH < 24.0)
		{
			thumbH = 24.0;
		}
		double thumbY = list.y + (s / maxS) * (list.h - thumbH);
		veilCanvasFillRect(c, list.x + list.w - 5.0, thumbY, 3.0, thumbH, 1.5, t->textSecondary);
	}

	veilCanvasPopClip(c);
	veilCanvasSetAlpha(c, 1.0);
}

bool veilSettingsKeyboardModalClick(VeilState *state, double cx, double cw, double ch, double mx, double my, bool shiftHeld)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	VeilRect m = veilSettingsKeyboardModalRect(cx, cw, ch);
	double nowSec = veilAnimNowSec();

	if (!pointIn(m, mx, my))
	{
		veilSettingsKeyboardCloseModal();
		return true;
	}

	VeilRect cancelRect = { m.x + 12.0, m.y + 9.0, 108.0, 30.0 };
	if (pointIn(cancelRect, mx, my))
	{
		veilSettingsKeyboardCloseModal();
		return true;
	}

	if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE)
	{
		VeilRect addRect = { m.x + m.w - 102.0, m.y + 9.0, 90.0, 30.0 };
		if (pointIn(addRect, mx, my) && ui->selectedVariantIdx >= 0)
		{
			const VeilKeyboardVariant *v = veilKeyboardVariantAt(ui->selectedVariantIdx);
			if (v != NULL && veilConfigAddKeyboardLayout(&state->config, v->code))
			{
				veilSettingsKeyboardSaveAndApply(state);
			}
			veilSettingsKeyboardCloseModal();
			return true;
		}

		bool cleared = false;
		if (veilInputMouseDown(&ui->searchInput, modalSearchRect(m), mx, my, shiftHeld, nowSec, state->config.reducedMotion, &cleared))
		{
			if (cleared)
			{
				ui->selectedVariantIdx = -1;
				veilScrollInit(&ui->modalScroll, 0.20);
			}
			return true;
		}
		veilInputSetFocus(&ui->searchInput, false, nowSec, state->config.reducedMotion);

		VeilRect card = modalCardRect(ui, m);
		if (ui->searchInput.length == 0 && ui->drillLangIdx >= 0 && pointIn(modalDrillHeaderRect(card), mx, my))
		{
			ui->drillLangIdx = -1;
			ui->selectedVariantIdx = -1;
			veilScrollInit(&ui->modalScroll, 0.20);
			return true;
		}
	}

	VeilRect list = modalListRect(ui, m);
	if (pointIn(list, mx, my))
	{
		int count = modalItemCount(ui);
		int idx = (int)floor(((my - list.y) + ui->modalScroll.position) / MODAL_ROW_H);
		if (idx >= 0 && idx < count)
		{
			if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE)
			{
				if (ui->searchInput.length == 0 && ui->drillLangIdx < 0)
				{
					ui->drillLangIdx = idx;
					ui->selectedVariantIdx = -1;
					veilSpringInit(&ui->drillSpring, state->config.reducedMotion ? 1.0 : 0.0, 420.0, 30.0);
					ui->drillSpring.target = 1.0;
					veilScrollInit(&ui->modalScroll, 0.20);
				}
				else
				{
					int filtered[64];
					int vIdx = (ui->searchInput.length > 0)
						? (collectFilteredVariants(ui->searchInput.text, filtered, 64), filtered[idx])
						: (veilKeyboardLanguageAt(ui->drillLangIdx)->startIdx + idx);
					const VeilKeyboardVariant *v = veilKeyboardVariantAt(vIdx);
					if (v != NULL && veilConfigKeyboardLayoutIndexOf(&state->config, v->code) < 0)
					{
						if (ui->selectedVariantIdx == vIdx)
						{
							if (veilConfigAddKeyboardLayout(&state->config, v->code))
							{
								veilSettingsKeyboardSaveAndApply(state);
							}
							veilSettingsKeyboardCloseModal();
						}
						else
						{
							ui->selectedVariantIdx = vIdx;
						}
					}
				}
			}
			else if (ui->modal == VEIL_KBD_MODAL_ALT_CHAR)
			{
				const VeilXkbOptionItem *opt = veilKeyboardAltCharOptionAt(idx);
				if (opt != NULL)
				{
					snprintf(state->config.keyboardAltCharKey, sizeof(state->config.keyboardAltCharKey), "%s", opt->option);
					state->config.keyboardLayoutsConfigured = true;
					veilSettingsKeyboardSaveAndApply(state);
					veilSettingsKeyboardCloseModal();
				}
			}
			else if (ui->modal == VEIL_KBD_MODAL_COMPOSE)
			{
				const VeilXkbOptionItem *opt = veilKeyboardComposeOptionAt(idx);
				if (opt != NULL)
				{
					snprintf(state->config.keyboardComposeKey, sizeof(state->config.keyboardComposeKey), "%s", opt->option);
					state->config.keyboardLayoutsConfigured = true;
					veilSettingsKeyboardSaveAndApply(state);
					veilSettingsKeyboardCloseModal();
				}
			}
		}
		return true;
	}

	return true;
}

bool veilSettingsKeyboardModalMouseMove(const VeilState *state, double cx, double cw, double ch, double mx, double my)
{
	(void)state;
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	VeilRect m = veilSettingsKeyboardModalRect(cx, cw, ch);

	bool changed = false;
	if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE)
	{
		changed |= veilInputMouseMove(&ui->searchInput, modalSearchRect(m), mx, my);
	}

	int prevBtn = ui->hoveredModalBtn;
	int prevItem = ui->hoveredModalItem;
	bool prevBack = ui->hoveredModalBack;

	ui->hoveredModalBtn = -1;
	ui->hoveredModalItem = -1;
	ui->hoveredModalBack = false;

	VeilRect cancelRect = { m.x + 12.0, m.y + 9.0, 108.0, 30.0 };
	if (pointIn(cancelRect, mx, my))
	{
		ui->hoveredModalBtn = 0;
	}
	else if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE)
	{
		VeilRect addRect = { m.x + m.w - 102.0, m.y + 9.0, 90.0, 30.0 };
		VeilRect card = modalCardRect(ui, m);
		if (pointIn(addRect, mx, my))
		{
			ui->hoveredModalBtn = 1;
		}
		else if (ui->searchInput.length == 0 && ui->drillLangIdx >= 0 && pointIn(modalDrillHeaderRect(card), mx, my))
		{
			ui->hoveredModalBack = true;
		}
	}

	VeilRect list = modalListRect(ui, m);
	if (pointIn(list, mx, my))
	{
		int count = modalItemCount(ui);
		int idx = (int)floor(((my - list.y) + ui->modalScroll.position) / MODAL_ROW_H);
		if (idx >= 0 && idx < count)
		{
			ui->hoveredModalItem = idx;
		}
	}

	return changed || prevBtn != ui->hoveredModalBtn || prevItem != ui->hoveredModalItem || prevBack != ui->hoveredModalBack;
}

void veilSettingsKeyboardModalMouseUp(void)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	veilInputMouseUp(&ui->searchInput);
}

bool veilSettingsKeyboardModalScroll(const VeilState *state, double ch, int deltaSteps)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	VeilRect m = veilSettingsKeyboardModalRect(0.0, 420.0, ch);
	VeilRect list = modalListRect(ui, m);
	double totalH = (double)modalItemCount(ui) * MODAL_ROW_H;
	double maxS = totalH > list.h ? (totalH - list.h) : 0.0;
	veilScrollSetBounds(&ui->modalScroll, maxS);
	bool changed = veilScrollWheel(&ui->modalScroll, deltaSteps, MODAL_ROW_H, veilAnimNowSec());
	if (changed && state->config.reducedMotion)
	{
		veilScrollUpdate(&ui->modalScroll, 0.0, true);
	}
	return changed;
}

bool veilSettingsKeyboardModalKey(VeilState *state, const XKeyEvent *ev, KeySym sym)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	if (sym == XK_Escape)
	{
		veilSettingsKeyboardCloseModal();
		return true;
	}
	if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE && ev != NULL)
	{
		double nowSec = veilAnimNowSec();
		VeilInputAction act = veilInputX11HandleKeyEvent(state->display, None, &ui->searchInput, ev, nowSec);
		(void)act;
		ui->selectedVariantIdx = -1;
		veilScrollInit(&ui->modalScroll, 0.20);
		return true;
	}
	return false;
}

VeilCursorKind veilSettingsKeyboardModalCursorAt(const VeilState *state, double cx, double cw, double ch, double mx, double my)
{
	(void)state;
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	VeilRect m = veilSettingsKeyboardModalRect(cx, cw, ch);
	if (ui->modal == VEIL_KBD_MODAL_ADD_SOURCE && pointIn(modalSearchRect(m), mx, my))
	{
		return VEIL_CURSOR_TEXT;
	}
	if (ui->hoveredModalBtn >= 0 || ui->hoveredModalItem >= 0 || ui->hoveredModalBack)
	{
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_DEFAULT;
}
