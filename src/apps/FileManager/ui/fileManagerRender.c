#include "fileManagerInternal.h"
#include "state/veilState.h"
#include "ui/x11/veilUiRibbonX11.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

static void renderPathGhostHint(VeilCanvas *c, const VeilTokens *t, const FmApp *app, VeilRect pathRect)
{
	if (app->focus != FM_FOCUS_PATH || !app->autocomplete.open || app->autocomplete.count <= 0)
	{
		return;
	}
	if (app->pathInput.cursor != app->pathInput.length || app->pathInput.selAnchor != app->pathInput.cursor)
	{
		return;
	}
	size_t curLen = strlen(app->pathInput.text);
	const char *lastSlash = strrchr(app->pathInput.text, '/');
	bool hasPrefix = (lastSlash != NULL && lastSlash[1] != '\0');
	if (app->autocomplete.selectedIndex < 0 && !hasPrefix)
	{
		return;
	}
	char completed[FM_PATH_MAX];
	if (!fmAutocompleteApplySelection(&app->autocomplete, completed, sizeof(completed), NULL))
	{
		return;
	}
	if (curLen == 0 || strlen(completed) <= curLen || strncasecmp(completed, app->pathInput.text, curLen) != 0)
	{
		return;
	}
	const char *suffix = completed + curLen;
	double padL = 10.0;
	double padR = app->pathInput.showClearButton && app->pathInput.length > 0 ? 30.0 : 10.0;
	double textW = veilDrawMeasureTextPlain(c, t->monoFamily, app->pathInput.fontSize, false, app->pathInput.text);
	double gx = pathRect.x + padL + textW - app->pathInput.scrollX;
	double maxW = (pathRect.x + pathRect.w - padR) - gx;
	if (maxW <= 8.0)
	{
		return;
	}
	veilCanvasPushClip(c, pathRect.x + padL, pathRect.y + 2.0, pathRect.w - padL - padR, pathRect.h - 4.0);
	veilDrawTextEllipsizedPlain(c, t->monoFamily, app->pathInput.fontSize, false, veilColorAlpha(t->textSecondary, 0.65), gx, pathRect.y + pathRect.h * 0.5 + 4.0, maxW, suffix);
	veilCanvasPopClip(c);
}

static void renderSidebar(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay, double w, double h)
{
	VeilUiPlacesRailView view;
	view.mobile = lay->mobile;
	view.topY = lay->ribbonH;
	view.sidebarW = lay->sidebarW;
	view.footerH = lay->footerH;
	view.slide = app->mobilePlacesSlide.value;
	view.navBtn = lay->navBtn;
	view.hiddenRect = lay->hiddenRect;
	view.navHovered = (app->hoverControl == FM_HOVER_NAV);
	view.hiddenHovered = false;
	view.showHidden = false;
	view.hiddenSwitchVal = 0.0;
	view.hiddenSwitchVel = 0.0;
	view.places = &app->model.places;
	view.currentDir = app->model.currentDir;
	view.hoveredPlace = app->hoveredPlace;
	view.hoveredRemove = app->hoveredPlaceRemove;
	view.allowRemove = true;
	veilUiDrawPlacesRail(c, t, &view, w, h);
	if (!lay->mobile && app->dropTargetPlace >= 0 && app->dropTargetPlace < app->model.places.count)
	{
		double py = lay->ribbonH + 34.0 + (double)app->dropTargetPlace * 30.0;
		veilCanvasFillStrokeRect(c, 8.0, py, lay->sidebarW - 16.0, 28.0, t->radiusSmall, veilColorAlpha(t->accent, 0.16), 2.0, t->accent);
	}
}

