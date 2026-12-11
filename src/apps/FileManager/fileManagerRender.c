#include "fileManagerInternal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static void formatSizeLocalized(uint64_t bytes, bool isDir, char *outText, size_t outSize)
{
	if (isDir)
	{
		snprintf(outText, outSize, "%s", corbanI18nGetCurrent("Folder"));
		return;
	}
	if (bytes < 1024ULL)
	{
		snprintf(outText, outSize, corbanI18nGetCurrent("%llu B"), (unsigned long long)bytes);
		return;
	}
	if (bytes < 1024ULL * 1024ULL)
	{
		snprintf(outText, outSize, corbanI18nGetCurrent("%.1f KB"), (double)bytes / 1024.0);
		return;
	}
	if (bytes < 1024ULL * 1024ULL * 1024ULL)
	{
		snprintf(outText, outSize, corbanI18nGetCurrent("%.1f MB"), (double)bytes / (1024.0 * 1024.0));
		return;
	}
	snprintf(outText, outSize, corbanI18nGetCurrent("%.1f GB"), (double)bytes / (1024.0 * 1024.0 * 1024.0));
}

static void drawStarGlyph(VeilCanvas *c, double cx, double cy, double r, bool filled, VeilColor col)
{
	if (filled)
	{
		veilCanvasFillCircle(c, cx, cy, r * 0.48, col);
		for (int i = 0; i < 5; i++)
		{
			double a = -1.5707963268 + (double)i * 1.2566370614;
			double px = cx + cos(a) * r * 0.72;
			double py = cy + sin(a) * r * 0.72;
			veilCanvasFillCircle(c, px, py, r * 0.28, col);
		}
		return;
	}
	veilCanvasStrokeCircle(c, cx, cy, r * 0.62, 1.5, col);
	veilCanvasFillCircle(c, cx, cy, r * 0.22, col);
}

static void drawToolButton(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilRect rect,
	const char *labelKey,
	VeilIconKind icon,
	bool hasIcon,
	bool hovered,
	bool disabled,
	bool danger
)
{
	VeilButtonVariant var = danger ? VEIL_BTN_DANGER : VEIL_BTN_SECONDARY;
	veilUiDrawButton(c, t, rect, labelKey, var, hasIcon && rect.w >= 112.0, icon, hovered && !disabled, disabled);
}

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

static void drawRightArrow(VeilCanvas *c, double cx, double cy, double sz, VeilColor col)
{
	veilCanvasLine(c, cx - sz * 0.45, cy, cx + sz * 0.45, cy, 1.8, col);
	veilCanvasLine(c, cx + sz * 0.05, cy - sz * 0.4, cx + sz * 0.45, cy, 1.8, col);
	veilCanvasLine(c, cx + sz * 0.05, cy + sz * 0.4, cx + sz * 0.45, cy, 1.8, col);
}

