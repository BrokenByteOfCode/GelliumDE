#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompCoreInternal.h"

#include <X11/Xatom.h>
#include <X11/extensions/shape.h>
#include <stdio.h>
#include <string.h>

static void refreshWallpaper(WmComp *comp)
{
	comp->wallpaperDirty = false;

	Pixmap rootPmap = None;
	Atom props[2] = { comp->atomRootPmap, comp->atomEsetrootPmap };
	for (int p = 0; p < 2 && rootPmap == None; p++)
	{
		Atom actualType = None;
		int actualFormat = 0;
		unsigned long count = 0;
		unsigned long bytesAfter = 0;
		unsigned char *raw = NULL;
		if (XGetWindowProperty(comp->display, comp->root, props[p], 0, 1, False, XA_PIXMAP, &actualType, &actualFormat, &count, &bytesAfter, &raw) == Success && raw != NULL)
		{
			if (actualFormat == 32 && count > 0)
			{
				rootPmap = (Pixmap)(*(const unsigned long *)raw);
			}
			XFree(raw);
		}
	}

	if (comp->wallpaperTex != NULL && comp->backend != NULL)
	{
		comp->backend->destroyTex(comp, comp->wallpaperTex);
		comp->wallpaperTex = NULL;
	}
	comp->wallpaperPixmap = None;
	comp->wallpaperW = 0;
	comp->wallpaperH = 0;

	if (rootPmap == None || comp->backend == NULL)
	{
		return;
	}

	Window rootRet = None;
	int rx = 0;
	int ry = 0;
	unsigned int rw = 0;
	unsigned int rh = 0;
	unsigned int rb = 0;
	unsigned int rdepth = 0;
	if (!XGetGeometry(comp->display, rootPmap, &rootRet, &rx, &ry, &rw, &rh, &rb, &rdepth) || rw == 0 || rh == 0)
	{
		return;
	}

	void *tex = comp->backend->createTex(comp, rootPmap, (int)rw, (int)rh, (int)rdepth);
	if (tex != NULL)
	{
		comp->wallpaperPixmap = rootPmap;
		comp->wallpaperTex = tex;
		comp->wallpaperW = (int)rw;
		comp->wallpaperH = (int)rh;
	}
}

