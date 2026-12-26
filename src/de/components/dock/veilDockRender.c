#include "components/dock/veilDockInternal.h"
#include "state/veilState.h"
#include "components/dock/veilDockMenu.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"

#include <X11/Xatom.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/shape.h>
#include <math.h>
#include <stdio.h>

static void updateDockBlurRect(VeilState *state, DockInstance *dock, int x, int y, int w, int h, int r)
{
	if (dock->win == None || state->display == NULL)
	{
		return;
	}
	if (dock->hasBlurProp &&
		x == dock->lastBlurX &&
		y == dock->lastBlurY &&
		w == dock->lastBlurW &&
		h == dock->lastBlurH &&
		r == dock->lastBlurR)
	{
		return;
	}

	dock->hasBlurProp = true;
	dock->lastBlurX = x;
	dock->lastBlurY = y;
	dock->lastBlurW = w;
	dock->lastBlurH = h;
	dock->lastBlurR = r;

	static Atom blurAtom = None;
	if (blurAtom == None)
	{
		blurAtom = XInternAtom(state->display, "_GELLIUM_BLUR_RECT", False);
	}

	unsigned long vals[5] = {
		(unsigned long)(x > 0 ? x : 0),
		(unsigned long)(y > 0 ? y : 0),
		(unsigned long)(w > 0 ? w : 0),
		(unsigned long)(h > 0 ? h : 0),
		(unsigned long)(r > 0 ? r : 0)
	};
	XChangeProperty(state->display, dock->win, blurAtom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)vals, 5);
}

static void clearDockInputShape(VeilState *state, DockInstance *dock)
{
	if (dock->inputShapeEmpty)
	{
		return;
	}
	dock->inputShapeEmpty = true;
	dock->lastShapeX = -1;
	dock->lastShapeY = -1;
	dock->lastShapeW = -1;
	dock->lastShapeH = -1;
	XserverRegion region = XFixesCreateRegion(state->display, NULL, 0);
	XFixesSetWindowShapeRegion(state->display, dock->win, ShapeInput, 0, 0, region);
	XFixesDestroyRegion(state->display, region);
}

static void updateDockInputShape(VeilState *state, DockInstance *dock, int x, int y, int w, int h)
{
	if (!dock->inputShapeEmpty && x == dock->lastShapeX && y == dock->lastShapeY && w == dock->lastShapeW && h == dock->lastShapeH)
	{
		return;
	}

	dock->inputShapeEmpty = false;
	dock->lastShapeX = x;
	dock->lastShapeY = y;
	dock->lastShapeW = w;
	dock->lastShapeH = h;

	XRectangle rect;
	rect.x = (short)x;
	rect.y = (short)y;
	rect.width = (unsigned short)(w > 0 ? w : 1);
	rect.height = (unsigned short)(h > 0 ? h : 1);

	XserverRegion region = XFixesCreateRegion(state->display, &rect, 1);
	XFixesSetWindowShapeRegion(state->display, dock->win, ShapeInput, 0, 0, region);
	XFixesDestroyRegion(state->display, region);
}

