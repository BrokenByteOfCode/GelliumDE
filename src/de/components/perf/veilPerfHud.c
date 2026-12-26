#include "components/perf/veilPerfHud.h"
#include "state/veilState.h"
#include "renderer/veilRenderer.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"

#include <X11/Xatom.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/shape.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PERF_HUD_W 316
#define PERF_HUD_H 194
#define PERF_HUD_HIST_MAX 48

typedef struct
{
	char backend[24];
	double fps;
	double avgMs;
	double maxMs;
	double gapMs;
	double texMs;
	double waitMs;
	double drawMs;
	double presMs;
	double mbps;
	double blurs;
	int updPerSec;
	int hotW;
	int hotH;
	double hotMs;
	bool unredirected;
	float hist[PERF_HUD_HIST_MAX];
	int histCount;
	bool valid;
} PerfSnapshot;

static Window gHudWin = None;
static VeilRenderTarget *gHudTarget = NULL;
static Atom gAtomCompPerf = None;
static bool gMapped = false;
static double gLastPollSec = 0.0;
static PerfSnapshot gSnap;
static char gLastRaw[1024];

static void parseKeyVal(PerfSnapshot *s, const char *key, const char *val)
{
	if (strcmp(key, "backend") == 0)
	{
		snprintf(s->backend, sizeof(s->backend), "%s", val);
	}
	else if (strcmp(key, "fps") == 0)
	{
		s->fps = atof(val);
	}
	else if (strcmp(key, "avg") == 0)
	{
		s->avgMs = atof(val);
	}
	else if (strcmp(key, "max") == 0)
	{
		s->maxMs = atof(val);
	}
	else if (strcmp(key, "gap") == 0)
	{
		s->gapMs = atof(val);
	}
	else if (strcmp(key, "tex") == 0)
	{
		s->texMs = atof(val);
	}
	else if (strcmp(key, "wait") == 0)
	{
		s->waitMs = atof(val);
	}
	else if (strcmp(key, "draw") == 0)
	{
		s->drawMs = atof(val);
	}
	else if (strcmp(key, "pres") == 0)
	{
		s->presMs = atof(val);
	}
	else if (strcmp(key, "mbps") == 0)
	{
		s->mbps = atof(val);
	}
	else if (strcmp(key, "blurs") == 0)
	{
		s->blurs = atof(val);
	}
	else if (strcmp(key, "upd") == 0)
	{
		s->updPerSec = atoi(val);
	}
	else if (strcmp(key, "hotW") == 0)
	{
		s->hotW = atoi(val);
	}
	else if (strcmp(key, "hotH") == 0)
	{
		s->hotH = atoi(val);
	}
	else if (strcmp(key, "hotMs") == 0)
	{
		s->hotMs = atof(val);
	}
	else if (strcmp(key, "unred") == 0)
	{
		s->unredirected = atoi(val) != 0;
	}
	else if (strcmp(key, "hist") == 0)
	{
		s->histCount = 0;
		const char *p = val;
		while (*p != '\0' && s->histCount < PERF_HUD_HIST_MAX)
		{
			char *end = NULL;
			float v = strtof(p, &end);
			if (end == p)
			{
				break;
			}
			s->hist[s->histCount++] = v;
			p = *end == ',' ? end + 1 : end;
		}
	}
}

static bool pollPerfProperty(VeilState *state)
{
	if (state->display == NULL || gAtomCompPerf == None)
	{
		return false;
	}

	Atom actualType = None;
	int actualFmt = 0;
	unsigned long nitems = 0;
	unsigned long bytesAfter = 0;
	unsigned char *prop = NULL;

	if (XGetWindowProperty(
			state->display,
			state->root,
			gAtomCompPerf,
			0,
			512,
			False,
			XA_STRING,
			&actualType,
			&actualFmt,
			&nitems,
			&bytesAfter,
			&prop
		) != Success ||
		prop == NULL ||
		actualFmt != 8 ||
		nitems == 0)
	{
		if (prop != NULL)
		{
			XFree(prop);
		}
		return false;
	}

	char raw[1024];
	size_t copyLen = nitems < sizeof(raw) - 1 ? nitems : sizeof(raw) - 1;
	memcpy(raw, prop, copyLen);
	raw[copyLen] = '\0';
	XFree(prop);

	if (strcmp(raw, gLastRaw) == 0)
	{
		return false;
	}
	snprintf(gLastRaw, sizeof(gLastRaw), "%s", raw);

	PerfSnapshot next;
	memset(&next, 0, sizeof(next));
	snprintf(next.backend, sizeof(next.backend), "n/a");

	char *savePtr = NULL;
	char *tok = strtok_r(raw, ";", &savePtr);
	while (tok != NULL)
	{
		char *eq = strchr(tok, '=');
		if (eq != NULL)
		{
			*eq = '\0';
			parseKeyVal(&next, tok, eq + 1);
		}
		tok = strtok_r(NULL, ";", &savePtr);
	}
	next.valid = true;
	gSnap = next;
	return true;
}