static void renderSidebar(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay, double w, double h)
{
	double slide = lay->mobile ? veilClamp(app->mobilePlacesSlide.value, 0.0, 1.0) : 1.0;
	if (lay->mobile && slide <= 0.001)
	{
		return;
	}
	if (lay->mobile)
	{
		veilCanvasSetOffset(c, -(1.0 - slide) * w, 0.0);
	}

	veilCanvasFillRect(c, 0.0, 0.0, lay->sidebarW, h - lay->footerH, 0.0, t->cardSurface);
	if (!lay->mobile)
	{
		veilCanvasFillRect(c, lay->sidebarW, 0.0, 1.0, h - lay->footerH, 0.0, t->border);
		veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, 16.0, 30.0, "Places");
	}
	else
	{
		veilCanvasFillRect(c, 0.0, 48.0, w, 1.0, 0.0, t->border);
		if (app->hoverControl == FM_HOVER_NAV)
		{
			veilCanvasFillRect(c, lay->navBtn.x, lay->navBtn.y, lay->navBtn.w, lay->navBtn.h, t->radiusSmall, t->hoverSurface);
		}
		veilDrawIcon(c, VEIL_ICON_ARROW_LEFT, lay->navBtn.x + lay->navBtn.w * 0.5, lay->navBtn.y + lay->navBtn.h * 0.5, 16.0, t->textPrimary);
		veilDrawText(c, t->fontFamily, 15.0, true, t->textPrimary, 50.0, 30.0, "Places");
	}

	double placesTop = lay->mobile ? 58.0 : 44.0;
	double maxPlacesH = lay->hiddenRect.y - placesTop - 8.0;
	int maxVisiblePlaces = (int)(maxPlacesH / 34.0);
	int count = app->model.places.count < maxVisiblePlaces ? app->model.places.count : maxVisiblePlaces;

	for (int i = 0; i < count; i++)
	{
		const VeilPlace *pl = &app->model.places.items[i];
		double py = placesTop + (double)i * 34.0;
		bool active = strcmp(app->model.currentDir, pl->path) == 0;
		bool hov = (app->hoveredPlace == i);
		VeilColor bg = active ? t->accent : (hov ? t->hoverSurface : (VeilColor){ 0.0, 0.0, 0.0, 0.0 });
		if (active || hov)
		{
			veilCanvasFillRect(c, 10.0, py, lay->sidebarW - 20.0, 29.0, t->radiusSmall, bg);
		}
		VeilColor fg = active ? t->accentText : t->textPrimary;
		fmDrawFolderGlyph(c, 18.0, py + 7.5, 1.0, active ? t->accentText : t->accent);
		double textMaxW = lay->sidebarW - (hov && !pl->isSystem ? 74.0 : 52.0);
		veilDrawTextEllipsized(c, t->fontFamily, 12.5, active, fg, 40.0, py + 19.0, textMaxW, pl->label);

		if (hov && !pl->isSystem)
		{
			double rx = lay->sidebarW - 34.0;
			double ry = py + 5.0;
			VeilColor rbg = (app->hoveredPlaceRemove == i) ? t->danger : t->controlSurface;
			VeilColor rfg = (app->hoveredPlaceRemove == i) ? t->accentText : fg;
			veilCanvasFillRect(c, rx, ry, 18.0, 18.0, 4.0, rbg);
			veilDrawIcon(c, VEIL_ICON_CLOSE, rx + 9.0, ry + 9.0, 9.0, rfg);
		}
	}

	veilCanvasFillStrokeRect(
		c,
		lay->hiddenRect.x,
		lay->hiddenRect.y,
		lay->hiddenRect.w,
		lay->hiddenRect.h,
		t->radiusSmall,
		app->hoverControl == FM_HOVER_HIDDEN ? t->hoverSurface : t->controlSurface,
		1.0,
		t->border
	);
	veilDrawTextEllipsized(c, t->fontFamily, 11.5, app->model.showHidden, t->textPrimary, lay->hiddenRect.x + 10.0, lay->hiddenRect.y + 20.0, lay->hiddenRect.w - 52.0, "Show Hidden");
	veilDrawToggleSwitchSpring(c, t, lay->hiddenRect.x + lay->hiddenRect.w - 38.0, lay->hiddenRect.y + 7.0, 30.0, 18.0, app->hiddenSwitchAnim.value, app->hiddenSwitchAnim.velocity);
	veilCanvasSetOffset(c, 0.0, 0.0);
}

