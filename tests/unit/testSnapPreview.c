#include "wm/wmSnapPreview.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int gFailures = 0;

static void check(bool cond, const char *name)
{
	if (!cond)
	{
		fprintf(stderr, "FAIL: %s\n", name);
		gFailures++;
	}
}

static void testTargetRects(void)
{
	WmRect work = { 0, 32, 1920, 1048 };
	WmRect out;

	check(!wmSnapPreviewComputeTargetRect(work, WM_SNAP_NONE, 6, &out), "none zone returns false");

	check(wmSnapPreviewComputeTargetRect(work, WM_SNAP_MAXIMIZE, 6, &out), "maximize zone succeeds");
	check(out.x == 6 && out.y == 38 && out.w == 1908 && out.h == 1036, "maximize preview inset by 6px");

	check(wmSnapPreviewComputeTargetRect(work, WM_SNAP_LEFT, 6, &out), "left zone succeeds");
	check(out.x == 6 && out.y == 38 && out.w == 951 && out.h == 1036, "left preview matches snap rect");
}

static void testEnterMorphAndDismiss(void)
{
	WmSnapPreview p;
	wmSnapPreviewReset(&p);

	WmRect work = { 0, 32, 1920, 1048 };
	WmRect drag = { 600, 300, 640, 420 };
	WmRect targetLeft;
	wmSnapPreviewComputeTargetRect(work, WM_SNAP_LEFT, 6, &targetLeft);

	wmSnapPreviewBegin(&p, WM_SNAP_LEFT, 0, targetLeft, drag, 1.0, false);
	check(p.mapped && p.active, "preview active and mapped on begin");
	check(p.alpha.value == 0.0 && p.alpha.target == 1.0, "alpha starts at 0 targeting 1");
	check(p.w.value < (double)targetLeft.w && p.x.value > (double)targetLeft.x, "starts blended from drag rect");

	double t = 1.0;
	for (int i = 0; i < 6; i++)
	{
		t += 0.016;
		wmSnapPreviewAdvance(&p, t, false);
	}
	check(p.alpha.value > 0.3 && p.alpha.value < 1.0, "alpha increases smoothly");
	check(p.x.value < (double)drag.x && p.x.value > (double)targetLeft.x, "x moves toward left target");

	for (int i = 0; i < 40; i++)
	{
		t += 0.016;
		wmSnapPreviewAdvance(&p, t, false);
	}
	check(fabs(p.x.value - (double)targetLeft.x) < 0.5, "x settles on left target");
	check(fabs(p.w.value - (double)targetLeft.w) < 0.5, "w settles on left target");
	check(fabs(p.alpha.value - 1.0) < 0.02, "alpha settles at 1");

	WmRect targetTopLeft;
	wmSnapPreviewComputeTargetRect(work, WM_SNAP_TOP_LEFT, 6, &targetTopLeft);
	wmSnapPreviewBegin(&p, WM_SNAP_TOP_LEFT, 0, targetTopLeft, drag, t, false);
	check(fabs(p.h.value - (double)targetLeft.h) < 1.0, "morph preserves current height without teleporting");
	check(fabs(p.h.target - (double)targetTopLeft.h) < 0.5, "morph updates height target");

	t += 0.032;
	wmSnapPreviewAdvance(&p, t, false);
	check(p.h.value < (double)targetLeft.h && p.h.value > (double)targetTopLeft.h, "height morphs smoothly between zones");

	wmSnapPreviewDismiss(&p, false, t, false);
	check(!p.active && p.mapped, "dismiss keeps mapped during fade out");
	check(p.alpha.target == 0.0, "dismiss targets zero alpha");
	check(p.w.target < (double)targetTopLeft.w, "cancel dismiss contracts rect");

	for (int i = 0; i < 40; i++)
	{
		t += 0.016;
		wmSnapPreviewAdvance(&p, t, false);
	}
	check(p.alpha.value < 0.01, "alpha fades to zero");

	wmSnapPreviewReset(&p);
	wmSnapPreviewBegin(&p, WM_SNAP_LEFT, 0, targetLeft, drag, 5.0, false);
	for (int i = 0; i < 30; i++)
	{
		wmSnapPreviewAdvance(&p, 5.0 + 0.016 * (double)(i + 1), false);
	}
	wmSnapPreviewDismiss(&p, true, 5.5, false);
	check(p.w.target > (double)targetLeft.w && p.h.target > (double)targetLeft.h, "snapped dismiss expands slightly");
}

static void testReducedMotionAndDrawItem(void)
{
	WmState state;
	memset(&state, 0, sizeof(state));
	state.rootW = 1920;
	state.rootH = 1080;
	state.config.reducedMotion = true;
	state.config.themeMode = VEIL_THEME_DARK;
	state.config.accentId = VEIL_ACCENT_OCEAN;
	veilConfigInitDefaults(&state.config);
	state.config.reducedMotion = true;
	veilTokensResolve(&state.config, &state.tokens);
	wmSnapPreviewInit(&state);

	WmRect work = { 0, 32, 1920, 1048 };
	WmRect drag = { 400, 200, 600, 400 };
	WmRect targetRight;
	wmSnapPreviewComputeTargetRect(work, WM_SNAP_RIGHT, 6, &targetRight);

	wmSnapPreviewBegin(&state.snapPreview, WM_SNAP_RIGHT, 0, targetRight, drag, 2.0, true);
	check(fabs(state.snapPreview.x.value - (double)targetRight.x) < 0.01, "reduced motion snaps x immediately");
	check(fabs(state.snapPreview.alpha.value - 1.0) < 0.01, "reduced motion snaps alpha immediately");

	WmCompDrawItem item;
	memset(&item, 0, sizeof(item));
	check(wmSnapPreviewFillDrawItem(&state, &item), "fill draw item returns true");
	check(item.borderWidth > 1.0f && item.borderA > 0.5f, "fill draw item sets crisp border");
	check(item.cornerRadius > 8.0f && !item.blurBackground, "fill draw item sets rounded corners without blur");

	wmSnapPreviewHide(&state, true);
	check(!state.snapPreview.mapped, "reduced motion hide unmaps immediately");
	check(!wmSnapPreviewFillDrawItem(&state, &item), "hidden preview returns false for draw item");
}

int main(void)
{
	testTargetRects();
	testEnterMorphAndDismiss();
	testReducedMotionAndDrawItem();

	if (gFailures > 0)
	{
		fprintf(stderr, "snap_preview: %d tests failed\n", gFailures);
		return 1;
	}

	printf("snap_preview: all tests passed\n");
	return 0;
}
