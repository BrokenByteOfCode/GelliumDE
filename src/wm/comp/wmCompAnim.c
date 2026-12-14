#include "wm/comp/wmCompInternal.h"

#include <math.h>
#include <string.h>

static float clamp01f(float v)
{
	if (v < 0.0f)
	{
		return 0.0f;
	}
	if (v > 1.0f)
	{
		return 1.0f;
	}
	return v;
}

static float evalCubicBezierEase(float x, float x1, float y1, float x2, float y2)
{
	if (x <= 0.0f)
	{
		return 0.0f;
	}
	if (x >= 1.0f)
	{
		return 1.0f;
	}

	float lo = 0.0f;
	float hi = 1.0f;
	for (int i = 0; i < 12; i++)
	{
		float u = 0.5f * (lo + hi);
		float inv = 1.0f - u;
		float bx = 3.0f * inv * inv * u * x1 + 3.0f * inv * u * u * x2 + u * u * u;
		if (bx < x)
		{
			lo = u;
		}
		else
		{
			hi = u;
		}
	}

	float u = 0.5f * (lo + hi);
	float inv = 1.0f - u;
	return 3.0f * inv * inv * u * y1 + 3.0f * inv * u * u * y2 + u * u * u;
}

static float evalSpringProgress(float elapsedSec, float wn, float zeta)
{
	if (elapsedSec <= 0.0f)
	{
		return 0.0f;
	}
	float wd = wn * sqrtf(1.0f - zeta * zeta);
	float decay = expf(-zeta * wn * elapsedSec);
	float k = zeta / sqrtf(1.0f - zeta * zeta);
	return 1.0f - decay * (cosf(wd * elapsedSec) + k * sinf(wd * elapsedSec));
}

void wmCompAnimStart(WmCompAnim *anim, WmCompAnimKind kind, double nowSec, bool reducedMotion)
{
	memset(anim, 0, sizeof(*anim));
	if (reducedMotion || kind == WM_COMP_ANIM_NONE)
	{
		return;
	}

	anim->kind = kind;
	anim->startSec = nowSec;

	switch (kind)
	{
		case WM_COMP_ANIM_OPEN:
			anim->duration = 0.22;
			anim->scaleFrom = 0.93f;
			anim->scaleTo = 1.0f;
			anim->offsetYFrom = 14.0f;
			anim->offsetYTo = 0.0f;
			anim->opacityFrom = 0.0f;
			anim->opacityTo = 1.0f;
			break;
		case WM_COMP_ANIM_CLOSE:
			anim->duration = 0.16;
			anim->scaleFrom = 1.0f;
			anim->scaleTo = 0.94f;
			anim->offsetYFrom = 0.0f;
			anim->offsetYTo = 0.0f;
			anim->opacityFrom = 1.0f;
			anim->opacityTo = 0.0f;
			break;
		case WM_COMP_ANIM_HIDE:
			anim->duration = 0.22;
			anim->scaleFrom = 1.0f;
			anim->scaleTo = 0.72f;
			anim->offsetYFrom = 0.0f;
			anim->offsetYTo = 110.0f;
			anim->opacityFrom = 1.0f;
			anim->opacityTo = 0.0f;
			break;
		case WM_COMP_ANIM_SHOW:
			anim->duration = 0.24;
			anim->scaleFrom = 0.72f;
			anim->scaleTo = 1.0f;
			anim->offsetYFrom = 110.0f;
			anim->offsetYTo = 0.0f;
			anim->opacityFrom = 0.0f;
			anim->opacityTo = 1.0f;
			break;
		case WM_COMP_ANIM_DRAWER_OPEN:
			anim->duration = 0.48;
			anim->scaleFrom = 1.0f;
			anim->scaleTo = 1.0f;
			anim->offsetYFrom = -50.0f;
			anim->offsetYTo = 0.0f;
			anim->opacityFrom = 0.0f;
			anim->opacityTo = 1.0f;
			break;
		case WM_COMP_ANIM_DRAWER_CLOSE:
			anim->duration = 0.26;
			anim->scaleFrom = 1.0f;
			anim->scaleTo = 1.0f;
			anim->offsetYFrom = 0.0f;
			anim->offsetYTo = -50.0f;
			anim->opacityFrom = 1.0f;
			anim->opacityTo = 0.0f;
			break;
		default:
			anim->kind = WM_COMP_ANIM_NONE;
			break;
	}
}

