#include "veilUreniumInternal.h"
#include "state/veilState.h"
#include "services/apps/veilApps.h"
#include "ui/veilUi.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static void addHit(UreniumWin *hw, UreniumHitKind kind, int index, int extra, VeilRect rect)
{
	if (hw->hitCount >= URENIUM_MAX_HITS)
	{
		return;
	}
	UreniumHit *h = &hw->hits[hw->hitCount++];
	h->kind = kind;
	h->index = index;
	h->extra = extra;
	h->rect = rect;
}

static void drawAppIconVisual(
	VeilState *state,
	VeilCanvas *c,
	int appIdx,
	double cx,
	double cy,
	double iconSz,
	double alpha
)
{
	const VeilTokens *t = &state->tokens;
	double ix = cx - iconSz * 0.5;
	double iy = cy - iconSz * 0.5;
	VeilImage *img = veilAppsGetIcon(state, appIdx);
	if (img != NULL)
	{
		veilCanvasImage(c, img, ix, iy, iconSz, iconSz, 10.0, alpha);
	}
	else
	{
		veilDrawFallbackAppIcon(c, t, state->apps[appIdx].name, ix, iy, iconSz);
	}
}

static void drawGridSlots(
	VeilState *state,
	UreniumWin *hw,
	const UreniumShared *shared,
	VeilCanvas *c,
	int page,
	double ox,
	double w,
	double h,
	bool recordHits,
	UreniumHitKind prevKind,
	int prevIdx
)
{
	const VeilTokens *t = &state->tokens;
	VeilRect area = ureniumGridAreaForPage(page, w, h);
	int rows = ureniumGridRowsForPage(page);
	int totalSlots = rows * URENIUM_COLS;
	double cellW = area.w / (double)URENIUM_COLS;
	double cellH = area.h / (double)rows;
	bool dragging = (hw->dragMode == 3);

	for (int s = 0; s < totalSlots; s++)
	{
		int col = s % URENIUM_COLS;
		int row = s / URENIUM_COLS;
		double x = ox + area.x + (double)col * cellW;
		double y = area.y + (double)row * cellH;
		VeilRect cell = { x, y, cellW, cellH };

		bool isDropTarget = dragging && !hw->dropRemove && page == hw->currentPage && s == hw->dropTargetSlot;
		if (dragging && page == hw->currentPage)
		{
			VeilColor slotFill = isDropTarget ? veilColorAlpha(t->accent, 0.18) : veilColorAlpha(t->cardSurface, 0.16);
			VeilColor slotBorder = isDropTarget ? t->accent : veilColorAlpha(t->border, 0.35);
			veilCanvasFillStrokeRect(c, x + 3.0, y + 3.0, cellW - 6.0, cellH - 6.0, t->radiusMedium, slotFill, isDropTarget ? 1.8 : 1.0, slotBorder);
		}

		const char *appId = shared->layout.slots[page][s];
		int appIdx = ureniumLayoutResolveAppIndex(state, appId);
		if (appIdx < 0)
		{
			continue;
		}
		if (dragging && page == hw->dragSrcPage && s == hw->dragSrcSlot)
		{
			continue;
		}
		if (!dragging && prevKind == URENIUM_HIT_APP && prevIdx == appIdx)
		{
			veilCanvasFillRect(c, x + 2.0, y + 2.0, cellW - 4.0, cellH - 4.0, t->radiusMedium, veilColorAlpha(t->hoverSurface, 0.65));
		}

		double iconSz = 46.0;
		double iconCenterX = x + cellW * 0.5;
		double iconCenterY = y + 8.0 + iconSz * 0.5;
		drawAppIconVisual(state, c, appIdx, iconCenterX, iconCenterY, iconSz, 1.0);

		double maxLabelW = cellW - 8.0;
		double nw = veilDrawMeasureTextPlain(c, t->fontFamily, 11.0, false, state->apps[appIdx].name);
		double nx = nw < maxLabelW ? (x + (cellW - nw) * 0.5) : (x + 4.0);
		veilDrawTextEllipsizedPlain(
			c,
			t->fontFamily,
			11.0,
			false,
			t->textPrimary,
			nx,
			y + 8.0 + iconSz + 15.0,
			maxLabelW,
			state->apps[appIdx].name
		);
		if (recordHits)
		{
			addHit(hw, URENIUM_HIT_APP, appIdx, s, cell);
		}
	}
}

