#include "services/snap/veilSnapPreview.h"
#include "state/veilState.h"
#include "renderer/veilRenderer.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#include <X11/extensions/Xfixes.h>
#include <X11/extensions/shape.h>

static Window gPreviewWin = None;
static VeilRenderTarget *gPreviewTarget = NULL;
static int gPreviewW = 0;
static int gPreviewH = 0;
static bool gPreviewMapped = false;
static VeilSpring gAlphaSpring;

void veilSnapPreviewInit(void)
{
	gPreviewWin = None;
	gPreviewTarget = NULL;
	gPreviewW = 0;
	gPreviewH = 0;
	gPreviewMapped = false;
	veilSpringInit(&gAlphaSpring, 0.0, 260.0, 24.0);
}

void veilSnapPreviewHide(VeilState *state)
{
	if (gPreviewMapped && gPreviewWin != None && state->display != NULL)
	{
		XUnmapWindow(state->display, gPreviewWin);
		gPreviewMapped = false;
		XFlush(state->display);
	}
}

void veilSnapPreviewShow(VeilState *state, int x, int y, int w, int h)
{
	if (gPreviewWin == None)
	{
		gPreviewWin = veilX11CreateArgbWindow(
			state,
			x,
			y,
			w,
			h,
			true,
			VEIL_WINTYPE_POPUP,
			"veilSnapPreview",
			"Gellium Snap Preview",
			ExposureMask
		);

		XserverRegion empty = XFixesCreateRegion(state->display, NULL, 0);
		XFixesSetWindowShapeRegion(state->display, gPreviewWin, ShapeInput, 0, 0, empty);
		XFixesDestroyRegion(state->display, empty);

		if (state->renderer != NULL)
		{
			gPreviewTarget = veilRenderTargetCreate(state->renderer, gPreviewWin, state->argbVisual, 32, w, h);
		}
		gPreviewW = w;
		gPreviewH = h;
	}
	else
	{
		XMoveResizeWindow(state->display, gPreviewWin, x, y, (unsigned int)w, (unsigned int)h);
		if (w != gPreviewW || h != gPreviewH)
		{
			if (gPreviewTarget != NULL)
			{
				veilRenderTargetResize(gPreviewTarget, w, h);
			}
			gPreviewW = w;
			gPreviewH = h;
		}
	}

	if (!gPreviewMapped)
	{
		XMapRaised(state->display, gPreviewWin);
		gPreviewMapped = true;
	}
}

bool veilSnapPreviewStep(const VeilState *state, double dt, bool active)
{
	gAlphaSpring.target = active ? 1.0 : 0.0;
	bool animating = veilSpringStep(&gAlphaSpring, dt, state->config.reducedMotion);
	if (gAlphaSpring.value < 0.02 && gAlphaSpring.target < 0.5)
	{
		veilSnapPreviewHide((VeilState *)state);
	}

	return animating;
}

void veilSnapPreviewRender(VeilState *state)
{
	if (!gPreviewMapped || gPreviewTarget == NULL || gAlphaSpring.value < 0.02)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(gPreviewTarget);
	if (c == NULL)
	{
		return;
	}

	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });

	double alpha = veilClamp(gAlphaSpring.value, 0.0, 1.0);
	const VeilTokens *t = &state->tokens;
	double pad = 4.0;
	double w = (double)gPreviewW - pad * 2.0;
	double h = (double)gPreviewH - pad * 2.0;

	veilCanvasFillStrokeRect(
		c,
		pad,
		pad,
		w,
		h,
		t->radiusMedium,
		veilColorAlpha(t->accent, 0.22 * alpha),
		2.0,
		veilColorAlpha(t->accent, 0.85 * alpha)
	);

	veilRenderTargetEnd(gPreviewTarget, c);
}

void veilSnapPreviewDestroy(VeilState *state)
{
	veilSnapPreviewHide(state);
	if (gPreviewTarget != NULL)
	{
		veilRenderTargetDestroy(gPreviewTarget);
		gPreviewTarget = NULL;
	}

	if (gPreviewWin != None && state->display != NULL)
	{
		XDestroyWindow(state->display, gPreviewWin);
		gPreviewWin = None;
	}
}
