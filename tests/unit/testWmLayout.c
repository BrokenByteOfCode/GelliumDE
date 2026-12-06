#include "wm/wmLayout.h"

#include <stdio.h>
#include <stdlib.h>

static int gFailures = 0;

static void check(bool cond, const char *name)
{
	if (!cond)
	{
		fprintf(stderr, "FAIL: %s\n", name);
		gFailures++;
	}
}

static void checkRect(WmRect actual, int x, int y, int w, int h, const char *name)
{
	if (actual.x != x || actual.y != y || actual.w != w || actual.h != h)
	{
		fprintf(stderr, "FAIL: %s (got %d,%d %dx%d expected %d,%d %dx%d)\n", name, actual.x, actual.y, actual.w, actual.h, x, y, w, h);
		gFailures++;
	}
}

static void testAsymmetricDualMonitors(void)
{
	WmMonitor mons[2] =
	{
		{ "DVI-D-0", 0, 130, 1920, 1080, true },
		{ "DP-1-1", 1920, 0, 1280, 1024, false }
	};

	check(wmLayoutMonitorAtPoint(mons, 2, 0, 500, 500) == 0, "monitorAtPoint left");
	check(wmLayoutMonitorAtPoint(mons, 2, 0, 2200, 300) == 1, "monitorAtPoint right");
	check(wmLayoutMonitorAtPoint(mons, 2, 0, 100, 50) == 0, "monitorAtPoint deadzone fallback primary");

	WmStrut struts[2];
	struts[0] = (WmStrut){ 0, 0, 162, 0, 0, 0, 0, 0, 0, 1919, 0, 0 };
	struts[1] = (WmStrut){ 0, 0, 32, 0, 0, 0, 0, 0, 1920, 3199, 0, 0 };

	WmRect work0 = wmLayoutComputeWorkArea(mons, 2, 0, 3200, 1210, struts, 2);
	WmRect work1 = wmLayoutComputeWorkArea(mons, 2, 1, 3200, 1210, struts, 2);

	checkRect(work0, 0, 162, 1920, 1048, "asymmetric left monitor top strut");
	checkRect(work1, 1920, 32, 1280, 992, "asymmetric right monitor top strut");

	WmStrut withBottom[3] = { struts[0], struts[1], { 0, 0, 0, 64, 0, 0, 0, 0, 0, 0, 0, 1919 } };
	WmRect work0Dock = wmLayoutComputeWorkArea(mons, 2, 0, 3200, 1210, withBottom, 3);
	WmRect work1Dock = wmLayoutComputeWorkArea(mons, 2, 1, 3200, 1210, withBottom, 3);
	checkRect(work0Dock, 0, 162, 1920, 984, "left monitor bottom strut");
	checkRect(work1Dock, 1920, 32, 1280, 992, "right monitor unaffected by left bottom strut");
}

static void testSnapZones(void)
{
	WmRect work = { 0, 32, 1000, 700 };
	WmRect out;

	check(wmLayoutComputeSnapRect(work, WM_SNAP_LEFT, 6, &out), "snap left ok");
	checkRect(out, 6, 38, 491, 688, "snap left rect");

	check(wmLayoutComputeSnapRect(work, WM_SNAP_RIGHT, 6, &out), "snap right ok");
	checkRect(out, 503, 38, 491, 688, "snap right rect");

	check(wmLayoutComputeSnapRect(work, WM_SNAP_MAXIMIZE, 6, &out), "snap max ok");
	checkRect(out, 0, 32, 1000, 700, "snap max rect");

	check(wmLayoutComputeSnapRect(work, WM_SNAP_TOP_LEFT, 6, &out), "snap tl ok");
	checkRect(out, 6, 38, 491, 341, "snap tl rect");

	check(wmLayoutComputeSnapRect(work, WM_SNAP_BOTTOM_RIGHT, 6, &out), "snap br ok");
	checkRect(out, 503, 385, 491, 341, "snap br rect");

	check(wmLayoutComputeSnapRect(work, WM_SNAP_CENTER, 6, &out), "snap center ok");
	check(out.w == 720 && out.h == 546, "snap center size");
	check(out.x == 140 && out.y == 109, "snap center position");
}

static void testCrossMonitorMove(void)
{
	WmRect srcWork = { 1920, 32, 1280, 992 };
	WmRect dstWork = { 0, 162, 1920, 1048 };
	WmRect dstFull = { 0, 130, 1920, 1080 };

	WmRect fsSrc = { 1920, 0, 1280, 1024 };
	WmRect fsDst = wmLayoutComputeMoveAcrossMonitors(fsSrc, srcWork, dstWork, false, true, dstFull);
	checkRect(fsDst, 0, 130, 1920, 1080, "fullscreen 1280x1024 adapts to 1920x1080");

	WmRect maxSrc = { 1920, 32, 1280, 992 };
	WmRect maxDst = wmLayoutComputeMoveAcrossMonitors(maxSrc, srcWork, dstWork, true, false, dstFull);
	checkRect(maxDst, 0, 162, 1920, 1048, "maximized adapts to dst workarea");

	WmRect bigFloat = { 100, 200, 1600, 900 };
	WmRect srcFullRight = { 1920, 0, 1280, 1024 };
	WmRect movedSmaller = wmLayoutComputeMoveAcrossMonitors(bigFloat, dstWork, srcWork, false, false, srcFullRight);
	check(movedSmaller.w <= srcWork.w && movedSmaller.h <= srcWork.h, "oversized floating window clamped to smaller monitor");
	check(movedSmaller.x >= srcWork.x && movedSmaller.y >= srcWork.y, "floating window inside dst workarea");
}

