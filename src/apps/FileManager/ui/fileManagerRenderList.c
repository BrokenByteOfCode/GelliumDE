#include "fileManagerInternal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void fmRenderEntriesListAndGrid(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay)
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
		veilUiDrawEmptyListState(c, t, lay->listRect, emptyMsg);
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
			bool isCut = fmIsPathInClipboardCut(&app->model, e->fullPath);

			veilCanvasSetAlpha(c, isCut ? fade * 0.55 : fade);
			VeilColor bg = sel ? t->accent : (hov ? t->hoverSurface : t->controlSurface);
			veilCanvasFillRect(c, cx, cy, lay->gridCellW, FM_GRID_H, t->radiusSmall, bg);
			if (app->dropTargetRow == v)
			{
				veilCanvasFillStrokeRect(c, cx, cy, lay->gridCellW, FM_GRID_H, t->radiusSmall, veilColorAlpha(t->accent, 0.16), 2.0, t->accent);
			}
			else if (foc && !sel)
			{
				veilCanvasStrokeRect(c, cx, cy, lay->gridCellW, FM_GRID_H, t->radiusSmall, 1.4, t->accent);
			}

			double gx = cx + lay->gridCellW * 0.5 - 15.0;
			double gy = cy + 16.0;
			VeilUiFileKind kind = veilUiDetectFileKind(e->name, e->isDir, e->mode);
			veilUiDrawFileGlyph(c, t, kind, e->isSymlink, gx, gy, 2.0, sel);

			VeilColor fg = sel ? t->accentText : t->textPrimary;
			VeilColor subFg = sel ? t->accentText : t->textSecondary;
			veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, sel, fg, cx + 8.0, cy + 74.0, lay->gridCellW - 16.0, e->name);
			char sizeBuf[32];
			veilUiFormatFileSize(e->sizeBytes, e->isDir, sizeBuf, sizeof(sizeBuf));
			veilDrawTextEllipsizedPlain(c, t->monoFamily, 10.0, false, subFg, cx + 8.0, cy + 94.0, lay->gridCellW - 16.0, sizeBuf);
		}
		veilCanvasSetAlpha(c, fade);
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
			bool isCut = fmIsPathInClipboardCut(&app->model, e->fullPath);

			veilCanvasSetAlpha(c, isCut ? fade * 0.55 : fade);
			veilUiDrawFileRowFrame(c, t, (VeilRect){ lay->listRect.x + 4.0, ry, rowW - 4.0, FM_ROW_H - 4.0 }, sel, foc, hov);
			if (app->dropTargetRow == v)
			{
				veilCanvasFillStrokeRect(c, lay->listRect.x + 4.0, ry, rowW - 4.0, FM_ROW_H - 4.0, t->radiusSmall, veilColorAlpha(t->accent, 0.16), 2.0, t->accent);
			}

			VeilColor fg = sel ? t->accentText : t->textPrimary;
			VeilColor subFg = sel ? t->accentText : t->textSecondary;
			VeilUiFileKind kind = veilUiDetectFileKind(e->name, e->isDir, e->mode);
			veilUiDrawFileGlyph(c, t, kind, e->isSymlink, lay->listRect.x + 12.0, ry + 8.0, 1.0, sel);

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
				veilUiFormatFileSize(e->sizeBytes, e->isDir, sizeBuf, sizeof(sizeBuf));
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
		veilCanvasSetAlpha(c, fade);
	}

	veilCanvasSetAlpha(c, 1.0);
	veilCanvasPopClip(c);

	if (app->dropTargetListBg)
	{
		veilCanvasStrokeRect(c, lay->listRect.x + 1.0, lay->listRect.y + 1.0, lay->listRect.w - 2.0, lay->listRect.h - 2.0, t->radiusMedium, 2.0, t->accent);
	}

	if (hasScroll)
	{
		veilUiDrawScrollbar(c, t, lay->listRect.x + lay->listRect.w - 8.0, lay->listRect.y + 4.0, lay->listRect.h - 8.0, (int)lay->listRect.h, (int)ceil(totalH), app->scroll.position);
	}
}

void fmRenderInspector(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay)
{
	if (lay->previewRect.w <= 12.0)
	{
		return;
	}
	int selCount = fmModelSelectedCount(&app->model);
	const FmEntry *focused = fmModelFocusedEntry(&app->model);

	if (selCount == 1 && focused != NULL)
	{
		char sizeBuf[32];
		char dateBuf[32];
		char permBuf[16];
		veilUiFormatFileSize(focused->sizeBytes, focused->isDir, sizeBuf, sizeof(sizeBuf));
		fmFormatDate(focused->mtime, dateBuf, sizeof(dateBuf));
		fmFormatPermissions(focused->mode, focused->isDir, focused->isSymlink, permBuf, sizeof(permBuf));
		VeilUiFileKind kind = veilUiDetectFileKind(focused->name, focused->isDir, focused->mode);
		veilUiDrawPreviewPane(
			c,
			t,
			lay->previewRect,
			app->previewImg,
			focused->name,
			sizeBuf,
			dateBuf,
			permBuf,
			kind,
			focused->isSymlink,
			1.0
		);
	}
	else if (selCount > 1)
	{
		char titleBuf[64];
		char bytesBuf[32];
		snprintf(titleBuf, sizeof(titleBuf), corbanI18nGetCurrent("%d items"), selCount);
		veilUiFormatFileSize(fmModelSelectedBytes(&app->model), false, bytesBuf, sizeof(bytesBuf));
		veilUiDrawPreviewPane(
			c,
			t,
			lay->previewRect,
			NULL,
			corbanI18nGetCurrent("Multiple items"),
			titleBuf,
			bytesBuf,
			NULL,
			VEIL_FILE_KIND_DIR,
			false,
			1.0
		);
	}
	else
	{
		const char *slash = strrchr(app->model.currentDir, '/');
		const char *folderName = (slash != NULL && slash[1] != '\0') ? slash + 1 : app->model.currentDir;
		char countBuf[64];
		snprintf(countBuf, sizeof(countBuf), corbanI18nGetCurrent("%d items"), app->model.visibleCount);
		veilUiDrawPreviewPane(
			c,
			t,
			lay->previewRect,
			NULL,
			folderName,
			corbanI18nGetCurrent("Current Folder"),
			countBuf,
			app->model.currentDir,
			VEIL_FILE_KIND_DIR,
			false,
			1.0
		);
	}

	VeilUiInspectorAction actions[8];
	int actionCount = fmBuildInspectorActions(app, actions, 8);
	veilUiDrawInspectorActions(c, t, lay->previewRect, actions, actionCount, app->hoveredInspectorAction);
}

void fmRenderAutocomplete(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay)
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
		VeilUiFileKind kind = veilUiDetectFileKind(item->label, item->isDir, 0);
		veilUiDrawFileGlyph(c, t, kind, false, r.x + 12.0, ry + 7.0, 0.9, sel);
		veilDrawTextEllipsizedPlain(c, t->monoFamily, 11.5, sel, fg, r.x + 32.0, ry + 18.5, r.w - 44.0, item->label);
	}

	veilCanvasPopClip(c);
	veilCanvasSetAlpha(c, 1.0);
}