bool wmCompAnimIsActive(const WmCompAnim *anim, double nowSec)
{
	if (anim->kind == WM_COMP_ANIM_NONE || anim->duration <= 0.0)
	{
		return false;
	}
	return (nowSec - anim->startSec) < anim->duration;
}

void wmCompAnimSample(
	const WmCompAnim *anim,
	double nowSec,
	float *scaleOut,
	float *offsetYOut,
	float *opacityOut
)
{
	if (anim->kind == WM_COMP_ANIM_NONE || anim->duration <= 0.0)
	{
		*scaleOut = 1.0f;
		*offsetYOut = 0.0f;
		*opacityOut = 1.0f;
		return;
	}

	float elapsed = (float)(nowSec - anim->startSec);
	float raw = clamp01f(elapsed / (float)anim->duration);
	float eased = raw;
	float opacityEased = raw;
	if (anim->kind == WM_COMP_ANIM_DRAWER_OPEN)
	{
		eased = raw >= 0.999f ? 1.0f : evalSpringProgress(elapsed, 21.0f, 0.52f);
		opacityEased = evalCubicBezierEase(clamp01f(elapsed / 0.18f), 0.22f, 1.0f, 0.36f, 1.0f);
	}
	else if (anim->kind == WM_COMP_ANIM_DRAWER_CLOSE)
	{
		eased = evalCubicBezierEase(raw, 0.36f, -0.32f, 0.72f, 1.0f);
		opacityEased = evalCubicBezierEase(raw, 0.4f, 0.0f, 0.8f, 1.0f);
	}
	else if (anim->kind == WM_COMP_ANIM_OPEN || anim->kind == WM_COMP_ANIM_SHOW)
	{
		eased = evalCubicBezierEase(raw, 0.22f, 1.0f, 0.36f, 1.0f);
		opacityEased = eased;
	}
	else if (anim->kind == WM_COMP_ANIM_HIDE)
	{
		eased = evalCubicBezierEase(raw, 0.4f, 0.0f, 0.6f, 1.0f);
		opacityEased = eased;
	}
	else if (anim->kind == WM_COMP_ANIM_CLOSE)
	{
		eased = evalCubicBezierEase(raw, 0.4f, 0.0f, 1.0f, 1.0f);
		opacityEased = eased;
	}

	*scaleOut = anim->scaleFrom + (anim->scaleTo - anim->scaleFrom) * eased;
	*offsetYOut = anim->offsetYFrom + (anim->offsetYTo - anim->offsetYFrom) * eased;
	*opacityOut = clamp01f(anim->opacityFrom + (anim->opacityTo - anim->opacityFrom) * opacityEased);
}

static void destroyGhost(WmComp *comp, WmCompGhost *g)
{
	if (!g->active)
	{
		return;
	}
	if (g->texHandle != NULL && comp->backend != NULL)
	{
		comp->backend->destroyTex(comp, g->texHandle);
		g->texHandle = NULL;
	}
	if (g->pixmap != None && comp->display != NULL)
	{
		XFreePixmap(comp->display, g->pixmap);
		g->pixmap = None;
	}
	g->active = false;
}

void wmCompGhostClearAll(WmComp *comp)
{
	for (int i = 0; i < WM_COMP_MAX_GHOSTS; i++)
	{
		destroyGhost(comp, &comp->ghosts[i]);
	}
}

void wmCompGhostCancelForWindow(WmComp *comp, Window win)
{
	if (comp == NULL || win == None)
	{
		return;
	}
	for (int i = 0; i < WM_COMP_MAX_GHOSTS; i++)
	{
		if (comp->ghosts[i].active && comp->ghosts[i].anchorWin == win)
		{
			destroyGhost(comp, &comp->ghosts[i]);
			comp->needsRedraw = true;
		}
	}
}

