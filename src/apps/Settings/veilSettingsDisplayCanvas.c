#include "veilSettingsDisplaysInternal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CAM_ZOOM_MIN 0.025
#define CAM_ZOOM_MAX 0.28

static void computePlanBounds(const VeilDisplayPlan *plan, double *minXOut, double *minYOut, double *spanWOut, double *spanHOut)
{
	if (plan == NULL || plan->outputCount <= 0)
	{
		*minXOut = 0.0;
		*minYOut = 0.0;
		*spanWOut = 1920.0;
		*spanHOut = 1080.0;
		return;
	}

	double minX = 1e9;
	double minY = 1e9;
	double maxX = -1e9;
	double maxY = -1e9;

	for (int i = 0; i < plan->outputCount; i++)
	{
		int ew = 0;
		int eh = 0;
		veilDisplayEffectiveSize(&plan->outputs[i], &ew, &eh);
		double x0 = (double)plan->outputs[i].x;
		double y0 = (double)plan->outputs[i].y;
		double x1 = x0 + (double)ew;
		double y1 = y0 + (double)eh;
		if (x0 < minX)
		{
			minX = x0;
		}
		if (y0 < minY)
		{
			minY = y0;
		}
		if (x1 > maxX)
		{
			maxX = x1;
		}
		if (y1 > maxY)
		{
			maxY = y1;
		}
	}

	double spanW = maxX - minX;
	double spanH = maxY - minY;
	if (spanW < 640.0)
	{
		spanW = 640.0;
	}
	if (spanH < 480.0)
	{
		spanH = 480.0;
	}

	*minXOut = minX;
	*minYOut = minY;
	*spanWOut = spanW;
	*spanHOut = spanH;
}

static void getHudButtonRects(double cx, double cy, double cw, VeilRect *outRects)
{
	double h = 24.0;
	double btnW = 24.0;
	double fitW = 36.0;
	double gap = 4.0;
	double pad = 8.0;
	double totalW = btnW * 2.0 + fitW + gap * 2.0;
	double sx = cx + cw - pad - totalW;
	double sy = cy + pad;

	outRects[0] = (VeilRect){ sx, sy, btnW, h };
	outRects[1] = (VeilRect){ sx + btnW + gap, sy, fitW, h };
	outRects[2] = (VeilRect){ sx + btnW + gap + fitW + gap, sy, btnW, h };
}

static int hitTestHud(double cx, double cy, double cw, double mx, double my)
{
	VeilRect rects[3];
	getHudButtonRects(cx, cy, cw, rects);
	for (int i = 0; i < 3; i++)
	{
		if (veilUiRectContains(rects[i], mx, my))
		{
			return i;
		}
	}
	return -1;
}

static void outputScreenRect(const VeilDisplayOutput *out, const VeilDisplayCamera *cam, double cx, double cy, double cw, double ch, double *rx, double *ry, double *rw, double *rh)
{
	int ew = 0;
	int eh = 0;
	veilDisplayEffectiveSize(out, &ew, &eh);
	double midX = cx + cw * 0.5;
	double midY = cy + ch * 0.5;
	double zoom = cam->zoom.value;
	*rx = midX + ((double)out->x - cam->centerX.value) * zoom;
	*ry = midY + ((double)out->y - cam->centerY.value) * zoom;
	*rw = (double)ew * zoom;
	*rh = (double)eh * zoom;
}

static int hitTestOutput(const VeilDisplayPlan *plan, const VeilDisplayCamera *cam, double cx, double cy, double cw, double ch, double mx, double my)
{
	for (int i = plan->outputCount - 1; i >= 0; i--)
	{
		double rx = 0.0;
		double ry = 0.0;
		double rw = 0.0;
		double rh = 0.0;
		outputScreenRect(&plan->outputs[i], cam, cx, cy, cw, ch, &rx, &ry, &rw, &rh);
		if (mx >= rx && mx <= rx + rw && my >= ry && my <= ry + rh)
		{
			return i;
		}
	}
	return -1;
}

void veilDisplayCameraInit(VeilDisplayCamera *cam)
{
	memset(cam, 0, sizeof(*cam));
	cam->hoveredOutput = -1;
	cam->hoveredHudBtn = -1;
	cam->dragOutputIdx = -1;
	veilSpringInit(&cam->centerX, 960.0, 340.0, 30.0);
	veilSpringInit(&cam->centerY, 540.0, 340.0, 30.0);
	veilSpringInit(&cam->zoom, 0.08, 340.0, 30.0);
}

