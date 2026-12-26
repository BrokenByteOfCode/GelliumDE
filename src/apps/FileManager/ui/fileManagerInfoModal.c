#include "fileManagerInternal.h"
#include "state/veilState.h"
#include "ui/x11/veilUiInputX11.h"

#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const uint32_t gPermMatrixBits[9] =
{
	0400u, 0200u, 0100u,
	0040u, 0020u, 0010u,
	0004u, 0002u, 0001u
};

typedef struct
{
	VeilRect card;
	VeilRect closeIconBtn;
	VeilRect applyBtn;
	VeilRect copyPathBtn;
	VeilRect closeBtn;
	bool showPerms;
	double permSectionY;
	VeilRect permCells[9];
	VeilRect execToggleRect;
	double feedbackY;
} InfoModalLayout;

static InfoModalLayout computeInfoModalLayout(const FmApp *app, double w, double h)
{
	InfoModalLayout lay;
	memset(&lay, 0, sizeof(lay));
	const FmItemInfo *info = &app->infoModal.info;
	lay.showPerms = (!info->isMulti && !info->isSymlink);

	double mw = veilClamp(w - 40.0, 340.0, 460.0);
	double mh = lay.showPerms ? veilClamp(h - 32.0, 396.0, 466.0) : veilClamp(h - 40.0, 290.0, 380.0);
	lay.card = (VeilRect){ (w - mw) * 0.5, (h - mh) * 0.5, mw, mh };
	lay.closeIconBtn = (VeilRect){ lay.card.x + mw - 38.0, lay.card.y + 12.0, 26.0, 26.0 };

	double btnH = 30.0;
	double by = lay.card.y + mh - 42.0;
	double closeW = 96.0;
	double copyW = 112.0;
	double applyW = 96.0;
	lay.closeBtn = (VeilRect){ lay.card.x + mw - 16.0 - closeW, by, closeW, btnH };
	lay.copyPathBtn = (VeilRect){ lay.closeBtn.x - 10.0 - copyW, by, copyW, btnH };
	if (lay.showPerms)
	{
		lay.applyBtn = (VeilRect){ lay.copyPathBtn.x - 10.0 - applyW, by, applyW, btnH };
		double divY = lay.card.y + 50.0;
		double ry = divY + 24.0 + 3.0 * 26.0;
		if (info->isDir)
		{
			ry += 26.0;
		}
		lay.permSectionY = ry + 18.0;
		double matrixX = lay.card.x + 18.0 + 96.0;
		double matrixW = mw - 36.0 - 96.0;
		double colW = matrixW / 3.0;
		double cellW = colW - 8.0;
		double cellH = 22.0;
		double rowY = lay.permSectionY + 34.0;
		for (int r = 0; r < 3; r++)
		{
			for (int col = 0; col < 3; col++)
			{
				lay.permCells[r * 3 + col] = (VeilRect){
					matrixX + (double)col * colW + 4.0,
					rowY + (double)r * 28.0,
					cellW,
					cellH
				};
			}
		}
		if (!info->isDir)
		{
			lay.execToggleRect = (VeilRect){ lay.card.x + 18.0, rowY + 3.0 * 28.0 + 4.0, mw - 36.0, 26.0 };
			lay.feedbackY = lay.execToggleRect.y + 34.0;
		}
		else
		{
			lay.feedbackY = rowY + 3.0 * 28.0 + 12.0;
		}
	}
	return lay;
}

static bool pointInRect(VeilRect r, double mx, double my)
{
	return mx >= r.x && mx <= r.x + r.w && my >= r.y && my <= r.y + r.h;
}

static bool applyDraftPermissions(FmApp *app)
{
	if (app == NULL || !app->infoModal.info.canEditPerms || !app->infoModal.permDirty)
	{
		return false;
	}
	char errBuf[128];
	if (fmInfoApplyPermissions(app->infoModal.info.fullPath, app->infoModal.draftPermBits, errBuf, sizeof(errBuf)))
	{
		app->infoModal.info.mode = (app->infoModal.info.mode & ~07777u) | (app->infoModal.draftPermBits & 07777u);
		fmInfoRefreshPermText(&app->infoModal.info);
		app->infoModal.permDirty = false;
		app->infoModal.permFeedbackError = false;
		snprintf(app->infoModal.permFeedback, sizeof(app->infoModal.permFeedback), "%s", corbanI18nGetCurrent("Permissions updated."));
		fmModelRefresh(&app->model);
		fmRequestRedraw(app);
		return true;
	}
	app->infoModal.permFeedbackError = true;
	snprintf(app->infoModal.permFeedback, sizeof(app->infoModal.permFeedback), "%s", errBuf[0] != '\0' ? errBuf : "Failed.");
	fmRequestRedraw(app);
	return false;
}

