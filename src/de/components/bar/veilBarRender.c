#include "components/bar/veilBarInternal.h"
#include "state/veilState.h"
#include "components/dock/veilDockItems.h"
#include "renderer/veilRenderer.h"
#include "services/tray/veilTray.h"
#include "ui/veilUi.h"

#include <X11/Xatom.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void updateBarBlurRect(VeilState *state, BarInstance *bar, int x, int y, int w, int h, int r)
{
	if (bar->win == None || state->display == NULL)
	{
		return;
	}
	if (bar->hasBlurProp &&
		x == bar->lastBlurX &&
		y == bar->lastBlurY &&
		w == bar->lastBlurW &&
		h == bar->lastBlurH &&
		r == bar->lastBlurR)
	{
		return;
	}

	bar->hasBlurProp = true;
	bar->lastBlurX = x;
	bar->lastBlurY = y;
	bar->lastBlurW = w;
	bar->lastBlurH = h;
	bar->lastBlurR = r;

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
	XChangeProperty(state->display, bar->win, blurAtom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)vals, 5);
}

static void addHit(BarInstance *bar, BarHitKind kind, int index, Window winId, double x, double y, double w, double h)
{
	if (bar->hitCount >= 32)
	{
		return;
	}

	BarHitBox *hb = &bar->hits[bar->hitCount++];
	hb->kind = kind;
	hb->index = index;
	hb->windowId = winId;
	hb->x = x;
	hb->y = y;
	hb->w = w;
	hb->h = h;
}