static void drawDockItemEntry(
	VeilState *state,
	DockInstance *dock,
	VeilCanvas *c,
	const VeilTokens *t,
	int i,
	double ix,
	double size,
	double iconBaseBottom,
	double pillY,
	double pillH,
	double form,
	bool clippingForm,
	double liftY,
	double angleRad
)
{
	const VeilDockItem *item = &dock->items[i];
	int itemCount = dock->itemCount;
	double bounceY = dock->bounceSpring[i].value * 16.0;
	double iy = iconBaseBottom - size - bounceY - liftY;

	double stagger = itemCount > 1 ? ((double)i / (double)(itemCount - 1)) * 0.30 : 0.0;
	double iconForm = clippingForm ? veilClamp((form - stagger) / 0.70, 0.0, 1.0) : 1.0;
	double drawSize = size * (0.45 + 0.55 * iconForm);
	double drawX = ix + (size - drawSize) * 0.5;
	double drawY = iy + (size - drawSize) * 0.5 + (1.0 - iconForm) * 14.0;

	dock->itemX[i] = ix;
	dock->itemY[i] = iy;
	dock->itemSize[i] = size;

	VeilImage *iconImg = veilDockItemsResolveImage(state, item);
	if (iconImg != NULL)
	{
		if (fabs(angleRad) > 1e-4)
		{
			veilCanvasImageRotated(c, iconImg, drawX, drawY, drawSize, drawSize, 0.0, 1.0, angleRad);
		}
		else
		{
			veilDrawImageScaled(c, iconImg, drawX, drawY, drawSize);
		}
	}
	else
	{
		veilDrawFallbackAppIcon(c, t, item->label, drawX, drawY, drawSize);
	}

	if (item->isRunning && liftY <= 0.1)
	{
		int dots = item->windowCount > 0 ? item->windowCount : 1;
		if (dots > 4)
		{
			dots = 4;
		}
		if (dots == 1)
		{
			double dotW = (item->isActive ? 14.0 : 5.0) * iconForm;
			double dotH = 3.5;
			if (dotW > 0.5)
			{
				veilCanvasFillRect(
					c,
					ix + (size - dotW) * 0.5,
					pillY + pillH - 7.5,
					dotW,
					dotH,
					dotH * 0.5,
					item->isActive ? t->accent : t->textSecondary
				);
			}
		}
		else
		{
			double dotD = 4.5 * iconForm;
			double dotGap = 3.5;
			double totalW = (double)dots * dotD + (double)(dots - 1) * dotGap;
			double dx = ix + (size - totalW) * 0.5;
			for (int d = 0; d < dots; d++)
			{
				VeilColor dCol = (d == 0 && item->isActive) ? t->accent : t->textSecondary;
				veilCanvasFillRect(c, dx, pillY + pillH - 8.0, dotD, dotD, dotD * 0.5, dCol);
				dx += dotD + dotGap;
			}
		}
	}
}

