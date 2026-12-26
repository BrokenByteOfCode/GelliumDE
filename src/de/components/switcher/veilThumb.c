#include "components/switcher/veilThumb.h"
#include "state/veilState.h"

#include <X11/Xutil.h>
#include <X11/extensions/Xcomposite.h>
#include <stdint.h>
#include <string.h>

static bool gHasComposite = false;
static bool gCompositeChecked = false;
static bool gCaptureError = false;

static int silentCaptureErrorHandler(Display *dpy, XErrorEvent *ev)
{
	(void)dpy;
	(void)ev;
	gCaptureError = true;
	return 0;
}

static Window findTopLevelParent(Display *dpy, Window root, Window win)
{
	Window cur = win;
	for (int depth = 0; depth < 8; depth++)
	{
		Window r = None;
		Window p = None;
		Window *ch = NULL;
		unsigned int n = 0;
		if (!XQueryTree(dpy, cur, &r, &p, &ch, &n))
		{
			return win;
		}
		if (ch != NULL)
		{
			XFree(ch);
		}
		if (p == None || p == root)
		{
			return cur;
		}
		cur = p;
	}
	return cur;
}

static int maskShift(unsigned long mask)
{
	if (mask == 0)
	{
		return 0;
	}

	int shift = 0;
	while ((mask & 1UL) == 0UL)
	{
		mask >>= 1;
		shift++;
	}
	return shift;
}

