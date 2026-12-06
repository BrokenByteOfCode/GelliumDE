#include "services/display/veilDisplay.h"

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

static VeilDisplayPlan buildTwoMonitorPlan(void)
{
	VeilDisplayPlan plan;
	memset(&plan, 0, sizeof(plan));
	plan.outputCount = 2;
	plan.loaded = true;

	VeilDisplayOutput *a = &plan.outputs[0];
	snprintf(a->name, sizeof(a->name), "DP-1");
	a->connected = true;
	a->enabled = true;
	a->isPrimary = true;
	a->x = 0;
	a->y = 0;
	a->width = 1920;
	a->height = 1080;
	a->refreshHz = 144.0;
	a->rotation = VEIL_ROT_NORMAL;
	a->modes[0] = (VeilDisplayMode){ 1920, 1080, 144.0 };
	a->modes[1] = (VeilDisplayMode){ 1920, 1080, 60.0 };
	a->modes[2] = (VeilDisplayMode){ 1280, 720, 60.0 };
	a->modeCount = 3;
	a->selectedMode = 0;

	VeilDisplayOutput *b = &plan.outputs[1];
	snprintf(b->name, sizeof(b->name), "HDMI-1");
	b->connected = true;
	b->enabled = true;
	b->isPrimary = false;
	b->x = 1920;
	b->y = 0;
	b->width = 1280;
	b->height = 1024;
	b->refreshHz = 60.0;
	b->rotation = VEIL_ROT_NORMAL;
	b->modes[0] = (VeilDisplayMode){ 1280, 1024, 75.0 };
	b->modes[1] = (VeilDisplayMode){ 1280, 1024, 60.0 };
	b->modeCount = 2;
	b->selectedMode = 1;

	return plan;
}

static void testActivationAndPrimaryGuard(void)
{
	VeilDisplayPlan plan = buildTwoMonitorPlan();
	check(veilDisplayActiveCount(&plan) == 2, "two active outputs initially");

	check(veilDisplayToggleEnabled(&plan, 0), "disabling primary succeeds when second exists");
	check(!plan.outputs[0].enabled, "output 0 disabled");
	check(!plan.outputs[0].isPrimary && plan.outputs[1].isPrimary, "primary transfers to remaining active output");
	check(plan.outputs[1].x == 0 && plan.outputs[1].y == 0, "remaining active output normalized to origin");

	check(!veilDisplayToggleEnabled(&plan, 1), "cannot disable last remaining active output");
	check(plan.outputs[1].enabled, "last output stays enabled");
	check(plan.statusIsError, "error status reported when attempting to disable last output");

	check(veilDisplayToggleEnabled(&plan, 0), "re-enabling disabled output succeeds");
	check(plan.outputs[0].enabled, "output 0 enabled again");
	check(plan.outputs[0].x == 1280 && plan.outputs[0].y == 0, "re-enabled output placed flush right of active monitor");
}

static void testModeAndRotationStepping(void)
{
	VeilDisplayPlan plan = buildTwoMonitorPlan();

	veilDisplayStepRefreshRate(&plan, 0, 1);
	check(fabs(plan.outputs[0].refreshHz - 60.0) < 0.1, "refresh stepper cycles within same resolution");
	check(plan.outputs[0].width == 1920 && plan.outputs[0].height == 1080, "resolution preserved when stepping refresh");

	veilDisplayStepResolution(&plan, 0, 1);
	check(plan.outputs[0].width == 1280 && plan.outputs[0].height == 720, "resolution stepper moves to next unique resolution");

	veilDisplaySetRotation(&plan, 0, VEIL_ROT_LEFT);
	int ew = 0;
	int eh = 0;
	veilDisplayEffectiveSize(&plan.outputs[0], &ew, &eh);
	check(ew == 720 && eh == 1280, "90-degree rotation swaps effective width and height");

	int resModes[VEIL_DISPLAY_MAX_MODES];
	int curRes = -1;
	int resCount = veilDisplayUniqueResolutions(&plan.outputs[0], resModes, VEIL_DISPLAY_MAX_MODES, &curRes);
	check(resCount == 2 && curRes == 1, "unique resolutions returns 2 modes and selects current");

	veilDisplaySelectMode(&plan, 0, resModes[0]);
	check(plan.outputs[0].width == 1920 && plan.outputs[0].height == 1080, "selectMode switches resolution");

	int rateModes[VEIL_DISPLAY_MAX_MODES];
	int curRate = -1;
	int rateCount = veilDisplayRefreshRatesForCurrentRes(&plan.outputs[0], rateModes, VEIL_DISPLAY_MAX_MODES, &curRate);
	check(rateCount == 2 && curRate == 1, "refresh rates for 1920x1080 returns 2 rates");

	veilDisplaySelectMode(&plan, 0, rateModes[0]);
	check(fabs(plan.outputs[0].refreshHz - 144.0) < 0.1, "selectMode switches refresh rate to 144 Hz");
}

static void testSnappingAndValidation(void)
{
	VeilDisplayPlan plan = buildTwoMonitorPlan();
	int sx = 0;
	int sy = 0;
	veilDisplaySnapPosition(&plan, 1, 1900, 18, &sx, &sy);
	check(sx == 1920 && sy == 0, "dragging near right edge and top alignment snaps cleanly");

	veilDisplaySnapPosition(&plan, 1, -1260, 20, &sx, &sy);
	check(sx == -1280 && sy == 0, "dragging near left edge snaps flush left");

	plan.outputs[1].x = -1280;
	plan.outputs[1].y = -100;
	veilDisplayNormalizePositions(&plan);
	check(plan.outputs[1].x == 0 && plan.outputs[1].y == 0, "normalization shifts leftmost/topmost active monitor to origin");
	check(plan.outputs[0].x == 1280 && plan.outputs[0].y == 100, "normalization preserves relative offset");

	check(veilDisplayIsValidOutputName("DVI-D-0"), "valid output name accepted");
	check(veilDisplayIsValidOutputName("DP-1-1.2"), "valid dotted output name accepted");
	check(!veilDisplayIsValidOutputName("DP-1;rm -rf /"), "shell metacharacters rejected");
	check(!veilDisplayIsValidOutputName(""), "empty output name rejected");
}

int main(void)
{
	testActivationAndPrimaryGuard();
	testModeAndRotationStepping();
	testSnappingAndValidation();

	if (gFailures > 0)
	{
		fprintf(stderr, "display_layout: %d failures\n", gFailures);
		return 1;
	}

	printf("display_layout: all tests passed\n");
	return 0;
}
