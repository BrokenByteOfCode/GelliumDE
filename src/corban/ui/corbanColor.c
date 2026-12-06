#include "ui/corbanColor.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static void unpremultiplyPixel(uint32_t px, bool hasAlpha, double *rOut, double *gOut, double *bOut, double *aOut)
{
	uint32_t a = hasAlpha ? ((px >> 24) & 0xFFu) : 255u;
	uint32_t r = (px >> 16) & 0xFFu;
	uint32_t g = (px >> 8) & 0xFFu;
	uint32_t b = px & 0xFFu;

	if (hasAlpha && a > 0u && a < 255u)
	{
		r = (r * 255u + (a / 2u)) / a;
		g = (g * 255u + (a / 2u)) / a;
		b = (b * 255u + (a / 2u)) / a;
		if (r > 255u)
		{
			r = 255u;
		}
		if (g > 255u)
		{
			g = 255u;
		}
		if (b > 255u)
		{
			b = 255u;
		}
	}

	*rOut = (double)r;
	*gOut = (double)g;
	*bOut = (double)b;
	*aOut = (double)a;
}

static double stripBackgroundAlpha(double r, double g, double b, double a, bool stripBg, double bgR, double bgG, double bgB)
{
	if (!stripBg || a <= 0.0)
	{
		return a;
	}

	double dr = r - bgR;
	double dg = g - bgG;
	double db = b - bgB;
	double dist = sqrt(dr * dr + dg * dg + db * db);
	if (dist <= 22.0)
	{
		return 0.0;
	}
	if (dist < 48.0)
	{
		return a * ((dist - 22.0) / 26.0);
	}
	return a;
}

static bool detectSolidCornerBackground(const uint32_t *srcArgb, int width, int height, bool hasAlpha, double *bgR, double *bgG, double *bgB)
{
	if (width < 2 || height < 2)
	{
		return false;
	}

	int coords[4][2] = {
		{ 0, 0 },
		{ width - 1, 0 },
		{ 0, height - 1 },
		{ width - 1, height - 1 }
	};

	double cr[4];
	double cg[4];
	double cb[4];
	double ca[4];
	for (int i = 0; i < 4; i++)
	{
		uint32_t px = srcArgb[coords[i][1] * width + coords[i][0]];
		unpremultiplyPixel(px, hasAlpha, &cr[i], &cg[i], &cb[i], &ca[i]);
		if (ca[i] <= 20.0)
		{
			return false;
		}
	}

	for (int i = 1; i < 4; i++)
	{
		if (fabs(cr[i] - cr[0]) > 28.0 || fabs(cg[i] - cg[0]) > 28.0 || fabs(cb[i] - cb[0]) > 28.0)
		{
			return false;
		}
	}

	*bgR = (cr[0] + cr[1] + cr[2] + cr[3]) * 0.25;
	*bgG = (cg[0] + cg[1] + cg[2] + cg[3]) * 0.25;
	*bgB = (cb[0] + cb[1] + cb[2] + cb[3]) * 0.25;
	return true;
}

static double mitchellWeight(double x)
{
	double ax = fabs(x);
	if (ax < 1.0)
	{
		return ((7.0 * ax - 12.0) * ax * ax + 16.0 / 3.0) / 6.0;
	}
	if (ax < 2.0)
	{
		return (((-7.0 / 3.0 * ax + 12.0) * ax - 20.0) * ax + 32.0 / 3.0) / 6.0;
	}
	return 0.0;
}

static double pixelSaturation(double r, double g, double b)
{
	double mx = fmax(r, fmax(g, b));
	double mn = fmin(r, fmin(g, b));
	if (mx <= 1.0)
	{
		return 0.0;
	}
	return (mx - mn) / mx;
}

static double smoothstepRange(double lo, double hi, double x)
{
	if (hi <= lo)
	{
		return x >= hi ? 1.0 : 0.0;
	}
	double t = (x - lo) / (hi - lo);
	if (t < 0.0)
	{
		t = 0.0;
	}
	if (t > 1.0)
	{
		t = 1.0;
	}
	return t * t * (3.0 - 2.0 * t);
}