static void positionHudWindow(VeilState *state)
{
	if (gHudWin == None || state->display == NULL || state->monitorCount <= 0)
	{
		return;
	}

	int idx = state->primaryMonitorIndex;
	if (idx < 0 || idx >= state->monitorCount)
	{
		idx = 0;
	}

	const VeilMonitor *mon = &state->monitors[idx];
	int x = mon->x + mon->width - PERF_HUD_W - 14;
	int y = mon->y + mon->height - PERF_HUD_H - 14;
	XMoveWindow(state->display, gHudWin, x, y);
}

static void ensureHudWindow(VeilState *state)
{
	if (gHudWin != None || state->display == NULL)
	{
		return;
	}

	int idx = state->primaryMonitorIndex;
	if (idx < 0 || idx >= state->monitorCount)
	{
		idx = 0;
	}

	int x = 14;
	int y = 14;
	if (state->monitorCount > 0)
	{
		const VeilMonitor *mon = &state->monitors[idx];
		x = mon->x + mon->width - PERF_HUD_W - 14;
		y = mon->y + mon->height - PERF_HUD_H - 14;
	}

	gHudWin = veilX11CreateArgbWindow(
		state,
		x,
		y,
		PERF_HUD_W,
		PERF_HUD_H,
		true,
		VEIL_WINTYPE_POPUP,
		"veilPerfHud",
		"Gellium Perf HUD",
		ExposureMask
	);

	if (gHudWin != None)
	{
		XserverRegion empty = XFixesCreateRegion(state->display, NULL, 0);
		XFixesSetWindowShapeRegion(state->display, gHudWin, ShapeInput, 0, 0, empty);
		XFixesDestroyRegion(state->display, empty);

		if (state->renderer != NULL)
		{
			gHudTarget = veilRenderTargetCreate(state->renderer, gHudWin, state->argbVisual, 32, PERF_HUD_W, PERF_HUD_H);
		}
	}
}

static void diagnoseBottleneck(const PerfSnapshot *s, const char **labelOut, VeilColor *colorOut)
{
	VeilColor okCol = { 0.30, 0.82, 0.50, 1.0 };
	VeilColor warnCol = { 0.96, 0.72, 0.22, 1.0 };
	VeilColor badCol = { 0.95, 0.34, 0.34, 1.0 };

	if (!s->valid)
	{
		*labelOut = "Waiting...";
		*colorOut = warnCol;
		return;
	}

	if (s->fps >= 55.0 && s->maxMs <= 19.5 && (s->texMs + s->drawMs) < 8.0)
	{
		*labelOut = "VSync OK";
		*colorOut = okCol;
		return;
	}

	if (s->texMs >= 2.5 && s->texMs >= s->waitMs && s->texMs >= s->drawMs)
	{
		*labelOut = "Tex Copy";
		*colorOut = s->texMs >= 6.0 ? badCol : warnCol;
		return;
	}
	if (s->waitMs >= 4.0 && s->waitMs >= s->presMs)
	{
		*labelOut = "Fence/Acq";
		*colorOut = s->waitMs >= 10.0 ? badCol : warnCol;
		return;
	}
	if (s->presMs >= 4.0)
	{
		*labelOut = "Present";
		*colorOut = s->presMs >= 10.0 ? badCol : warnCol;
		return;
	}
	if (s->drawMs >= 3.0)
	{
		*labelOut = s->blurs >= 1.0 ? "Blur/Draw" : "Draw";
		*colorOut = s->drawMs >= 8.0 ? badCol : warnCol;
		return;
	}
	if (s->gapMs >= 24.0 || s->maxMs >= 20.0)
	{
		*labelOut = "Frame Spike";
		*colorOut = warnCol;
		return;
	}

	*labelOut = "Smooth";
	*colorOut = okCol;
}

