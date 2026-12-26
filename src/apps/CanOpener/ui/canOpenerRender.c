#include "canOpenerInternal.h"
#include "state/veilState.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static bool hasImageExtension(const char *name)
{
	if (name == NULL)
	{
		return false;
	}
	const char *dot = strrchr(name, '.');
	if (dot == NULL)
	{
		return false;
	}
	return strcasecmp(dot, ".png") == 0 || strcasecmp(dot, ".jpg") == 0 || strcasecmp(dot, ".jpeg") == 0;
}

void canOpenerUpdatePreview(CanOpenerApp *app)
{
	if (app == NULL)
	{
		return;
	}
	const char *targetPath = "";
	int idx = app->model.focusedIndex;
	if (idx >= 0 && idx < app->model.entryCount && !app->model.entries[idx].isDir && hasImageExtension(app->model.entries[idx].name))
	{
		targetPath = app->model.entries[idx].fullPath;
	}
	if (strcmp(app->previewPath, targetPath) == 0)
	{
		return;
	}
	if (app->previewImg != NULL)
	{
		veilImageDestroy(app->previewImg);
		app->previewImg = NULL;
	}
	snprintf(app->previewPath, sizeof(app->previewPath), "%s", targetPath);
	if (targetPath[0] != '\0')
	{
		app->previewImg = veilImageLoadFile(targetPath);
	}
}