typedef struct
{
	double minL;
	double maxL;
	double meanL;
	double totalWeight;
	double brightNeutralWeight;
	double boundaryLumSum;
	double boundaryRSum;
	double boundaryGSum;
	double boundaryBSum;
	double boundaryWeight;
	double interiorLumSum;
	double interiorWeight;
} MonoStats;

static double sampleAlphaAt(
	const uint32_t *srcArgb,
	int width,
	int height,
	int x,
	int y,
	bool hasAlpha,
	bool stripBg,
	double bgR,
	double bgG,
	double bgB
)
{
	if (x < 0 || x >= width || y < 0 || y >= height)
	{
		return 0.0;
	}
	double r = 0.0;
	double g = 0.0;
	double b = 0.0;
	double a = 0.0;
	unpremultiplyPixel(srcArgb[y * width + x], hasAlpha, &r, &g, &b, &a);
	return stripBackgroundAlpha(r, g, b, a, stripBg, bgR, bgG, bgB);
}

static void analyzeIcon(
	const uint32_t *srcArgb,
	int width,
	int height,
	bool hasAlpha,
	bool stripBg,
	double bgR,
	double bgG,
	double bgB,
	double alphaThreshold,
	MonoStats *out
)
{
	memset(out, 0, sizeof(*out));
	out->minL = 1.0;
	out->maxL = 0.0;

	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			double r = 0.0;
			double g = 0.0;
			double b = 0.0;
			double a = 0.0;
			unpremultiplyPixel(srcArgb[y * width + x], hasAlpha, &r, &g, &b, &a);
			a = stripBackgroundAlpha(r, g, b, a, stripBg, bgR, bgG, bgB);
			if (a <= alphaThreshold)
			{
				continue;
			}

			double lum = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0;
			double sat = pixelSaturation(r, g, b);
			if (lum < out->minL)
			{
				out->minL = lum;
			}
			if (lum > out->maxL)
			{
				out->maxL = lum;
			}
			out->totalWeight += a;
			out->meanL += lum * a;
			if (lum >= 0.78 && sat <= 0.22)
			{
				out->brightNeutralWeight += a;
			}

			bool isBoundary = (x == 0 || y == 0 || x == width - 1 || y == height - 1);
			if (!isBoundary)
			{
				double aL = sampleAlphaAt(srcArgb, width, height, x - 1, y, hasAlpha, stripBg, bgR, bgG, bgB);
				double aR = sampleAlphaAt(srcArgb, width, height, x + 1, y, hasAlpha, stripBg, bgR, bgG, bgB);
				double aU = sampleAlphaAt(srcArgb, width, height, x, y - 1, hasAlpha, stripBg, bgR, bgG, bgB);
				double aD = sampleAlphaAt(srcArgb, width, height, x, y + 1, hasAlpha, stripBg, bgR, bgG, bgB);
				if (aL <= alphaThreshold || aR <= alphaThreshold || aU <= alphaThreshold || aD <= alphaThreshold)
				{
					isBoundary = true;
				}
			}

			if (isBoundary)
			{
				out->boundaryLumSum += lum * a;
				out->boundaryRSum += r * a;
				out->boundaryGSum += g * a;
				out->boundaryBSum += b * a;
				out->boundaryWeight += a;
			}
			else
			{
				out->interiorLumSum += lum * a;
				out->interiorWeight += a;
			}
		}
	}

	if (out->totalWeight > 0.0)
	{
		out->meanL /= out->totalWeight;
	}
}