void veilDisplayCameraFit(VeilDisplayCamera *cam, const VeilDisplayPlan *plan, double cw, double ch, bool immediate)
{
	double minX = 0.0;
	double minY = 0.0;
	double spanW = 0.0;
	double spanH = 0.0;
	computePlanBounds(plan, &minX, &minY, &spanW, &spanH);

	double padX = 48.0;
	double padY = 40.0;
	double sx = (cw - padX) / spanW;
	double sy = (ch - padY) / spanH;
	double z = veilClamp(sx < sy ? sx : sy, CAM_ZOOM_MIN, 0.16);

	cam->centerX.target = minX + spanW * 0.5;
	cam->centerY.target = minY + spanH * 0.5;
	cam->zoom.target = z;

	if (immediate || !cam->initialized)
	{
		cam->centerX.value = cam->centerX.target;
		cam->centerX.velocity = 0.0;
		cam->centerY.value = cam->centerY.target;
		cam->centerY.velocity = 0.0;
		cam->zoom.value = cam->zoom.target;
		cam->zoom.velocity = 0.0;
		cam->initialized = true;
	}
}

bool veilDisplayCameraUpdate(VeilDisplayCamera *cam, double dt, bool reducedMotion)
{
	if (!cam->initialized || cam->panning || cam->draggingMonitor)
	{
		return false;
	}

	bool a = veilSpringStep(&cam->centerX, dt, reducedMotion);
	bool b = veilSpringStep(&cam->centerY, dt, reducedMotion);
	bool c = veilSpringStep(&cam->zoom, dt, reducedMotion);
	return a || b || c;
}

void veilDisplayCameraZoomAt(VeilDisplayCamera *cam, double cx, double cy, double cw, double ch, double mx, double my, int deltaSteps)
{
	if (deltaSteps == 0)
	{
		return;
	}

	double oldZoom = cam->zoom.value > 0.001 ? cam->zoom.value : 0.08;
	double factor = deltaSteps < 0 ? 1.15 : (1.0 / 1.15);
	double newZoom = veilClamp(oldZoom * factor, CAM_ZOOM_MIN, CAM_ZOOM_MAX);
	double midX = cx + cw * 0.5;
	double midY = cy + ch * 0.5;
	double worldX = cam->centerX.value + (mx - midX) / oldZoom;
	double worldY = cam->centerY.value + (my - midY) / oldZoom;

	cam->zoom.target = newZoom;
	cam->zoom.value = newZoom;
	cam->zoom.velocity = 0.0;
	cam->centerX.target = worldX - (mx - midX) / newZoom;
	cam->centerX.value = cam->centerX.target;
	cam->centerX.velocity = 0.0;
	cam->centerY.target = worldY - (my - midY) / newZoom;
	cam->centerY.value = cam->centerY.target;
	cam->centerY.velocity = 0.0;
}

void veilDisplayCameraStepZoom(VeilDisplayCamera *cam, int deltaSteps, bool reducedMotion)
{
	double factor = deltaSteps > 0 ? 1.22 : (1.0 / 1.22);
	cam->zoom.target = veilClamp(cam->zoom.target * factor, CAM_ZOOM_MIN, CAM_ZOOM_MAX);
	if (reducedMotion)
	{
		cam->zoom.value = cam->zoom.target;
		cam->zoom.velocity = 0.0;
	}
}