static void renderPageZero(
	VeilState *state,
	UreniumWin *hw,
	const UreniumShared *shared,
	VeilCanvas *c,
	double ox,
	double w,
	double h,
	bool recordHits,
	UreniumHitKind prevKind,
	int prevIdx
)
{
	const VeilTokens *t = &state->tokens;
	double padX = 16.0;
	double cw = w - padX * 2.0;
	double cx = ox + padX;
	double curY = 10.0;

	double clockH = 68.0;
	double clockW = veilDrawMeasureTextPlain(c, t->fontFamily, 38.0, true, state->metrics.clockText);
	veilDrawTextPlain(c, t->fontFamily, 38.0, true, t->textPrimary, cx + (cw - clockW) * 0.5, curY + 38.0, state->metrics.clockText);
	if (state->metrics.dateText[0] != '\0')
	{
		double dateW = veilDrawMeasureTextPlain(c, t->fontFamily, 12.5, false, state->metrics.dateText);
		veilDrawTextPlain(c, t->fontFamily, 12.5, false, t->textSecondary, cx + (cw - dateW) * 0.5, curY + 58.0, state->metrics.dateText);
	}
	curY += clockH + 10.0;

	double mediaH = 128.0;
	veilCanvasFillStrokeRect(c, cx, curY, cw, mediaH, t->radiusLarge, t->barSurface, 1.0, t->border);

	double artSize = 52.0;
	double artX = cx + 14.0;
	double artY = curY + 12.0;
	if (shared->artImg != NULL)
	{
		veilCanvasImage(c, shared->artImg, artX, artY, artSize, artSize, t->radiusSmall, 1.0);
	}
	else
	{
		veilCanvasFillStrokeRect(c, artX, artY, artSize, artSize, t->radiusSmall, t->controlSurface, 1.0, t->border);
		veilDrawIcon(c, VEIL_ICON_MEDIA_PLAY, artX + artSize * 0.5, artY + artSize * 0.5, 18.0, t->textSecondary);
	}

	double tx = artX + artSize + 12.0;
	double tw = cw - (tx - cx) - 14.0;
	const char *appLabel = (shared->media.active && shared->media.appName[0] != '\0')
		? shared->media.appName
		: corbanI18nGetCurrent("Media");
	const char *titleLabel = (shared->media.active && shared->media.title[0] != '\0')
		? shared->media.title
		: corbanI18nGetCurrent("Nothing playing");
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 10.5, true, t->textSecondary, tx, curY + 22.0, tw, appLabel);
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 14.0, true, t->textPrimary, tx, curY + 41.0, tw, titleLabel);
	if (shared->media.active && shared->media.artist[0] != '\0')
	{
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, false, t->textSecondary, tx, curY + 58.0, tw, shared->media.artist);
	}

	double btnY = curY + 76.0;
	double btnH = 38.0;
	double btnW = 44.0;
	double midX = cx + cw * 0.5;
	VeilRect prevBtn = { midX - btnW * 1.5 - 12.0, btnY, btnW, btnH };
	VeilRect playBtn = { midX - btnW * 0.5, btnY, btnW, btnH };
	VeilRect nextBtn = { midX + btnW * 0.5 + 12.0, btnY, btnW, btnH };

	VeilColor iconCol = shared->media.active ? t->textPrimary : veilColorAlpha(t->textSecondary, 0.45);
	if (prevKind == URENIUM_HIT_MEDIA_PREV && shared->media.active)
	{
		veilCanvasFillRect(c, prevBtn.x, prevBtn.y, prevBtn.w, prevBtn.h, t->radiusSmall, t->hoverSurface);
	}
	veilDrawIcon(c, VEIL_ICON_MEDIA_PREV, prevBtn.x + btnW * 0.5, prevBtn.y + btnH * 0.5, 16.0, iconCol);

	VeilColor playBg = shared->media.active
		? (prevKind == URENIUM_HIT_MEDIA_PLAY ? veilColorLerp(t->accent, t->accentText, 0.14) : t->accent)
		: t->controlSurface;
	VeilColor playFg = shared->media.active ? t->accentText : iconCol;
	veilCanvasFillRect(c, playBtn.x, playBtn.y, playBtn.w, playBtn.h, btnH * 0.5, playBg);
	veilDrawIcon(c, shared->media.isPlaying ? VEIL_ICON_MEDIA_PAUSE : VEIL_ICON_MEDIA_PLAY, playBtn.x + btnW * 0.5, playBtn.y + btnH * 0.5, 16.0, playFg);

	if (prevKind == URENIUM_HIT_MEDIA_NEXT && shared->media.active)
	{
		veilCanvasFillRect(c, nextBtn.x, nextBtn.y, nextBtn.w, nextBtn.h, t->radiusSmall, t->hoverSurface);
	}
	veilDrawIcon(c, VEIL_ICON_MEDIA_NEXT, nextBtn.x + btnW * 0.5, nextBtn.y + btnH * 0.5, 16.0, iconCol);

	if (recordHits)
	{
		addHit(hw, URENIUM_HIT_MEDIA_PREV, 0, 0, prevBtn);
		addHit(hw, URENIUM_HIT_MEDIA_PLAY, 0, 0, playBtn);
		addHit(hw, URENIUM_HIT_MEDIA_NEXT, 0, 0, nextBtn);
	}

	drawGridSlots(state, hw, shared, c, 0, ox, w, h, recordHits, prevKind, prevIdx);
}

