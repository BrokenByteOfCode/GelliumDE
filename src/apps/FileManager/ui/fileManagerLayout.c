#include "fileManagerInternal.h"

#include <math.h>

FmLayout fmComputeLayout(const FmApp *app)
{
	FmLayout lay;
	double w = (double)app->winW;
	double h = (double)app->winH;
	double pad = w < 560.0 ? 10.0 : 14.0;

	lay.mobile = (app->winW < 600);
	lay.ribbonH = veilUiRibbonHeight(&app->ribbon);
	lay.footerH = FM_FOOTER_H;
	lay.sidebarW = lay.mobile ? w : veilClamp(w * 0.20, 168.0, 212.0);
	double contentX = lay.mobile ? pad : (lay.sidebarW + pad);
	double contentW = lay.mobile ? (w - pad * 2.0) : (w - lay.sidebarW - pad * 2.0);
	if (contentW < 160.0)
	{
		contentW = 160.0;
	}

	lay.navBtn = lay.mobile ? (VeilRect){ 8.0, lay.ribbonH + 8.0, 34.0, 34.0 } : (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };

	double row1Y = lay.ribbonH + (lay.mobile ? 48.0 : 10.0);
	double btnSz = 32.0;
	double gap = 6.0;
	double rightBtnsW = btnSz * 2.0 + gap;
	double pathW = contentW - rightBtnsW - gap;
	if (pathW < 80.0)
	{
		pathW = 80.0;
	}
	lay.pathRect = (VeilRect){ contentX, row1Y, pathW, btnSz };
	lay.favBtn = (VeilRect){ contentX + pathW + gap, row1Y, btnSz, btnSz };
	lay.filterBtn = (VeilRect){ lay.favBtn.x + btnSz + gap, row1Y, btnSz, btnSz };

	double curY = row1Y + btnSz + 8.0;

	double filterProg = veilClamp(app->filterSlide.value, 0.0, 1.0);
	double filterH = filterProg * 38.0;
	lay.filterBarRect = (VeilRect){ contentX, curY, contentW, filterH > 1.0 ? 32.0 : 0.0 };
	curY += filterH;

	double promptProg = veilClamp(app->promptSlide.value, 0.0, 1.0);
	double promptH = promptProg * 44.0;
	lay.promptBarRect = (VeilRect){ contentX, curY, contentW, promptH > 1.0 ? 36.0 : 0.0 };
	double pCancelW = 84.0;
	double pOkW = 92.0;
	lay.promptCancelBtn = (VeilRect){ contentX + contentW - pCancelW, curY + 2.0, pCancelW, 32.0 };
	lay.promptOkBtn = (VeilRect){ lay.promptCancelBtn.x - 8.0 - pOkW, curY + 2.0, pOkW, 32.0 };
	double pInW = lay.promptOkBtn.x - contentX - 8.0;
	lay.promptInputRect = (VeilRect){ contentX, curY + 2.0, pInW > 80.0 ? pInW : 80.0, 32.0 };
	curY += promptH;

	lay.headerH = curY;

	bool showInspector = (!lay.mobile && w >= 720.0 && app->inspectorVisible);
	double previewW = showInspector ? veilClamp(w * 0.24, 224.0, 268.0) : 0.0;
	double listW = contentW - (previewW > 1.0 ? (previewW + 10.0) : 0.0);
	if (listW < 160.0)
	{
		listW = 160.0;
	}

	double listHeaderH = (app->model.viewMode == FM_VIEW_LIST) ? 28.0 : 0.0;
	lay.listHeaderRect = (VeilRect){ contentX, curY, listW, listHeaderH };
	lay.showSizeCol = (listW >= 290.0);
	lay.showDateCol = (listW >= 470.0);

	double dateColW = lay.showDateCol ? 132.0 : 0.0;
	double sizeColW = lay.showSizeCol ? 84.0 : 0.0;
	double nameColW = listW - dateColW - sizeColW - 14.0;
	if (nameColW < 80.0)
	{
		nameColW = 80.0;
	}
	lay.sortNameRect = (VeilRect){ contentX, curY, nameColW, listHeaderH };
	lay.sortSizeRect = (VeilRect){ contentX + nameColW, curY, sizeColW, listHeaderH };
	lay.sortDateRect = (VeilRect){ contentX + nameColW + sizeColW, curY, dateColW, listHeaderH };

	double listY = curY + listHeaderH;
	double listH = h - listY - lay.footerH - 10.0;
	if (listH < 100.0)
	{
		listH = 100.0;
	}
	lay.listRect = (VeilRect){ contentX, listY, listW, listH };
	lay.previewRect = (VeilRect){ contentX + listW + 10.0, curY, previewW, listH + listHeaderH };
	lay.hiddenRect = (VeilRect){ 0.0, h - lay.footerH - 10.0, 0.0, 0.0 };

	double gridInnerW = listW - 24.0;
	int cols = (int)floor((gridInnerW + FM_GRID_GAP) / (FM_GRID_MIN_W + FM_GRID_GAP));
	if (cols < 1)
	{
		cols = 1;
	}
	lay.gridCols = cols;
	lay.gridCellW = (gridInnerW - FM_GRID_GAP * (double)(cols - 1)) / (double)cols;
	if (lay.gridCellW < 96.0)
	{
		lay.gridCellW = 96.0;
	}

	int acRows = app->autocomplete.count;
	if (acRows > 8)
	{
		acRows = 8;
	}
	double acH = (double)acRows * FM_AC_ROW_H + (acRows > 0 ? 8.0 : 0.0);
	double acW = lay.pathRect.w;
	if (acW < 260.0 && w - contentX - pad >= 260.0)
	{
		acW = 260.0;
	}
	if (lay.pathRect.x + acW > w - pad)
	{
		acW = w - pad - lay.pathRect.x;
	}
	lay.autocompleteRect = (VeilRect){ lay.pathRect.x, lay.pathRect.y + lay.pathRect.h + 4.0, acW, acH };

	return lay;
}

