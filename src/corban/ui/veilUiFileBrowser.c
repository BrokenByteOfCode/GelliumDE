#define _POSIX_C_SOURCE 200809L

#include "ui/veilUiFileBrowser.h"
#include "ui/corbanI18n.h"
#include "ui/veilUiControls.h"
#include "ui/veilUiIcons.h"
#include "utils/veilAnim.h"

#include <stdio.h>
#include <string.h>

void veilUiFormatFileSize(uint64_t bytes, bool isDir, char *outText, size_t outSize)
{
	if (outText == NULL || outSize == 0)
	{
		return;
	}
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

void veilUiFormatDate(time_t t, char *outText, size_t outSize)
{
	if (outText == NULL || outSize == 0)
	{
		return;
	}
	struct tm tmBuf;
	if (localtime_r(&t, &tmBuf) == NULL)
	{
		snprintf(outText, outSize, "-");
		return;
	}
	strftime(outText, outSize, "%Y-%m-%d %H:%M", &tmBuf);
}

void veilUiDrawPlacesRail(
	VeilCanvas *c,
	const VeilTokens *t,
	const VeilUiPlacesRailView *view,
	double winW,
	double winH
)
{
	if (c == NULL || t == NULL || view == NULL || view->places == NULL)
	{
		return;
	}
	double slide = view->mobile ? veilClamp(view->slide, 0.0, 1.0) : 1.0;
	if (view->mobile && slide <= 0.001)
	{
		return;
	}
	if (view->mobile)
	{
		veilCanvasSetOffset(c, -(1.0 - slide) * winW, 0.0);
	}

	double topY = view->topY;
	veilCanvasFillRect(c, 0.0, topY, view->sidebarW, winH - view->footerH - topY, 0.0, t->cardSurface);
	if (!view->mobile)
	{
		veilCanvasFillRect(c, view->sidebarW, topY, 1.0, winH - view->footerH - topY, 0.0, t->border);
		veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, 16.0, topY + 26.0, "Places");
	}
	else
	{
		veilCanvasFillRect(c, 0.0, topY + 48.0, winW, 1.0, 0.0, t->border);
		if (view->navHovered)
		{
			veilCanvasFillRect(c, view->navBtn.x, view->navBtn.y, view->navBtn.w, view->navBtn.h, t->radiusSmall, t->hoverSurface);
		}
		veilDrawIcon(c, VEIL_ICON_ARROW_LEFT, view->navBtn.x + view->navBtn.w * 0.5, view->navBtn.y + view->navBtn.h * 0.5, 16.0, t->textPrimary);
		veilDrawText(c, t->fontFamily, 15.0, true, t->textPrimary, 50.0, topY + 30.0, "Places");
	}

	double placesTop = topY + (view->mobile ? 58.0 : 40.0);
	bool hasHiddenToggle = (view->hiddenRect.w > 0.0 && view->hiddenRect.h > 0.0);
	double bottomLimit = hasHiddenToggle ? (view->hiddenRect.y - 8.0) : (winH - view->footerH - 10.0);
	double maxPlacesH = bottomLimit - placesTop;
	int maxVisible = (int)(maxPlacesH / 34.0);
	if (maxVisible < 0)
	{
		maxVisible = 0;
	}
	int count = view->places->count < maxVisible ? view->places->count : maxVisible;

	for (int i = 0; i < count; i++)
	{
		const VeilPlace *pl = &view->places->items[i];
		double py = placesTop + (double)i * 34.0;
		bool active = (view->currentDir != NULL && strcmp(view->currentDir, pl->path) == 0);
		bool hov = (view->hoveredPlace == i);
		VeilColor bg = active ? t->accent : (hov ? t->hoverSurface : (VeilColor){ 0.0, 0.0, 0.0, 0.0 });
		if (active || hov)
		{
			veilCanvasFillRect(c, 10.0, py, view->sidebarW - 20.0, 29.0, t->radiusSmall, bg);
		}
		VeilColor fg = active ? t->accentText : t->textPrimary;
		veilUiDrawFolderGlyph(c, 18.0, py + 7.5, 1.0, active ? t->accentText : t->accent);
		double textMaxW = view->sidebarW - (view->allowRemove && hov && !pl->isSystem ? 74.0 : 52.0);
		veilDrawTextEllipsized(c, t->fontFamily, 12.5, active, fg, 40.0, py + 19.0, textMaxW, pl->label);

		if (view->allowRemove && hov && !pl->isSystem)
		{
			double rx = view->sidebarW - 34.0;
			double ry = py + 5.0;
			VeilColor rbg = (view->hoveredRemove == i) ? t->danger : t->controlSurface;
			VeilColor rfg = (view->hoveredRemove == i) ? t->accentText : fg;
			veilCanvasFillRect(c, rx, ry, 18.0, 18.0, 4.0, rbg);
			veilDrawIcon(c, VEIL_ICON_CLOSE, rx + 9.0, ry + 9.0, 9.0, rfg);
		}
	}

	if (hasHiddenToggle)
	{
		veilCanvasFillStrokeRect(
			c,
			view->hiddenRect.x,
			view->hiddenRect.y,
			view->hiddenRect.w,
			view->hiddenRect.h,
			t->radiusSmall,
			view->hiddenHovered ? t->hoverSurface : t->controlSurface,
			1.0,
			t->border
		);
		veilDrawTextEllipsized(
			c,
			t->fontFamily,
			11.5,
			view->showHidden,
			t->textPrimary,
			view->hiddenRect.x + 10.0,
			view->hiddenRect.y + 20.0,
			view->hiddenRect.w - 52.0,
			"Show Hidden"
		);
		veilDrawToggleSwitchSpring(
			c,
			t,
			view->hiddenRect.x + view->hiddenRect.w - 38.0,
			view->hiddenRect.y + 7.0,
			30.0,
			18.0,
			view->hiddenSwitchVal,
			view->hiddenSwitchVel
		);
	}
	veilCanvasSetOffset(c, 0.0, 0.0);
}

