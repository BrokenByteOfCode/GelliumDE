#include "wm/wmSnapPreview.h"
#include "wm/wmLayout.h"

#include <math.h>
#include <string.h>

static double clampDouble(double v, double lo, double hi)
{
	if (v < lo)
	{
		return lo;
	}
	if (v > hi)
	{
		return hi;
	}
	return v;
}

static VeilColor mixAccentWhite(VeilColor accent, double whiteRatio, double alpha)
{
	double inv = 1.0 - whiteRatio;
	VeilColor out;
	out.r = clampDouble(accent.r * inv + whiteRatio, 0.0, 1.0);
	out.g = clampDouble(accent.g * inv + whiteRatio, 0.0, 1.0);
	out.b = clampDouble(accent.b * inv + whiteRatio, 0.0, 1.0);
	out.a = clampDouble(alpha, 0.0, 1.0);
	return out;
}

static void setGeomSpringParams(WmSnapPreview *p, double stiffness, double damping)
{
	p->x.stiffness = stiffness;
	p->x.damping = damping;
	p->y.stiffness = stiffness;
	p->y.damping = damping;
	p->w.stiffness = stiffness;
	p->w.damping = damping;
	p->h.stiffness = stiffness;
	p->h.damping = damping;
}

static void setGeomValues(WmSnapPreview *p, double x, double y, double w, double h)
{
	p->x.value = x;
	p->y.value = y;
	p->w.value = w;
	p->h.value = h;
	p->x.velocity = 0.0;
	p->y.velocity = 0.0;
	p->w.velocity = 0.0;
	p->h.velocity = 0.0;
}

static bool stepGeomSpring(VeilSpring *s, double dt, bool reducedMotion)
{
	bool active = veilSpringStep(s, dt, reducedMotion);
	if (!reducedMotion && fabs(s->value - s->target) < 0.35 && fabs(s->velocity) < 2.0)
	{
		s->value = s->target;
		s->velocity = 0.0;
		return false;
	}
	return active;
}

bool wmSnapPreviewComputeTargetRect(WmRect workArea, WmSnapZone zone, int gap, WmRect *outRect)
{
	if (outRect == NULL || zone == WM_SNAP_NONE)
	{
		return false;
	}

	WmRect rect;
	if (!wmLayoutComputeSnapRect(workArea, zone, gap, &rect))
	{
		return false;
	}

	if (zone == WM_SNAP_MAXIMIZE)
	{
		int inset = gap;
		if (rect.w > inset * 2 + 32 && rect.h > inset * 2 + 32)
		{
			rect.x += inset;
			rect.y += inset;
			rect.w -= inset * 2;
			rect.h -= inset * 2;
		}
	}

	*outRect = rect;
	return true;
}

void wmSnapPreviewReset(WmSnapPreview *preview)
{
	if (preview == NULL)
	{
		return;
	}
	memset(preview, 0, sizeof(*preview));
	preview->monitorIndex = -1;
	preview->zone = WM_SNAP_NONE;
	veilSpringInit(&preview->x, 0.0, 460.0, 40.0);
	veilSpringInit(&preview->y, 0.0, 460.0, 40.0);
	veilSpringInit(&preview->w, 64.0, 460.0, 40.0);
	veilSpringInit(&preview->h, 64.0, 460.0, 40.0);
	veilSpringInit(&preview->alpha, 0.0, 380.0, 36.0);
}