double fmTotalContentHeight(const FmApp *app, const FmLayout *lay)
{
	if (app->model.viewMode == FM_VIEW_GRID)
	{
		int rows = (app->model.visibleCount + lay->gridCols - 1) / lay->gridCols;
		return (double)rows * (FM_GRID_H + FM_GRID_GAP) + 12.0;
	}
	return (double)app->model.visibleCount * FM_ROW_H + 4.0;
}

int fmHitTestEntry(const FmApp *app, const FmLayout *lay, double mx, double my)
{
	if (mx < lay->listRect.x || mx > lay->listRect.x + lay->listRect.w ||
		my < lay->listRect.y || my > lay->listRect.y + lay->listRect.h)
	{
		return -1;
	}
	double relY = my - lay->listRect.y + app->scroll.position;
	if (app->model.viewMode == FM_VIEW_GRID)
	{
		double relX = mx - (lay->listRect.x + 10.0);
		double stepX = lay->gridCellW + FM_GRID_GAP;
		double stepY = FM_GRID_H + FM_GRID_GAP;
		if (relX < 0.0 || relY < 8.0)
		{
			return -1;
		}
		int col = (int)(relX / stepX);
		double inCellX = fmod(relX, stepX);
		if (col < 0 || col >= lay->gridCols || inCellX > lay->gridCellW)
		{
			return -1;
		}
		int row = (int)((relY - 8.0) / stepY);
		double inCellY = fmod(relY - 8.0, stepY);
		if (row < 0 || inCellY > FM_GRID_H)
		{
			return -1;
		}
		int idx = row * lay->gridCols + col;
		return (idx >= 0 && idx < app->model.visibleCount) ? idx : -1;
	}

	int idx = (int)((relY - 2.0) / FM_ROW_H);
	return (idx >= 0 && idx < app->model.visibleCount) ? idx : -1;
}

void fmEnsureVisible(FmApp *app, int visibleIdx, bool reducedMotion)
{
	if (visibleIdx < 0 || visibleIdx >= app->model.visibleCount)
	{
		return;
	}
	FmLayout lay = fmComputeLayout(app);
	double totalH = fmTotalContentHeight(app, &lay);
	double maxScroll = totalH - lay.listRect.h;
	veilScrollSetBounds(&app->scroll, maxScroll > 0.0 ? maxScroll : 0.0);

	double top = 0.0;
	double bot = 0.0;
	if (app->model.viewMode == FM_VIEW_GRID)
	{
		int row = visibleIdx / lay.gridCols;
		top = 8.0 + (double)row * (FM_GRID_H + FM_GRID_GAP);
		bot = top + FM_GRID_H;
	}
	else
	{
		top = 2.0 + (double)visibleIdx * FM_ROW_H;
		bot = top + FM_ROW_H;
	}

	if (top < app->scroll.target)
	{
		app->scroll.target = top;
	}
	else if (bot > app->scroll.target + lay.listRect.h)
	{
		app->scroll.target = bot - lay.listRect.h;
	}
	if (reducedMotion)
	{
		veilScrollUpdate(&app->scroll, 0.0, true);
	}
}