void veilDisplayCameraRender(VeilCanvas *c, const VeilTokens *t, const VeilDisplayPlan *plan, const VeilDisplayCamera *cam, double cx, double cy, double cw, double ch)
{
	veilCanvasFillStrokeRect(c, cx, cy, cw, ch, t->radiusMedium, veilColorAlpha(t->barSurface, 0.94), 1.0, t->border);
	veilCanvasPushClip(c, cx + 1.0, cy + 1.0, cw - 2.0, ch - 2.0);

	double midX = cx + cw * 0.5;
	double midY = cy + ch * 0.5;
	double originX = midX - cam->centerX.value * cam->zoom.value;
	double originY = midY - cam->centerY.value * cam->zoom.value;
	VeilColor axisCol = veilColorAlpha(t->hairline, 0.22);
	veilCanvasLine(c, originX - 8.0, originY, originX + 8.0, originY, 1.0, axisCol);
	veilCanvasLine(c, originX, originY - 8.0, originX, originY + 8.0, 1.0, axisCol);

	for (int pass = 0; pass < 2; pass++)
	{
		for (int i = 0; i < plan->outputCount; i++)
		{
			bool sel = (i == plan->selectedIndex);
			if ((pass == 0 && sel) || (pass == 1 && !sel))
			{
				continue;
			}

			const VeilDisplayOutput *out = &plan->outputs[i];
			double rx = 0.0;
			double ry = 0.0;
			double rw = 0.0;
			double rh = 0.0;
			outputScreenRect(out, cam, cx, cy, cw, ch, &rx, &ry, &rw, &rh);

			bool hov = (i == cam->hoveredOutput);
			VeilColor fillCol = out->enabled
				? (sel ? t->controlSurface : (hov ? veilColorLerp(t->cardSurface, t->controlSurface, 0.45) : t->cardSurface))
				: veilColorAlpha(t->panelSurface, 0.48);
			VeilColor borderCol = sel ? t->accent : (hov ? veilColorLerp(t->border, t->accent, 0.45) : t->border);
			double borderW = sel ? 2.2 : 1.1;

			if (out->enabled)
			{
				veilCanvasFillStrokeRect(c, rx + 1.0, ry + 1.0, rw - 2.0, rh - 2.0, 9.0, fillCol, borderW, borderCol);
			}
			else
			{
				veilCanvasFillRect(c, rx + 1.0, ry + 1.0, rw - 2.0, rh - 2.0, 9.0, fillCol);
				veilCanvasStrokeDashedRect(c, rx + 1.0, ry + 1.0, rw - 2.0, rh - 2.0, 9.0, borderW, 5.0, borderCol);
			}

			if (rw >= 38.0 && rh >= 32.0)
			{
				int ew = 0;
				int eh = 0;
				veilDisplayEffectiveSize(out, &ew, &eh);
				double nameW = veilDrawMeasureText(c, t->fontFamily, 12.0, true, out->name);
				double maxW = rw - 14.0;
				double nx = rx + (rw - (nameW < maxW ? nameW : maxW)) * 0.5;
				double ny = ry + rh * 0.42;
				VeilColor titleCol = out->enabled ? t->textPrimary : t->textSecondary;
				veilDrawTextEllipsized(c, t->fontFamily, 12.0, true, titleCol, nx, ny, maxW, out->name);

				if (rh >= 48.0)
				{
					char resBuf[48];
					if (cam->draggingMonitor && i == cam->dragOutputIdx)
					{
						snprintf(resBuf, sizeof(resBuf), "(%d, %d)", out->x, out->y);
					}
					else
					{
						snprintf(resBuf, sizeof(resBuf), "%dx%d", ew, eh);
					}
					double resW = veilDrawMeasureText(c, t->fontFamily, 10.5, false, resBuf);
					double rtx = rx + (rw - (resW < maxW ? resW : maxW)) * 0.5;
					veilDrawTextEllipsized(c, t->fontFamily, 10.5, false, t->textSecondary, rtx, ny + 15.0, maxW, resBuf);
				}

				if ((out->isPrimary && out->enabled) || !out->enabled)
				{
					const char *tag = out->enabled ? "Primary" : "Off";
					double tagW = veilDrawMeasureText(c, t->fontFamily, 9.5, true, tag) + 12.0;
					if (tagW <= rw - 10.0 && rh >= 64.0)
					{
						double bx = rx + (rw - tagW) * 0.5;
						double by = ry + rh - 22.0;
						veilUiDrawBadge(
							c,
							t,
							bx,
							by,
							tagW,
							15.0,
							5.0,
							out->enabled ? t->accent : t->controlSurface,
							(VeilColor){ 0.0, 0.0, 0.0, 0.0 },
							out->enabled ? t->accentText : t->textSecondary,
							t->fontFamily,
							9.5,
							true,
							tag
						);
					}
				}
			}
		}
	}

	VeilRect hudRects[3];
	getHudButtonRects(cx, cy, cw, hudRects);
	static const char *hudLabels[3] = { "-", "Fit", "+" };
	for (int i = 0; i < 3; i++)
	{
		veilUiDrawButton(c, t, hudRects[i], hudLabels[i], VEIL_BTN_SUBTLE, false, VEIL_ICON_LOGO, cam->hoveredHudBtn == i, false);
	}

	veilCanvasPopClip(c);
}