void veilDockRenderInstance(VeilState *state, DockInstance *dock)
{
	if (dock->target == NULL)
	{
		return;
	}

	int itemCount = dock->itemCount;
	VeilDockItem *items = dock->items;

	VeilCanvas *c = veilRenderTargetBegin(dock->target);
	if (c == NULL)
	{
		return;
	}

	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });

	if (dock->fullscreenSuppressed || dock->formSpring.value <= 0.01)
	{
		clearDockInputShape(state, dock);
		updateDockBlurRect(state, dock, 0, 0, 0, 0, 0);
		veilRenderTargetEnd(dock->target, c);
		return;
	}

	const VeilTokens *t = &state->tokens;
	double baseSize = (double)state->config.dockIconSize;
	double gap = 10.0;
	double padX = 14.0;
	double padY = 10.0;
	double bottomMargin = 8.0;

	double totalContentW = 0.0;
	for (int i = 0; i < itemCount; i++)
	{
		if (i > 0)
		{
			totalContentW += gap;
		}

		totalContentW += items[i].isSeparator ? 10.0 : (baseSize * dock->scaleSpring[i].value);
	}

	if (totalContentW < baseSize)
	{
		totalContentW = baseSize;
	}

	double form = veilClamp(dock->formSpring.value, 0.0, 1.0);
	double invite = veilClamp(dock->dropInviteSpring.value, 0.0, 1.0);
	double fullPillW = totalContentW + padX * 2.0 + invite * (baseSize + 14.0);
	double minPillW = baseSize + padX * 2.0;
	if (minPillW > fullPillW)
	{
		minPillW = fullPillW;
	}
	double pillW = minPillW + (fullPillW - minPillW) * form;
	double pillH = baseSize + padY * 2.0 + 4.0 + invite * 6.0;
	double hiddenOffset = dock->hideSpring.value * (pillH + bottomMargin + 16.0);
	double fullPillX = ((double)dock->winW - fullPillW) * 0.5;
	double pillX = ((double)dock->winW - pillW) * 0.5;
	double pillY = (double)dock->winH - pillH - bottomMargin + hiddenOffset;

	dock->pillX = pillX;
	dock->pillY = pillY;
	dock->pillW = pillW;
	dock->pillH = pillH;

	if (dock->hideSpring.value > 0.92)
	{
		updateDockInputShape(state, dock, 0, dock->winH - 10, dock->winW, 10);
	}
	else if (dock->dragActive)
	{
		updateDockInputShape(state, dock, 0, 0, dock->winW, dock->winH);
	}
	else
	{
		int sx = (int)floor(pillX - 8.0);
		int sy = (int)floor(pillY - 38.0);
		int sw = (int)ceil(pillW + 16.0);
		int sh = (int)ceil(pillH + 46.0);
		if (sx < 0)
		{
			sx = 0;
		}

		if (sy < 0)
		{
			sy = 0;
		}

		updateDockInputShape(state, dock, sx, sy, sw, sh);
	}

	if (pillY >= (double)dock->winH)
	{
		updateDockBlurRect(state, dock, 0, 0, 0, 0, 0);
	}
	else
	{
		updateDockBlurRect(
			state,
			dock,
			(int)floor(pillX + 0.5),
			(int)floor(pillY + 0.5),
			(int)floor(pillW + 0.5),
			(int)floor(pillH + 0.5),
			(int)floor(t->radiusLarge + 0.5)
		);
	}

	veilDrawGlassPanel(c, t, pillX, pillY, pillW, pillH, t->radiusLarge, t->dockSurface);
	if (invite > 0.02)
	{
		veilCanvasStrokeRect(c, pillX + 0.5, pillY + 0.5, pillW - 1.0, pillH - 1.0, t->radiusLarge, 1.5, veilColorAlpha(t->accent, 0.55 * invite));
	}

	bool clippingForm = form < 0.995;
	if (clippingForm)
	{
		veilCanvasPushClip(c, pillX + 2.0, 0.0, fmax(0.0, pillW - 4.0), (double)dock->winH);
	}

	double curX = fullPillX + padX;
	double iconBaseBottom = pillY + pillH - padY - 4.0;
	dock->hoveredIndex = -1;

	bool dragging = (dock->dragActive && dock->dragIndex >= 0 && dock->dragIndex < itemCount && items[dock->dragIndex].isPinned);
	double slotX[VEIL_DOCK_MAX_ITEMS];
	double slotSize[VEIL_DOCK_MAX_ITEMS];

	double slotBaseX = fullPillX + padX;
	for (int i = 0; i < itemCount; i++)
	{
		if (i > 0)
		{
			curX += gap;
			slotBaseX += gap;
		}

		if (items[i].isSeparator)
		{
			slotX[i] = curX;
			slotSize[i] = 10.0;
			dock->slotCenterX[i] = slotBaseX + 5.0;
			double lineX = curX + 5.0;
			veilCanvasLine(c, lineX, pillY + 14.0, lineX, pillY + pillH - 14.0, 1.2, t->border);
			curX += 10.0;
			slotBaseX += 10.0;
			continue;
		}

		double size = baseSize * dock->scaleSpring[i].value;
		slotX[i] = curX;
		slotSize[i] = size;
		dock->slotCenterX[i] = slotBaseX + baseSize * 0.5;

		if (!dragging &&
			dock->pointerInside &&
			dock->localMouseX >= curX - gap * 0.5 - 2.0 &&
			dock->localMouseX <= curX + size + gap * 0.5 + 2.0 &&
			dock->localMouseY >= pillY - 24.0 &&
			dock->localMouseY <= (double)dock->winH)
		{
			dock->hoveredIndex = i;
		}

		curX += size;
		slotBaseX += baseSize;
	}

	for (int i = 0; i < itemCount; i++)
	{
		if (items[i].isSeparator || (dragging && i == dock->dragIndex))
		{
			continue;
		}
		double drawAtX = slotX[i] + dock->offsetXSpring[i].value;
		drawDockItemEntry(state, dock, c, t, i, drawAtX, slotSize[i], iconBaseBottom, pillY, pillH, form, clippingForm, 0.0, 0.0);
	}

	if (dragging)
	{
		int di = dock->dragIndex;
		double dragX = dock->dragPhysics.x - slotSize[di] * 0.5;
		double liftY = (iconBaseBottom - slotSize[di]) - (dock->dragPhysics.y - slotSize[di] * 0.5);
		if (liftY < 0.0)
		{
			liftY = 0.0;
		}
		if (dock->dragOutside)
		{
			veilCanvasSetAlpha(c, 0.55);
		}
		double angleRad = dock->dragPhysics.angleDeg * (3.14159265358979323846 / 180.0);
		drawDockItemEntry(state, dock, c, t, di, dragX, slotSize[di], iconBaseBottom, pillY, pillH, form, clippingForm, liftY, angleRad);
		if (dock->dragOutside)
		{
			veilCanvasSetAlpha(c, 1.0);
			double bx = dragX + slotSize[di] - 10.0;
			double by = (dock->dragPhysics.y - slotSize[di] * 0.5) - 2.0;
			veilCanvasFillCircle(c, bx, by, 9.0, t->danger);
			veilDrawIcon(c, VEIL_ICON_CLOSE, bx, by, 8.0, t->accentText);
		}
	}

	if (invite > 0.05 && form > 0.8)
	{
		double slotSz = baseSize * (0.85 + 0.15 * invite);
		double slotXPos = fullPillX + fullPillW - padX - slotSz;
		double slotYPos = iconBaseBottom - slotSz - (baseSize - slotSz) * 0.5;
		veilCanvasFillStrokeRect(
			c,
			slotXPos,
			slotYPos,
			slotSz,
			slotSz,
			t->radiusMedium,
			veilColorAlpha(t->accent, 0.16 * invite),
			1.5,
			veilColorAlpha(t->accent, 0.65 * invite)
		);
		veilDrawIcon(c, VEIL_ICON_PLUS, slotXPos + slotSz * 0.5, slotYPos + slotSz * 0.5, 16.0, veilColorAlpha(t->accent, 0.9 * invite));
	}

	double hintAlpha = veilClamp(dock->superHintSpring.value, 0.0, 1.0);
	if (hintAlpha > 0.02 && !dragging)
	{
		int slot = 0;
		for (int i = 0; i < itemCount; i++)
		{
			if (items[i].isSeparator)
			{
				continue;
			}
			slot++;
			if (slot > 10)
			{
				break;
			}
			int dispNum = (slot == 10) ? 0 : slot;
			char numStr[4];
			snprintf(numStr, sizeof(numStr), "%d", dispNum);
			double ix = slotX[i] + dock->offsetXSpring[i].value;
			double sz = slotSize[i];
			double bw = 18.0;
			double bh = 18.0;
			double bx = ix + (sz - bw) * 0.5;
			double by = iconBaseBottom - bh * 0.65;
			veilCanvasFillStrokeRect(
				c,
				bx,
				by,
				bw,
				bh,
				6.0,
				veilColorAlpha(t->panelSurface, 0.94 * hintAlpha),
				1.2,
				veilColorAlpha(t->accent, 0.9 * hintAlpha)
			);
			double tw = veilDrawMeasureTextPlain(c, t->fontFamily, 11.0, true, numStr);
			veilDrawTextPlain(
				c,
				t->fontFamily,
				11.0,
				true,
				veilColorAlpha(t->textPrimary, hintAlpha),
				bx + (bw - tw) * 0.5,
				by + 13.0,
				numStr
			);
		}
	}

	if (clippingForm)
	{
		veilCanvasPopClip(c);
	}

	if (!dragging && !veilDockMenuIsOpen() && dock->winW >= 600 && dock->hoveredIndex >= 0 && dock->hoveredIndex < itemCount && dock->hideSpring.value < 0.2)
	{
		const VeilDockItem *hItem = &items[dock->hoveredIndex];
		veilUiDrawTooltip(
			c,
			t,
			dock->itemX[dock->hoveredIndex],
			dock->itemSize[dock->hoveredIndex],
			dock->itemY[dock->hoveredIndex],
			(double)dock->winW,
			hItem->label
		);
	}

	VeilCursorKind desiredCursor = (dock->hoveredIndex >= 0 && dock->hideSpring.value < 0.25) ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT;
	if (desiredCursor != dock->lastCursor)
	{
		dock->lastCursor = desiredCursor;
		veilX11SetWindowCursor(state, dock->win, desiredCursor);
	}

	veilRenderTargetEnd(dock->target, c);
}

void veilDockRenderAll(VeilState *state)
{
	for (int i = 0; i < gDockCount; i++)
	{
		veilDockRenderInstance(state, &gDocks[i]);
	}
	veilDockMenuRender(state);

	XFlush(state->display);
}
