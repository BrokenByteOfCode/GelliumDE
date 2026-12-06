#include "ui/veilUiLogo.h"

#include <math.h>
#include <stddef.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static double evalCubicBezierSample(double t, double p1, double p2)
{
	double inv = 1.0 - t;
	return 3.0 * inv * inv * t * p1 + 3.0 * inv * t * t * p2 + t * t * t;
}

static double evalCubicBezierSlope(double t, double p1, double p2)
{
	double inv = 1.0 - t;
	return 3.0 * inv * inv * p1 + 6.0 * inv * t * (p2 - p1) + 3.0 * t * t * (1.0 - p2);
}

static double evalKeySpline(double x)
{
	if (x <= 0.0)
	{
		return 0.0;
	}
	if (x >= 1.0)
	{
		return 1.0;
	}

	double t = x;
	for (int i = 0; i < 6; i++)
	{
		double err = evalCubicBezierSample(t, 0.65, 0.35) - x;
		double slope = evalCubicBezierSlope(t, 0.65, 0.35);
		if (fabs(slope) < 1e-6)
		{
			break;
		}
		t -= err / slope;
		if (t < 0.0)
		{
			t = 0.0;
		}
		else if (t > 1.0)
		{
			t = 1.0;
		}
	}

	return evalCubicBezierSample(t, 0.0, 1.0);
}

static void computeCornerRadii(double phase, double rRounded, double rSharp, double outRadii[4])
{
	static const int sharpCornerOrder[4] = { 3, 0, 1, 2 };

	double wrapped = fmod(phase, 1.0);
	if (wrapped < 0.0)
	{
		wrapped += 1.0;
	}

	double scaled = wrapped * 4.0;
	int seg = (int)floor(scaled);
	if (seg >= 4)
	{
		seg = 3;
	}
	double localT = evalKeySpline(scaled - (double)seg);

	int fromSharp = sharpCornerOrder[seg];
	int toSharp = sharpCornerOrder[(seg + 1) & 3];

	for (int i = 0; i < 4; i++)
	{
		double startR = (i == fromSharp) ? rSharp : rRounded;
		double endR = (i == toSharp) ? rSharp : rRounded;
		outRadii[i] = startR + (endR - startR) * localT;
	}
}

static void drawStrokedRoundedRect4(
	VeilCanvas *canvas,
	double x0,
	double y0,
	double x1,
	double y1,
	const double r[4],
	double lineWidth,
	VeilColor color
)
{
	if (r[0] > 0.05)
	{
		veilCanvasStrokeArc(canvas, x0 + r[0], y0 + r[0], r[0], M_PI, M_PI * 1.5, lineWidth, color);
	}
	if (r[1] > 0.05)
	{
		veilCanvasStrokeArc(canvas, x1 - r[1], y0 + r[1], r[1], -M_PI * 0.5, 0.0, lineWidth, color);
	}
	if (r[2] > 0.05)
	{
		veilCanvasStrokeArc(canvas, x1 - r[2], y1 - r[2], r[2], 0.0, M_PI * 0.5, lineWidth, color);
	}
	if (r[3] > 0.05)
	{
		veilCanvasStrokeArc(canvas, x0 + r[3], y1 - r[3], r[3], M_PI * 0.5, M_PI, lineWidth, color);
	}

	veilCanvasLine(canvas, x0 + r[0], y0, x1 - r[1], y0, lineWidth, color);
	veilCanvasLine(canvas, x1, y0 + r[1], x1, y1 - r[2], lineWidth, color);
	veilCanvasLine(canvas, x1 - r[2], y1, x0 + r[3], y1, lineWidth, color);
	veilCanvasLine(canvas, x0, y1 - r[3], x0, y0 + r[0], lineWidth, color);
}

