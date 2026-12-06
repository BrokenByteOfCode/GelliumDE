#include "veilSettingsInternal.h"

#include <X11/Xatom.h>
#include <math.h>
#include <stdint.h>

#define ICON_SIZE 64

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

void veilSettingsSetWindowIcon(Display *dpy, Window win, VeilColor accent)
{
	if (dpy == NULL || win == None)
	{
		return;
	}

	unsigned long data[2 + ICON_SIZE * ICON_SIZE];
	data[0] = ICON_SIZE;
	data[1] = ICON_SIZE;

	double center = ((double)ICON_SIZE - 1.0) * 0.5;
	for (int y = 0; y < ICON_SIZE; y++)
	{
		double py = (double)y - center;
		double gradT = (double)y / (double)(ICON_SIZE - 1);
		for (int x = 0; x < ICON_SIZE; x++)
		{
			double px = (double)x - center;
			double boxDist = sdfRoundedBox(px, py, 29.0, 29.0, 12.5);
			double boxAlpha = 1.0 - smoothstep(-0.75, 0.75, boxDist);
			if (boxAlpha <= 0.001)
			{
				data[2 + y * ICON_SIZE + x] = 0;
				continue;
			}

			double r = 0.17 + (0.09 - 0.17) * gradT;
			double g = 0.21 + (0.11 - 0.21) * gradT;
			double b = 0.29 + (0.16 - 0.29) * gradT;
			double a = boxAlpha;

			double borderAlpha = smoothstep(-2.0, -0.8, boxDist) * (1.0 - smoothstep(-0.8, 0.4, boxDist));
			blendOver(&r, &g, &b, &a, 1.0, 1.0, 1.0, borderAlpha * 0.22 * boxAlpha);

			double dist = sqrt(px * px + py * py);
			double angle = atan2(py, px);
			double toothWave = cos(angle * 8.0);
			double toothShape = smoothstep(-0.22, 0.32, toothWave);
			double gearOuter = 11.8 + 4.4 * toothShape;
			double gearDist = dist - gearOuter;
			double holeDist = 5.4 - dist;
			double gearSdf = gearDist > holeDist ? gearDist : holeDist;
			double gearAlpha = 1.0 - smoothstep(-0.75, 0.75, gearSdf);
			blendOver(&r, &g, &b, &a, 0.94, 0.96, 0.99, gearAlpha * boxAlpha);

			double ringDist = fabs(dist - 5.4) - 1.1;
			double ringAlpha = (1.0 - smoothstep(-0.7, 0.7, ringDist)) * 0.85;
			blendOver(&r, &g, &b, &a, accent.r, accent.g, accent.b, ringAlpha * boxAlpha);

			data[2 + y * ICON_SIZE + x] = packArgb(r, g, b, a);
		}
	}

	Atom netWmIcon = XInternAtom(dpy, "_NET_WM_ICON", False);
	XChangeProperty(dpy, win, netWmIcon, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)data, 2 + ICON_SIZE * ICON_SIZE);
}
