#include "wm/wmLayout.h"

#include <stdlib.h>

static int maxInt(int a, int b)
{
	return a > b ? a : b;
}

static int minInt(int a, int b)
{
	return a < b ? a : b;
}

int wmLayoutMonitorAtPoint(const WmMonitor *monitors, int count, int primaryIndex, int x, int y)
{
	if (monitors == NULL || count <= 0)
	{
		return 0;
	}

	for (int i = 0; i < count; i++)
	{
		if (x >= monitors[i].x && x < monitors[i].x + monitors[i].w &&
			y >= monitors[i].y && y < monitors[i].y + monitors[i].h)
		{
			return i;
		}
	}

	int best = (primaryIndex >= 0 && primaryIndex < count) ? primaryIndex : 0;
	long bestDist = 1L << 60;
	for (int i = 0; i < count; i++)
	{
		int cx = monitors[i].x + monitors[i].w / 2;
		int cy = monitors[i].y + monitors[i].h / 2;
		long dx = (long)(x - cx);
		long dy = (long)(y - cy);
		long dist = dx * dx + dy * dy;
		if (dist < bestDist)
		{
			bestDist = dist;
			best = i;
		}
	}

	return best;
}

WmRect wmLayoutComputeWorkArea(
	const WmMonitor *monitors,
	int monitorCount,
	int monitorIndex,
	int rootW,
	int rootH,
	const WmStrut *struts,
	int strutCount
)
{
	WmRect area = { 0, 0, rootW > 0 ? rootW : 800, rootH > 0 ? rootH : 600 };
	if (monitors == NULL || monitorCount <= 0 || monitorIndex < 0 || monitorIndex >= monitorCount)
	{
		return area;
	}

	const WmMonitor *mon = &monitors[monitorIndex];
	int left = mon->x;
	int top = mon->y;
	int right = mon->x + mon->w;
	int bottom = mon->y + mon->h;

	for (int i = 0; i < strutCount; i++)
	{
		const WmStrut *s = &struts[i];

		if (s->top > 0)
		{
			int sx0 = s->topEndX > 0 ? s->topStartX : 0;
			int sx1 = s->topEndX > 0 ? s->topEndX + 1 : rootW;
			if (sx0 < right && sx1 > left && s->top > top && s->top < bottom - 80)
			{
				top = s->top;
			}
		}

		if (s->bottom > 0)
		{
			int sx0 = s->bottomEndX > 0 ? s->bottomStartX : 0;
			int sx1 = s->bottomEndX > 0 ? s->bottomEndX + 1 : rootW;
			int cutY = rootH - s->bottom;
			if (sx0 < right && sx1 > left && cutY < bottom && cutY > top + 80)
			{
				bottom = cutY;
			}
		}

		if (s->left > 0)
		{
			int sy0 = s->leftEndY > 0 ? s->leftStartY : 0;
			int sy1 = s->leftEndY > 0 ? s->leftEndY + 1 : rootH;
			if (sy0 < bottom && sy1 > top && s->left > left && s->left < right - 120)
			{
				left = s->left;
			}
		}

		if (s->right > 0)
		{
			int sy0 = s->rightEndY > 0 ? s->rightStartY : 0;
			int sy1 = s->rightEndY > 0 ? s->rightEndY + 1 : rootH;
			int cutX = rootW - s->right;
			if (sy0 < bottom && sy1 > top && cutX < right && cutX > left + 120)
			{
				right = cutX;
			}
		}
	}

	area.x = left;
	area.y = top;
	area.w = maxInt(120, right - left);
	area.h = maxInt(80, bottom - top);
	return area;
}

bool wmLayoutComputeSnapRect(WmRect workArea, WmSnapZone zone, int gap, WmRect *out)
{
	if (out == NULL)
	{
		return false;
	}

	int halfW = (workArea.w - gap * 3) / 2;
	int halfH = (workArea.h - gap * 3) / 2;

	switch (zone)
	{
		case WM_SNAP_LEFT:
			out->x = workArea.x + gap;
			out->y = workArea.y + gap;
			out->w = halfW;
			out->h = workArea.h - gap * 2;
			return true;

		case WM_SNAP_RIGHT:
			out->x = workArea.x + gap * 2 + halfW;
			out->y = workArea.y + gap;
			out->w = workArea.w - gap * 3 - halfW;
			out->h = workArea.h - gap * 2;
			return true;

		case WM_SNAP_MAXIMIZE:
			*out = workArea;
			return true;

		case WM_SNAP_TOP_LEFT:
			out->x = workArea.x + gap;
			out->y = workArea.y + gap;
			out->w = halfW;
			out->h = halfH;
			return true;

		case WM_SNAP_TOP_RIGHT:
			out->x = workArea.x + gap * 2 + halfW;
			out->y = workArea.y + gap;
			out->w = workArea.w - gap * 3 - halfW;
			out->h = halfH;
			return true;

		case WM_SNAP_BOTTOM_LEFT:
			out->x = workArea.x + gap;
			out->y = workArea.y + gap * 2 + halfH;
			out->w = halfW;
			out->h = workArea.h - gap * 3 - halfH;
			return true;

		case WM_SNAP_BOTTOM_RIGHT:
			out->x = workArea.x + gap * 2 + halfW;
			out->y = workArea.y + gap * 2 + halfH;
			out->w = workArea.w - gap * 3 - halfW;
			out->h = workArea.h - gap * 3 - halfH;
			return true;

		case WM_SNAP_CENTER:
			out->w = (workArea.w * 72) / 100;
			out->h = (workArea.h * 78) / 100;
			out->x = workArea.x + (workArea.w - out->w) / 2;
			out->y = workArea.y + (workArea.h - out->h) / 2;
			return true;

		case WM_SNAP_NONE:
		default:
			return false;
	}
}