static void renderMobileBar(
	VeilState *state,
	BarInstance *bar,
	VeilCanvas *c,
	double padX,
	double padY,
	double w,
	double h,
	BarHitKind prevHoveredKind,
	int prevHoveredIndex
)
{
	const VeilTokens *t = &state->tokens;
	double btnY = padY + 4.0;
	double btnH = h - 8.0;
	double midY = padY + h * 0.5;
	double textBase = midY + 4.5;

	double rx = padX + w - 8.0;
	double ctrlW = 28.0;
	rx -= ctrlW;
	if (prevHoveredKind == BAR_HIT_CONTROL)
	{
		veilCanvasFillRect(c, rx, btnY, ctrlW, btnH, 7.0, t->hoverSurface);
	}
	veilDrawIcon(c, VEIL_ICON_SLIDERS, rx + ctrlW * 0.5, midY, 13.5, t->textPrimary);
	addHit(bar, BAR_HIT_CONTROL, 0, None, rx, btnY, ctrlW, btnH);
	rx -= 4.0;

	if (state->metrics.hasBattery)
	{
		char batStr[16];
		snprintf(batStr, sizeof(batStr), "%d%%", state->metrics.batteryPercent);
		double bw = veilDrawMeasureText(c, t->fontFamily, 11.5, false, batStr) + 28.0;
		rx -= bw;
		veilDrawBatteryIcon(c, rx + 2.0, midY - 5.0, 20.0, 10.0, state->metrics.batteryPercent, state->metrics.batteryCharging, t->textPrimary, t->success);
		veilDrawText(c, t->fontFamily, 11.5, false, t->textPrimary, rx + 25.0, textBase - 0.5, batStr);
		rx -= 6.0;
	}

	double volW = 26.0;
	rx -= volW;
	if (prevHoveredKind == BAR_HIT_VOLUME)
	{
		veilCanvasFillRect(c, rx, btnY, volW, btnH, 7.0, t->hoverSurface);
	}
	veilDrawVolumeIcon(c, rx + volW * 0.5, midY, 13.5, state->metrics.volumePercent, state->metrics.volumeMuted, t->textPrimary, t->textSecondary, t->accent);
	addHit(bar, BAR_HIT_VOLUME, 0, None, rx, btnY, volW, btnH);
	rx -= 2.0;

	double netW = 26.0;
	rx -= netW;
	if (prevHoveredKind == BAR_HIT_NETWORK)
	{
		veilCanvasFillRect(c, rx, btnY, netW, btnH, 7.0, t->hoverSurface);
	}
	veilDrawNetworkIcon(c, rx + netW * 0.5, midY, 13.5, (int)state->metrics.networkKind, state->metrics.wifiSignal, t->textPrimary, t->textSecondary);
	addHit(bar, BAR_HIT_NETWORK, 0, None, rx, btnY, netW, btnH);

	rx -= 2.0;
	double searchW = 26.0;
	rx -= searchW;
	if (prevHoveredKind == BAR_HIT_SEARCH)
	{
		veilCanvasFillRect(c, rx, btnY, searchW, btnH, 7.0, t->hoverSurface);
	}
	veilDrawIcon(c, VEIL_ICON_SEARCH, rx + searchW * 0.5, midY, 13.0, t->textPrimary);
	addHit(bar, BAR_HIT_SEARCH, 0, None, rx, btnY, searchW, btnH);

	double x = padX + 10.0;
	double clockW = veilDrawMeasureTextPlain(c, t->fontFamily, 13.0, true, state->metrics.clockText);
	if (prevHoveredKind == BAR_HIT_CONTROL)
	{
		veilCanvasFillRect(c, x - 4.0, btnY, clockW + 8.0, btnH, 7.0, t->hoverSurface);
	}
	veilDrawTextPlain(c, t->fontFamily, 13.0, true, t->textPrimary, x, textBase, state->metrics.clockText);
	addHit(bar, BAR_HIT_CONTROL, 1, None, x - 4.0, btnY, clockW + 8.0, btnH);
	x += clockW + 10.0;

	if (state->notificationCount > 0 && x + 26.0 < rx - 6.0)
	{
		char nbuf[16];
		if (state->notificationCount > 9)
		{
			snprintf(nbuf, sizeof(nbuf), "9+");
		}
		else
		{
			snprintf(nbuf, sizeof(nbuf), "%d", state->notificationCount);
		}
		double nw = veilDrawMeasureTextPlain(c, t->monoFamily, 10.5, true, nbuf) + 12.0;
		if (nw < 20.0)
		{
			nw = 20.0;
		}
		double ny = midY - 9.0;
		veilCanvasFillRect(c, x, ny, nw, 18.0, 9.0, prevHoveredKind == BAR_HIT_NOTIFY ? t->textPrimary : t->accent);
		double tw = veilDrawMeasureTextPlain(c, t->monoFamily, 10.5, true, nbuf);
		veilDrawTextPlain(c, t->monoFamily, 10.5, true, t->accentText, x + (nw - tw) * 0.5, ny + 12.5, nbuf);
		addHit(bar, BAR_HIT_NOTIFY, 0, None, x, btnY, nw, btnH);
		x += nw + 8.0;
	}

	VeilDockItem items[VEIL_DOCK_MAX_ITEMS];
	int itemCount = 0;
	veilDockItemsBuildForMonitor(state, bar->monitorIndex, items, &itemCount);
	int drawnApps = 0;
	for (int i = 0; i < itemCount && drawnApps < 5; i++)
	{
		if (items[i].isSeparator || !items[i].isRunning || items[i].windowId == None)
		{
			continue;
		}
		if (x + 22.0 > rx - 6.0)
		{
			break;
		}
		if (prevHoveredKind == BAR_HIT_APP && prevHoveredIndex == drawnApps)
		{
			veilCanvasFillRect(c, x, btnY, 22.0, btnH, 6.0, t->hoverSurface);
		}
		VeilImage *img = veilDockItemsResolveImage(state, &items[i]);
		if (img != NULL)
		{
			veilCanvasImage(c, img, x + 3.0, midY - 8.0, 16.0, 16.0, 4.0, 1.0);
		}
		else
		{
			char ch[2] = { items[i].label[0] != '\0' ? items[i].label[0] : '?', '\0' };
			veilCanvasFillStrokeRect(c, x + 3.0, midY - 8.0, 16.0, 16.0, 4.0, t->controlSurface, 1.0, t->border);
			double cw = veilDrawMeasureTextPlain(c, t->fontFamily, 10.0, true, ch);
			veilDrawTextPlain(c, t->fontFamily, 10.0, true, t->textPrimary, x + 11.0 - cw * 0.5, midY + 3.5, ch);
		}
		if (items[i].isActive)
		{
			veilCanvasFillRect(c, x + 7.0, padY + h - 4.0, 8.0, 2.2, 1.1, t->accent);
		}
		addHit(bar, BAR_HIT_APP, drawnApps, items[i].windowId, x, btnY, 22.0, btnH);
		x += 24.0;
		drawnApps++;
	}
}