static void renderHeaderAndToolbar(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay, double w)
{
	if (lay->mobile)
	{
		veilCanvasFillRect(c, 0.0, 0.0, w, 46.0, 0.0, t->cardSurface);
		veilCanvasFillRect(c, 0.0, 46.0, w, 1.0, 0.0, t->border);
		if (app->hoverControl == FM_HOVER_NAV)
		{
			veilCanvasFillRect(c, lay->navBtn.x, lay->navBtn.y, lay->navBtn.w, lay->navBtn.h, t->radiusSmall, t->hoverSurface);
		}
		veilDrawIcon(c, VEIL_ICON_MENU, lay->navBtn.x + lay->navBtn.w * 0.5, lay->navBtn.y + lay->navBtn.h * 0.5, 16.0, t->textPrimary);
		veilDrawTextEllipsized(c, t->fontFamily, 15.0, true, t->textPrimary, 50.0, 29.0, w - 64.0, "File Manager");
	}

	bool canBack = fmModelCanGoBack(&app->model);
	bool canFwd = fmModelCanGoForward(&app->model);
	bool canUp = strcmp(app->model.currentDir, "/") != 0;
	bool isFav = fmModelIsFavourite(&app->model, app->model.currentDir);

	veilUiDrawIconButton(c, t, lay->backBtn, VEIL_ICON_ARROW_LEFT, 12.0, app->hoverControl == FM_HOVER_BACK && canBack, canBack, false);
	VeilColor fwdBg = (app->hoverControl == FM_HOVER_FWD && canFwd) ? t->hoverSurface : t->controlSurface;
	VeilColor fwdFg = canFwd ? t->textPrimary : t->textSecondary;
	veilCanvasFillStrokeRect(c, lay->fwdBtn.x, lay->fwdBtn.y, lay->fwdBtn.w, lay->fwdBtn.h, t->radiusSmall, fwdBg, 1.0, t->border);
	drawRightArrow(c, lay->fwdBtn.x + lay->fwdBtn.w * 0.5, lay->fwdBtn.y + lay->fwdBtn.h * 0.5, 11.0, fwdFg);
	veilUiDrawIconButton(c, t, lay->upBtn, VEIL_ICON_CHEVRON_UP, 11.0, app->hoverControl == FM_HOVER_UP && canUp, canUp, false);

	veilInputRender(c, t, &app->pathInput, lay->pathRect);
	renderPathGhostHint(c, t, app, lay->pathRect);

	VeilColor favBg = isFav ? t->accent : (app->hoverControl == FM_HOVER_FAV ? t->hoverSurface : t->controlSurface);
	VeilColor favFg = isFav ? t->accentText : t->textPrimary;
	veilCanvasFillStrokeRect(c, lay->favBtn.x, lay->favBtn.y, lay->favBtn.w, lay->favBtn.h, t->radiusSmall, favBg, 1.0, isFav ? t->accent : t->border);
	drawStarGlyph(c, lay->favBtn.x + lay->favBtn.w * 0.5, lay->favBtn.y + lay->favBtn.h * 0.5, 9.0, isFav, favFg);

	veilUiDrawIconButton(c, t, lay->filterBtn, VEIL_ICON_SEARCH, 13.0, app->hoverControl == FM_HOVER_FILTER_BTN, app->filterVisible, false);

	int selCount = fmModelSelectedCount(&app->model);
	bool hasClip = app->model.clipboardOp != FM_CLIP_NONE && app->model.clipboardCount > 0;

	drawToolButton(c, t, lay->newFolderBtn, "New Folder", VEIL_ICON_PLUS, true, app->hoverControl == FM_HOVER_NEW_FOLDER, false, false);
	drawToolButton(c, t, lay->renameBtn, "Rename", VEIL_ICON_SLIDERS, false, app->hoverControl == FM_HOVER_RENAME, selCount != 1, false);
	drawToolButton(c, t, lay->copyBtn, "Copy", VEIL_ICON_LOGO, false, app->hoverControl == FM_HOVER_COPY, selCount == 0, false);
	drawToolButton(c, t, lay->cutBtn, "Cut", VEIL_ICON_LOGO, false, app->hoverControl == FM_HOVER_CUT, selCount == 0, false);
	drawToolButton(c, t, lay->pasteBtn, "Paste", VEIL_ICON_LOGO, false, app->hoverControl == FM_HOVER_PASTE, !hasClip, false);
	drawToolButton(c, t, lay->deleteBtn, "Delete", VEIL_ICON_CLOSE, true, app->hoverControl == FM_HOVER_DELETE, selCount == 0, true);

	const char *viewLabels[2] = { corbanI18nGetCurrent("List"), corbanI18nGetCurrent("Grid") };
	veilDrawSegmentedControl(
		c,
		t,
		lay->viewToggleRect.x,
		lay->viewToggleRect.y,
		lay->viewToggleRect.w,
		lay->viewToggleRect.h,
		viewLabels,
		2,
		app->viewModeAnim.value,
		app->viewModeAnim.velocity,
		false,
		true
	);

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

static void renderEntriesListAndGrid(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay)
{
	veilCanvasFillStrokeRect(c, lay->listRect.x, lay->listRect.y, lay->listRect.w, lay->listRect.h, t->radiusMedium, t->cardSurface, 1.0, t->border);

	double totalH = fmTotalContentHeight(app, lay);
	bool hasScroll = totalH > lay->listRect.h;
	double fade = veilClamp(app->dirTransition.value, 0.2, 1.0);

	veilCanvasPushClip(c, lay->listRect.x + 1.0, lay->listRect.y + 1.0, lay->listRect.w - 2.0, lay->listRect.h - 2.0);
	veilCanvasSetAlpha(c, fade);

	if (app->model.visibleCount == 0)
	{
		const char *emptyMsg = app->model.filterQuery[0] != '\0' ? "No matching items." : "This folder is empty.";
		veilDrawText(c, t->fontFamily, 12.5, false, t->textSecondary, lay->listRect.x + 16.0, lay->listRect.y + 34.0, emptyMsg);
	}
	else if (app->model.viewMode == FM_VIEW_GRID)
	{
		double stepX = lay->gridCellW + FM_GRID_GAP;
		double stepY = FM_GRID_H + FM_GRID_GAP;
		int firstRow = (int)floor((app->scroll.position - 8.0) / stepY);
		if (firstRow < 0)
		{
			firstRow = 0;
		}
		int lastRow = (int)ceil((app->scroll.position + lay->listRect.h) / stepY);
		int firstIdx = firstRow * lay->gridCols;
		int lastIdx = (lastRow + 1) * lay->gridCols;
		if (lastIdx > app->model.visibleCount)
		{
			lastIdx = app->model.visibleCount;
		}

		for (int v = firstIdx; v < lastIdx; v++)
		{
			const FmEntry *e = &app->model.entries[app->model.visibleIndices[v]];
			int row = v / lay->gridCols;
			int col = v % lay->gridCols;
			double cx = lay->listRect.x + 10.0 + (double)col * stepX;
			double cy = lay->listRect.y + 8.0 + (double)row * stepY - app->scroll.position;
			bool sel = e->selected;
			bool foc = (app->focus == FM_FOCUS_LIST && app->model.focusedVisibleIndex == v);
			bool hov = (app->hoveredRow == v);

			VeilColor bg = sel ? t->accent : (hov ? t->hoverSurface : t->controlSurface);
			veilCanvasFillRect(c, cx, cy, lay->gridCellW, FM_GRID_H, t->radiusSmall, bg);
			if (foc && !sel)
			{
				veilCanvasStrokeRect(c, cx, cy, lay->gridCellW, FM_GRID_H, t->radiusSmall, 1.4, t->accent);
			}

			double gx = cx + lay->gridCellW * 0.5 - 15.0;
			double gy = cy + 16.0;
			FmFileKind kind = fmDetectFileKind(e->name, e->isDir, e->mode);
			fmDrawFileKindGlyph(c, t, kind, e->isSymlink, gx, gy, 2.0, sel);

			VeilColor fg = sel ? t->accentText : t->textPrimary;
			VeilColor subFg = sel ? t->accentText : t->textSecondary;
			veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, sel, fg, cx + 8.0, cy + 74.0, lay->gridCellW - 16.0, e->name);
			char sizeBuf[32];
			formatSizeLocalized(e->sizeBytes, e->isDir, sizeBuf, sizeof(sizeBuf));
			veilDrawTextEllipsizedPlain(c, t->monoFamily, 10.0, false, subFg, cx + 8.0, cy + 94.0, lay->gridCellW - 16.0, sizeBuf);
		}
	}
	else
	{
		double rowW = hasScroll ? (lay->listRect.w - 14.0) : (lay->listRect.w - 4.0);
		int firstIdx = (int)floor(app->scroll.position / FM_ROW_H);
		if (firstIdx < 0)
		{
			firstIdx = 0;
		}
		int lastIdx = (int)ceil((app->scroll.position + lay->listRect.h) / FM_ROW_H);
		if (lastIdx > app->model.visibleCount)
		{
			lastIdx = app->model.visibleCount;
		}

		for (int v = firstIdx; v < lastIdx; v++)
		{
			const FmEntry *e = &app->model.entries[app->model.visibleIndices[v]];
			double ry = lay->listRect.y + 2.0 + (double)v * FM_ROW_H - app->scroll.position;
			bool sel = e->selected;
			bool foc = (app->focus == FM_FOCUS_LIST && app->model.focusedVisibleIndex == v);
			bool hov = (app->hoveredRow == v);

			if (sel)
			{
				veilCanvasFillRect(c, lay->listRect.x + 4.0, ry, rowW - 4.0, FM_ROW_H - 4.0, t->radiusSmall, t->accent);
			}
			else if (hov)
			{
				veilCanvasFillRect(c, lay->listRect.x + 4.0, ry, rowW - 4.0, FM_ROW_H - 4.0, t->radiusSmall, t->hoverSurface);
			}
			if (foc && !sel)
			{
				veilCanvasStrokeRect(c, lay->listRect.x + 4.0, ry, rowW - 4.0, FM_ROW_H - 4.0, t->radiusSmall, 1.2, t->accent);
			}

			VeilColor fg = sel ? t->accentText : t->textPrimary;
			VeilColor subFg = sel ? t->accentText : t->textSecondary;
			FmFileKind kind = fmDetectFileKind(e->name, e->isDir, e->mode);
			fmDrawFileKindGlyph(c, t, kind, e->isSymlink, lay->listRect.x + 12.0, ry + 8.0, 1.0, sel);

			double rightEdge = lay->listRect.x + rowW - 8.0;
			if (lay->showDateCol)
			{
				char dateBuf[32];
				fmFormatDate(e->mtime, dateBuf, sizeof(dateBuf));
				veilDrawText(c, t->monoFamily, 10.5, false, subFg, lay->sortDateRect.x + 6.0, ry + 19.5, dateBuf);
				rightEdge = lay->sortDateRect.x - 8.0;
			}
			if (lay->showSizeCol)
			{
				char sizeBuf[32];
				formatSizeLocalized(e->sizeBytes, e->isDir, sizeBuf, sizeof(sizeBuf));
				double sizeW = veilDrawMeasureText(c, t->monoFamily, 11.0, false, sizeBuf);
				double sx = lay->showDateCol ? (lay->sortDateRect.x - sizeW - 12.0) : (rightEdge - sizeW);
				veilDrawText(c, t->monoFamily, 11.0, false, subFg, sx, ry + 19.5, sizeBuf);
				rightEdge = sx - 12.0;
			}
			double nameMaxW = rightEdge - (lay->listRect.x + 34.0);
			if (nameMaxW > 20.0)
			{
				veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.5, sel, fg, lay->listRect.x + 34.0, ry + 20.0, nameMaxW, e->name);
			}
		}
	}

	veilCanvasSetAlpha(c, 1.0);
	veilCanvasPopClip(c);

	if (hasScroll)
	{
		veilUiDrawScrollbar(c, t, lay->listRect.x + lay->listRect.w - 8.0, lay->listRect.y + 4.0, lay->listRect.h - 8.0, (int)lay->listRect.h, (int)ceil(totalH), app->scroll.position);
	}
}