static void testClampSizeHints(void)
{
	WmRect desired = { 10, 10, 100, 80 };
	WmRect clamped = wmLayoutClampClientSize(desired, 4, 4, 30, 4, 300, 200, 800, 600, 0, 0, 0, 0);
	checkRect(clamped, 10, 10, 308, 234, "min size hint respected");

	WmRect huge = { 10, 10, 1200, 900 };
	WmRect clampedMax = wmLayoutClampClientSize(huge, 4, 4, 30, 4, 300, 200, 800, 600, 0, 0, 0, 0);
	checkRect(clampedMax, 10, 10, 808, 634, "max size hint respected");

	WmRect term = { 0, 0, 415, 341 };
	WmRect stepped = wmLayoutClampClientSize(term, 4, 4, 30, 4, 100, 100, 0, 0, 20, 20, 10, 16);
	int clientW = stepped.w - 8;
	int clientH = stepped.h - 34;
	check((clientW - 20) % 10 == 0 && (clientH - 20) % 16 == 0, "resize increment aligned");
}

static void testEightWayResize(void)
{
	WmRect start = { 200, 200, 400, 300 };

	checkRect(wmLayoutResizeFromEdge(start, WM_HIT_EDGE_LEFT, -50, 0, 160, 120), 150, 200, 450, 300, "resize left expand");
	checkRect(wmLayoutResizeFromEdge(start, WM_HIT_EDGE_RIGHT, 60, 0, 160, 120), 200, 200, 460, 300, "resize right expand");
	checkRect(wmLayoutResizeFromEdge(start, WM_HIT_EDGE_TOP, 0, -40, 160, 120), 200, 160, 400, 340, "resize top expand");
	checkRect(wmLayoutResizeFromEdge(start, WM_HIT_EDGE_BOTTOM, 0, 70, 160, 120), 200, 200, 400, 370, "resize bottom expand");
	checkRect(wmLayoutResizeFromEdge(start, WM_HIT_EDGE_TOPLEFT, -30, -20, 160, 120), 170, 180, 430, 320, "resize top-left");
	checkRect(wmLayoutResizeFromEdge(start, WM_HIT_EDGE_TOPRIGHT, 30, -20, 160, 120), 200, 180, 430, 320, "resize top-right");
	checkRect(wmLayoutResizeFromEdge(start, WM_HIT_EDGE_BOTTOMLEFT, -30, 20, 160, 120), 170, 200, 430, 320, "resize bottom-left");
	checkRect(wmLayoutResizeFromEdge(start, WM_HIT_EDGE_BOTTOMRIGHT, 30, 20, 160, 120), 200, 200, 430, 320, "resize bottom-right");

	WmRect minClamped = wmLayoutResizeFromEdge(start, WM_HIT_EDGE_TOPLEFT, 500, 500, 160, 120);
	checkRect(minClamped, 440, 380, 160, 120, "top-left min clamp preserves right/bottom anchor");
}

static void testHotSpotsAndPlacement(void)
{
	WmMonitor mon = { "MonLeft", 0, 60, 1000, 700, true };
	WmRect work = { 0, 92, 1000, 668 };

	check(wmLayoutDetectHotSpot(&mon, work, 5, 95) == WM_SNAP_TOP_LEFT, "hotspot top-left");
	check(wmLayoutDetectHotSpot(&mon, work, 995, 95) == WM_SNAP_TOP_RIGHT, "hotspot top-right");
	check(wmLayoutDetectHotSpot(&mon, work, 5, 755) == WM_SNAP_BOTTOM_LEFT, "hotspot bottom-left");
	check(wmLayoutDetectHotSpot(&mon, work, 995, 755) == WM_SNAP_BOTTOM_RIGHT, "hotspot bottom-right");
	check(wmLayoutDetectHotSpot(&mon, work, 5, 400) == WM_SNAP_LEFT, "hotspot left");
	check(wmLayoutDetectHotSpot(&mon, work, 995, 400) == WM_SNAP_RIGHT, "hotspot right");
	check(wmLayoutDetectHotSpot(&mon, work, 500, 93) == WM_SNAP_MAXIMIZE, "hotspot top maximize");
	check(wmLayoutDetectHotSpot(&mon, work, 500, 400) == WM_SNAP_NONE, "hotspot center none");

	WmRect p0 = wmLayoutPlaceNewWindow(work, 600, 400, 0);
	WmRect p1 = wmLayoutPlaceNewWindow(work, 600, 400, 1);
	check(p0.x >= work.x && p0.y >= work.y, "place window inside workarea");
	check(p1.x > p0.x && p1.y > p0.y, "cascade offsets subsequent windows");
}

int main(void)
{
	testAsymmetricDualMonitors();
	testSnapZones();
	testCrossMonitorMove();
	testClampSizeHints();
	testEightWayResize();
	testHotSpotsAndPlacement();

	if (gFailures > 0)
	{
		fprintf(stderr, "wm_layout: %d failures\n", gFailures);
		return 1;
	}
	printf("wm_layout: all tests passed\n");
	return 0;
}
