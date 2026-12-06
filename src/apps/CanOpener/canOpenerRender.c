#include "canOpenerInternal.h"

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
	double w = (double)app->winW;
	double h = (double)app->winH;
	double pad = w < 540.0 ? 12.0 : 16.0;

	lay.mobile = (app->winW < 540);
	lay.footerH = (lay.mobile && app->model.mode == CAN_OPENER_MODE_SAVE && w < 460.0) ? 104.0 : CO_FOOTER_H;

	if (lay.mobile)
	{
		lay.sidebarW = w;
		lay.navBtn = (VeilRect){ 8.0, 6.0, 36.0, 36.0 };
		lay.hiddenRect = (VeilRect){ 12.0, h - lay.footerH - 42.0, w - 24.0, 32.0 };
		lay.upBtn = (VeilRect){ pad, 58.0, 32.0, 32.0 };
		lay.pathRect = (VeilRect){ pad + 40.0, 58.0, w - pad * 2.0 - 40.0, 32.0 };
		double listY = 98.0;
		double listH = h - listY - lay.footerH - 10.0;
		if (listH < 100.0)
		{
			listH = 100.0;
		}
		lay.listRect = (VeilRect){ pad, listY, w - pad * 2.0, listH };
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
	double listH = h - CO_HEADER_H - lay.footerH - 12.0;
	if (listH < 120.0)
	{
		listH = 120.0;
	}
	bool showPreview = (app->previewImg != NULL && w >= 680.0);
	double previewW = showPreview ? 206.0 : 0.0;
	double listW = w - lay.sidebarW - pad * 2.0 - (showPreview ? (previewW + 12.0) : 0.0);
	lay.listRect = (VeilRect){ lay.sidebarW + pad, CO_HEADER_H + 6.0, listW, listH };
	lay.previewRect = (VeilRect){ lay.listRect.x + listW + 12.0, lay.listRect.y, previewW, listH };
	lay.hiddenRect = (VeilRect){ 12.0, h - lay.footerH - 40.0, lay.sidebarW - 24.0, 32.0 };

	double footY = h - lay.footerH + 14.0;
	double acceptW = 128.0;
	double cancelW = 92.0;
	lay.acceptBtn = (VeilRect){ w - pad - acceptW, footY, acceptW, 34.0 };
	lay.cancelBtn = (VeilRect){ lay.acceptBtn.x - 10.0 - cancelW, footY, cancelW, 34.0 };
	double nameW = lay.cancelBtn.x - (lay.sidebarW + pad) - 14.0;
	if (nameW < 120.0)
	{
		nameW = 120.0;
	}
	lay.nameRect = (VeilRect){ lay.sidebarW + pad, footY, nameW, 34.0 };
	return lay;
}

static void drawFolderGlyph(VeilCanvas *c, double x, double y, VeilColor col)
{
	veilCanvasFillRect(c, x, y + 1.0, 7.0, 3.0, 1.5, col);
	veilCanvasFillRect(c, x, y + 3.0, 15.0, 10.0, 2.5, col);
}