void veilBarRenderInstance(VeilState *state, BarInstance *bar, int barCount)
{
	if (bar->target == NULL)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(bar->target);
	if (c == NULL)
	{
		return;
	}

	const VeilTokens *t = &state->tokens;
	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	veilCanvasSetScale(c, s);
	double raw = bar->dockSpring.value;
	double p = veilClamp(raw, 0.0, 1.0);
	double overshoot = veilClamp(raw - p, -0.18, 0.14);
	double padX = veilClamp((1.0 - p) * BAR_FLOAT_MARGIN_X - overshoot * 5.0, 0.0, BAR_FLOAT_MARGIN_X + 4.0);
	double padY = veilClamp((1.0 - p) * (double)BAR_FLOAT_MARGIN_Y - overshoot * 3.5, 0.0, (double)BAR_FLOAT_MARGIN_Y + 3.0);
	double w = (double)bar->width - padX * 2.0;
	double maxH = (double)(bar->height + BAR_FLOAT_MARGIN_Y) - padY;
	double h = (double)bar->height + (overshoot > 0.0 ? overshoot * 6.0 : 0.0);
	if (h > maxH)
	{
		h = maxH;
	}
	double rad = veilClamp((1.0 - p) * t->radiusMedium - overshoot * 4.0, 0.0, t->radiusMedium + 4.0);

	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });
	veilCanvasFillStrokeRect(c, padX, padY, w, h, rad, t->barSurface, 1.0, t->border);
	updateBarBlurRect(
		state,
		bar,
		(int)llround(padX * s),
		(int)llround(padY * s),
		(int)llround(w * s),
		(int)llround(h * s),
		(int)llround(rad * s)
	);

	BarHitKind prevHoveredKind = BAR_HIT_NONE;
	int prevHoveredIndex = 0;
	if (bar->hoveredHit >= 0 && bar->hoveredHit < bar->hitCount)
	{
		prevHoveredKind = bar->hits[bar->hoveredHit].kind;
		prevHoveredIndex = bar->hits[bar->hoveredHit].index;
	}

	bar->hitCount = 0;

	if (bar->width < 600)
	{
		renderMobileBar(state, bar, c, padX, padY, w, h, prevHoveredKind, prevHoveredIndex);
		bar->hoveredHit = -1;
		if (prevHoveredKind != BAR_HIT_NONE)
		{
			for (int i = 0; i < bar->hitCount; i++)
			{
				if (bar->hits[i].kind == prevHoveredKind && bar->hits[i].index == prevHoveredIndex)
				{
					bar->hoveredHit = i;
					break;
				}
			}
		}
		veilRenderTargetEnd(bar->target, c);
		return;
	}

	bool logoRight = (state->config.barLogoSide == VEIL_BAR_LOGO_RIGHT);
	double x = padX + 8.0;
	double btnY = padY + 4.0;
	double btnH = h - 8.0;
	double midY = padY + h * 0.5;
	double textBase = midY + 4.5;

	if (!logoRight)
	{
		if (prevHoveredKind == BAR_HIT_LOGO)
		{
			veilCanvasFillRect(c, x, btnY, 28.0, btnH, 7.0, t->hoverSurface);
		}
		veilDrawIcon(c, VEIL_ICON_LOGO, x + 14.0, midY, 14.0, t->accent);
		addHit(bar, BAR_HIT_LOGO, 0, None, x, btnY, 28.0, btnH);
		x += 38.0;
	}
	else
	{
		x = padX + 12.0;
	}
	const char *appTitle = corbanI18nGetCurrent("Desktop");
	if (strcmp(state->activeClass, "GelliumShell") == 0 && state->activeTitle[0] != '\0')
	{
		appTitle = state->activeTitle;
	}
	else if (state->activeClass[0] != '\0')
	{
		appTitle = state->activeClass;
	}

	double maxTitleW = (padX + w * 0.5 - 120.0) - x;
	if (state->config.barShowActiveApp && maxTitleW > 60.0)
	{
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 13.0, true, t->textPrimary, x, textBase, maxTitleW, appTitle);
	}

	char clockFull[160];
	if (state->config.barShowDate)
	{
		snprintf(clockFull, sizeof(clockFull), "%s   %s", state->metrics.dateText, state->metrics.clockText);
	}
	else
	{
		snprintf(clockFull, sizeof(clockFull), "%s", state->metrics.clockText);
	}
	double clockW = veilDrawMeasureTextPlain(c, t->fontFamily, 13.0, true, clockFull);
	veilDrawTextPlain(c, t->fontFamily, 13.0, true, t->textPrimary, padX + (w - clockW) * 0.5, textBase, clockFull);

	double rx = padX + w - 8.0;

	if (logoRight)
	{
		double logoW = 28.0;
		rx -= logoW;
		if (prevHoveredKind == BAR_HIT_LOGO)
		{
			veilCanvasFillRect(c, rx, btnY, logoW, btnH, 7.0, t->hoverSurface);
		}
		veilDrawIcon(c, VEIL_ICON_LOGO, rx + logoW * 0.5, midY, 14.0, t->accent);
		addHit(bar, BAR_HIT_LOGO, 0, None, rx, btnY, logoW, btnH);
		rx -= 6.0;
	}

	if (state->metrics.hasBattery)
	{
		char batStr[16];
		snprintf(batStr, sizeof(batStr), "%d%%", state->metrics.batteryPercent);
		double bw = veilDrawMeasureText(c, t->fontFamily, 12.0, false, batStr) + 34.0;
		rx -= bw;
		veilDrawBatteryIcon(c, rx + 4.0, midY - 5.5, 22.0, 11.0, state->metrics.batteryPercent, state->metrics.batteryCharging, t->textPrimary, t->success);
		veilDrawText(c, t->fontFamily, 12.0, false, t->textPrimary, rx + 30.0, textBase - 0.5, batStr);
		rx -= 8.0;
	}

	double volW = 30.0;
	rx -= volW;
	if (prevHoveredKind == BAR_HIT_VOLUME)
	{
		veilCanvasFillRect(c, rx, btnY, volW, btnH, 7.0, t->hoverSurface);
	}

	veilDrawVolumeIcon(
		c,
		rx + volW * 0.5,
		midY,
		14.5,
		state->metrics.volumePercent,
		state->metrics.volumeMuted,
		t->textPrimary,
		t->textSecondary,
		t->accent
	);
	addHit(bar, BAR_HIT_VOLUME, 0, None, rx, btnY, volW, btnH);
	rx -= 4.0;

	double netW = 30.0;
	rx -= netW;
	if (prevHoveredKind == BAR_HIT_NETWORK)
	{
		veilCanvasFillRect(c, rx, btnY, netW, btnH, 7.0, t->hoverSurface);
	}

	veilDrawNetworkIcon(
		c,
		rx + netW * 0.5,
		midY,
		14.5,
		(int)state->metrics.networkKind,
		state->metrics.wifiSignal,
		t->textPrimary,
		t->textSecondary
	);
	addHit(bar, BAR_HIT_NETWORK, 0, None, rx, btnY, netW, btnH);
	rx -= 6.0;

	double kbdW = 32.0;
	rx -= kbdW;
	if (prevHoveredKind == BAR_HIT_KEYBOARD)
	{
		veilCanvasFillRect(c, rx, btnY, kbdW, btnH, 7.0, t->hoverSurface);
	}

	double kw = veilDrawMeasureText(c, t->fontFamily, 11.5, true, state->metrics.keyboardLayout);
	veilDrawText(c, t->fontFamily, 11.5, true, t->textSecondary, rx + (kbdW - kw) * 0.5, textBase - 0.5, state->metrics.keyboardLayout);
	addHit(bar, BAR_HIT_KEYBOARD, 0, None, rx, btnY, kbdW, btnH);
	rx -= 4.0;

	double searchW = 30.0;
	rx -= searchW;
	if (prevHoveredKind == BAR_HIT_SEARCH)
	{
		veilCanvasFillRect(c, rx, btnY, searchW, btnH, 7.0, t->hoverSurface);
	}

	veilDrawIcon(c, VEIL_ICON_SEARCH, rx + searchW * 0.5, midY, 13.5, t->textPrimary);
	addHit(bar, BAR_HIT_SEARCH, 0, None, rx, btnY, searchW, btnH);

	if (bar->monitorIndex == state->primaryMonitorIndex || barCount == 1)
	{
		veilTrayUpdateLayout(state, (int)rx - 8, (int)llround(padY), bar->height);
		veilTrayRender(c, state);
	}

	bar->hoveredHit = -1;
	if (prevHoveredKind != BAR_HIT_NONE)
	{
		for (int i = 0; i < bar->hitCount; i++)
		{
			if (bar->hits[i].kind == prevHoveredKind && bar->hits[i].index == prevHoveredIndex)
			{
				bar->hoveredHit = i;
				break;
			}
		}
	}

	veilRenderTargetEnd(bar->target, c);
}
