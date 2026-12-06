#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompCoreInternal.h"
#include "wm/wmSnapPreview.h"

#include <math.h>
#include <string.h>

void wmCompTickAndRender(WmState *state, double nowSec)
{
	if (state == NULL || state->comp == NULL || state->comp->backend == NULL)
	{
		return;
	}

	WmComp *comp = state->comp;
	bool ghostsActive = wmCompGhostPruneAndCheckActive(comp, nowSec);

	bool anyWinAnim = false;
	bool anyCornerAnim = false;
	for (int i = 0; i < comp->windowCount; i++)
	{
		const WmCompWindow *w = &comp->windows[i];
		if (w->anim.kind != WM_COMP_ANIM_NONE)
		{
			anyWinAnim = true;
		}
		if (w->mapped && w->hasCurCornerRadius && fabsf(w->curCornerRadius - w->rules.cornerRadius) > 0.05f)
		{
			anyCornerAnim = true;
		}
		if (w->geomAnimActive)
		{
			anyCornerAnim = true;
		}
	}

	bool snapPending = wmSnapPreviewIsAnimating(state);
	bool anyAnim = ghostsActive || anyWinAnim || anyCornerAnim || snapPending;
	bool previewNeedsSync = (state->snapPreview.mapped != state->snapPreview.hasLastDrawnRect);
	if (!comp->needsRedraw && !anyAnim && !previewNeedsSync)
	{
		return;
	}

	if (anyAnim && !comp->needsRedraw && !previewNeedsSync && (nowSec - comp->lastRenderSec) < 0.006)
	{
		return;
	}

	if (anyCornerAnim)
	{
		float dt = comp->lastRenderSec > 0.0 ? (float)(nowSec - comp->lastRenderSec) : (1.0f / 60.0f);
		if (dt < 0.001f)
		{
			dt = 0.001f;
		}
		if (dt > 0.05f)
		{
			dt = 0.05f;
		}
		float factor = comp->reducedMotion ? 1.0f : (1.0f - expf(-22.0f * dt));
		float geomFactor = comp->reducedMotion ? 1.0f : (1.0f - expf(-16.0f * dt));
		for (int i = 0; i < comp->windowCount; i++)
		{
			WmCompWindow *w = &comp->windows[i];
			if (w->geomAnimActive)
			{
				wmCompMarkDirtyRect(comp, (int)w->geomX - 40, (int)w->geomY - 40, (int)w->geomW + 80, (int)w->geomH + 80);
				w->geomX += ((float)w->x - w->geomX) * geomFactor;
				w->geomY += ((float)w->y - w->geomY) * geomFactor;
				w->geomW += ((float)w->w - w->geomW) * geomFactor;
				w->geomH += ((float)w->h - w->geomH) * geomFactor;
				if (fabsf((float)w->x - w->geomX) < 0.6f && fabsf((float)w->y - w->geomY) < 0.6f &&
					fabsf((float)w->w - w->geomW) < 0.6f && fabsf((float)w->h - w->geomH) < 0.6f)
				{
					w->geomAnimActive = false;
				}
				wmCompMarkDirtyRect(comp, (int)w->geomX - 40, (int)w->geomY - 40, (int)w->geomW + 80, (int)w->geomH + 80);
			}
		}
		for (int i = 0; i < comp->windowCount; i++)
		{
			WmCompWindow *w = &comp->windows[i];
			if (!w->mapped || !w->hasCurCornerRadius)
			{
				continue;
			}
			float diff = w->rules.cornerRadius - w->curCornerRadius;
			if (fabsf(diff) > 0.05f)
			{
				w->curCornerRadius += diff * factor;
				if (fabsf(w->rules.cornerRadius - w->curCornerRadius) <= 0.08f)
				{
					w->curCornerRadius = w->rules.cornerRadius;
				}
				wmCompMarkWindowDirty(comp, w);
			}
		}
	}

	bool wasPreviewMapped = state->snapPreview.mapped;
	bool snapStillAnim = wmSnapPreviewStep(state, nowSec);
	bool previewJustHidden = (wasPreviewMapped || state->snapPreview.hasLastDrawnRect) && !state->snapPreview.mapped;
	if (previewJustHidden)
	{
		if (state->snapPreview.hasLastDrawnRect)
		{
			WmRect prev = state->snapPreview.lastDrawnRect;
			wmCompMarkDirtyRect(comp, prev.x - 8, prev.y - 8, prev.w + 16, prev.h + 16);
			state->snapPreview.hasLastDrawnRect = false;
		}
		comp->needsRedraw = true;
	}

	wmCompUpdateUnredirect(state, comp, anyAnim || state->snapPreview.mapped);
	if (comp->unredirectedWin != None && !comp->overlayMapped)
	{
		comp->needsRedraw = false;
		comp->lastRenderSec = nowSec;
		return;
	}

	double tFrameStart = wmCompMonotonicSec();
	comp->perf.lastWaitMs = 0.0;
	comp->perf.lastDrawMs = 0.0;
	comp->perf.lastPresentMs = 0.0;
	comp->perf.lastBlurPasses = 0;

	double tTexStart = tFrameStart;
	wmCompSyncWindowTextures(comp);
	double texMs = (wmCompMonotonicSec() - tTexStart) * 1000.0;

	WmCompDrawItem items[WM_COMP_MAX_WINDOWS + WM_COMP_MAX_GHOSTS + 1];
	bool stillAnimating = false;
	int count = wmCompBuildDrawList(state, comp, nowSec, items, WM_COMP_MAX_WINDOWS + WM_COMP_MAX_GHOSTS, &stillAnimating);

	if (state->snapPreview.mapped)
	{
		WmCompDrawItem overlayItem;
		memset(&overlayItem, 0, sizeof(overlayItem));
		if (wmSnapPreviewFillDrawItem(state, &overlayItem))
		{
			items[count++] = overlayItem;
		}

		WmRect curRect = {
			(int)floor(state->snapPreview.x.value),
			(int)floor(state->snapPreview.y.value),
			(int)ceil(state->snapPreview.w.value) + 1,
			(int)ceil(state->snapPreview.h.value) + 1
		};
		if (snapStillAnim || !state->snapPreview.hasLastDrawnRect ||
			curRect.x != state->snapPreview.lastDrawnRect.x ||
			curRect.y != state->snapPreview.lastDrawnRect.y ||
			curRect.w != state->snapPreview.lastDrawnRect.w ||
			curRect.h != state->snapPreview.lastDrawnRect.h)
		{
			if (state->snapPreview.hasLastDrawnRect)
			{
				WmRect prev = state->snapPreview.lastDrawnRect;
				wmCompMarkDirtyRect(comp, prev.x - 8, prev.y - 8, prev.w + 16, prev.h + 16);
			}
			wmCompMarkDirtyRect(comp, curRect.x - 8, curRect.y - 8, curRect.w + 16, curRect.h + 16);
		}
		state->snapPreview.lastDrawnRect = curRect;
		state->snapPreview.hasLastDrawnRect = true;
	}

	if (anyAnim)
	{
		for (int i = 0; i < comp->windowCount; i++)
		{
			if (comp->windows[i].anim.kind != WM_COMP_ANIM_NONE)
			{
				const WmCompWindow *w = &comp->windows[i];
				wmCompMarkDirtyRect(comp, w->x - 40, w->y - 120, w->w + 80, w->h + 240);
			}
		}
		for (int g = 0; g < WM_COMP_MAX_GHOSTS; g++)
		{
			if (comp->ghosts[g].active)
			{
				const WmCompGhost *gh = &comp->ghosts[g];
				wmCompMarkDirtyRect(comp, gh->x - 40, gh->y - 120, gh->w + 80, gh->h + 240);
			}
		}
	}

	if (!comp->hasDirtyRect)
	{
		wmCompMarkFullDirty(comp);
	}

	double tRenderStart = wmCompMonotonicSec();
	comp->backend->renderFrame(comp, items, count, comp->wallpaperTex, comp->wallpaperW, comp->wallpaperH);
	double tFrameEnd = wmCompMonotonicSec();
	double renderMs = (tFrameEnd - tRenderStart) * 1000.0;
	double frameMs = (tFrameEnd - tFrameStart) * 1000.0;
	wmCompPublishPerfProperty(comp, tFrameEnd, frameMs, texMs, renderMs);

	comp->hasDirtyRect = false;
	comp->dirtyRectCount = 0;
	comp->needsRedraw = false;
	comp->lastRenderSec = nowSec;
}