bool veilDisplayCameraMouseDown(VeilDisplayCamera *cam, VeilDisplayPlan *plan, double cx, double cy, double cw, double ch, double mx, double my, unsigned int button, bool reducedMotion)
{
	int hudHit = hitTestHud(cx, cy, cw, mx, my);
	if (button == 1 && hudHit >= 0)
	{
		if (hudHit == 0)
		{
			veilDisplayCameraStepZoom(cam, -1, reducedMotion);
		}
		else if (hudHit == 1)
		{
			veilDisplayCameraFit(cam, plan, cw, ch, reducedMotion);
		}
		else
		{
			veilDisplayCameraStepZoom(cam, 1, reducedMotion);
		}
		return true;
	}

	int hit = (button == 1) ? hitTestOutput(plan, cam, cx, cy, cw, ch, mx, my) : -1;
	if (hit >= 0)
	{
		plan->selectedIndex = hit;
		if (plan->outputs[hit].enabled && veilDisplayActiveCount(plan) > 1)
		{
			cam->draggingMonitor = true;
			cam->dragOutputIdx = hit;
			cam->dragStartMouseX = mx;
			cam->dragStartMouseY = my;
			cam->dragStartPosX = plan->outputs[hit].x;
			cam->dragStartPosY = plan->outputs[hit].y;
		}
		return true;
	}

	cam->panning = true;
	cam->panStartMouseX = mx;
	cam->panStartMouseY = my;
	cam->panStartCamX = cam->centerX.value;
	cam->panStartCamY = cam->centerY.value;
	return true;
}

bool veilDisplayCameraMouseMove(VeilDisplayCamera *cam, VeilDisplayPlan *plan, double cx, double cy, double cw, double ch, double mx, double my)
{
	if (cam->panning)
	{
		double zoom = cam->zoom.value > 0.001 ? cam->zoom.value : 0.08;
		double nx = cam->panStartCamX - (mx - cam->panStartMouseX) / zoom;
		double ny = cam->panStartCamY - (my - cam->panStartMouseY) / zoom;
		cam->centerX.value = nx;
		cam->centerX.target = nx;
		cam->centerX.velocity = 0.0;
		cam->centerY.value = ny;
		cam->centerY.target = ny;
		cam->centerY.velocity = 0.0;
		return true;
	}

	if (cam->draggingMonitor)
	{
		if (cam->dragOutputIdx < 0 || cam->dragOutputIdx >= plan->outputCount)
		{
			return false;
		}

		double invZoom = cam->zoom.value > 0.005 ? (1.0 / cam->zoom.value) : 12.0;
		int rawX = cam->dragStartPosX + (int)((mx - cam->dragStartMouseX) * invZoom);
		int rawY = cam->dragStartPosY + (int)((my - cam->dragStartMouseY) * invZoom);
		int snappedX = rawX;
		int snappedY = rawY;
		veilDisplaySnapPosition(plan, cam->dragOutputIdx, rawX, rawY, &snappedX, &snappedY);

		if (snappedX != plan->outputs[cam->dragOutputIdx].x || snappedY != plan->outputs[cam->dragOutputIdx].y)
		{
			plan->outputs[cam->dragOutputIdx].x = snappedX;
			plan->outputs[cam->dragOutputIdx].y = snappedY;
			plan->dirty = true;
			plan->statusMessage[0] = '\0';
			plan->statusIsError = false;
			return true;
		}
		return false;
	}

	int nextHud = (mx >= cx && mx <= cx + cw && my >= cy && my <= cy + ch) ? hitTestHud(cx, cy, cw, mx, my) : -1;
	int nextOut = (nextHud < 0 && mx >= cx && mx <= cx + cw && my >= cy && my <= cy + ch) ? hitTestOutput(plan, cam, cx, cy, cw, ch, mx, my) : -1;
	bool changed = (nextHud != cam->hoveredHudBtn) || (nextOut != cam->hoveredOutput);
	cam->hoveredHudBtn = nextHud;
	cam->hoveredOutput = nextOut;
	return changed;
}

bool veilDisplayCameraMouseUp(VeilDisplayCamera *cam, VeilDisplayPlan *plan)
{
	if (cam->panning)
	{
		cam->panning = false;
		return true;
	}
	if (cam->draggingMonitor)
	{
		cam->draggingMonitor = false;
		cam->dragOutputIdx = -1;
		veilDisplayNormalizePositions(plan);
		return true;
	}
	return false;
}

VeilCursorKind veilDisplayCameraCursorAt(const VeilDisplayPlan *plan, const VeilDisplayCamera *cam, double cx, double cy, double cw, double ch, double mx, double my)
{
	if (cam->panning || cam->draggingMonitor)
	{
		return VEIL_CURSOR_GRABBING;
	}
	if (mx < cx || mx > cx + cw || my < cy || my > cy + ch)
	{
		return VEIL_CURSOR_DEFAULT;
	}
	if (hitTestHud(cx, cy, cw, mx, my) >= 0)
	{
		return VEIL_CURSOR_HAND;
	}
	int hit = hitTestOutput(plan, cam, cx, cy, cw, ch, mx, my);
	if (hit >= 0)
	{
		if (plan->outputs[hit].enabled && veilDisplayActiveCount(plan) > 1)
		{
			return VEIL_CURSOR_GRAB;
		}
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_GRAB;
}