static void renderInspector(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay)
{
	if (lay->previewRect.w <= 12.0)
	{
		return;
	}
	const FmEntry *focused = fmModelFocusedEntry(&app->model);
	if (focused == NULL)
	{
		return;
	}
	double alpha = veilClamp(app->previewSlide.value, 0.0, 1.0);
	veilCanvasSetAlpha(c, alpha);

	VeilRect pr = lay->previewRect;
	veilCanvasFillStrokeRect(c, pr.x, pr.y, pr.w, pr.h, t->radiusMedium, t->cardSurface, 1.0, t->border);
	veilCanvasPushClip(c, pr.x + 1.0, pr.y + 1.0, pr.w - 2.0, pr.h - 2.0);
	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, pr.x + 12.0, pr.y + 24.0, "Preview");

	double infoTop = pr.y + 42.0;
	if (app->previewImg != NULL && pr.h > 210.0)
	{
		double boxW = pr.w - 24.0;
		double boxH = pr.h - 165.0;
		double sx = boxW / (double)app->previewImg->width;
		double sy = boxH / (double)app->previewImg->height;
		double sc = sx < sy ? sx : sy;
		if (sc > 1.0)
		{
			sc = 1.0;
		}
		double dw = (double)app->previewImg->width * sc;
		double dh = (double)app->previewImg->height * sc;
		double dx = pr.x + 12.0 + (boxW - dw) * 0.5;
		double dy = pr.y + 34.0 + (boxH - dh) * 0.5;
		veilCanvasImage(c, app->previewImg, dx, dy, dw, dh, t->radiusSmall, 1.0);
		infoTop = pr.y + 44.0 + boxH;
	}
	else
	{
		double gx = pr.x + pr.w * 0.5 - 22.0;
		double gy = pr.y + 48.0;
		FmFileKind kind = fmDetectFileKind(focused->name, focused->isDir, focused->mode);
		fmDrawFileKindGlyph(c, t, kind, focused->isSymlink, gx, gy, 3.0, false);
		infoTop = pr.y + 110.0;
	}

	veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.5, true, t->textPrimary, pr.x + 12.0, infoTop, pr.w - 24.0, focused->name);

	char sizeBuf[32];
	formatSizeLocalized(focused->sizeBytes, focused->isDir, sizeBuf, sizeof(sizeBuf));
	veilDrawTextEllipsizedPlain(c, t->monoFamily, 11.0, false, t->textSecondary, pr.x + 12.0, infoTop + 22.0, pr.w - 24.0, sizeBuf);

	char dateBuf[32];
	fmFormatDate(focused->mtime, dateBuf, sizeof(dateBuf));
	veilDrawTextEllipsizedPlain(c, t->monoFamily, 11.0, false, t->textSecondary, pr.x + 12.0, infoTop + 40.0, pr.w - 24.0, dateBuf);

	char permBuf[16];
	fmFormatPermissions(focused->mode, focused->isDir, focused->isSymlink, permBuf, sizeof(permBuf));
	veilDrawTextEllipsizedPlain(c, t->monoFamily, 11.0, false, t->textSecondary, pr.x + 12.0, infoTop + 58.0, pr.w - 24.0, permBuf);

	veilCanvasPopClip(c);
	veilCanvasSetAlpha(c, 1.0);
}