CanOpenerLayout canOpenerComputeLayout(const CanOpenerApp *app)
{
	CanOpenerLayout lay;
	memset(&lay, 0, sizeof(lay));
	double w = (double)app->winW;
	double h = (double)app->winH;
	double pad = w < 540.0 ? 12.0 : 16.0;

	lay.mobile = (app->winW < 540);
	lay.footerH = (lay.mobile && app->model.mode == CAN_OPENER_MODE_SAVE && w < 460.0) ? 104.0 : CO_FOOTER_H;
	double newFolderProg = veilClamp(app->newFolderSlide.value, 0.0, 1.0);
	double newFolderSpace = newFolderProg * 40.0;

	if (lay.mobile)
	{
		lay.sidebarW = w;
		lay.navBtn = (VeilRect){ 8.0, 6.0, 36.0, 36.0 };
		lay.hiddenRect = (VeilRect){ 12.0, h - lay.footerH - 42.0, w - 24.0, 32.0 };
		lay.upBtn = (VeilRect){ pad, 58.0, 32.0, 32.0 };
		lay.pathRect = (VeilRect){ pad + 40.0, 58.0, w - pad * 2.0 - 40.0, 32.0 };

		double barY = 98.0;
		double barW = w - pad * 2.0;
		if (newFolderSpace > 1.0)
		{
			lay.newFolderBarRect = (VeilRect){ pad, barY, barW, 32.0 };
			double cancelW = 76.0;
			double okW = 76.0;
			lay.newFolderCancelBtn = (VeilRect){ pad + barW - cancelW, barY, cancelW, 32.0 };
			lay.newFolderOkBtn = (VeilRect){ lay.newFolderCancelBtn.x - 6.0 - okW, barY, okW, 32.0 };
			double inW = lay.newFolderOkBtn.x - pad - 6.0;
			lay.newFolderInputRect = (VeilRect){ pad, barY, inW > 60.0 ? inW : 60.0, 32.0 };
		}

		double listY = 98.0 + newFolderSpace;
		double listH = h - listY - lay.footerH - 10.0;
		if (listH < 100.0)
		{
			listH = 100.0;
		}
		lay.listRect = (VeilRect){ pad, listY, barW, listH };
		lay.previewRect = (VeilRect){ 0.0, 0.0, 0.0, 0.0 };

		if (app->model.mode == CAN_OPENER_MODE_SAVE && w < 460.0)
		{
			lay.nameRect = (VeilRect){ pad, h - lay.footerH + 10.0, w - pad * 2.0, 34.0 };
			double footY = h - 48.0;
			double btnW = (w - pad * 2.0 - 10.0) * 0.5;
			lay.cancelBtn = (VeilRect){ pad, footY, btnW, 34.0 };
			lay.acceptBtn = (VeilRect){ pad + btnW + 10.0, footY, btnW, 34.0 };
		}
		else
		{
			double footY = h - lay.footerH + 14.0;
			double acceptW = w < 440.0 ? 104.0 : 128.0;
			double cancelW = w < 440.0 ? 80.0 : 92.0;
			lay.acceptBtn = (VeilRect){ w - pad - acceptW, footY, acceptW, 34.0 };
			lay.cancelBtn = (VeilRect){ lay.acceptBtn.x - 10.0 - cancelW, footY, cancelW, 34.0 };
			double nameW = lay.cancelBtn.x - pad - 12.0;
			lay.nameRect = (VeilRect){ pad, footY, nameW > 90.0 ? nameW : 90.0, 34.0 };
		}
		return lay;
	}

	lay.sidebarW = (app->winW < 760) ? 152.0 : 184.0;
	lay.navBtn = (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };
	lay.upBtn = (VeilRect){ lay.sidebarW + pad, 46.0, 32.0, 32.0 };
	lay.pathRect = (VeilRect){ lay.sidebarW + pad + 40.0, 46.0, w - lay.sidebarW - pad * 2.0 - 40.0, 32.0 };

	double contentX = lay.sidebarW + pad;
	double contentW = w - lay.sidebarW - pad * 2.0;
	if (newFolderSpace > 1.0)
	{
		double barY = CO_HEADER_H + 4.0;
		lay.newFolderBarRect = (VeilRect){ contentX, barY, contentW, 32.0 };
		double cancelW = 84.0;
		double okW = 84.0;
		lay.newFolderCancelBtn = (VeilRect){ contentX + contentW - cancelW, barY, cancelW, 32.0 };
		lay.newFolderOkBtn = (VeilRect){ lay.newFolderCancelBtn.x - 8.0 - okW, barY, okW, 32.0 };
		double inW = lay.newFolderOkBtn.x - contentX - 8.0;
		lay.newFolderInputRect = (VeilRect){ contentX, barY, inW > 80.0 ? inW : 80.0, 32.0 };
	}

	double listY = CO_HEADER_H + 6.0 + newFolderSpace;
	double listH = h - listY - lay.footerH - 6.0;
	if (listH < 120.0)
	{
		listH = 120.0;
	}
	bool showPreview = (app->previewImg != NULL && w >= 680.0);
	double previewW = showPreview ? 206.0 : 0.0;
	double listW = contentW - (showPreview ? (previewW + 12.0) : 0.0);
	lay.listRect = (VeilRect){ contentX, listY, listW, listH };
	lay.previewRect = (VeilRect){ lay.listRect.x + listW + 12.0, listY, previewW, listH };
	lay.hiddenRect = (VeilRect){ 12.0, h - lay.footerH - 40.0, lay.sidebarW - 24.0, 32.0 };

	double footY = h - lay.footerH + 14.0;
	double acceptW = 128.0;
	double cancelW = 92.0;
	lay.acceptBtn = (VeilRect){ w - pad - acceptW, footY, acceptW, 34.0 };
	lay.cancelBtn = (VeilRect){ lay.acceptBtn.x - 10.0 - cancelW, footY, cancelW, 34.0 };
	double rightEdge = lay.cancelBtn.x;
	if (app->model.filterCount > 0 && app->model.mode != CAN_OPENER_MODE_DIR)
	{
		double fw = app->model.mode == CAN_OPENER_MODE_SAVE ? 148.0 : 176.0;
		double maxFw = lay.cancelBtn.x - contentX - 130.0;
		if (maxFw > 72.0)
		{
			if (fw > maxFw)
			{
				fw = maxFw;
			}
			lay.filterBtn = (VeilRect){ lay.cancelBtn.x - 10.0 - fw, footY, fw, 34.0 };
			rightEdge = lay.filterBtn.x;
		}
	}
	double nameW = rightEdge - contentX - 14.0;
	if (nameW < 120.0)
	{
		nameW = 120.0;
	}
	lay.nameRect = (VeilRect){ contentX, footY, nameW, 34.0 };
	return lay;
}

bool canOpenerCanAccept(const CanOpenerApp *app)
{
	if (app->model.mode == CAN_OPENER_MODE_SAVE)
	{
		return canOpenerValidateSaveName(app->nameInput.text);
	}
	if (app->model.mode == CAN_OPENER_MODE_DIR)
	{
		return true;
	}
	return canOpenerModelSelectedCount(&app->model) > 0;
}

void canOpenerEnsureVisible(CanOpenerApp *app, int index, bool reducedMotion)
{
	if (index < 0 || index >= app->model.entryCount)
	{
		return;
	}
	CanOpenerLayout lay = canOpenerComputeLayout(app);
	double totalH = (double)app->model.entryCount * CO_ROW_H;
	double maxScroll = totalH - lay.listRect.h;
	veilScrollSetBounds(&app->scroll, maxScroll > 0.0 ? maxScroll : 0.0);

	double rowTop = (double)index * CO_ROW_H;
	double rowBot = rowTop + CO_ROW_H;
	if (rowTop < app->scroll.target)
	{
		app->scroll.target = rowTop;
	}
	else if (rowBot > app->scroll.target + lay.listRect.h)
	{
		app->scroll.target = rowBot - lay.listRect.h;
	}
	if (reducedMotion)
	{
		veilScrollUpdate(&app->scroll, 0.0, true);
	}
}