void wmCompGhostSpawn(
	WmComp *comp,
	WmCompWindow *win,
	int stackIndex,
	WmCompAnimKind kind,
	double nowSec
)
{
	if (comp->reducedMotion || !win->rules.allowAnimations || win->rules.baseOpacity <= 0.01f ||
		win->texHandle == NULL || win->w <= 0 || win->h <= 0)
	{
		return;
	}

	int slot = -1;
	double oldestStart = 1e30;
	int oldestSlot = 0;
	for (int i = 0; i < WM_COMP_MAX_GHOSTS; i++)
	{
		if (comp->ghosts[i].active && comp->ghosts[i].anchorWin == win->win)
		{
			destroyGhost(comp, &comp->ghosts[i]);
			slot = i;
			break;
		}
		if (!comp->ghosts[i].active && slot < 0)
		{
			slot = i;
		}
		if (comp->ghosts[i].active && comp->ghosts[i].anim.startSec < oldestStart)
		{
			oldestStart = comp->ghosts[i].anim.startSec;
			oldestSlot = i;
		}
	}

	if (slot < 0)
	{
		slot = oldestSlot;
		destroyGhost(comp, &comp->ghosts[slot]);
	}

	WmCompGhost *g = &comp->ghosts[slot];
	memset(g, 0, sizeof(*g));
	g->active = true;
	g->anchorWin = win->win;
	g->stackIndex = stackIndex;
	g->x = win->x;
	g->y = win->y;
	g->w = win->w;
	g->h = win->h;
	g->hasAlpha = win->depth == 32;
	g->rules = win->rules;
	g->pixmap = win->pixmap;
	g->texHandle = win->texHandle;
	win->pixmap = None;
	win->texHandle = NULL;
	wmCompAnimStart(&g->anim, kind, nowSec, false);
	comp->needsRedraw = true;
}

bool wmCompGhostPruneAndCheckActive(WmComp *comp, double nowSec)
{
	bool anyActive = false;
	for (int i = 0; i < WM_COMP_MAX_GHOSTS; i++)
	{
		WmCompGhost *g = &comp->ghosts[i];
		if (!g->active)
		{
			continue;
		}
		if (!wmCompAnimIsActive(&g->anim, nowSec))
		{
			destroyGhost(comp, g);
			comp->needsRedraw = true;
			continue;
		}
		anyActive = true;
	}
	return anyActive;
}

static void computeMonitorClip(
	const WmState *state,
	const WmComp *comp,
	float x,
	float y,
	float w,
	float h,
	float *clipX,
	float *clipY,
	float *clipW,
	float *clipH
)
{
	int x0 = comp->rootW;
	int y0 = comp->rootH;
	int x1 = 0;
	int y1 = 0;
	bool found = false;

	for (int i = 0; i < state->monitorCount; i++)
	{
		const WmMonitor *m = &state->monitors[i];
		if (x + w > (float)m->x && x < (float)(m->x + m->w) &&
			y + h > (float)m->y && y < (float)(m->y + m->h))
		{
			if (!found || m->x < x0)
			{
				x0 = m->x;
			}
			if (!found || m->y < y0)
			{
				y0 = m->y;
			}
			if (!found || m->x + m->w > x1)
			{
				x1 = m->x + m->w;
			}
			if (!found || m->y + m->h > y1)
			{
				y1 = m->y + m->h;
			}
			found = true;
		}
	}

	if (!found)
	{
		*clipX = 0.0f;
		*clipY = 0.0f;
		*clipW = (float)comp->rootW;
		*clipH = (float)comp->rootH;
		return;
	}

	*clipX = (float)x0;
	*clipY = (float)y0;
	*clipW = (float)(x1 - x0);
	*clipH = (float)(y1 - y0);
}

static void fillDrawItem(
	const WmState *state,
	const WmComp *comp,
	WmCompDrawItem *dst,
	void *texHandle,
	float x,
	float y,
	float w,
	float h,
	bool hasAlpha,
	const WmCompRules *rules,
	const WmCompAnim *anim,
	double nowSec
)
{
	float scale = 1.0f;
	float offsetY = 0.0f;
	float animOpacity = 1.0f;
	wmCompAnimSample(anim, nowSec, &scale, &offsetY, &animOpacity);

	float fw = (float)w * scale;
	float fh = (float)h * scale;
	float fx = (float)x + ((float)w - fw) * 0.5f;
	float fy = (float)y + ((float)h - fh) * 0.5f + offsetY;

	dst->texHandle = texHandle;
	dst->x = fx;
	dst->y = fy;
	dst->w = fw;
	dst->h = fh;
	dst->opacity = clamp01f(rules->baseOpacity * animOpacity);
	dst->cornerRadius = rules->cornerRadius * scale;
	dst->hasAlpha = hasAlpha;
	dst->hasShadow = rules->hasShadow;
	dst->blurBackground = rules->blurBackground;
	if (rules->hasBlurRect)
	{
		dst->blurX = fx + rules->blurRectX * scale;
		dst->blurY = fy + rules->blurRectY * scale;
		dst->blurW = rules->blurRectW * scale;
		dst->blurH = rules->blurRectH * scale;
		dst->blurRadius = rules->blurRadius * scale;
	}
	else
	{
		dst->blurX = fx;
		dst->blurY = fy;
		dst->blurW = fw;
		dst->blurH = fh;
		dst->blurRadius = dst->cornerRadius;
	}
	dst->shadowRadius = 22.0f * scale;
	dst->shadowOpacity = 0.38f;
	dst->shadowOffsetX = 0.0f;
	dst->shadowOffsetY = 8.0f * scale;
	dst->borderWidth = 0.0f;
	dst->borderR = 0.0f;
	dst->borderG = 0.0f;
	dst->borderB = 0.0f;
	dst->borderA = 0.0f;
	dst->isOverlay = false;
	dst->fillR = 0.0f;
	dst->fillG = 0.0f;
	dst->fillB = 0.0f;
	dst->fillA = 0.0f;
	computeMonitorClip(
		state,
		comp,
		(float)x,
		(float)y,
		(float)w,
		(float)h,
		&dst->shadowClipX,
		&dst->shadowClipY,
		&dst->shadowClipW,
		&dst->shadowClipH
	);
}