static void drawFileGlyph(VeilCanvas *c, double x, double y, VeilColor borderCol, VeilColor fillCol)
{
	veilCanvasFillStrokeRect(c, x + 2.0, y + 1.0, 11.0, 13.0, 2.0, fillCol, 1.2, borderCol);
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

	if (!lay.mobile || slide > 0.001)
	{
		if (lay.mobile)
		{
			veilCanvasSetOffset(c, -(1.0 - slide) * w, 0.0);
		}
		veilCanvasFillRect(c, 0.0, 0.0, lay.sidebarW, h - lay.footerH, 0.0, t->cardSurface);
		if (!lay.mobile)
		{
			veilCanvasFillRect(c, lay.sidebarW, 0.0, 1.0, h - lay.footerH, 0.0, t->border);
			veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, 16.0, 32.0, "Places");
		}
		else
		{
			veilCanvasFillRect(c, 0.0, 48.0, w, 1.0, 0.0, t->border);
			if (app->hoveredNavBtn)
			{
				veilCanvasFillRect(c, lay.navBtn.x, lay.navBtn.y, lay.navBtn.w, lay.navBtn.h, t->radiusSmall, t->hoverSurface);
			}
			veilDrawIcon(c, VEIL_ICON_ARROW_LEFT, lay.navBtn.x + lay.navBtn.w * 0.5, lay.navBtn.y + lay.navBtn.h * 0.5, 16.0, t->textPrimary);
			veilDrawText(c, t->fontFamily, 15.0, true, t->textPrimary, 52.0, 29.0, "Places");
		}

		double placesTop = lay.mobile ? 60.0 : 46.0;
		for (int i = 0; i < app->model.placeCount; i++)
		{
			double py = placesTop + (double)i * 36.0;
			bool active = strcmp(app->model.currentDir, app->model.places[i].path) == 0;
			bool hov = (app->hoveredPlace == i);
			VeilColor bg = active ? t->accent : (hov ? t->hoverSurface : (VeilColor){ 0.0, 0.0, 0.0, 0.0 });
			if (active || hov)
			{
				veilCanvasFillRect(c, 10.0, py, lay.sidebarW - 20.0, 30.0, t->radiusSmall, bg);
			}
			VeilColor fg = active ? t->accentText : t->textPrimary;
			drawFolderGlyph(c, 18.0, py + 8.0, active ? t->accentText : t->accent);
			veilDrawTextEllipsized(c, t->fontFamily, 12.5, active, fg, 40.0, py + 19.5, lay.sidebarW - 54.0, app->model.places[i].label);
		}

		veilCanvasFillStrokeRect(
			c,
			lay.hiddenRect.x,
			lay.hiddenRect.y,
			lay.hiddenRect.w,
			lay.hiddenRect.h,
			t->radiusSmall,
			app->hoveredHidden ? t->hoverSurface : t->controlSurface,
			1.0,
			t->border
		);
		veilDrawText(c, t->fontFamily, 11.5, app->model.showHidden, t->textPrimary, lay.hiddenRect.x + 10.0, lay.hiddenRect.y + 20.0, "Show Hidden");
		veilDrawToggleSwitch(c, t, lay.hiddenRect.x + lay.hiddenRect.w - 38.0, lay.hiddenRect.y + 7.0, 30.0, 18.0, app->model.showHidden);

		if (lay.mobile)
		{
			veilCanvasSetOffset(c, 0.0, 0.0);
			if (slide >= 0.999)
			{
				goto render_footer;
			}
		}
	}

	if (lay.mobile)
	{
		veilCanvasSetOffset(c, slide * w, 0.0);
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
		veilDrawText(c, t->fontFamily, 12.5, false, t->textSecondary, lay.listRect.x + 16.0, lay.listRect.y + 34.0, "This folder is empty.");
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

			if (sel)
			{
				veilCanvasFillRect(c, lay.listRect.x + 4.0, ry, rowW - 4.0, CO_ROW_H - 4.0, t->radiusSmall, t->accent);
			}
			else if (hov)
			{
				veilCanvasFillRect(c, lay.listRect.x + 4.0, ry, rowW - 4.0, CO_ROW_H - 4.0, t->radiusSmall, t->hoverSurface);
			}
			if (foc && !sel)
			{
				veilCanvasStrokeRect(c, lay.listRect.x + 4.0, ry, rowW - 4.0, CO_ROW_H - 4.0, t->radiusSmall, 1.2, t->accent);
			}

			VeilColor fg = sel ? t->accentText : t->textPrimary;
			VeilColor subFg = sel ? t->accentText : t->textSecondary;
			if (e->isDir)
			{
				drawFolderGlyph(c, lay.listRect.x + 12.0, ry + 8.0, sel ? t->accentText : t->accent);
			}
			else
			{
				drawFileGlyph(c, lay.listRect.x + 12.0, ry + 8.0, subFg, sel ? t->accentText : t->controlSurface);
			}

			char sizeBuf[32];
			formatSizeLocalized(e->sizeBytes, e->isDir, sizeBuf, sizeof(sizeBuf));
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
		VeilRect pr = lay.previewRect;
		veilCanvasFillStrokeRect(c, pr.x, pr.y, pr.w, pr.h, t->radiusMedium, t->cardSurface, 1.0, t->border);
		veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, pr.x + 12.0, pr.y + 24.0, "Preview");

		double boxW = pr.w - 24.0;
		double boxH = pr.h - 86.0;
		if (boxH > 40.0)
		{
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
		}

		const char *baseName = strrchr(app->previewPath, '/');
		baseName = baseName != NULL ? baseName + 1 : app->previewPath;
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, true, t->textPrimary, pr.x + 12.0, pr.y + pr.h - 32.0, pr.w - 24.0, baseName);
		char dimBuf[48];
		snprintf(dimBuf, sizeof(dimBuf), "%d × %d", app->previewImg->width, app->previewImg->height);
		veilDrawText(c, t->monoFamily, 10.5, false, t->textSecondary, pr.x + 12.0, pr.y + pr.h - 14.0, dimBuf);
	}

render_footer:
	veilCanvasSetOffset(c, 0.0, 0.0);
	veilCanvasFillRect(c, 0.0, h - lay.footerH, w, lay.footerH, 0.0, t->cardSurface);
	veilCanvasFillRect(c, 0.0, h - lay.footerH, w, 1.0, 0.0, t->border);

	if (app->model.mode == CAN_OPENER_MODE_SAVE)
	{
		veilInputRender(c, t, &app->nameInput, lay.nameRect);
		if (app->statusMessage[0] != '\0')
		{
			veilDrawTextEllipsized(c, t->fontFamily, 11.0, true, t->danger, lay.nameRect.x, lay.nameRect.y + 46.0, lay.nameRect.w, app->statusMessage);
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
		VeilColor sumCol = app->statusMessage[0] != '\0' ? t->danger : t->textSecondary;
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, false, sumCol, 16.0, h - lay.footerH + 36.0, lay.cancelBtn.x - 28.0, summary);
	}

	bool canAcc = canOpenerCanAccept(app);
	veilUiDrawButton(c, t, lay.cancelBtn, "Cancel", VEIL_BTN_SUBTLE, false, VEIL_ICON_LOGO, app->hoveredBtn == 0, false);
	veilUiDrawButton(c, t, lay.acceptBtn, app->model.acceptLabel, VEIL_BTN_PRIMARY, false, VEIL_ICON_LOGO, app->hoveredBtn == 1 && canAcc, !canAcc);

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

	veilRenderTargetEnd(app->target, c);
}