static void drawFilledRoundedRect4(
	VeilCanvas *canvas,
	double x,
	double y,
	double w,
	double h,
	const double r[4],
	VeilColor color
)
{
	double halfW = w * 0.5;
	double halfH = h * 0.5;
	double minR = r[0];
	for (int i = 1; i < 4; i++)
	{
		if (r[i] < minR)
		{
			minR = r[i];
		}
	}
	double maxR = r[0];
	for (int i = 1; i < 4; i++)
	{
		if (r[i] > maxR)
		{
			maxR = r[i];
		}
	}

	if (fabs(maxR - minR) < 0.05)
	{
		veilCanvasFillRect(canvas, x, y, w, h, minR, color);
		return;
	}

	veilCanvasFillRect(canvas, x, y, w, h, maxR, color);

	if (r[0] < maxR - 0.05)
	{
		veilCanvasFillRect(canvas, x, y, halfW, halfH, r[0], color);
	}
	if (r[1] < maxR - 0.05)
	{
		veilCanvasFillRect(canvas, x + halfW, y, halfW, halfH, r[1], color);
	}
	if (r[2] < maxR - 0.05)
	{
		veilCanvasFillRect(canvas, x + halfW, y + halfH, halfW, halfH, r[2], color);
	}
	if (r[3] < maxR - 0.05)
	{
		veilCanvasFillRect(canvas, x, y + halfH, halfW, halfH, r[3], color);
	}
}

static double clampUnit(double v)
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

static VeilColor scaleLogoColor(VeilColor c, double alpha)
{
	double a = clampUnit(alpha);
	return (VeilColor){ c.r * a, c.g * a, c.b * a, c.a };
}

void veilUiDrawLogoAnimated(VeilCanvas *canvas, double cx, double cy, double size, VeilLogoAnimParams params, VeilColor color)
{
	if (canvas == NULL || size <= 0.0)
	{
		return;
	}

	double tailProgress = clampUnit(params.tailProgress);
	double fillProgress = clampUnit(params.fillProgress);
	double outerScale = params.outerScale;
	double innerScale = params.innerScale;
	double outerAlpha = clampUnit(params.outerAlpha);
	double innerAlpha = clampUnit(params.innerAlpha);

	double phase = params.timeSec / 6.0;

	if (outerScale > 0.01 && outerAlpha > 0.005)
	{
		double os = (size * outerScale) / 128.0;
		double oox = cx - (size * outerScale) * 0.5;
		double ooy = cy - (size * outerScale) * 0.5;
		double outerRadii[4];
		computeCornerRadii(phase, 36.0 * os, 0.0, outerRadii);
		double lw = fmax(1.4, 10.0 * os);
		VeilColor oc = scaleLogoColor(color, outerAlpha);
		drawStrokedRoundedRect4(
			canvas,
			oox + 5.0 * os,
			ooy + 5.0 * os,
			oox + 123.0 * os,
			ooy + 123.0 * os,
			outerRadii,
			lw,
			oc
		);
	}

	if (innerScale > 0.01 && innerAlpha > 0.005)
	{
		double is = (size * innerScale) / 128.0;
		double iox = cx - (size * innerScale) * 0.5;
		double ioy = cy - (size * innerScale) * 0.5;
		double innerRadii[4] = {
			14.0 * is,
			14.0 * is,
			14.0 * is,
			(14.0 - 10.0 * tailProgress) * is
		};
		double ix = iox + 40.0 * is;
		double iy = ioy + 40.0 * is;
		double iw = 48.0 * is;
		VeilColor ic = scaleLogoColor(color, innerAlpha);

		if (fillProgress >= 0.999)
		{
			drawFilledRoundedRect4(canvas, ix, iy, iw, iw, innerRadii, ic);
		}
		else
		{
			double innerLw = fmax(1.2, 4.0 * is);
			double halfLw = innerLw * 0.5;
			double hollowRadii[4];
			for (int i = 0; i < 4; i++)
			{
				hollowRadii[i] = fmax(0.0, innerRadii[i] - halfLw);
			}
			drawStrokedRoundedRect4(
				canvas,
				ix + halfLw,
				iy + halfLw,
				ix + iw - halfLw,
				iy + iw - halfLw,
				hollowRadii,
				innerLw,
				ic
			);

			if (fillProgress > 0.01)
			{
				double fw = iw * fillProgress;
				double fx = ix + (iw - fw) * 0.5;
				double fy = iy + (iw - fw) * 0.5;
				double scaledRadii[4];
				for (int i = 0; i < 4; i++)
				{
					scaledRadii[i] = innerRadii[i] * fillProgress;
				}
				drawFilledRoundedRect4(canvas, fx, fy, fw, fw, scaledRadii, ic);
			}
		}
	}
}

void veilUiDrawLogo(VeilCanvas *canvas, double cx, double cy, double size, VeilColor color)
{
	VeilLogoAnimParams params = { 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 };
	veilUiDrawLogoAnimated(canvas, cx, cy, size, params, color);
}