void veilPerfHudInit(VeilState *state)
{
	gHudWin = None;
	gHudTarget = NULL;
	gMapped = false;
	gLastPollSec = 0.0;
	gLastRaw[0] = '\0';
	memset(&gSnap, 0, sizeof(gSnap));
	if (state->display != NULL)
	{
		gAtomCompPerf = XInternAtom(state->display, "_GELLIUM_COMP_PERF", False);
	}
}

void veilPerfHudSync(VeilState *state, double nowSec)
{
	if (!state->config.perfOverlay)
	{
		if (gMapped && gHudWin != None && state->display != NULL)
		{
			XUnmapWindow(state->display, gHudWin);
			XFlush(state->display);
			gMapped = false;
		}
		return;
	}

	ensureHudWindow(state);
	if (gHudWin == None)
	{
		return;
	}

	if (!gMapped)
	{
		positionHudWindow(state);
		XMapRaised(state->display, gHudWin);
		XFlush(state->display);
		gMapped = true;
		pollPerfProperty(state);
		veilPerfHudRender(state);
		gLastPollSec = nowSec;
		return;
	}

	if (nowSec - gLastPollSec >= 0.25)
	{
		gLastPollSec = nowSec;
		if (pollPerfProperty(state))
		{
			veilPerfHudRender(state);
		}
	}
}

