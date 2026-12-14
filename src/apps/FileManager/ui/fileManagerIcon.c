#include "fileManagerInternal.h"

#include <X11/Xatom.h>
#include <math.h>
#include <stdint.h>

#define FM_ICON_SIZE 64

static double clamp01(double v)
{
	if (v < 0.0)
	{
		return 0.0;
	}
	if (v > 1.0)
	{
		return 1.0;
	}
	return v;
}

static double smoothstep(double edge0, double edge1, double x)
{
	double t = clamp01((x - edge0) / (edge1 - edge0));
	return t * t * (3.0 - 2.0 * t);
}

static double sdfRoundedBox(double px, double py, double halfW, double halfH, double radius)
{
	double dx = fabs(px) - (halfW - radius);
	double dy = fabs(py) - (halfH - radius);
	double ox = dx > 0.0 ? dx : 0.0;
	double oy = dy > 0.0 ? dy : 0.0;
	double inside = dx > dy ? dx : dy;
	if (inside > 0.0)
	{
		inside = 0.0;
	}
	return sqrt(ox * ox + oy * oy) + inside - radius;
}

static unsigned long packArgb(double r, double g, double b, double a)
{
	uint32_t ia = (uint32_t)llround(clamp01(a) * 255.0);
	uint32_t ir = (uint32_t)llround(clamp01(r) * 255.0);
	uint32_t ig = (uint32_t)llround(clamp01(g) * 255.0);
	uint32_t ib = (uint32_t)llround(clamp01(b) * 255.0);
	return (unsigned long)((ia << 24) | (ir << 16) | (ig << 8) | ib);
}

static void blendOver(double *dstR, double *dstG, double *dstB, double *dstA, double srcR, double srcG, double srcB, double srcA)
{
	double a = clamp01(srcA);
	double inv = 1.0 - a;
	*dstR = srcR * a + *dstR * inv;
	*dstG = srcG * a + *dstG * inv;
	*dstB = srcB * a + *dstB * inv;
	*dstA = a + *dstA * inv;
}

void fmSetWindowIcon(Display *dpy, Window win, VeilColor accent)
{
	if (dpy == NULL || win == None)
	{
		return;
	}

	unsigned long data[2 + FM_ICON_SIZE * FM_ICON_SIZE];
	data[0] = FM_ICON_SIZE;
	data[1] = FM_ICON_SIZE;

	double backR = clamp01(accent.r * 0.78);
	double backG = clamp01(accent.g * 0.78);
	double backB = clamp01(accent.b * 0.82);
	double hiR = clamp01(accent.r + 0.16);
	double hiG = clamp01(accent.g + 0.16);
	double hiB = clamp01(accent.b + 0.14);
	double center = ((double)FM_ICON_SIZE - 1.0) * 0.5;

	for (int y = 0; y < FM_ICON_SIZE; y++)
	{
		double py = (double)y - center;
		for (int x = 0; x < FM_ICON_SIZE; x++)
		{
			double px = (double)x - center;
			double r = 0.0;
			double g = 0.0;
			double b = 0.0;
			double a = 0.0;

			double shadowDist = sdfRoundedBox(px, py - 7.5, 27.5, 17.5, 6.0);
			double shadowAlpha = (1.0 - smoothstep(-1.0, 3.0, shadowDist)) * 0.32;
			if (shadowAlpha > 0.001)
			{
				blendOver(&r, &g, &b, &a, 0.03, 0.04, 0.07, shadowAlpha);
			}

			double tabDist = sdfRoundedBox(px + 13.5, py + 17.0, 14.0, 7.0, 4.0);
			double backDist = sdfRoundedBox(px, py + 6.5, 27.5, 16.5, 5.5);
			double backSdf = tabDist < backDist ? tabDist : backDist;
			double backAlpha = 1.0 - smoothstep(-0.75, 0.75, backSdf);
			if (backAlpha > 0.001)
			{
				blendOver(&r, &g, &b, &a, backR, backG, backB, backAlpha);
			}

			double sheetDist = sdfRoundedBox(px, py + 2.5, 23.0, 12.0, 3.0);
			double sheetAlpha = 1.0 - smoothstep(-0.75, 0.75, sheetDist);
			if (sheetAlpha > 0.001)
			{
				blendOver(&r, &g, &b, &a, 0.95, 0.97, 1.0, sheetAlpha * 0.95);
			}

			double frontDist = sdfRoundedBox(px, py - 6.0, 27.5, 17.5, 5.5);
			double frontAlpha = 1.0 - smoothstep(-0.75, 0.75, frontDist);
			if (frontAlpha > 0.001)
			{
				double fgT = clamp01((py + 11.5) / 35.0);
				double fr = hiR + (accent.r * 0.88 - hiR) * fgT;
				double fg = hiG + (accent.g * 0.88 - hiG) * fgT;
				double fb = hiB + (accent.b * 0.92 - hiB) * fgT;
				blendOver(&r, &g, &b, &a, fr, fg, fb, frontAlpha);

				double hlDist = sdfRoundedBox(px, py + 9.2, 22.0, 1.2, 0.6);
				double hlAlpha = (1.0 - smoothstep(-0.6, 0.6, hlDist)) * 0.36;
				blendOver(&r, &g, &b, &a, 1.0, 1.0, 1.0, hlAlpha * frontAlpha);
			}

			data[2 + y * FM_ICON_SIZE + x] = packArgb(r, g, b, a);
		}
	}

	Atom netWmIcon = XInternAtom(dpy, "_NET_WM_ICON", False);
	XChangeProperty(dpy, win, netWmIcon, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)data, 2 + FM_ICON_SIZE * FM_ICON_SIZE);
}