void wmSnapPreviewBegin(
	WmSnapPreview *preview,
	WmSnapZone zone,
	int monitorIndex,
	WmRect targetRect,
	WmRect dragRect,
	double nowSec,
	bool reducedMotion
)
{
	if (preview == NULL || zone == WM_SNAP_NONE)
	{
		return;
	}

	bool startingFresh = !preview->mapped || preview->alpha.value < 0.02;
	preview->mapped = true;
	preview->active = true;
	preview->zone = zone;
	preview->monitorIndex = monitorIndex;
	preview->targetRect = targetRect;
	preview->lastStepSec = nowSec;

	setGeomSpringParams(preview, 460.0, 40.0);
	preview->alpha.stiffness = 380.0;
	preview->alpha.damping = 36.0;

	if (reducedMotion)
	{
		setGeomValues(preview, (double)targetRect.x, (double)targetRect.y, (double)targetRect.w, (double)targetRect.h);
		preview->alpha.value = 1.0;
		preview->alpha.velocity = 0.0;
	}
	else if (startingFresh)
	{
		double sx = veilLerp((double)dragRect.x, (double)targetRect.x, 0.42);
		double sy = veilLerp((double)dragRect.y, (double)targetRect.y, 0.42);
		double sw = veilLerp((double)dragRect.w, (double)targetRect.w, 0.42);
		double sh = veilLerp((double)dragRect.h, (double)targetRect.h, 0.42);

		if (fabs(sw - (double)targetRect.w) < 14.0 && fabs(sh - (double)targetRect.h) < 14.0)
		{
			double inset = 14.0;
			sx = (double)targetRect.x + inset;
			sy = (double)targetRect.y + inset;
			sw = (double)targetRect.w - inset * 2.0;
			sh = (double)targetRect.h - inset * 2.0;
		}

		setGeomValues(preview, sx, sy, sw < 64.0 ? 64.0 : sw, sh < 48.0 ? 48.0 : sh);
		preview->alpha.value = 0.0;
		preview->alpha.velocity = 0.0;
	}

	preview->x.target = (double)targetRect.x;
	preview->y.target = (double)targetRect.y;
	preview->w.target = (double)targetRect.w;
	preview->h.target = (double)targetRect.h;
	preview->alpha.target = 1.0;
}

void wmSnapPreviewDismiss(WmSnapPreview *preview, bool snapped, double nowSec, bool reducedMotion)
{
	if (preview == NULL)
	{
		return;
	}

	preview->active = false;
	preview->zone = WM_SNAP_NONE;
	preview->monitorIndex = -1;

	if (!preview->mapped)
	{
		return;
	}

	preview->lastStepSec = nowSec;
	if (reducedMotion)
	{
		preview->alpha.value = 0.0;
		preview->alpha.target = 0.0;
		preview->alpha.velocity = 0.0;
		return;
	}

	preview->alpha.target = 0.0;
	if (snapped)
	{
		preview->alpha.stiffness = 560.0;
		preview->alpha.damping = 46.0;
		preview->x.target -= 4.0;
		preview->y.target -= 4.0;
		preview->w.target += 8.0;
		preview->h.target += 8.0;
	}
	else
	{
		preview->alpha.stiffness = 400.0;
		preview->alpha.damping = 36.0;
		double insetX = preview->w.target > 80.0 ? 12.0 : 0.0;
		double insetY = preview->h.target > 80.0 ? 12.0 : 0.0;
		preview->x.target += insetX;
		preview->y.target += insetY;
		preview->w.target -= insetX * 2.0;
		preview->h.target -= insetY * 2.0;
	}
}

bool wmSnapPreviewAdvance(WmSnapPreview *preview, double nowSec, bool reducedMotion)
{
	if (preview == NULL || !preview->mapped)
	{
		return false;
	}

	double dt = preview->lastStepSec > 0.0 ? (nowSec - preview->lastStepSec) : (1.0 / 120.0);
	dt = clampDouble(dt, 0.001, 0.033);
	preview->lastStepSec = nowSec;

	bool ax = stepGeomSpring(&preview->x, dt, reducedMotion);
	bool ay = stepGeomSpring(&preview->y, dt, reducedMotion);
	bool aw = stepGeomSpring(&preview->w, dt, reducedMotion);
	bool ah = stepGeomSpring(&preview->h, dt, reducedMotion);
	bool aa = veilSpringStep(&preview->alpha, dt, reducedMotion);

	if (preview->w.value < 16.0)
	{
		preview->w.value = 16.0;
	}
	if (preview->h.value < 16.0)
	{
		preview->h.value = 16.0;
	}
	preview->alpha.value = clampDouble(preview->alpha.value, 0.0, 1.0);

	return ax || ay || aw || ah || aa;
}

void wmSnapPreviewInit(WmState *state)
{
	if (state == NULL)
	{
		return;
	}
	wmSnapPreviewReset(&state->snapPreview);
	state->dragPreviewZone = WM_SNAP_NONE;
	state->dragPreviewMon = -1;
}