static void openInfoWithPaths(VeilState *state, FmApp *app, const char *const *paths, int count)
{
	if (app == NULL || paths == NULL || count <= 0)
	{
		return;
	}
	veilUiMenuClose(&app->contextMenu, state->config.reducedMotion);
	app->infoModal.open = true;
	app->infoModal.hoveredBtn = 0;
	app->infoModal.hoveredPermCell = -1;
	app->infoModal.permDirty = false;
	app->infoModal.permFeedback[0] = '\0';
	app->infoModal.permFeedbackError = false;
	fmInfoSessionStart(&app->infoModal.session, paths, count);
	fmInfoSessionPoll(&app->infoModal.session, &app->infoModal.info);
	app->infoModal.draftPermBits = app->infoModal.info.mode & 07777u;
	app->infoModal.scanning = app->infoModal.info.scanPending;
	fmRequestRedraw(app);
}

void fmInfoModalOpenForPath(VeilState *state, FmApp *app, const char *path)
{
	if (path == NULL || path[0] == '\0')
	{
		return;
	}
	const char *arr[1] = { path };
	openInfoWithPaths(state, app, arr, 1);
}

void fmInfoModalOpenForSelection(VeilState *state, FmApp *app)
{
	int selCount = fmModelSelectedCount(&app->model);
	if (selCount <= 0)
	{
		fmInfoModalOpenForPath(state, app, app->model.currentDir);
		return;
	}

	const char **paths = calloc((size_t)selCount, sizeof(char *));
	if (paths == NULL)
	{
		return;
	}
	int n = 0;
	for (int v = 0; v < app->model.visibleCount && n < selCount; v++)
	{
		const FmEntry *e = &app->model.entries[app->model.visibleIndices[v]];
		if (e->selected)
		{
			paths[n++] = e->fullPath;
		}
	}
	if (n > 0)
	{
		openInfoWithPaths(state, app, paths, n);
	}
	free(paths);
}

void fmInfoModalClose(FmApp *app)
{
	if (app == NULL || !app->infoModal.open)
	{
		return;
	}
	fmInfoSessionStop(&app->infoModal.session);
	app->infoModal.open = false;
	app->infoModal.scanning = false;
	app->infoModal.hoveredBtn = 0;
	app->infoModal.hoveredPermCell = -1;
	app->infoModal.permDirty = false;
	app->infoModal.permFeedback[0] = '\0';
	fmRequestRedraw(app);
}

bool fmInfoModalPoll(FmApp *app)
{
	if (app == NULL || !app->infoModal.open)
	{
		return false;
	}
	if (fmInfoSessionPoll(&app->infoModal.session, &app->infoModal.info))
	{
		if (!app->infoModal.permDirty)
		{
			app->infoModal.draftPermBits = app->infoModal.info.mode & 07777u;
		}
		app->infoModal.scanning = app->infoModal.info.scanPending;
		return true;
	}
	return false;
}

bool fmInfoModalUpdateHover(VeilState *state, FmApp *app, double mx, double my)
{
	if (app == NULL || !app->infoModal.open)
	{
		return false;
	}
	InfoModalLayout lay = computeInfoModalLayout(app, (double)app->winW, (double)app->winH);
	int nextHover = 0;
	int nextPerm = -1;
	if (pointInRect(lay.closeIconBtn, mx, my))
	{
		nextHover = 1;
	}
	else if (!app->infoModal.info.isMulti && pointInRect(lay.copyPathBtn, mx, my))
	{
		nextHover = 2;
	}
	else if (pointInRect(lay.closeBtn, mx, my))
	{
		nextHover = 3;
	}
	else if (lay.showPerms && app->infoModal.info.canEditPerms && app->infoModal.permDirty && pointInRect(lay.applyBtn, mx, my))
	{
		nextHover = 4;
	}
	else if (lay.showPerms && app->infoModal.info.canEditPerms)
	{
		for (int i = 0; i < 9; i++)
		{
			if (pointInRect(lay.permCells[i], mx, my))
			{
				nextPerm = i;
				break;
			}
		}
		if (nextPerm < 0 && !app->infoModal.info.isDir && pointInRect(lay.execToggleRect, mx, my))
		{
			nextPerm = 9;
		}
	}

	bool changed = (nextHover != app->infoModal.hoveredBtn || nextPerm != app->infoModal.hoveredPermCell);
	app->infoModal.hoveredBtn = nextHover;
	app->infoModal.hoveredPermCell = nextPerm;

	VeilCursorKind cur = (nextHover > 0 || nextPerm >= 0) ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT;
	if (cur != app->lastCursor)
	{
		app->lastCursor = cur;
		veilX11SetWindowCursor(state, app->win, cur);
	}
	return changed;
}