static void renderSidebar(VeilCanvas *c, const VeilTokens *t, const CanOpenerApp *app, const CanOpenerLayout *lay, double w, double h)
{
	VeilUiPlacesRailView view;
	view.mobile = lay->mobile;
	view.topY = 0.0;
	view.sidebarW = lay->sidebarW;
	view.footerH = lay->footerH;
	view.slide = app->mobilePlacesSlide.value;
	view.navBtn = lay->navBtn;
	view.hiddenRect = lay->hiddenRect;
	view.navHovered = app->hoveredNavBtn;
	view.hiddenHovered = app->hoveredHidden;
	view.showHidden = app->model.showHidden;
	view.hiddenSwitchVal = app->hiddenSwitchAnim.value;
	view.hiddenSwitchVel = app->hiddenSwitchAnim.velocity;
	view.places = &app->model.placesList;
	view.currentDir = app->model.currentDir;
	view.hoveredPlace = app->hoveredPlace;
	view.hoveredRemove = -1;
	view.allowRemove = false;
	veilUiDrawPlacesRail(c, t, &view, w, h);
}

static void renderFooter(VeilCanvas *c, const VeilTokens *t, const CanOpenerApp *app, const CanOpenerLayout *lay, double w, double h)
{
	veilCanvasFillRect(c, 0.0, h - lay->footerH, w, lay->footerH, 0.0, t->cardSurface);
	veilCanvasFillRect(c, 0.0, h - lay->footerH, w, 1.0, 0.0, t->border);

	if (app->model.mode == CAN_OPENER_MODE_SAVE)
	{
		veilInputRender(c, t, &app->nameInput, lay->nameRect);
		if (app->statusMessage[0] != '\0')
		{
			VeilColor stCol = app->statusIsError ? t->danger : t->textSecondary;
			veilDrawTextEllipsized(c, t->fontFamily, 11.0, app->statusIsError, stCol, lay->nameRect.x, lay->nameRect.y + 46.0, lay->nameRect.w, app->statusMessage);
		}
	}
	else
	{
		char summary[512];
		int selCount = canOpenerModelSelectedCount(&app->model);
		if (app->statusMessage[0] != '\0')
		{
			snprintf(summary, sizeof(summary), "%s", app->statusMessage);
		}
		else if (app->model.mode == CAN_OPENER_MODE_DIR && selCount == 0)
		{
			snprintf(summary, sizeof(summary), corbanI18nGetCurrent("Current folder: %s"), app->model.currentDir);
		}
		else if (selCount == 0)
		{
			const char *hint = app->model.multiple
				? corbanI18nGetCurrent("Select a file (Ctrl/Shift for multiple), or double-click to open")
				: corbanI18nGetCurrent("Select a file, or double-click to open");
			snprintf(summary, sizeof(summary), "%s", hint);
		}
		else if (selCount == 1)
		{
			const char *selName = "";
			for (int i = 0; i < app->model.entryCount; i++)
			{
				if (app->model.entries[i].selected)
				{
					selName = app->model.entries[i].name;
					break;
				}
			}
			snprintf(summary, sizeof(summary), corbanI18nGetCurrent("Selected: %s"), selName);
		}
		else
		{
			snprintf(summary, sizeof(summary), corbanI18nGetCurrent("%d items selected"), selCount);
		}
		VeilColor sumCol = (app->statusMessage[0] != '\0' && app->statusIsError) ? t->danger : t->textSecondary;
		double summaryRight = (lay->filterBtn.w > 24.0) ? lay->filterBtn.x : lay->cancelBtn.x;
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, false, sumCol, 16.0, h - lay->footerH + 36.0, summaryRight - 28.0, summary);
	}

	if (lay->filterBtn.w > 24.0 && app->model.filterCount > 0)
	{
		int fIdx = app->model.activeFilter;
		if (fIdx < 0 || fIdx >= app->model.filterCount)
		{
			fIdx = 0;
		}
		bool canSwitch = app->model.filterCount > 1;
		veilUiDrawButton(
			c,
			t,
			lay->filterBtn,
			app->model.filters[fIdx].label,
			VEIL_BTN_SUBTLE,
			canSwitch,
			VEIL_ICON_CHEVRON_DOWN,
			app->hoveredFilter && canSwitch,
			false
		);
	}

	bool canAcc = canOpenerCanAccept(app);
	veilUiDrawButton(c, t, lay->cancelBtn, "Cancel", VEIL_BTN_SUBTLE, false, VEIL_ICON_LOGO, app->hoveredBtn == 0, false);
	veilUiDrawButton(c, t, lay->acceptBtn, app->model.acceptLabel, VEIL_BTN_PRIMARY, false, VEIL_ICON_LOGO, app->hoveredBtn == 1 && canAcc, !canAcc);
}