WmRect wmLayoutComputeMoveAcrossMonitors(
	WmRect currentFrame,
	WmRect srcWork,
	WmRect dstWork,
	bool isMaximized,
	bool isFullscreen,
	WmRect dstFullMonitor
)
{
	if (isFullscreen)
	{
		return dstFullMonitor;
	}

	if (isMaximized || (abs(currentFrame.w - srcWork.w) <= 24 && abs(currentFrame.h - srcWork.h) <= 24))
	{
		return dstWork;
	}

	double relX = srcWork.w > 0 ? (double)(currentFrame.x - srcWork.x) / (double)srcWork.w : 0.1;
	double relY = srcWork.h > 0 ? (double)(currentFrame.y - srcWork.y) / (double)srcWork.h : 0.1;

	WmRect dst;
	dst.w = minInt(currentFrame.w, dstWork.w);
	dst.h = minInt(currentFrame.h, dstWork.h);
	dst.x = dstWork.x + (int)(relX * (double)dstWork.w);
	dst.y = dstWork.y + (int)(relY * (double)dstWork.h);

	if (dst.x < dstWork.x)
	{
		dst.x = dstWork.x;
	}

	if (dst.y < dstWork.y)
	{
		dst.y = dstWork.y;
	}

	if (dst.x + dst.w > dstWork.x + dstWork.w)
	{
		dst.x = dstWork.x + dstWork.w - dst.w;
	}

	if (dst.y + dst.h > dstWork.y + dstWork.h)
	{
		dst.y = dstWork.y + dstWork.h - dst.h;
	}

	return dst;
}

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
)
{
	int cw = desiredFrame.w - frameLeft - frameRight;
	int ch = desiredFrame.h - frameTop - frameBottom;

	int effMinW = maxInt(64, minW);
	int effMinH = maxInt(48, minH);
	if (cw < effMinW)
	{
		cw = effMinW;
	}

	if (ch < effMinH)
	{
		ch = effMinH;
	}

	if (maxW > 0 && maxW >= effMinW && cw > maxW)
	{
		cw = maxW;
	}

	if (maxH > 0 && maxH >= effMinH && ch > maxH)
	{
		ch = maxH;
	}

	if (incW > 1 && cw > baseW)
	{
		cw = baseW + ((cw - baseW) / incW) * incW;
		if (cw < effMinW)
		{
			cw = effMinW;
		}
	}

	if (incH > 1 && ch > baseH)
	{
		ch = baseH + ((ch - baseH) / incH) * incH;
		if (ch < effMinH)
		{
			ch = effMinH;
		}
	}

	WmRect out = desiredFrame;
	out.w = cw + frameLeft + frameRight;
	out.h = ch + frameTop + frameBottom;
	return out;
}

WmSnapZone wmLayoutDetectHotSpot(const WmMonitor *mon, WmRect workArea, int px, int py)
{
	if (mon == NULL)
	{
		return WM_SNAP_NONE;
	}

	int edgePad = 14;
	int cornerPad = 42;
	int topEdge = workArea.y;

	bool nearLeft = px <= mon->x + edgePad;
	bool nearRight = px >= mon->x + mon->w - 1 - edgePad;
	bool nearTop = py <= topEdge + edgePad;
	bool nearBottom = py >= mon->y + mon->h - 1 - edgePad;

	bool inCornerLeft = px <= mon->x + cornerPad;
	bool inCornerRight = px >= mon->x + mon->w - 1 - cornerPad;
	bool inCornerTop = py <= topEdge + cornerPad;
	bool inCornerBottom = py >= mon->y + mon->h - 1 - cornerPad;

	if ((nearLeft && inCornerTop) || (nearTop && inCornerLeft))
	{
		return WM_SNAP_TOP_LEFT;
	}

	if ((nearRight && inCornerTop) || (nearTop && inCornerRight))
	{
		return WM_SNAP_TOP_RIGHT;
	}

	if ((nearLeft && inCornerBottom) || (nearBottom && inCornerLeft))
	{
		return WM_SNAP_BOTTOM_LEFT;
	}

	if ((nearRight && inCornerBottom) || (nearBottom && inCornerRight))
	{
		return WM_SNAP_BOTTOM_RIGHT;
	}

	if (nearTop)
	{
		return WM_SNAP_MAXIMIZE;
	}

	if (nearLeft)
	{
		return WM_SNAP_LEFT;
	}

	if (nearRight)
	{
		return WM_SNAP_RIGHT;
	}

	return WM_SNAP_NONE;
}