static void renderAutocomplete(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay)
{
	double prog = veilClamp(app->autocompleteSlide.value, 0.0, 1.0);
	if (prog <= 0.01 || app->autocomplete.count <= 0 || lay->autocompleteRect.h <= 0.0)
	{
		return;
	}

	VeilRect r = lay->autocompleteRect;
	double animH = r.h * prog;
	veilCanvasSetAlpha(c, prog);
	veilCanvasFillStrokeRect(c, r.x, r.y, r.w, animH, t->radiusMedium, t->cardSurface, 1.0, t->border);
	veilCanvasPushClip(c, r.x + 1.0, r.y + 1.0, r.w - 2.0, animH - 2.0);

	int maxRows = app->autocomplete.count < 8 ? app->autocomplete.count : 8;
	for (int i = 0; i < maxRows; i++)
	{
		const FmAutocompleteItem *item = &app->autocomplete.items[i];
		double ry = r.y + 4.0 + (double)i * FM_AC_ROW_H;
		bool sel = (app->autocomplete.selectedIndex == i);
		bool hov = (app->hoveredAcRow == i);
		if (sel)
		{
			veilCanvasFillRect(c, r.x + 4.0, ry, r.w - 8.0, FM_AC_ROW_H - 2.0, t->radiusSmall, t->accent);
		}
		else if (hov)
		{
			veilCanvasFillRect(c, r.x + 4.0, ry, r.w - 8.0, FM_AC_ROW_H - 2.0, t->radiusSmall, t->hoverSurface);
		}
		VeilColor fg = sel ? t->accentText : t->textPrimary;
		FmFileKind kind = fmDetectFileKind(item->label, item->isDir, 0);
		fmDrawFileKindGlyph(c, t, kind, false, r.x + 12.0, ry + 7.0, 0.9, sel);
		veilDrawTextEllipsizedPlain(c, t->monoFamily, 11.5, sel, fg, r.x + 32.0, ry + 18.5, r.w - 44.0, item->label);
	}

	veilCanvasPopClip(c);
	veilCanvasSetAlpha(c, 1.0);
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
		formatSizeLocalized(fmModelSelectedBytes(&app->model), false, bytesBuf, sizeof(bytesBuf));
		snprintf(summary, sizeof(summary), corbanI18nGetCurrent("%d items selected (%s)"), selCount, bytesBuf);
	}

	VeilColor col = (app->statusMessage[0] != '\0' && app->statusIsError) ? t->danger : t->textSecondary;
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, false, col, 16.0, h - 13.0, w - 32.0, summary);
}

static void renderTooltip(VeilCanvas *c, const VeilTokens *t, const FmApp *app, double w, double h)
{
	const char *key = NULL;
	if (app->hoveredPlaceRemove >= 0) { key = "Remove from Places"; }
	else if (app->hoverControl == FM_HOVER_BACK) { key = "Back"; }
	else if (app->hoverControl == FM_HOVER_FWD) { key = "Forward"; }
	else if (app->hoverControl == FM_HOVER_UP) { key = "Up"; }
	else if (app->hoverControl == FM_HOVER_FAV) { key = "Toggle Favourite"; }
	else if (app->hoverControl == FM_HOVER_FILTER_BTN) { key = "Filter"; }
	else if (app->hoverControl == FM_HOVER_NAV) { key = "Places"; }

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
		renderEntriesListAndGrid(c, t, app, &lay);
		renderInspector(c, t, app, &lay);
		renderAutocomplete(c, t, app, &lay);
		veilCanvasSetOffset(c, 0.0, 0.0);
	}

	renderSidebar(c, t, app, &lay, w, h);
	renderFooter(c, t, app, &lay, w, h);
	renderTooltip(c, t, app, w, h);

	veilRenderTargetEnd(app->target, c);
}