void wmCompSyncWindowTextures(WmComp *comp)
{
	if (comp->wallpaperDirty)
	{
		refreshWallpaper(comp);
	}

	for (int i = 0; i < comp->windowCount; i++)
	{
		WmCompWindow *w = &comp->windows[i];
		if (!w->mapped || w->isInputOnly || w->w <= 0 || w->h <= 0 || w->win == comp->unredirectedWin)
		{
			continue;
		}

		if (w->pixmapDirty || w->pixmap == None || w->texHandle == NULL)
		{
			wmCompReleaseWindowPixmap(comp, w);
			Pixmap pix = XCompositeNameWindowPixmap(comp->display, w->win);
			if (pix != None)
			{
				Window rootRet = None;
				int gx = 0;
				int gy = 0;
				unsigned int gw = 0;
				unsigned int gh = 0;
				unsigned int gb = 0;
				unsigned int gdepth = 0;
				if (XGetGeometry(comp->display, pix, &rootRet, &gx, &gy, &gw, &gh, &gb, &gdepth) && gw > 0 && gh > 0)
				{
					w->w = (int)gw;
					w->h = (int)gh;
					w->depth = (int)gdepth;
					double t0 = wmCompMonotonicSec();
					void *tex = comp->backend->createTex(comp, pix, (int)gw, (int)gh, (int)gdepth);
					double dtMs = (wmCompMonotonicSec() - t0) * 1000.0;
					comp->perf.texUpdates++;
					comp->perf.texUploadBytes += (double)gw * (double)gh * 4.0;
					if (dtMs > comp->perf.hotspotMs)
					{
						comp->perf.hotspotMs = dtMs;
						comp->perf.hotspotW = (int)gw;
						comp->perf.hotspotH = (int)gh;
					}
					if (tex != NULL)
					{
						w->pixmap = pix;
						w->texHandle = tex;
						w->pixmapDirty = false;
						w->damaged = false;
						w->pixmapRetries = 0;
					}
					else
					{
						XFreePixmap(comp->display, pix);
					}
				}
				else
				{
					XFreePixmap(comp->display, pix);
				}
			}
			if (w->texHandle == NULL && w->pixmapRetries < 12)
			{
				w->pixmapRetries++;
				comp->needsRedraw = true;
			}
		}
		else if (w->damaged)
		{
			if (comp->backend == &kWmCompSoftwareBackend)
			{
				bool hiddenByOpaque = false;
				for (int j = i + 1; j < comp->windowCount; j++)
				{
					const WmCompWindow *above = &comp->windows[j];
					if (!above->mapped || above->isInputOnly || above->depth == 32 ||
						above->rules.baseOpacity < 0.995f || above->anim.kind != WM_COMP_ANIM_NONE)
					{
						continue;
					}
					int padR = above->rules.cornerRadius > 0.5f ? (int)above->rules.cornerRadius + 2 : 0;
					int ax0 = above->x + padR;
					int ay0 = above->y + padR;
					int ax1 = above->x + above->w - padR;
					int ay1 = above->y + above->h - padR;
					if (ax0 <= w->x && ay0 <= w->y && ax1 >= w->x + w->w && ay1 >= w->y + w->h)
					{
						hiddenByOpaque = true;
						break;
					}
				}
				if (hiddenByOpaque)
				{
					continue;
				}
			}

			double t0 = wmCompMonotonicSec();
			int uw = w->w;
			int uh = w->h;
			if (w->hasDamageRect && comp->backend->updateTexRegion != NULL)
			{
				int rx = w->dmgX0;
				int ry = w->dmgY0;
				int rw = w->dmgX1 - w->dmgX0;
				int rh = w->dmgY1 - w->dmgY0;
				uw = rw;
				uh = rh;
				comp->backend->updateTexRegion(comp, w->texHandle, w->pixmap, w->w, w->h, w->depth, rx, ry, rw, rh);
			}
			else
			{
				comp->backend->updateTex(comp, w->texHandle, w->pixmap, w->w, w->h, w->depth);
			}
			double dtMs = (wmCompMonotonicSec() - t0) * 1000.0;
			comp->perf.texUpdates++;
			if (comp->backend != &kWmCompGlxBackend)
			{
				comp->perf.texUploadBytes += (double)uw * (double)uh * 4.0;
			}
			if (dtMs > comp->perf.hotspotMs)
			{
				comp->perf.hotspotMs = dtMs;
				comp->perf.hotspotW = uw;
				comp->perf.hotspotH = uh;
			}
			w->damaged = false;
			w->hasDamageRect = false;
		}
	}
}