static void renderHeaderAndToolbar(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay, double w)
{
	if (lay->mobile)
	{
		veilCanvasFillRect(c, 0.0, lay->ribbonH, w, 46.0, 0.0, t->cardSurface);
		veilCanvasFillRect(c, 0.0, lay->ribbonH + 46.0, w, 1.0, 0.0, t->border);
		if (app->hoverControl == FM_HOVER_NAV)
		{
			veilCanvasFillRect(c, lay->navBtn.x, lay->navBtn.y, lay->navBtn.w, lay->navBtn.h, t->radiusSmall, t->hoverSurface);
		}
		veilDrawIcon(c, VEIL_ICON_MENU, lay->navBtn.x + lay->navBtn.w * 0.5, lay->navBtn.y + lay->navBtn.h * 0.5, 16.0, t->textPrimary);
		veilDrawTextEllipsized(c, t->fontFamily, 15.0, true, t->textPrimary, 50.0, lay->ribbonH + 29.0, w - 64.0, "File Manager");
	}

	bool isFav = fmModelIsFavourite(&app->model, app->model.currentDir);

	veilInputRender(c, t, &app->pathInput, lay->pathRect);
	renderPathGhostHint(c, t, app, lay->pathRect);

	VeilColor favBg = isFav ? t->accent : (app->hoverControl == FM_HOVER_FAV ? t->hoverSurface : t->controlSurface);
	VeilColor favFg = isFav ? t->accentText : t->textPrimary;
	veilCanvasFillStrokeRect(c, lay->favBtn.x, lay->favBtn.y, lay->favBtn.w, lay->favBtn.h, t->radiusSmall, favBg, 1.0, isFav ? t->accent : t->border);
	veilDrawIcon(c, isFav ? VEIL_ICON_STAR_FILLED : VEIL_ICON_STAR, lay->favBtn.x + lay->favBtn.w * 0.5, lay->favBtn.y + lay->favBtn.h * 0.5, 16.0, favFg);

	veilUiDrawIconButton(c, t, lay->filterBtn, VEIL_ICON_SEARCH, 13.0, app->hoverControl == FM_HOVER_FILTER_BTN, app->filterVisible, false);

	if (lay->filterBarRect.h > 1.0)
	{
		double alpha = veilClamp(app->filterSlide.value, 0.0, 1.0);
		veilCanvasSetAlpha(c, alpha);
		veilInputRender(c, t, &app->filterInput, lay->filterBarRect);
		veilCanvasSetAlpha(c, 1.0);
	}

	if (lay->promptBarRect.h > 1.0)
	{
		double alpha = veilClamp(app->promptSlide.value, 0.0, 1.0);
		veilCanvasSetAlpha(c, alpha);
		if (app->promptKind == FM_PROMPT_DELETE)
		{
			char msg[256];
			int count = fmModelSelectedCount(&app->model);
			snprintf(msg, sizeof(msg), corbanI18nGetCurrent("Delete %d selected item(s)?"), count);
			veilCanvasFillStrokeRect(c, lay->promptInputRect.x, lay->promptInputRect.y, lay->promptInputRect.w, lay->promptInputRect.h, t->radiusSmall, t->cardSurface, 1.0, t->danger);
			veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, true, t->danger, lay->promptInputRect.x + 12.0, lay->promptInputRect.y + 20.0, lay->promptInputRect.w - 24.0, msg);
		}
		else
		{
			veilInputRender(c, t, &app->promptInput, lay->promptInputRect);
		}
		const char *okLabel = (app->promptKind == FM_PROMPT_DELETE) ? "Delete" : "Apply";
		veilUiDrawButton(c, t, lay->promptOkBtn, okLabel, app->promptKind == FM_PROMPT_DELETE ? VEIL_BTN_DANGER : VEIL_BTN_PRIMARY, false, VEIL_ICON_CHECK, app->hoverControl == FM_HOVER_PROMPT_OK, false);
		veilUiDrawButton(c, t, lay->promptCancelBtn, "Cancel", VEIL_BTN_SUBTLE, false, VEIL_ICON_CLOSE, app->hoverControl == FM_HOVER_PROMPT_CANCEL, false);
		if (app->promptKind == FM_PROMPT_DELETE && app->focus == FM_FOCUS_PROMPT)
		{
			VeilRect fRect = (app->deleteFocusBtn == 0) ? lay->promptOkBtn : lay->promptCancelBtn;
			veilCanvasStrokeRect(c, fRect.x - 1.5, fRect.y - 1.5, fRect.w + 3.0, fRect.h + 3.0, t->radiusSmall + 1.0, 1.5, t->accent);
		}
		veilCanvasSetAlpha(c, 1.0);
	}
}