VeilUiPlacesHitKind veilUiPlacesRailHitTestOffset(
	double sidebarW,
	double footerH,
	double topY,
	bool mobile,
	bool mobileOpen,
	VeilRect navBtn,
	VeilRect hiddenRect,
	const VeilPlacesList *places,
	bool allowRemove,
	double mx,
	double my,
	int *outIndex
)
{
	if (outIndex != NULL)
	{
		*outIndex = -1;
	}
	if (places == NULL)
	{
		return VEIL_PLACES_HIT_NONE;
	}
	bool placesOpen = !mobile || mobileOpen;
	bool hasHiddenToggle = (hiddenRect.w > 0.0 && hiddenRect.h > 0.0);
	double maxY = hasHiddenToggle ? (hiddenRect.y + hiddenRect.h + 42.0) : (hiddenRect.y + 42.0);
	if (!placesOpen || mx < 0.0 || mx >= sidebarW || my < topY || my >= maxY)
	{
		(void)footerH;
		return VEIL_PLACES_HIT_NONE;
	}
	if (mobile && veilUiRectContains(navBtn, mx, my))
	{
		return VEIL_PLACES_HIT_NAV;
	}
	if (hasHiddenToggle && veilUiRectContains(hiddenRect, mx, my))
	{
		return VEIL_PLACES_HIT_HIDDEN;
	}

	double placesTop = topY + (mobile ? 58.0 : 40.0);
	double maxPlacesH = hiddenRect.y - placesTop - 8.0;
	int maxVisible = (int)(maxPlacesH / 34.0);
	int count = places->count < maxVisible ? places->count : maxVisible;
	if (my < placesTop || count <= 0)
	{
		return VEIL_PLACES_HIT_NONE;
	}
	int idx = (int)((my - placesTop) / 34.0);
	if (idx >= 0 && idx < count && my < placesTop + (double)idx * 34.0 + 30.0 && mx >= 10.0 && mx <= sidebarW - 10.0)
	{
		if (outIndex != NULL)
		{
			*outIndex = idx;
		}
		double py = placesTop + (double)idx * 34.0;
		if (allowRemove && !places->items[idx].isSystem &&
			mx >= sidebarW - 36.0 && mx <= sidebarW - 14.0 &&
			my >= py + 4.0 && my <= py + 24.0)
		{
			return VEIL_PLACES_HIT_REMOVE;
		}
		return VEIL_PLACES_HIT_PLACE;
	}
	return VEIL_PLACES_HIT_NONE;
}