WmRect wmLayoutResizeFromEdge(WmRect startRect, WmFrameHit edge, int dx, int dy, int minFrameW, int minFrameH)
{
	int left = startRect.x;
	int top = startRect.y;
	int right = startRect.x + startRect.w;
	int bottom = startRect.y + startRect.h;

	if (minFrameW < 80)
	{
		minFrameW = 80;
	}

	if (minFrameH < 64)
	{
		minFrameH = 64;
	}

	if (edge == WM_HIT_EDGE_LEFT || edge == WM_HIT_EDGE_TOPLEFT || edge == WM_HIT_EDGE_BOTTOMLEFT)
	{
		left = minInt(startRect.x + dx, right - minFrameW);
	}

	if (edge == WM_HIT_EDGE_RIGHT || edge == WM_HIT_EDGE_TOPRIGHT || edge == WM_HIT_EDGE_BOTTOMRIGHT)
	{
		right = maxInt(startRect.x + startRect.w + dx, left + minFrameW);
	}

	if (edge == WM_HIT_EDGE_TOP || edge == WM_HIT_EDGE_TOPLEFT || edge == WM_HIT_EDGE_TOPRIGHT)
	{
		top = minInt(startRect.y + dy, bottom - minFrameH);
	}

	if (edge == WM_HIT_EDGE_BOTTOM || edge == WM_HIT_EDGE_BOTTOMLEFT || edge == WM_HIT_EDGE_BOTTOMRIGHT)
	{
		bottom = maxInt(startRect.y + startRect.h + dy, top + minFrameH);
	}

	WmRect out = { left, top, right - left, bottom - top };
	return out;
}

WmRect wmLayoutPlaceNewWindow(WmRect workArea, int frameW, int frameH, int cascadeIndex)
{
	int w = minInt(frameW, workArea.w);
	int h = minInt(frameH, workArea.h);
	int step = 28;
	int offset = (cascadeIndex % 8) * step;

	int x = workArea.x + (workArea.w - w) / 2 + offset - step * 2;
	int y = workArea.y + (workArea.h - h) / 2 + offset - step * 2;

	if (x < workArea.x + 8)
	{
		x = workArea.x + 8;
	}

	if (y < workArea.y + 8)
	{
		y = workArea.y + 8;
	}

	if (x + w > workArea.x + workArea.w)
	{
		x = workArea.x + workArea.w - w;
	}

	if (y + h > workArea.y + workArea.h)
	{
		y = workArea.y + workArea.h - h;
	}

	if (x < workArea.x)
	{
		x = workArea.x;
	}

	if (y < workArea.y)
	{
		y = workArea.y;
	}

	WmRect out = { x, y, w, h };
	return out;
}

WmRect wmLayoutClampTopStrut(
	WmRect rect,
	const WmMonitor *monitors,
	int monitorCount,
	int monitorIndex,
	WmRect workArea,
	bool preserveBottom,
	int minFrameH
)
{
	if (monitors == NULL || monitorIndex < 0 || monitorIndex >= monitorCount)
	{
		return rect;
	}
	if (workArea.y <= monitors[monitorIndex].y || rect.y >= workArea.y)
	{
		return rect;
	}

	int cx = rect.x + rect.w / 2;
	for (int i = 0; i < monitorCount; i++)
	{
		if (i == monitorIndex)
		{
			continue;
		}
		const WmMonitor *m = &monitors[i];
		if (cx >= m->x && cx < m->x + m->w && rect.y >= m->y && rect.y < m->y + m->h)
		{
			return rect;
		}
	}

	if (preserveBottom)
	{
		int bottom = rect.y + rect.h;
		rect.y = workArea.y;
		rect.h = bottom - rect.y;
		if (rect.h < minFrameH)
		{
			rect.h = minFrameH;
		}
	}
	else
	{
		rect.y = workArea.y;
	}
	return rect;
}