bool fmInfoModalHandleClick(VeilState *state, FmApp *app, double mx, double my, Time evTime)
{
	if (app == NULL || !app->infoModal.open)
	{
		return false;
	}
	InfoModalLayout lay = computeInfoModalLayout(app, (double)app->winW, (double)app->winH);
	if (!pointInRect(lay.card, mx, my) || pointInRect(lay.closeIconBtn, mx, my) || pointInRect(lay.closeBtn, mx, my))
	{
		fmInfoModalClose(app);
		return true;
	}
	if (!app->infoModal.info.isMulti && pointInRect(lay.copyPathBtn, mx, my))
	{
		veilInputX11SetClipboard(state->display, app->win, app->infoModal.info.fullPath, evTime);
		fmSetStatus(app, corbanI18nGetCurrent("Copied path to clipboard."), false);
		fmRequestRedraw(app);
		return true;
	}
	if (lay.showPerms && app->infoModal.info.canEditPerms && app->infoModal.permDirty && pointInRect(lay.applyBtn, mx, my))
	{
		applyDraftPermissions(app);
		return true;
	}
	if (lay.showPerms && app->infoModal.info.canEditPerms)
	{
		for (int i = 0; i < 9; i++)
		{
			if (pointInRect(lay.permCells[i], mx, my))
			{
				app->infoModal.draftPermBits ^= gPermMatrixBits[i];
				app->infoModal.permDirty = ((app->infoModal.draftPermBits & 07777u) != (app->infoModal.info.mode & 07777u));
				app->infoModal.permFeedback[0] = '\0';
				fmRequestRedraw(app);
				return true;
			}
		}
		if (!app->infoModal.info.isDir && pointInRect(lay.execToggleRect, mx, my))
		{
			if ((app->infoModal.draftPermBits & 0111u) != 0)
			{
				app->infoModal.draftPermBits &= ~0111u;
			}
			else
			{
				app->infoModal.draftPermBits |= S_IXUSR;
				if ((app->infoModal.draftPermBits & S_IRGRP) != 0) { app->infoModal.draftPermBits |= S_IXGRP; }
				if ((app->infoModal.draftPermBits & S_IROTH) != 0) { app->infoModal.draftPermBits |= S_IXOTH; }
			}
			app->infoModal.permDirty = ((app->infoModal.draftPermBits & 07777u) != (app->infoModal.info.mode & 07777u));
			app->infoModal.permFeedback[0] = '\0';
			fmRequestRedraw(app);
			return true;
		}
	}
	return true;
}

bool fmInfoModalHandleKey(VeilState *state, FmApp *app, KeySym sym, Time evTime)
{
	(void)state;
	(void)evTime;
	if (app == NULL || !app->infoModal.open)
	{
		return false;
	}
	if (sym == XK_Escape)
	{
		fmInfoModalClose(app);
		return true;
	}
	if (sym == XK_Return || sym == XK_KP_Enter)
	{
		if (app->infoModal.permDirty && app->infoModal.info.canEditPerms)
		{
			applyDraftPermissions(app);
		}
		else
		{
			fmInfoModalClose(app);
		}
		return true;
	}
	return true;
}

static void drawInfoRow(
	VeilCanvas *c,
	const VeilTokens *t,
	double x,
	double y,
	double labelW,
	double valW,
	const char *labelKey,
	const char *valText,
	bool mono
)
{
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, false, t->textSecondary, x, y, labelW, corbanI18nGetCurrent(labelKey));
	const char *font = mono ? t->monoFamily : t->fontFamily;
	double fsize = mono ? 11.5 : 12.0;
	veilDrawTextEllipsizedPlain(c, font, fsize, false, t->textPrimary, x + labelW + 8.0, y, valW, valText != NULL ? valText : "-");
}