VeilUiPlacesHitKind veilUiPlacesRailHitTest(
	double sidebarW,
	double footerH,
	bool mobile,
	bool mobileOpen,
	VeilRect navBtn,
	VeilRect hiddenRect,
	const VeilPlacesList *places,
	bool allowRemove,
	double mx,
	double my,
	int *outIndex
)
{
	return veilUiPlacesRailHitTestOffset(sidebarW, footerH, 0.0, mobile, mobileOpen, navBtn, hiddenRect, places, allowRemove, mx, my, outIndex);
}

void veilUiDrawEmptyListState(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilRect listRect,
	const char *messageKey
)
{
	if (c == NULL || t == NULL || messageKey == NULL)
	{
		return;
	}
	veilDrawText(c, t->fontFamily, 12.5, false, t->textSecondary, listRect.x + 16.0, listRect.y + 34.0, messageKey);
}

void veilUiDrawFileRowFrame(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilRect rowRect,
	bool selected,
	bool focused,
	bool hovered
)
{
	if (c == NULL || t == NULL || rowRect.w <= 0.0 || rowRect.h <= 0.0)
	{
		return;
	}
	if (selected)
	{
		veilCanvasFillRect(c, rowRect.x, rowRect.y, rowRect.w, rowRect.h, t->radiusSmall, t->accent);
	}
	else if (hovered)
	{
		veilCanvasFillRect(c, rowRect.x, rowRect.y, rowRect.w, rowRect.h, t->radiusSmall, t->hoverSurface);
	}
	if (focused && !selected)
	{
		veilCanvasStrokeRect(c, rowRect.x, rowRect.y, rowRect.w, rowRect.h, t->radiusSmall, 1.2, t->accent);
	}
}

void veilUiDrawPreviewPane(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilRect pr,
	const VeilImage *img,
	const char *fileName,
	const char *meta1,
	const char *meta2,
	const char *meta3,
	VeilUiFileKind fallbackKind,
	bool isSymlink,
	double alpha
)
{
	if (c == NULL || t == NULL || pr.w <= 12.0 || alpha <= 0.01)
	{
		return;
	}
	veilCanvasSetAlpha(c, alpha);
	veilCanvasFillStrokeRect(c, pr.x, pr.y, pr.w, pr.h, t->radiusMedium, t->cardSurface, 1.0, t->border);
	veilCanvasPushClip(c, pr.x + 1.0, pr.y + 1.0, pr.w - 2.0, pr.h - 2.0);
	veilDrawText(c, t->fontFamily, 12.0, true, t->textSecondary, pr.x + 12.0, pr.y + 24.0, "Preview");

	double infoTop = pr.y + 42.0;
	if (img != NULL && pr.h > 210.0)
	{
		double boxW = pr.w - 24.0;
		double boxH = pr.h - 165.0;
		double sx = boxW / (double)img->width;
		double sy = boxH / (double)img->height;
		double sc = sx < sy ? sx : sy;
		if (sc > 1.0)
		{
			sc = 1.0;
		}
		double dw = (double)img->width * sc;
		double dh = (double)img->height * sc;
		double dx = pr.x + 12.0 + (boxW - dw) * 0.5;
		double dy = pr.y + 34.0 + (boxH - dh) * 0.5;
		veilCanvasImage(c, img, dx, dy, dw, dh, t->radiusSmall, 1.0);
		infoTop = pr.y + 44.0 + boxH;
	}
	else
	{
		double gx = pr.x + pr.w * 0.5 - 22.0;
		double gy = pr.y + 48.0;
		veilUiDrawFileGlyph(c, t, fallbackKind, isSymlink, gx, gy, 3.0, false);
		infoTop = pr.y + 110.0;
	}

	if (fileName != NULL && fileName[0] != '\0')
	{
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.5, true, t->textPrimary, pr.x + 12.0, infoTop, pr.w - 24.0, fileName);
	}
	if (meta1 != NULL && meta1[0] != '\0')
	{
		veilDrawTextEllipsizedPlain(c, t->monoFamily, 11.0, false, t->textSecondary, pr.x + 12.0, infoTop + 22.0, pr.w - 24.0, meta1);
	}
	if (meta2 != NULL && meta2[0] != '\0')
	{
		veilDrawTextEllipsizedPlain(c, t->monoFamily, 11.0, false, t->textSecondary, pr.x + 12.0, infoTop + 40.0, pr.w - 24.0, meta2);
	}
	if (meta3 != NULL && meta3[0] != '\0')
	{
		veilDrawTextEllipsizedPlain(c, t->monoFamily, 11.0, false, t->textSecondary, pr.x + 12.0, infoTop + 58.0, pr.w - 24.0, meta3);
	}

	veilCanvasPopClip(c);
	veilCanvasSetAlpha(c, 1.0);
}