void ureniumRenderWin(VeilState *state, UreniumWin *hw, const UreniumShared *shared)
{
	if (hw->target == NULL)
	{
		return;
	}
	VeilCanvas *c = veilRenderTargetBegin(hw->target);
	if (c == NULL)
	{
		return;
	}

	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	veilCanvasSetScale(c, s);

	const VeilTokens *t = &state->tokens;
	double w = (double)hw->width;
	double h = (double)hw->height;

	UreniumHitKind prevKind = URENIUM_HIT_NONE;
	int prevIdx = -1;
	if (hw->hoveredHit >= 0 && hw->hoveredHit < hw->hitCount)
	{
		prevKind = hw->hits[hw->hoveredHit].kind;
		prevIdx = hw->hits[hw->hoveredHit].index;
	}
	hw->hitCount = 0;

	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });

	double pagePos = hw->pageSpring.value;
	int pageCount = shared->layout.pageCount;
	for (int p = 0; p < pageCount; p++)
	{
		double ox = ((double)p - pagePos) * w;
		if (ox + w < -2.0 || ox > w + 2.0)
		{
			continue;
		}
		bool recordHits = (p == hw->currentPage && fabs(pagePos - (double)p) < 0.15);
		if (p == 0)
		{
			renderPageZero(state, hw, shared, c, ox, w, h, recordHits, prevKind, prevIdx);
		}
		else
		{
			drawGridSlots(state, hw, shared, c, p, ox, w, h, recordHits, prevKind, prevIdx);
		}
	}

	double dotY = h - 14.0;
	double searchH = 38.0;
	double searchY = dotY - 10.0 - searchH;
	double searchPadX = 16.0;
	VeilRect searchRect = { searchPadX, searchY, w - searchPadX * 2.0, searchH };
	VeilColor searchBg = prevKind == URENIUM_HIT_SEARCH ? t->hoverSurface : t->barSurface;
	veilCanvasFillStrokeRect(c, searchRect.x, searchRect.y, searchRect.w, searchRect.h, searchH * 0.5, searchBg, 1.0, t->border);
	veilDrawIcon(c, VEIL_ICON_SEARCH, searchRect.x + 18.0, searchRect.y + searchH * 0.5, 14.0, t->textSecondary);
	veilDrawTextPlain(c, t->fontFamily, 12.5, false, t->textSecondary, searchRect.x + 36.0, searchRect.y + 23.5, corbanI18nGetCurrent("Search apps..."));
	addHit(hw, URENIUM_HIT_SEARCH, 0, 0, searchRect);

	double dotGap = 8.0;
	double totalDotW = 0.0;
	for (int p = 0; p < pageCount; p++)
	{
		totalDotW += (p == hw->currentPage ? 18.0 : 6.0);
		if (p > 0)
		{
			totalDotW += dotGap;
		}
	}
	double dx = (w - totalDotW) * 0.5;
	for (int p = 0; p < pageCount; p++)
	{
		double dw = (p == hw->currentPage) ? 18.0 : 6.0;
		VeilColor col = (p == hw->currentPage) ? t->accent : veilColorAlpha(t->textSecondary, 0.45);
		veilCanvasFillRect(c, dx, dotY, dw, 6.0, 3.0, col);
		addHit(hw, URENIUM_HIT_DOT, p, 0, (VeilRect){ dx - 4.0, dotY - 6.0, dw + 8.0, 18.0 });
		dx += dw + dotGap;
	}

	if (hw->dragMode == 3 && hw->dragAppIdx >= 0)
	{
		double rmW = 148.0;
		double rmH = 32.0;
		double rmX = (w - rmW) * 0.5;
		double rmY = 10.0;
		VeilColor rmBg = hw->dropRemove ? t->danger : veilColorAlpha(t->barSurface, 0.92);
		VeilColor rmFg = hw->dropRemove ? t->accentText : t->textPrimary;
		veilCanvasFillStrokeRect(c, rmX, rmY, rmW, rmH, rmH * 0.5, rmBg, 1.2, hw->dropRemove ? t->danger : t->border);
		const char *rmLabel = corbanI18nGetCurrent("Remove");
		double tw = veilDrawMeasureTextPlain(c, t->fontFamily, 12.0, true, rmLabel);
		veilDrawTextPlain(c, t->fontFamily, 12.0, true, rmFg, rmX + (rmW - tw) * 0.5, rmY + 20.5, rmLabel);

		drawAppIconVisual(state, c, hw->dragAppIdx, hw->dragCurX, hw->dragCurY, 54.0, 0.96);
	}

	veilRenderTargetEnd(hw->target, c);
}