void canOpenerRender(VeilState *state, CanOpenerApp *app)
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
	CanOpenerLayout lay = canOpenerComputeLayout(app);
	double w = (double)app->winW;
	double h = (double)app->winH;

	veilCanvasClear(c, t->panelSurface);

	double slide = lay.mobile ? veilClamp(app->mobilePlacesSlide.value, 0.0, 1.0) : 1.0;
	if (!lay.mobile || slide < 0.999)
	{
		if (lay.mobile && slide > 0.001)
		{
			veilCanvasSetOffset(c, slide * w, 0.0);
		}
		if (lay.mobile)
		{
			veilCanvasFillRect(c, 0.0, 0.0, w, 48.0, 0.0, t->cardSurface);
			veilCanvasFillRect(c, 0.0, 48.0, w, 1.0, 0.0, t->border);
			if (app->hoveredNavBtn)
			{
				veilCanvasFillRect(c, lay.navBtn.x, lay.navBtn.y, lay.navBtn.w, lay.navBtn.h, t->radiusSmall, t->hoverSurface);
			}
			veilDrawIcon(c, VEIL_ICON_MENU, lay.navBtn.x + lay.navBtn.w * 0.5, lay.navBtn.y + lay.navBtn.h * 0.5, 16.0, t->textPrimary);
			veilDrawTextEllipsizedPlain(c, t->fontFamily, 15.0, true, t->textPrimary, 52.0, 29.0, w - 68.0, corbanI18nGetCurrent(app->model.title));
		}
		else
		{
			veilDrawTextEllipsizedPlain(c, t->fontFamily, 16.5, true, t->textPrimary, lay.sidebarW + 16.0, 32.0, w - lay.sidebarW - 32.0, corbanI18nGetCurrent(app->model.title));
		}

		bool canUp = strcmp(app->model.currentDir, "/") != 0;
		veilUiDrawIconButton(c, t, lay.upBtn, VEIL_ICON_CHEVRON_UP, 11.0, app->hoveredUp && canUp, canUp, false);
		veilInputRender(c, t, &app->pathInput, lay.pathRect);

		if (lay.newFolderBarRect.h > 1.0)
		{
			double nfAlpha = veilClamp(app->newFolderSlide.value, 0.0, 1.0);
			veilCanvasSetAlpha(c, nfAlpha);
			veilInputRender(c, t, &app->newFolderInput, lay.newFolderInputRect);
			veilUiDrawButton(c, t, lay.newFolderOkBtn, "Create", VEIL_BTN_PRIMARY, false, VEIL_ICON_CHECK, app->hoveredNewFolderBtn == 0, false);
			veilUiDrawButton(c, t, lay.newFolderCancelBtn, "Cancel", VEIL_BTN_SUBTLE, false, VEIL_ICON_CLOSE, app->hoveredNewFolderBtn == 1, false);
			veilCanvasSetAlpha(c, 1.0);
		}

		veilCanvasFillStrokeRect(c, lay.listRect.x, lay.listRect.y, lay.listRect.w, lay.listRect.h, t->radiusMedium, t->cardSurface, 1.0, t->border);

		double totalH = (double)app->model.entryCount * CO_ROW_H;
		bool hasScroll = totalH > lay.listRect.h;
		double rowW = hasScroll ? (lay.listRect.w - 14.0) : (lay.listRect.w - 4.0);
		int firstIdx = (int)floor(app->scroll.position / CO_ROW_H);
		if (firstIdx < 0)
		{
			firstIdx = 0;
		}
		int lastIdx = (int)ceil((app->scroll.position + lay.listRect.h) / CO_ROW_H);
		if (lastIdx > app->model.entryCount)
		{
			lastIdx = app->model.entryCount;
		}

		veilCanvasPushClip(c, lay.listRect.x + 1.0, lay.listRect.y + 1.0, lay.listRect.w - 2.0, lay.listRect.h - 2.0);
		if (app->model.entryCount == 0)
		{
			const char *emptyMsg = app->model.filterCount > 0 ? "No matching files in this folder." : "This folder is empty.";
			veilUiDrawEmptyListState(c, t, lay.listRect, emptyMsg);
		}
		else
		{
			for (int i = firstIdx; i < lastIdx; i++)
			{
				const CanOpenerEntry *e = &app->model.entries[i];
				double ry = lay.listRect.y + 2.0 + (double)i * CO_ROW_H - app->scroll.position;
				bool sel = e->selected;
				bool foc = (app->focus == CO_FOCUS_LIST && app->model.focusedIndex == i);
				bool hov = (app->hoveredRow == i);

				veilUiDrawFileRowFrame(c, t, (VeilRect){ lay.listRect.x + 4.0, ry, rowW - 4.0, CO_ROW_H - 4.0 }, sel, foc, hov);

				VeilColor fg = sel ? t->accentText : t->textPrimary;
				VeilColor subFg = sel ? t->accentText : t->textSecondary;
				VeilUiFileKind kind = veilUiDetectFileKind(e->name, e->isDir, e->mode);
				veilUiDrawFileGlyph(c, t, kind, e->isSymlink, lay.listRect.x + 12.0, ry + 8.0, 1.0, sel);

				char sizeBuf[32];
				veilUiFormatFileSize(e->sizeBytes, e->isDir, sizeBuf, sizeof(sizeBuf));
				double sizeW = veilDrawMeasureText(c, t->monoFamily, 11.0, false, sizeBuf);
				veilDrawText(c, t->monoFamily, 11.0, false, subFg, lay.listRect.x + rowW - sizeW - 10.0, ry + 19.5, sizeBuf);
				veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.5, sel, fg, lay.listRect.x + 34.0, ry + 20.0, rowW - sizeW - 54.0, e->name);
			}
		}
		veilCanvasPopClip(c);

		if (hasScroll)
		{
			veilUiDrawScrollbar(c, t, lay.listRect.x + lay.listRect.w - 8.0, lay.listRect.y + 4.0, lay.listRect.h - 8.0, (int)lay.listRect.h, (int)ceil(totalH), app->scroll.position);
		}

		if (lay.previewRect.w > 0.0 && app->previewImg != NULL)
		{
			const char *baseName = strrchr(app->previewPath, '/');
			baseName = baseName != NULL ? baseName + 1 : app->previewPath;
			char dimBuf[48];
			snprintf(dimBuf, sizeof(dimBuf), "%d × %d", app->previewImg->width, app->previewImg->height);
			char sizeBuf[32] = "";
			int fIdx = app->model.focusedIndex;
			if (fIdx >= 0 && fIdx < app->model.entryCount)
			{
				veilUiFormatFileSize(app->model.entries[fIdx].sizeBytes, app->model.entries[fIdx].isDir, sizeBuf, sizeof(sizeBuf));
			}
			veilUiDrawPreviewPane(c, t, lay.previewRect, app->previewImg, baseName, dimBuf, sizeBuf, NULL, VEIL_FILE_KIND_IMAGE, false, 1.0);
		}
		veilCanvasSetOffset(c, 0.0, 0.0);
	}

	renderSidebar(c, t, app, &lay, w, h);
	renderFooter(c, t, app, &lay, w, h);

	if (app->backGestureActive && app->backGestureProgress > 0.02)
	{
		double p = veilClamp(app->backGestureProgress, 0.0, 1.0);
		bool ready = p >= 0.75;
		double pillW = 14.0 + p * 26.0;
		double pillH = 44.0;
		double py = veilClamp(app->backGestureStartY - pillH * 0.5, 56.0, h - lay.footerH - pillH - 8.0);
		double px = app->backGestureEdge < 0 ? (-10.0 + p * 12.0) : (w - pillW + 10.0 - p * 12.0);
		VeilColor bg = ready ? t->accent : t->cardSurface;
		VeilColor fg = ready ? t->accentText : t->textPrimary;
		VeilColor border = ready ? t->accent : t->border;
		veilCanvasFillStrokeRect(c, px, py, pillW, pillH, pillH * 0.5, bg, 1.2, border);
		veilDrawIcon(c, VEIL_ICON_ARROW_LEFT, px + pillW * 0.5, py + pillH * 0.5, 14.0, fg);
	}

	veilUiMenuRender(c, t, &app->contextMenu);

	veilRenderTargetEnd(app->target, c);
}