void wmSnapPreviewShutdown(WmState *state)
{
	if (state == NULL)
	{
		return;
	}
	wmSnapPreviewReset(&state->snapPreview);
	state->dragPreviewZone = WM_SNAP_NONE;
	state->dragPreviewMon = -1;
}

void wmSnapPreviewShow(WmState *state, WmSnapZone zone, int monitorIndex, WmRect workArea, WmRect dragRect)
{
	if (state == NULL || zone == WM_SNAP_NONE)
	{
		return;
	}

	WmRect targetRect;
	if (!wmSnapPreviewComputeTargetRect(workArea, zone, state->config.snapRoundedCorners ? state->config.snapGap : 0, &targetRect))
	{
		return;
	}

	wmSnapPreviewBegin(
		&state->snapPreview,
		zone,
		monitorIndex,
		targetRect,
		dragRect,
		veilAnimNowSec(),
		state->config.reducedMotion
	);

	state->dragPreviewZone = zone;
	state->dragPreviewMon = monitorIndex;
}

void wmSnapPreviewHide(WmState *state, bool snapped)
{
	if (state == NULL)
	{
		return;
	}

	state->dragPreviewZone = WM_SNAP_NONE;
	state->dragPreviewMon = -1;
	wmSnapPreviewDismiss(&state->snapPreview, snapped, veilAnimNowSec(), state->config.reducedMotion);

	if (state->config.reducedMotion && state->snapPreview.mapped)
	{
		state->snapPreview.mapped = false;
	}
}

bool wmSnapPreviewStep(WmState *state, double nowSec)
{
	if (state == NULL || !state->snapPreview.mapped)
	{
		return false;
	}

	bool animating = wmSnapPreviewAdvance(&state->snapPreview, nowSec, state->config.reducedMotion);
	if (!state->snapPreview.active && state->snapPreview.alpha.value < 0.01 && state->snapPreview.alpha.target < 0.01)
	{
		state->snapPreview.mapped = false;
		state->snapPreview.alpha.value = 0.0;
		state->snapPreview.alpha.velocity = 0.0;
		return true;
	}

	return animating;
}

bool wmSnapPreviewIsAnimating(const WmState *state)
{
	if (state == NULL || !state->snapPreview.mapped)
	{
		return false;
	}
	const WmSnapPreview *p = &state->snapPreview;
	if (!p->active)
	{
		return true;
	}
	return fabs(p->x.value - p->x.target) > 0.05 ||
		fabs(p->y.value - p->y.target) > 0.05 ||
		fabs(p->w.value - p->w.target) > 0.05 ||
		fabs(p->h.value - p->h.target) > 0.05 ||
		fabs(p->alpha.value - p->alpha.target) > 0.002;
}

bool wmSnapPreviewFillDrawItem(const WmState *state, WmCompDrawItem *item)
{
	if (state == NULL || item == NULL || !state->snapPreview.mapped)
	{
		return false;
	}

	const WmSnapPreview *p = &state->snapPreview;
	float opacity = (float)clampDouble(p->alpha.value, 0.0, 1.0);
	if (opacity <= 0.004f)
	{
		return false;
	}

	bool light = state->config.themeMode == VEIL_THEME_LIGHT;
	VeilColor fillCol = state->tokens.accent;
	VeilColor borderCol = mixAccentWhite(state->tokens.accent, light ? 0.14 : 0.36, light ? 0.90 : 0.94);

	item->texHandle = NULL;
	item->isOverlay = true;
	item->x = (float)p->x.value;
	item->y = (float)p->y.value;
	item->w = (float)p->w.value;
	item->h = (float)p->h.value;
	item->opacity = opacity;
	item->cornerRadius = (float)state->tokens.radiusMedium;
	item->hasAlpha = true;
	item->blurBackground = false;
	item->hasShadow = false;
	item->fillR = (float)fillCol.r;
	item->fillG = (float)fillCol.g;
	item->fillB = (float)fillCol.b;
	item->fillA = light ? 0.22f : 0.24f;
	item->borderWidth = 2.0f;
	item->borderR = (float)borderCol.r;
	item->borderG = (float)borderCol.g;
	item->borderB = (float)borderCol.b;
	item->borderA = (float)borderCol.a;
	return true;
}