static void renderSortHeader(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay)
{
	if (app->model.viewMode != FM_VIEW_LIST || lay->listHeaderRect.h <= 0.0)
	{
		return;
	}
	VeilRect r = lay->listHeaderRect;
	veilCanvasFillRect(c, r.x, r.y, r.w, r.h, 0.0, t->panelSurface);
	veilCanvasFillRect(c, r.x, r.y + r.h - 1.0, r.w, 1.0, 0.0, t->border);

	struct
	{
		VeilRect rect;
		const char *label;
		FmSortField field;
		FmHoverControl hover;
		bool visible;
	} cols[3] = {
		{ lay->sortNameRect, "Name", FM_SORT_NAME, FM_HOVER_SORT_NAME, true },
		{ lay->sortSizeRect, "Size", FM_SORT_SIZE, FM_HOVER_SORT_SIZE, lay->showSizeCol },
		{ lay->sortDateRect, "Modified", FM_SORT_MODIFIED, FM_HOVER_SORT_DATE, lay->showDateCol }
	};

	for (int i = 0; i < 3; i++)
	{
		if (!cols[i].visible)
		{
			continue;
		}
		bool active = (app->model.sortField == cols[i].field);
		bool hov = (app->hoverControl == cols[i].hover);
		if (hov)
		{
			veilCanvasFillRect(c, cols[i].rect.x + 2.0, cols[i].rect.y + 2.0, cols[i].rect.w - 4.0, cols[i].rect.h - 4.0, t->radiusSmall, t->hoverSurface);
		}
		VeilColor fg = active ? t->textPrimary : t->textSecondary;
		const char *txt = corbanI18nGetCurrent(cols[i].label);
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, active, fg, cols[i].rect.x + 10.0, cols[i].rect.y + 18.0, cols[i].rect.w - 28.0, txt);
		if (active)
		{
			double tw = veilDrawMeasureText(c, t->fontFamily, 11.5, active, txt);
			double ix = cols[i].rect.x + 16.0 + tw;
			if (ix < cols[i].rect.x + cols[i].rect.w - 10.0)
			{
				veilDrawIcon(c, app->model.sortAscending ? VEIL_ICON_CHEVRON_UP : VEIL_ICON_CHEVRON_DOWN, ix, cols[i].rect.y + 14.0, 9.0, t->accent);
			}
		}
	}
}

static void renderFooter(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay, double w, double h)
{
	veilCanvasFillRect(c, 0.0, h - lay->footerH, w, lay->footerH, 0.0, t->cardSurface);
	veilCanvasFillRect(c, 0.0, h - lay->footerH, w, 1.0, 0.0, t->border);

	char summary[256];
	int selCount = fmModelSelectedCount(&app->model);
	if (app->statusMessage[0] != '\0')
	{
		snprintf(summary, sizeof(summary), "%s", app->statusMessage);
	}
	else if (selCount == 0)
	{
		snprintf(summary, sizeof(summary), corbanI18nGetCurrent("%d items"), app->model.visibleCount);
	}
	else if (selCount == 1)
	{
		const FmEntry *focused = fmModelFocusedEntry(&app->model);
		snprintf(summary, sizeof(summary), corbanI18nGetCurrent("Selected: %s"), focused != NULL ? focused->name : "");
	}
	else
	{
		char bytesBuf[32];
		veilUiFormatFileSize(fmModelSelectedBytes(&app->model), false, bytesBuf, sizeof(bytesBuf));
		snprintf(summary, sizeof(summary), corbanI18nGetCurrent("%d items selected (%s)"), selCount, bytesBuf);
	}

	VeilColor col = (app->statusMessage[0] != '\0' && app->statusIsError) ? t->danger : t->textSecondary;
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, false, col, 16.0, h - 13.0, w - 32.0, summary);
}