static void renderPermEditor(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const InfoModalLayout *lay)
{
	const FmItemInfo *info = &app->infoModal.info;
	veilCanvasFillRect(c, lay->card.x + 16.0, lay->permSectionY - 10.0, lay->card.w - 32.0, 1.0, 0.0, t->border);

	const char *colKeys[3] = { "Read", "Write", "Execute" };
	const char *rowKeys[3] = { "Owner", "Group", "Others" };
	for (int col = 0; col < 3; col++)
	{
		VeilRect cr = lay->permCells[col];
		const char *lbl = corbanI18nGetCurrent(colKeys[col]);
		double lw = veilDrawMeasureText(c, t->fontFamily, 11.0, false, lbl);
		double lx = cr.x + (cr.w - lw) * 0.5;
		if (lx < cr.x) { lx = cr.x; }
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.0, false, t->textSecondary, lx, lay->permSectionY + 18.0, cr.w, lbl);
	}

	for (int r = 0; r < 3; r++)
	{
		VeilRect firstCell = lay->permCells[r * 3];
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, false, t->textSecondary, lay->card.x + 18.0, firstCell.y + 15.0, 88.0, corbanI18nGetCurrent(rowKeys[r]));
		for (int col = 0; col < 3; col++)
		{
			int idx = r * 3 + col;
			VeilRect cell = lay->permCells[idx];
			bool on = (app->infoModal.draftPermBits & gPermMatrixBits[idx]) != 0;
			bool hov = (info->canEditPerms && app->infoModal.hoveredPermCell == idx);
			VeilColor bg = on ? (info->canEditPerms ? t->accent : veilColorAlpha(t->accent, 0.45)) : (hov ? t->hoverSurface : t->controlSurface);
			VeilColor border = on ? t->accent : t->border;
			veilCanvasFillStrokeRect(c, cell.x, cell.y, cell.w, cell.h, t->radiusSmall, bg, 1.0, border);
			if (on)
			{
				veilDrawIcon(c, VEIL_ICON_CHECK, cell.x + cell.w * 0.5, cell.y + cell.h * 0.5, 11.0, t->accentText);
			}
		}
	}

	if (!info->isDir)
	{
		VeilRect er = lay->execToggleRect;
		bool isExec = (app->infoModal.draftPermBits & 0111u) != 0;
		bool hov = (info->canEditPerms && app->infoModal.hoveredPermCell == 9);
		veilCanvasFillStrokeRect(c, er.x, er.y, er.w, er.h, t->radiusSmall, hov ? t->hoverSurface : t->panelSurface, 1.0, t->border);
		VeilRect box = { er.x + 10.0, er.y + 5.0, 16.0, 16.0 };
		veilCanvasFillStrokeRect(c, box.x, box.y, box.w, box.h, 3.0, isExec ? t->accent : t->controlSurface, 1.0, isExec ? t->accent : t->border);
		if (isExec)
		{
			veilDrawIcon(c, VEIL_ICON_CHECK, box.x + 8.0, box.y + 8.0, 10.0, t->accentText);
		}
		veilDrawTextEllipsized(c, t->fontFamily, 11.5, false, info->canEditPerms ? t->textPrimary : t->textSecondary, er.x + 34.0, er.y + 17.0, er.w - 44.0, "Executable");
	}

	if (app->infoModal.permFeedback[0] != '\0')
	{
		VeilColor fc = app->infoModal.permFeedbackError ? t->danger : t->accent;
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.0, false, fc, lay->card.x + 18.0, lay->feedbackY + 10.0, lay->card.w - 36.0, app->infoModal.permFeedback);
	}
}

