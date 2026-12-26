#ifndef VEIL_WM_LAYOUT_H
#define VEIL_WM_LAYOUT_H

#include "wm/wmState.h"

int wmLayoutMonitorAtPoint(const WmMonitor *monitors, int count, int primaryIndex, int x, int y);
WmRect wmLayoutComputeWorkArea(
	const WmMonitor *monitors,
	int monitorCount,
	int monitorIndex,
	int rootW,
	int rootH,
	const WmStrut *struts,
	int strutCount
);
bool wmLayoutComputeSnapRect(WmRect workArea, WmSnapZone zone, int gap, WmRect *out);
WmRect wmLayoutComputeMoveAcrossMonitors(
	WmRect currentFrame,
	WmRect srcWork,
	WmRect dstWork,
	bool isMaximized,
	bool isFullscreen,
	WmRect dstFullMonitor
);
WmRect wmLayoutClampClientSize(
	WmRect desiredFrame,
	int frameLeft,
	int frameRight,
	int frameTop,
	int frameBottom,
	int minW,
	int minH,
	int maxW,
	int maxH,
	int baseW,
	int baseH,
	int incW,
	int incH
);
WmSnapZone wmLayoutDetectHotSpot(const WmMonitor *mon, WmRect workArea, int px, int py);
WmRect wmLayoutResizeFromEdge(WmRect startRect, WmFrameHit edge, int dx, int dy, int minFrameW, int minFrameH);
WmRect wmLayoutPlaceNewWindow(WmRect workArea, int frameW, int frameH, int cascadeIndex);
WmRect wmLayoutClampTopStrut(
	WmRect rect,
	const WmMonitor *monitors,
	int monitorCount,
	int monitorIndex,
	WmRect workArea,
	bool preserveBottom,
	int minFrameH
);

#endif