static void renderTooltip(VeilCanvas *c, const VeilTokens *t, const FmApp *app, double w, double h)
{
	const char *key = veilUiRibbonHoveredTooltip(&app->ribbon);
	if (key == NULL)
	{
		if (app->hoveredPlaceRemove >= 0) { key = "Remove from Places"; }
		else if (app->hoverControl == FM_HOVER_FAV) { key = "Toggle Favourite"; }
		else if (app->hoverControl == FM_HOVER_FILTER_BTN) { key = "Filter"; }
		else if (app->hoverControl == FM_HOVER_NAV) { key = "Places"; }
	}

	if (key == NULL)
	{
		return;
	}
	const char *label = corbanI18nGetCurrent(key);
	double tw = veilDrawMeasureText(c, t->fontFamily, 11.0, false, label);
	double pw = tw + 16.0;
	double ph = 24.0;
	double px = app->hoverX + 10.0;
	double py = app->hoverY + 18.0;
	if (px + pw > w - 8.0) { px = w - pw - 8.0; }
	if (px < 8.0) { px = 8.0; }
	if (py + ph > h - 8.0) { py = app->hoverY - ph - 8.0; }
	veilCanvasFillStrokeRect(c, px, py, pw, ph, t->radiusSmall, t->cardSurface, 1.0, t->border);
	veilDrawTextPlain(c, t->fontFamily, 11.0, false, t->textPrimary, px + 8.0, py + 15.5, label);
}

void fmRender(VeilState *state, FmApp *app)
{
	if (app->target == NULL)
	{
		return;
	}
	VeilCanvas *c = veilRenderTargetBegin(app->target);
	if (c == NULL)
	{
		return;
	}

	fmRibbonSync(state, app);

	const VeilTokens *t = &state->tokens;
	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	veilCanvasSetScale(c, s);
	int targetLogW = (int)((double)c->width / s + 0.5);
	int targetLogH = (int)((double)c->height / s + 0.5);
	if (targetLogW >= 1 && targetLogH >= 1)
	{
		app->winW = targetLogW;
		app->winH = targetLogH;
	}
	FmLayout lay = fmComputeLayout(app);
	double w = (double)c->width / s;
	double h = (double)c->height / s;

	veilCanvasClear(c, t->panelSurface);

	double slide = lay.mobile ? veilClamp(app->mobilePlacesSlide.value, 0.0, 1.0) : 1.0;
	if (!lay.mobile || slide < 0.999)
	{
		if (lay.mobile && slide > 0.001)
		{
			veilCanvasSetOffset(c, slide * w, 0.0);
		}
		renderHeaderAndToolbar(c, t, app, &lay, w);
		renderSortHeader(c, t, app, &lay);
		fmRenderEntriesListAndGrid(c, t, app, &lay);
		fmRenderInspector(c, t, app, &lay);
		fmRenderAutocomplete(c, t, app, &lay);
		veilCanvasSetOffset(c, 0.0, 0.0);
	}

	renderSidebar(c, t, app, &lay, w, h);
	renderFooter(c, t, app, &lay, w, h);
	fmRibbonSync(state, app);
	veilUiRibbonX11Sync(state->display, state->root, app->win, &app->ribbon);
	veilUiRibbonRender(c, t, &app->ribbon, w);
	if (!app->contextMenu.open && !app->infoModal.open)
	{
		renderTooltip(c, t, app, w, h);
	}
	fmRenderInfoModal(c, t, app, w, h);
	veilUiMenuRender(c, t, &app->contextMenu);

	veilRenderTargetEnd(app->target, c);
}