static VeilRect inspectorActionRect(VeilRect pr, int count, int index)
{
	int cols = (count <= 5 && pr.w >= 204.0) ? count : (count <= 4 ? count : (count + 1) / 2);
	if (cols < 1) { cols = 1; }
	int rows = (count + cols - 1) / cols;
	double btnSz = 32.0;
	double gap = 6.0;
	double totalH = (double)rows * btnSz + (double)(rows - 1) * gap;
	double startY = pr.y + pr.h - 32.0 - totalH;
	int r = index / cols;
	int cIdx = index % cols;
	int rowItems = (r == rows - 1 && (count % cols) != 0) ? (count % cols) : cols;
	double rowW = (double)rowItems * btnSz + (double)(rowItems - 1) * gap;
	double startX = pr.x + (pr.w - rowW) * 0.5;
	return (VeilRect){ startX + (double)cIdx * (btnSz + gap), startY + (double)r * (btnSz + gap), btnSz, btnSz };
}

void veilUiDrawInspectorActions(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilRect pr,
	const VeilUiInspectorAction *actions,
	int count,
	int hoveredIdx
)
{
	if (c == NULL || t == NULL || actions == NULL || count <= 0 || pr.w <= 40.0 || pr.h <= 120.0)
	{
		return;
	}
	VeilRect first = inspectorActionRect(pr, count, 0);
	veilCanvasFillRect(c, pr.x + 12.0, first.y - 10.0, pr.w - 24.0, 1.0, 0.0, t->border);

	for (int i = 0; i < count; i++)
	{
		VeilRect r = inspectorActionRect(pr, count, i);
		bool hov = (i == hoveredIdx && actions[i].enabled);
		veilUiDrawIconButton(c, t, r, actions[i].icon, 14.0, hov, actions[i].enabled, actions[i].danger);
		if (actions[i].active && !actions[i].danger)
		{
			veilCanvasStrokeRect(c, r.x, r.y, r.w, r.h, t->radiusSmall, 1.2, t->accent);
		}
	}

	if (hoveredIdx >= 0 && hoveredIdx < count && actions[hoveredIdx].tooltip[0] != '\0')
	{
		const char *lbl = corbanI18nGetCurrent(actions[hoveredIdx].tooltip);
		double lw = veilDrawMeasureText(c, t->fontFamily, 10.5, false, lbl);
		double lx = pr.x + (pr.w - lw) * 0.5;
		if (lx < pr.x + 8.0) { lx = pr.x + 8.0; }
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 10.5, false, t->textSecondary, lx, pr.y + pr.h - 10.0, pr.w - 16.0, lbl);
	}
}

int veilUiHitTestInspectorActions(
	VeilRect pr,
	const VeilUiInspectorAction *actions,
	int count,
	double mx,
	double my
)
{
	if (actions == NULL || count <= 0 || pr.w <= 40.0 || pr.h <= 120.0)
	{
		return -1;
	}
	for (int i = 0; i < count; i++)
	{
		if (actions[i].enabled && veilUiRectContains(inspectorActionRect(pr, count, i), mx, my))
		{
			return i;
		}
	}
	return -1;
}