void veilPerfHudRender(VeilState *state)
{
	if (!gMapped || gHudTarget == NULL)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(gHudTarget);
	if (c == NULL)
	{
		return;
	}

	const VeilTokens *t = &state->tokens;
	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });

	VeilColor bg = { 0.06, 0.08, 0.12, 0.88 };
	VeilColor border = { 1.0, 1.0, 1.0, 0.16 };
	veilCanvasFillRect(c, 0.0, 0.0, PERF_HUD_W, PERF_HUD_H, 10.0, bg);
	veilCanvasStrokeRect(c, 0.5, 0.5, PERF_HUD_W - 1.0, PERF_HUD_H - 1.0, 10.0, 1.0, border);

	double pad = 12.0;
	double cw = PERF_HUD_W - pad * 2.0;

	char title[64];
	snprintf(title, sizeof(title), corbanI18nGetCurrent("Comp %s"), gSnap.valid ? gSnap.backend : "...");
	veilDrawText(c, t->fontFamily, 12.0, true, (VeilColor){ 0.94, 0.96, 1.0, 1.0 }, pad, 22.0, title);

	const char *diagLabel = NULL;
	VeilColor diagCol;
	diagnoseBottleneck(&gSnap, &diagLabel, &diagCol);
	double diagW = veilDrawMeasureText(c, t->fontFamily, 10.5, true, diagLabel) + 14.0;
	veilUiDrawBadge(
		c,
		t,
		PERF_HUD_W - pad - diagW,
		9.0,
		diagW,
		18.0,
		9.0,
		veilColorAlpha(diagCol, 0.22),
		(VeilColor){ 0.0, 0.0, 0.0, 0.0 },
		diagCol,
		t->fontFamily,
		10.5,
		true,
		diagLabel
	);

	char summary[96];
	if (gSnap.valid)
	{
		snprintf(summary, sizeof(summary), corbanI18nGetCurrent("%.0f fps   avg %.1fms   max %.1fms   gap %.0fms"), gSnap.fps, gSnap.avgMs, gSnap.maxMs, gSnap.gapMs);
	}
	else
	{
		snprintf(summary, sizeof(summary), "Waiting for compositor frames...");
	}
	veilDrawTextEllipsized(c, t->fontFamily, 11.0, false, (VeilColor){ 0.82, 0.87, 0.95, 1.0 }, pad, 42.0, cw, summary);

	double graphY = 50.0;
	double graphH = 34.0;
	veilCanvasFillRect(c, pad, graphY, cw, graphH, 5.0, (VeilColor){ 0.0, 0.0, 0.0, 0.34 });
	double ref16Y = graphY + graphH - (16.67 / 33.33) * graphH;
	veilCanvasLine(c, pad + 2.0, ref16Y, pad + cw - 2.0, ref16Y, 1.0, (VeilColor){ 1.0, 1.0, 1.0, 0.16 });

	if (gSnap.histCount > 0)
	{
		double barStep = (cw - 4.0) / (double)PERF_HUD_HIST_MAX;
		double barW = barStep > 2.2 ? barStep - 1.2 : 1.0;
		int offset = PERF_HUD_HIST_MAX - gSnap.histCount;
		for (int i = 0; i < gSnap.histCount; i++)
		{
			double v = (double)gSnap.hist[i];
			double frac = v / 33.33;
			if (frac > 1.0)
			{
				frac = 1.0;
			}
			double bh = frac * (graphH - 4.0);
			if (bh < 1.5)
			{
				bh = 1.5;
			}
			VeilColor col = v > 18.0
				? (VeilColor){ 0.95, 0.34, 0.34, 0.95 }
				: (v > 12.0 ? (VeilColor){ 0.96, 0.72, 0.22, 0.95 } : (VeilColor){ 0.30, 0.82, 0.50, 0.90 });
			double bx = pad + 2.0 + (double)(offset + i) * barStep;
			veilCanvasFillRect(c, bx, graphY + graphH - 2.0 - bh, barW, bh, 1.0, col);
		}
	}

	char rTex[64];
	char rWait[64];
	char rDraw[64];
	snprintf(rTex, sizeof(rTex), "%.2fms  %.0f MB/s  %d/s", gSnap.texMs, gSnap.mbps, gSnap.updPerSec);
	snprintf(rWait, sizeof(rWait), corbanI18nGetCurrent("wait %.2fms  pres %.2fms"), gSnap.waitMs, gSnap.presMs);
	snprintf(rDraw, sizeof(rDraw), corbanI18nGetCurrent("%.2fms  blurs %.0f"), gSnap.drawMs, gSnap.blurs);

	veilUiDrawProgressBar(c, t, pad, 92.0, cw, "Tex Sync", rTex, gSnap.texMs / 16.67, (VeilColor){ 0.96, 0.52, 0.26, 0.95 });
	veilUiDrawProgressBar(c, t, pad, 116.0, cw, "Sync/Pres", rWait, (gSnap.waitMs + gSnap.presMs) / 16.67, (VeilColor){ 0.35, 0.68, 0.98, 0.95 });
	veilUiDrawProgressBar(c, t, pad, 140.0, cw, "Draw/Blur", rDraw, gSnap.drawMs / 16.67, (VeilColor){ 0.62, 0.56, 0.96, 0.95 });

	char hotBuf[96];
	if (gSnap.hotW > 0 && gSnap.hotH > 0)
	{
		snprintf(hotBuf, sizeof(hotBuf), corbanI18nGetCurrent("Hot: %dx%d (%.2fms)  Unred: %s"), gSnap.hotW, gSnap.hotH, gSnap.hotMs, gSnap.unredirected ? corbanI18nGetCurrent("ON") : corbanI18nGetCurrent("OFF"));
	}
	else
	{
		snprintf(hotBuf, sizeof(hotBuf), corbanI18nGetCurrent("Hot: idle  Unred: %s"), gSnap.unredirected ? corbanI18nGetCurrent("ON") : corbanI18nGetCurrent("OFF"));
	}
	veilDrawTextEllipsized(c, t->fontFamily, 10.5, false, (VeilColor){ 0.72, 0.78, 0.88, 1.0 }, pad, 180.0, cw, hotBuf);

	veilRenderTargetEnd(gHudTarget, c);
}

void veilPerfHudDestroy(VeilState *state)
{
	if (gHudTarget != NULL)
	{
		veilRenderTargetDestroy(gHudTarget);
		gHudTarget = NULL;
	}
	if (gHudWin != None && state->display != NULL)
	{
		XDestroyWindow(state->display, gHudWin);
		gHudWin = None;
	}
	gMapped = false;
}