VeilImage *veilThumbCaptureWindow(VeilState *state, Window clientWin, int thumbW, int thumbH)
{
	Display *dpy = state->display;
	if (!gCompositeChecked)
	{
		int evBase = 0;
		int errBase = 0;
		gHasComposite = XCompositeQueryExtension(dpy, &evBase, &errBase) != 0;
		gCompositeChecked = true;
	}
	if (!gHasComposite || thumbW < 8 || thumbH < 8)
	{
		return NULL;
	}

	XWindowAttributes clientAttrs;
	if (!XGetWindowAttributes(dpy, clientWin, &clientAttrs))
	{
		return NULL;
	}
	if (clientAttrs.map_state != IsViewable || clientAttrs.width < 8 || clientAttrs.height < 8)
	{
		return NULL;
	}

	Window topWin = findTopLevelParent(dpy, state->root, clientWin);
	XWindowAttributes topAttrs;
	if (!XGetWindowAttributes(dpy, topWin, &topAttrs))
	{
		return NULL;
	}
	if (topAttrs.map_state != IsViewable || topAttrs.width < 8 || topAttrs.height < 8)
	{
		return NULL;
	}

	int cropX = 0;
	int cropY = 0;
	int cropW = clientAttrs.width;
	int cropH = clientAttrs.height;
	if (topWin != clientWin)
	{
		Window child = None;
		XTranslateCoordinates(dpy, clientWin, topWin, 0, 0, &cropX, &cropY, &child);
		if (cropX < 0)
		{
			cropX = 0;
		}
		if (cropY < 0)
		{
			cropY = 0;
		}
		if (cropX + cropW > topAttrs.width)
		{
			cropW = topAttrs.width - cropX;
		}
		if (cropY + cropH > topAttrs.height)
		{
			cropH = topAttrs.height - cropY;
		}
	}
	if (cropW < 8 || cropH < 8)
	{
		return NULL;
	}

	gCaptureError = false;
	int (*prevHandler)(Display *, XErrorEvent *) = XSetErrorHandler(silentCaptureErrorHandler);
	Pixmap pix = XCompositeNameWindowPixmap(dpy, topWin);
	XSync(dpy, False);

	XImage *ximg = NULL;
	if (!gCaptureError && pix != None)
	{
		ximg = XGetImage(dpy, pix, cropX, cropY, (unsigned int)cropW, (unsigned int)cropH, AllPlanes, ZPixmap);
		XSync(dpy, False);
	}

	XSetErrorHandler(prevHandler);

	if (pix != None)
	{
		XFreePixmap(dpy, pix);
	}

	if (gCaptureError || ximg == NULL)
	{
		if (ximg != NULL)
		{
			XDestroyImage(ximg);
		}
		return NULL;
	}

	VeilImage *cropped = veilImageCreate(cropW, cropH);
	if (cropped == NULL)
	{
		XDestroyImage(ximg);
		return NULL;
	}

	unsigned long rMask = ximg->red_mask != 0 ? ximg->red_mask : (topAttrs.visual != NULL ? topAttrs.visual->red_mask : 0xFF0000UL);
	unsigned long gMask = ximg->green_mask != 0 ? ximg->green_mask : (topAttrs.visual != NULL ? topAttrs.visual->green_mask : 0x00FF00UL);
	unsigned long bMask = ximg->blue_mask != 0 ? ximg->blue_mask : (topAttrs.visual != NULL ? topAttrs.visual->blue_mask : 0x0000FFUL);

	bool fastPath = (ximg->bits_per_pixel == 32 &&
		rMask == 0xFF0000UL &&
		gMask == 0x00FF00UL &&
		bMask == 0x0000FFUL);

	if (fastPath)
	{
		for (int y = 0; y < cropH; y++)
		{
			const uint32_t *srcRow = (const uint32_t *)(ximg->data + (size_t)y * (size_t)ximg->bytes_per_line);
			uint32_t *dstRow = cropped->pixels + (size_t)y * (size_t)cropW;
			for (int x = 0; x < cropW; x++)
			{
				dstRow[x] = 0xFF000000u | (srcRow[x] & 0x00FFFFFFu);
			}
		}
	}
	else
	{
		int rShift = maskShift(rMask);
		int gShift = maskShift(gMask);
		int bShift = maskShift(bMask);
		for (int y = 0; y < cropH; y++)
		{
			uint32_t *dstRow = cropped->pixels + (size_t)y * (size_t)cropW;
			for (int x = 0; x < cropW; x++)
			{
				unsigned long px = XGetPixel(ximg, x, y);
				uint32_t r = (uint32_t)((px & rMask) >> rShift) & 0xFFu;
				uint32_t g = (uint32_t)((px & gMask) >> gShift) & 0xFFu;
				uint32_t b = (uint32_t)((px & bMask) >> bShift) & 0xFFu;
				dstRow[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
			}
		}
	}

	XDestroyImage(ximg);

	double sx = (double)thumbW / (double)cropW;
	double sy = (double)thumbH / (double)cropH;
	double scale = sx < sy ? sx : sy;
	int drawW = (int)((double)cropW * scale + 0.5);
	int drawH = (int)((double)cropH * scale + 0.5);
	if (drawW < 1)
	{
		drawW = 1;
	}
	if (drawH < 1)
	{
		drawH = 1;
	}
	if (drawW > thumbW)
	{
		drawW = thumbW;
	}
	if (drawH > thumbH)
	{
		drawH = thumbH;
	}

	VeilImage *scaled = veilImageCreateScaled(cropped, drawW, drawH);
	veilImageDestroy(cropped);
	if (scaled == NULL)
	{
		return NULL;
	}

	if (drawW == thumbW && drawH == thumbH)
	{
		return scaled;
	}

	VeilImage *thumb = veilImageCreate(thumbW, thumbH);
	if (thumb == NULL)
	{
		veilImageDestroy(scaled);
		return NULL;
	}

	int ox = (thumbW - drawW) / 2;
	int oy = (thumbH - drawH) / 2;
	for (int y = 0; y < drawH; y++)
	{
		memcpy(
			thumb->pixels + (size_t)(oy + y) * (size_t)thumbW + (size_t)ox,
			scaled->pixels + (size_t)y * (size_t)drawW,
			(size_t)drawW * sizeof(uint32_t)
		);
	}

	veilImageDestroy(scaled);
	return thumb;
}

bool veilThumbClientPassesSwitcherFilter(const VeilState *state, const VeilClientWindow *client, int monitorIndex)
{
	if (!state->config.switcherShowMinimized && client->minimized)
	{
		return false;
	}
	if (!state->config.switcherAllMonitors && monitorIndex >= 0 && monitorIndex < state->monitorCount)
	{
		int cx = client->x + client->width / 2;
		int cy = client->y + client->height / 2;
		int winMon = veilStateMonitorAtPoint(state, cx, cy);
		if (winMon != monitorIndex)
		{
			return false;
		}
	}
	return true;
}