int wmCompBuildDrawList(
	const WmState *state,
	WmComp *comp,
	double nowSec,
	WmCompDrawItem *outItems,
	int maxItems,
	bool *anyAnimatingOut
)
{
	int count = 0;
	bool anyAnim = false;

	for (int i = 0; i < comp->windowCount; i++)
	{
		for (int g = 0; g < WM_COMP_MAX_GHOSTS; g++)
		{
			WmCompGhost *ghost = &comp->ghosts[g];
			if (!ghost->active || ghost->stackIndex != i || ghost->texHandle == NULL)
			{
				continue;
			}
			if (count < maxItems)
			{
				fillDrawItem(
					state,
					comp,
					&outItems[count],
					ghost->texHandle,
					ghost->x,
					ghost->y,
					ghost->w,
					ghost->h,
					ghost->hasAlpha,
					&ghost->rules,
					&ghost->anim,
					nowSec
				);
				if (outItems[count].opacity > 0.004f)
				{
					count++;
				}
			}
			anyAnim = true;
		}

		WmCompWindow *w = &comp->windows[i];
		if (!w->mapped || w->isInputOnly || w->texHandle == NULL || w->w <= 0 || w->h <= 0)
		{
			continue;
		}

		if (wmCompAnimIsActive(&w->anim, nowSec))
		{
			anyAnim = true;
		}
		else if (w->anim.kind != WM_COMP_ANIM_NONE)
		{
			w->anim.kind = WM_COMP_ANIM_NONE;
		}

		if (count < maxItems)
		{
			WmCompRules drawRules = w->rules;
			if (w->hasCurCornerRadius)
			{
				drawRules.cornerRadius = w->curCornerRadius;
			}
			float drawX = (float)w->x;
			float drawY = (float)w->y;
			float drawW = (float)w->w;
			float drawH = (float)w->h;
			if (w->geomAnimActive)
			{
				drawX = w->geomX;
				drawY = w->geomY;
				drawW = w->geomW;
				drawH = w->geomH;
				anyAnim = true;
			}
			fillDrawItem(
				state,
				comp,
				&outItems[count],
				w->texHandle,
				drawX,
				drawY,
				drawW,
				drawH,
				w->depth == 32,
				&drawRules,
				&w->anim,
				nowSec
			);
			if (outItems[count].opacity > 0.004f)
			{
				count++;
			}
		}
	}

	for (int g = 0; g < WM_COMP_MAX_GHOSTS; g++)
	{
		WmCompGhost *ghost = &comp->ghosts[g];
		if (!ghost->active || ghost->stackIndex < comp->windowCount || ghost->texHandle == NULL)
		{
			continue;
		}
		if (count < maxItems)
		{
			fillDrawItem(
				state,
				comp,
				&outItems[count],
				ghost->texHandle,
				ghost->x,
				ghost->y,
				ghost->w,
				ghost->h,
				ghost->hasAlpha,
				&ghost->rules,
				&ghost->anim,
				nowSec
			);
			if (outItems[count].opacity > 0.004f)
			{
				count++;
			}
		}
		anyAnim = true;
	}

	if (anyAnimatingOut != NULL)
	{
		*anyAnimatingOut = anyAnim;
	}
	return count;
}