void corbanCol2Mono(const uint32_t *srcArgb, uint32_t *dstArgb, int width, int height, bool hasAlpha, VeilColor tint)
{
	if (srcArgb == NULL || dstArgb == NULL || width <= 0 || height <= 0)
	{
		return;
	}

	int count = width * height;
	double bgR = 0.0;
	double bgG = 0.0;
	double bgB = 0.0;
	bool stripBg = detectSolidCornerBackground(srcArgb, width, height, hasAlpha, &bgR, &bgG, &bgB);

	MonoStats stats;
	analyzeIcon(srcArgb, width, height, hasAlpha, stripBg, bgR, bgG, bgB, 96.0, &stats);
	if (stats.totalWeight <= 0.0)
	{
		analyzeIcon(srcArgb, width, height, hasAlpha, stripBg, bgR, bgG, bgB, 16.0, &stats);
	}

	if (stats.totalWeight <= 0.0)
	{
		memset(dstArgb, 0, (size_t)count * sizeof(uint32_t));
		return;
	}

	double range = stats.maxL - stats.minL;
	bool flatIcon = range < 0.18;
	bool hasInterior = stats.interiorWeight > 0.0 && stats.boundaryWeight > 0.0;
	double boundaryL = hasInterior ? (stats.boundaryLumSum / stats.boundaryWeight) : stats.meanL;
	double interiorL = hasInterior ? (stats.interiorLumSum / stats.interiorWeight) : stats.meanL;
	bool inverted = !flatIcon && hasInterior && (boundaryL - interiorL > 0.08) && ((boundaryL - stats.minL) / range > 0.72);
	bool mostlyBrightNeutral = !inverted && (stats.brightNeutralWeight / stats.totalWeight) >= 0.50;

	double bdR = stats.boundaryWeight > 0.0 ? (stats.boundaryRSum / stats.boundaryWeight) : 0.0;
	double bdG = stats.boundaryWeight > 0.0 ? (stats.boundaryGSum / stats.boundaryWeight) : 0.0;
	double bdB = stats.boundaryWeight > 0.0 ? (stats.boundaryBSum / stats.boundaryWeight) : 0.0;
	bool stripColoredBadge = !flatIcon && !mostlyBrightNeutral && !inverted &&
		stats.boundaryWeight > 0.0 && pixelSaturation(bdR, bdG, bdB) > 0.25;
	double maxColorDist = 0.0;
	if (!flatIcon && !mostlyBrightNeutral && stats.boundaryWeight > 0.0)
	{
		for (int i = 0; i < count; i++)
		{
			double r = 0.0;
			double g = 0.0;
			double b = 0.0;
			double a = 0.0;
			unpremultiplyPixel(srcArgb[i], hasAlpha, &r, &g, &b, &a);
			a = stripBackgroundAlpha(r, g, b, a, stripBg, bgR, bgG, bgB);
			if (a > 96.0)
			{
				double dr = r - bdR;
				double dg = g - bdG;
				double db = b - bdB;
				double d = sqrt(dr * dr + dg * dg + db * db);
				if (d > maxColorDist)
				{
					maxColorDist = d;
				}
			}
		}
	}

	uint32_t tr = (uint32_t)(tint.r * 255.0 + 0.5);
	uint32_t tg = (uint32_t)(tint.g * 255.0 + 0.5);
	uint32_t tb = (uint32_t)(tint.b * 255.0 + 0.5);

	for (int i = 0; i < count; i++)
	{
		double r = 0.0;
		double g = 0.0;
		double b = 0.0;
		double a = 0.0;
		unpremultiplyPixel(srcArgb[i], hasAlpha, &r, &g, &b, &a);
		a = stripBackgroundAlpha(r, g, b, a, stripBg, bgR, bgG, bgB);

		if (a <= 0.5)
		{
			dstArgb[i] = 0u;
			continue;
		}

		double outA = a;
		if (!flatIcon)
		{
			double lum = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0;
			double normL = (lum - stats.minL) / range;
			if (normL < 0.0)
			{
				normL = 0.0;
			}
			if (normL > 1.0)
			{
				normL = 1.0;
			}

			if (mostlyBrightNeutral)
			{
				double tone = smoothstepRange(0.0, 0.75, normL);
				outA = a * (0.45 + 0.55 * tone);
			}
			else
			{
				double detail = inverted ? (1.0 - normL) : normL;
				if (maxColorDist > 20.0)
				{
					double dr = r - bdR;
					double dg = g - bdG;
					double db = b - bdB;
					double colorScore = sqrt(dr * dr + dg * dg + db * db) / maxColorDist;
					if (colorScore > detail)
					{
						detail = colorScore;
					}
				}
				double tone = smoothstepRange(0.14, 0.52, detail);
				double baseAlpha = stripColoredBadge ? 0.0 : 0.18;
				outA = a * (baseAlpha + (1.0 - baseAlpha) * tone);
			}
		}

		uint32_t ta = (uint32_t)(outA * tint.a + 0.5);
		if (ta > 255u)
		{
			ta = 255u;
		}
		uint32_t pr = (tr * ta + 127u) / 255u;
		uint32_t pg = (tg * ta + 127u) / 255u;
		uint32_t pb = (tb * ta + 127u) / 255u;
		dstArgb[i] = (ta << 24) | (pr << 16) | (pg << 8) | pb;
	}

	if (width < 8 || height < 8)
	{
		return;
	}

	int minX = width;
	int minY = height;
	int maxX = -1;
	int maxY = -1;
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			if ((dstArgb[y * width + x] >> 24) > 24u)
			{
				if (x < minX)
				{
					minX = x;
				}
				if (x > maxX)
				{
					maxX = x;
				}
				if (y < minY)
				{
					minY = y;
				}
				if (y > maxY)
				{
					maxY = y;
				}
			}
		}
	}

	if (maxX < minX || maxY < minY)
	{
		return;
	}

	int bw = maxX - minX + 1;
	int bh = maxY - minY + 1;
	int maxDim = bw > bh ? bw : bh;
	int targetDim = (width < height ? width : height) - 2;
	if (maxDim < targetDim && maxDim > 0)
	{
		uint32_t *copy = malloc((size_t)count * sizeof(uint32_t));
		if (copy == NULL)
		{
			return;
		}
		memcpy(copy, dstArgb, (size_t)count * sizeof(uint32_t));

		double scale = (double)targetDim / (double)maxDim;
		double dstW = (double)bw * scale;
		double dstH = (double)bh * scale;
		double offX = ((double)width - dstW) * 0.5;
		double offY = ((double)height - dstH) * 0.5;

		for (int dy = 0; dy < height; dy++)
		{
			for (int dx = 0; dx < width; dx++)
			{
				double sx = (double)minX + ((double)dx + 0.5 - offX) / scale - 0.5;
				double sy = (double)minY + ((double)dy + 0.5 - offY) / scale - 0.5;
				if (sx < (double)minX - 0.5 || sx > (double)maxX + 0.5 ||
					sy < (double)minY - 0.5 || sy > (double)maxY + 0.5)
				{
					dstArgb[dy * width + dx] = 0u;
					continue;
				}

				int ix = (int)floor(sx);
				int iy = (int)floor(sy);
				double sumA = 0.0;
				double sumR = 0.0;
				double sumG = 0.0;
				double sumB = 0.0;
				double wSum = 0.0;

				for (int ky = -1; ky <= 2; ky++)
				{
					int cy = iy + ky;
					double wy = mitchellWeight(sy - (double)cy);
					for (int kx = -1; kx <= 2; kx++)
					{
						int cx = ix + kx;
						double w = wy * mitchellWeight(sx - (double)cx);
						wSum += w;
						if (cx < minX || cx > maxX || cy < minY || cy > maxY)
						{
							continue;
						}
						uint32_t p = copy[cy * width + cx];
						sumA += (double)((p >> 24) & 0xFFu) * w;
						sumR += (double)((p >> 16) & 0xFFu) * w;
						sumG += (double)((p >> 8) & 0xFFu) * w;
						sumB += (double)(p & 0xFFu) * w;
					}
				}

				if (wSum > 0.0)
				{
					sumA /= wSum;
					sumR /= wSum;
					sumG /= wSum;
					sumB /= wSum;
				}
				if (sumA < 0.0)
				{
					sumA = 0.0;
				}
				if (sumR < 0.0)
				{
					sumR = 0.0;
				}
				if (sumG < 0.0)
				{
					sumG = 0.0;
				}
				if (sumB < 0.0)
				{
					sumB = 0.0;
				}

				uint32_t oa = (uint32_t)(sumA + 0.5);
				uint32_t orr = (uint32_t)(sumR + 0.5);
				uint32_t og = (uint32_t)(sumG + 0.5);
				uint32_t ob = (uint32_t)(sumB + 0.5);
				if (oa > 255u)
				{
					oa = 255u;
				}
				if (orr > oa)
				{
					orr = oa;
				}
				if (og > oa)
				{
					og = oa;
				}
				if (ob > oa)
				{
					ob = oa;
				}
				dstArgb[dy * width + dx] = (oa << 24) | (orr << 16) | (og << 8) | ob;
			}
		}

		free(copy);
	}
}