static bool rectsIntersectComp(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh)
{
	return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

void wmCompUpdateUnredirect(const WmState *state, WmComp *comp, bool anyAnimating)
{
	Window candidate = None;
	bool candidateCoversAll = false;
	bool hasHud = false;
	XRectangle candRect = { 0, 0, 0, 0 };
	XRectangle hudRect = { 0, 0, 0, 0 };

	if (!anyAnimating)
	{
		for (int i = comp->windowCount - 1; i >= 0; i--)
		{
			const WmCompWindow *w = &comp->windows[i];
			if (!w->mapped || w->isInputOnly || w->w <= 0 || w->h <= 0)
			{
				continue;
			}
			if (w->isPerfHud)
			{
				hasHud = true;
				hudRect.x = (short)w->x;
				hudRect.y = (short)w->y;
				hudRect.width = (unsigned short)w->w;
				hudRect.height = (unsigned short)w->h;
				continue;
			}
			if (w->rules.isDesktop || w->depth == 32 || w->rules.baseOpacity < 0.999f)
			{
				continue;
			}

			bool coversAll = (w->x <= 0 && w->y <= 0 && w->w >= comp->rootW && w->h >= comp->rootH);
			bool coversMon = coversAll;
			int monX = 0;
			int monY = 0;
			int monW = comp->rootW;
			int monH = comp->rootH;

			if (!coversMon && state != NULL)
			{
				for (int m = 0; m < state->monitorCount; m++)
				{
					const WmMonitor *mon = &state->monitors[m];
					if (w->x <= mon->x && w->y <= mon->y &&
						w->x + w->w >= mon->x + mon->w &&
						w->y + w->h >= mon->y + mon->h)
					{
						coversMon = true;
						monX = mon->x;
						monY = mon->y;
						monW = mon->w;
						monH = mon->h;
						break;
					}
				}
			}

			if (!coversMon)
			{
				continue;
			}

			bool occludedOnMon = false;
			for (int j = i + 1; j < comp->windowCount; j++)
			{
				const WmCompWindow *above = &comp->windows[j];
				if (!above->mapped || above->isInputOnly || above->isPerfHud || above->isDock || above->w <= 0 || above->h <= 0)
				{
					continue;
				}
				if (rectsIntersectComp(above->x, above->y, above->w, above->h, monX, monY, monW, monH))
				{
					occludedOnMon = true;
					break;
				}
			}

			if (!occludedOnMon)
			{
				candidate = w->win;
				candidateCoversAll = coversAll;
				candRect.x = (short)w->x;
				candRect.y = (short)w->y;
				candRect.width = (unsigned short)w->w;
				candRect.height = (unsigned short)w->h;
				break;
			}
		}
	}

	if (candidate == comp->unredirectedWin)
	{
		return;
	}

	if (comp->unredirectedWin != None)
	{
		XCompositeRedirectWindow(comp->display, comp->unredirectedWin, CompositeRedirectManual);
		int prevIdx = wmCompFindWindowIndex(comp, comp->unredirectedWin);
		if (prevIdx >= 0)
		{
			comp->windows[prevIdx].pixmapDirty = true;
			comp->windows[prevIdx].damaged = true;
		}
		comp->unredirectedWin = None;
		XFixesSetWindowShapeRegion(comp->display, comp->overlayWin, ShapeBounding, 0, 0, None);
		XFixesSetWindowShapeRegion(comp->display, comp->outputWin, ShapeBounding, 0, 0, None);
	}

	if (candidate != None)
	{
		int candIdx = wmCompFindWindowIndex(comp, candidate);
		if (candIdx >= 0)
		{
			wmCompReleaseWindowPixmap(comp, &comp->windows[candIdx]);
		}
		XCompositeUnredirectWindow(comp->display, candidate, CompositeRedirectManual);
		if (candidateCoversAll && !hasHud)
		{
			if (comp->overlayMapped)
			{
				XUnmapWindow(comp->display, comp->outputWin);
				XUnmapWindow(comp->display, comp->overlayWin);
				comp->overlayMapped = false;
			}
		}
		else
		{
			if (!comp->overlayMapped)
			{
				XMapWindow(comp->display, comp->overlayWin);
				XMapWindow(comp->display, comp->outputWin);
				comp->overlayMapped = true;
			}
			XRectangle fullRect = { 0, 0, (unsigned short)comp->rootW, (unsigned short)comp->rootH };
			XserverRegion fullReg = XFixesCreateRegion(comp->display, &fullRect, 1);
			XserverRegion holeReg = XFixesCreateRegion(comp->display, &candRect, 1);
			XFixesSubtractRegion(comp->display, fullReg, fullReg, holeReg);
			if (hasHud)
			{
				XserverRegion hudReg = XFixesCreateRegion(comp->display, &hudRect, 1);
				XFixesUnionRegion(comp->display, fullReg, fullReg, hudReg);
				XFixesDestroyRegion(comp->display, hudReg);
			}
			XFixesSetWindowShapeRegion(comp->display, comp->overlayWin, ShapeBounding, 0, 0, fullReg);
			XFixesSetWindowShapeRegion(comp->display, comp->outputWin, ShapeBounding, 0, 0, fullReg);
			XFixesDestroyRegion(comp->display, holeReg);
			XFixesDestroyRegion(comp->display, fullReg);
			comp->needsRedraw = true;
		}
		comp->unredirectedWin = candidate;
	}
	else if (!comp->overlayMapped)
	{
		XMapWindow(comp->display, comp->overlayWin);
		XMapWindow(comp->display, comp->outputWin);
		comp->overlayMapped = true;
		comp->needsRedraw = true;
	}

	XFlush(comp->display);
}

void wmCompPublishPerfProperty(WmComp *comp, double nowSec, double frameMs, double texMs, double renderMs)
{
	WmCompPerfState *p = &comp->perf;
	if (p->windowStartSec <= 0.0)
	{
		p->windowStartSec = nowSec;
		p->lastPublishSec = nowSec;
	}

	if (p->lastFrameEndSec > 0.0)
	{
		double gapMs = (nowSec - p->lastFrameEndSec) * 1000.0;
		if (gapMs > p->maxGapMs && gapMs < 1000.0)
		{
			p->maxGapMs = gapMs;
		}
	}
	p->lastFrameEndSec = nowSec;

	p->frameCount++;
	p->sumFrameMs += frameMs;
	if (frameMs > p->maxFrameMs)
	{
		p->maxFrameMs = frameMs;
	}
	p->sumTexMs += texMs;
	p->sumWaitMs += p->lastWaitMs;
	p->sumDrawMs += (p->lastDrawMs > 0.0 ? p->lastDrawMs : renderMs);
	p->sumPresentMs += p->lastPresentMs;
	p->blurPasses += p->lastBlurPasses;

	p->historyMs[p->historyHead] = (float)frameMs;
	p->historyHead = (p->historyHead + 1) % WM_COMP_PERF_HISTORY;
	if (p->historyCount < WM_COMP_PERF_HISTORY)
	{
		p->historyCount++;
	}

	double elapsed = nowSec - p->lastPublishSec;
	if (elapsed < 0.25 || comp->atomCompPerf == None)
	{
		return;
	}

	double winSec = nowSec - p->windowStartSec;
	if (winSec < 0.001)
	{
		winSec = 0.001;
	}

	int n = p->frameCount > 0 ? p->frameCount : 1;
	double fps = (double)p->frameCount / winSec;
	double avgMs = p->sumFrameMs / (double)n;
	double avgTex = p->sumTexMs / (double)n;
	double avgWait = p->sumWaitMs / (double)n;
	double avgDraw = p->sumDrawMs / (double)n;
	double avgPres = p->sumPresentMs / (double)n;
	double mbps = (p->texUploadBytes / (1024.0 * 1024.0)) / winSec;
	double avgBlurs = (double)p->blurPasses / (double)n;
	int updPerSec = (int)((double)p->texUpdates / winSec + 0.5);

	char buf[1024];
	int pos = snprintf(
		buf,
		sizeof(buf),
		"backend=%s;fps=%.1f;avg=%.2f;max=%.2f;gap=%.1f;tex=%.2f;wait=%.2f;draw=%.2f;pres=%.2f;mbps=%.1f;blurs=%.1f;upd=%d;hotW=%d;hotH=%d;hotMs=%.2f;unred=%d;hist=",
		comp->backend != NULL ? comp->backend->name : "none",
		fps,
		avgMs,
		p->maxFrameMs,
		p->maxGapMs,
		avgTex,
		avgWait,
		avgDraw,
		avgPres,
		mbps,
		avgBlurs,
		updPerSec,
		p->hotspotW,
		p->hotspotH,
		p->hotspotMs,
		comp->unredirectedWin != None ? 1 : 0
	);

	int start = (p->historyHead - p->historyCount + WM_COMP_PERF_HISTORY) % WM_COMP_PERF_HISTORY;
	for (int i = 0; i < p->historyCount && pos + 8 < (int)sizeof(buf); i++)
	{
		int idx = (start + i) % WM_COMP_PERF_HISTORY;
		pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, i > 0 ? ",%.1f" : "%.1f", p->historyMs[idx]);
	}

	XChangeProperty(
		comp->display,
		comp->root,
		comp->atomCompPerf,
		XA_STRING,
		8,
		PropModeReplace,
		(const unsigned char *)buf,
		pos
	);

	p->windowStartSec = nowSec;
	p->lastPublishSec = nowSec;
	p->frameCount = 0;
	p->sumFrameMs = 0.0;
	p->maxFrameMs = 0.0;
	p->maxGapMs = 0.0;
	p->sumTexMs = 0.0;
	p->sumWaitMs = 0.0;
	p->sumDrawMs = 0.0;
	p->sumPresentMs = 0.0;
	p->texUpdates = 0;
	p->texUploadBytes = 0.0;
	p->blurPasses = 0;
	p->hotspotMs = 0.0;
	p->hotspotW = 0;
	p->hotspotH = 0;
}