void fmRenderInfoModal(VeilCanvas *c, const VeilTokens *t, const FmApp *app, double w, double h)
{
	if (!app->infoModal.open)
	{
		return;
	}
	const FmItemInfo *info = &app->infoModal.info;
	InfoModalLayout lay = computeInfoModalLayout(app, w, h);

	veilCanvasFillRect(c, 0.0, 0.0, w, h, 0.0, veilColorAlpha(t->panelSurface, 0.65));
	veilCanvasFillStrokeRect(c, lay.card.x, lay.card.y, lay.card.w, lay.card.h, t->radiusLarge, t->cardSurface, 1.0, t->border);

	VeilUiFileKind kind = info->isMulti ? veilUiDetectFileKind(info->name, true, 0) : veilUiDetectFileKind(info->name, info->isDir, info->mode);
	veilUiDrawFileGlyph(c, t, kind, info->isSymlink, lay.card.x + 18.0, lay.card.y + 18.0, 1.25, false);

	char titleBuf[320];
	if (info->isMulti)
	{
		snprintf(titleBuf, sizeof(titleBuf), "%s (%d)", corbanI18nGetCurrent("Multiple items"), info->selectedCount);
	}
	else
	{
		snprintf(titleBuf, sizeof(titleBuf), "%s", info->name);
	}
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 14.5, true, t->textPrimary, lay.card.x + 48.0, lay.card.y + 30.0, lay.card.w - 98.0, titleBuf);
	veilUiDrawIconButton(c, t, lay.closeIconBtn, VEIL_ICON_CLOSE, 11.0, app->infoModal.hoveredBtn == 1, true, false);

	double divY = lay.card.y + 50.0;
	veilCanvasFillRect(c, lay.card.x + 16.0, divY, lay.card.w - 32.0, 1.0, 0.0, t->border);

	double rx = lay.card.x + 18.0;
	double ry = divY + 24.0;
	double labelW = 104.0;
	double valW = lay.card.w - 36.0 - labelW - 8.0;
	double stepY = 26.0;

	const char *typeKey = info->isMulti ? "Multiple items" : (info->isSymlink ? "Symbolic Link" : (info->isDir ? "Folder" : "File"));
	drawInfoRow(c, t, rx, ry, labelW, valW, "Type", corbanI18nGetCurrent(typeKey), false);
	ry += stepY;

	drawInfoRow(c, t, rx, ry, labelW, valW, "Location", info->parentDir, true);
	ry += stepY;

	char humanSize[32];
	char exactSize[48];
	char sizeLine[128];
	veilUiFormatFileSize(info->totalBytes, false, humanSize, sizeof(humanSize));
	fmInfoFormatExactBytes(info->totalBytes, exactSize, sizeof(exactSize));
	if (info->scanPending)
	{
		snprintf(sizeLine, sizeof(sizeLine), "%s (%s)", corbanI18nGetCurrent("Calculating..."), humanSize);
	}
	else
	{
		snprintf(sizeLine, sizeof(sizeLine), "%s (%s)", humanSize, exactSize);
	}
	drawInfoRow(c, t, rx, ry, labelW, valW, "Size", sizeLine, true);
	ry += stepY;

	if (info->isDir || info->isMulti)
	{
		char contentsLine[96];
		snprintf(
			contentsLine,
			sizeof(contentsLine),
			corbanI18nGetCurrent("%llu files, %llu folders"),
			(unsigned long long)info->fileCount,
			(unsigned long long)info->dirCount
		);
		drawInfoRow(c, t, rx, ry, labelW, valW, "Contents", contentsLine, false);
		ry += stepY;
	}

	if (info->isSymlink && info->linkTarget[0] != '\0')
	{
		drawInfoRow(c, t, rx, ry, labelW, valW, "Link Target", info->linkTarget, true);
		ry += stepY;
	}

	if (!info->isMulti)
	{
		drawInfoRow(c, t, rx, ry, labelW, valW, "Modified", info->modifiedText, true);
		if (!lay.showPerms)
		{
			ry += stepY;
			drawInfoRow(c, t, rx, ry, labelW, valW, "Permissions", info->permText, true);
		}
	}

	if (lay.showPerms)
	{
		renderPermEditor(c, t, app, &lay);
	}

	double footY = lay.card.y + lay.card.h - 54.0;
	veilCanvasFillRect(c, lay.card.x + 16.0, footY, lay.card.w - 32.0, 1.0, 0.0, t->border);
	if (lay.showPerms)
	{
		bool canApply = (info->canEditPerms && app->infoModal.permDirty);
		veilUiDrawButton(c, t, lay.applyBtn, "Apply", canApply ? VEIL_BTN_PRIMARY : VEIL_BTN_SECONDARY, false, VEIL_ICON_CHECK, app->infoModal.hoveredBtn == 4, !canApply);
	}
	veilUiDrawButton(c, t, lay.copyPathBtn, "Copy Path", VEIL_BTN_SECONDARY, false, VEIL_ICON_COPY, app->infoModal.hoveredBtn == 2, info->isMulti);
	veilUiDrawButton(c, t, lay.closeBtn, "Close", VEIL_BTN_PRIMARY, false, VEIL_ICON_CLOSE, app->infoModal.hoveredBtn == 3, false);
}
