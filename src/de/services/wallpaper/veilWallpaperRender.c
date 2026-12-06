#include "services/wallpaper/veilWallpaperInternal.h"
#include "renderer/veilImage.h"

#include <math.h>
#include <stdlib.h>

typedef struct
{
	double pos;
	double r;
	double g;
	double b;
} GradStop;

typedef struct
{
	double cx;
	double cy;
	double rx;
	double ry;
	double r;
	double g;
	double b;
	double intensity;
} DiffusedBloom;

const char *veilWallpaperPresetLabel(VeilWallpaperPreset preset)
{
	switch (preset)
	{
		case VEIL_WALLPAPER_ALPINE:
			return "Faceted Prisms";
		case VEIL_WALLPAPER_COAST:
			return "Orbital Glass";
		case VEIL_WALLPAPER_MIST:
			return "Silver Mist";
		case VEIL_WALLPAPER_CUSTOM:
			return "Custom Image";
		case VEIL_WALLPAPER_DUSK:
		default:
			return "Glass Waves";
	}
}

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

static double bayerDither4x4(int x, int y)
{
	static const double matrix[4][4] = {
		{  0.0 / 16.0,  8.0 / 16.0,  2.0 / 16.0, 10.0 / 16.0 },
		{ 12.0 / 16.0,  4.0 / 16.0, 14.0 / 16.0,  6.0 / 16.0 },
		{  3.0 / 16.0, 11.0 / 16.0,  1.0 / 16.0,  9.0 / 16.0 },
		{ 15.0 / 16.0,  7.0 / 16.0, 13.0 / 16.0,  5.0 / 16.0 }
	};
	return (matrix[y & 3][x & 3] - 0.5) * (2.2 / 255.0);
}

uint32_t veilWallpaperPackRgbDithered(double r, double g, double b, int x, int y)
{
	double d = bayerDither4x4(x, y);
	uint32_t ri = (uint32_t)(clamp01(r + d) * 255.0 + 0.5);
	uint32_t gi = (uint32_t)(clamp01(g + d) * 255.0 + 0.5);
	uint32_t bi = (uint32_t)(clamp01(b + d) * 255.0 + 0.5);
	return 0xFF000000u | (ri << 16) | (gi << 8) | bi;
}

static void evalStops(const GradStop *stops, int count, double t, double *outR, double *outG, double *outB)
{
	if (t <= stops[0].pos)
	{
		*outR = stops[0].r;
		*outG = stops[0].g;
		*outB = stops[0].b;
		return;
	}

	for (int i = 0; i < count - 1; i++)
	{
		if (t <= stops[i + 1].pos)
		{
			double span = stops[i + 1].pos - stops[i].pos;
			double f = span > 1e-6 ? (t - stops[i].pos) / span : 0.0;
			*outR = stops[i].r + (stops[i + 1].r - stops[i].r) * f;
			*outG = stops[i].g + (stops[i + 1].g - stops[i].g) * f;
			*outB = stops[i].b + (stops[i + 1].b - stops[i].b) * f;
			return;
		}
	}

	*outR = stops[count - 1].r;
	*outG = stops[count - 1].g;
	*outB = stops[count - 1].b;
}

static double evalCubicBezierY(double xNorm, double x1, double y1, double x2, double y2, double y0, double y3)
{
	double lo = 0.0;
	double hi = 1.0;
	for (int iter = 0; iter < 14; iter++)
	{
		double u = 0.5 * (lo + hi);
		double inv = 1.0 - u;
		double bx = 3.0 * inv * inv * u * x1 + 3.0 * inv * u * u * x2 + u * u * u;
		if (bx < xNorm)
		{
			lo = u;
		}
		else
		{
			hi = u;
		}
	}

	double u = 0.5 * (lo + hi);
	double inv = 1.0 - u;
	return inv * inv * inv * y0
		+ 3.0 * inv * inv * u * y1
		+ 3.0 * inv * u * u * y2
		+ u * u * u * y3;
}

static void mixAccentTint(VeilColor accent, double satBoost, double warmShift, double *outR, double *outG, double *outB)
{
	double lum = 0.2126 * accent.r + 0.7152 * accent.g + 0.0722 * accent.b;
	double r = lum + (accent.r - lum) * satBoost + warmShift * 0.12;
	double g = lum + (accent.g - lum) * satBoost;
	double b = lum + (accent.b - lum) * satBoost - warmShift * 0.12;
	*outR = clamp01(r);
	*outG = clamp01(g);
	*outB = clamp01(b);
}

static void applyGlassLayer(
	double signedDist,
	int layer,
	bool isLight,
	double acR,
	double acG,
	double acB,
	double *r,
	double *g,
	double *b
)
{
	if (signedDist < 0.0 && signedDist > -22.0)
	{
		double shadow = (1.0 + signedDist / 22.0);
		double sAmt = shadow * shadow * (isLight ? 0.05 : 0.34);
		*r *= (1.0 - sAmt);
		*g *= (1.0 - sAmt);
		*b *= (1.0 - sAmt);
	}

	double cov = clamp01(signedDist + 0.5);
	if (cov > 0.0)
	{
		double rim = exp(-fabs(signedDist) * 0.44);
		double innerSheen = exp(-fmax(0.0, signedDist) / (34.0 + (double)layer * 14.0));
		double glassAlpha = (isLight ? 0.16 : 0.24) * cov;
		double glassR = (isLight ? 0.96 : 0.06 + acR * 0.12);
		double glassG = (isLight ? 0.97 : 0.08 + acG * 0.12);
		double glassB = (isLight ? 0.99 : 0.13 + acB * 0.14);

		*r = *r * (1.0 - glassAlpha) + glassR * glassAlpha;
		*g = *g * (1.0 - glassAlpha) + glassG * glassAlpha;
		*b = *b * (1.0 - glassAlpha) + glassB * glassAlpha;

		double sheenAmt = innerSheen * (isLight ? 0.10 : 0.10);
		*r += (0.55 + acR * 0.45) * sheenAmt;
		*g += (0.60 + acG * 0.40) * sheenAmt;
		*b += (0.70 + acB * 0.30) * sheenAmt;

		double rimAmt = rim * (isLight ? 0.38 : 0.26) * cov;
		*r += (0.75 + acR * 0.25) * rimAmt;
		*g += (0.78 + acG * 0.22) * rimAmt;
		*b += (0.85 + acB * 0.15) * rimAmt;
	}
}

void veilWallpaperDrawPresetMonitor(VeilImage *dst, VeilWallpaperPreset preset, VeilColor accent, int mx, int my, int mw, int mh)
{
	if (dst == NULL || mw <= 0 || mh <= 0)
	{
		return;
	}

	int x0 = mx < 0 ? 0 : mx;
	int y0 = my < 0 ? 0 : my;
	int x1 = mx + mw > dst->width ? dst->width : mx + mw;
	int y1 = my + mh > dst->height ? dst->height : my + mh;
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}

	bool isLight = (preset == VEIL_WALLPAPER_MIST);
	double acR = clamp01(accent.r);
	double acG = clamp01(accent.g);
	double acB = clamp01(accent.b);
	double acCoolR = 0.0;
	double acCoolG = 0.0;
	double acCoolB = 0.0;
	double acWarmR = 0.0;
	double acWarmG = 0.0;
	double acWarmB = 0.0;
	mixAccentTint(accent, 1.15, -0.8, &acCoolR, &acCoolG, &acCoolB);
	mixAccentTint(accent, 1.05, 0.8, &acWarmR, &acWarmG, &acWarmB);

	GradStop stops[3];
	if (isLight)
	{
		stops[0] = (GradStop){ 0.0, 0.84, 0.88, 0.93 };
		stops[1] = (GradStop){ 0.55, 0.90, 0.92, 0.96 };
		stops[2] = (GradStop){ 1.0, 0.78, 0.83, 0.89 };
	}
	else if (preset == VEIL_WALLPAPER_ALPINE)
	{
		stops[0] = (GradStop){ 0.0, 0.015, 0.020, 0.032 };
		stops[1] = (GradStop){ 0.52, 0.032 + acR * 0.04, 0.044 + acG * 0.04, 0.072 + acB * 0.05 };
		stops[2] = (GradStop){ 1.0, 0.014, 0.018, 0.030 };
	}
	else if (preset == VEIL_WALLPAPER_COAST)
	{
		stops[0] = (GradStop){ 0.0, 0.012, 0.022, 0.032 };
		stops[1] = (GradStop){ 0.50, 0.024 + acR * 0.04, 0.048 + acG * 0.05, 0.068 + acB * 0.05 };
		stops[2] = (GradStop){ 1.0, 0.012, 0.018, 0.028 };
	}
	else
	{
		stops[0] = (GradStop){ 0.0, 0.012, 0.016, 0.026 };
		stops[1] = (GradStop){ 0.55, 0.030 + acR * 0.04, 0.036 + acG * 0.04, 0.062 + acB * 0.05 };
		stops[2] = (GradStop){ 1.0, 0.014, 0.017, 0.028 };
	}

	double w = (double)mw;
	double h = (double)mh;

	DiffusedBloom blooms[3];
	if (preset == VEIL_WALLPAPER_ALPINE)
	{
		blooms[0] = (DiffusedBloom){ (double)mx + w * 0.28, (double)my + h * 0.28, w * 0.46, h * 0.48, acR, acG, acB, 0.52 };
		blooms[1] = (DiffusedBloom){ (double)mx + w * 0.78, (double)my + h * 0.68, w * 0.48, h * 0.46, acCoolR, acCoolG, acCoolB, 0.36 };
		blooms[2] = (DiffusedBloom){ (double)mx + w * 0.52, (double)my + h * 0.50, w * 0.62, h * 0.56, acWarmR, acWarmG, acWarmB, 0.20 };
	}
	else if (preset == VEIL_WALLPAPER_COAST)
	{
		blooms[0] = (DiffusedBloom){ (double)mx + w * 0.76, (double)my + h * 0.44, w * 0.46, h * 0.48, acR, acG, acB, 0.52 };
		blooms[1] = (DiffusedBloom){ (double)mx + w * 0.32, (double)my + h * 0.30, w * 0.44, h * 0.44, acCoolR, acCoolG, acCoolB, 0.34 };
		blooms[2] = (DiffusedBloom){ (double)mx + w * 0.54, (double)my + h * 0.74, w * 0.58, h * 0.52, acWarmR, acWarmG, acWarmB, 0.22 };
	}
	else
	{
		blooms[0] = (DiffusedBloom){ (double)mx + w * 0.68, (double)my + h * 0.34, w * 0.46, h * 0.48, acR, acG, acB, isLight ? 0.28 : 0.48 };
		blooms[1] = (DiffusedBloom){ (double)mx + w * 0.24, (double)my + h * 0.72, w * 0.50, h * 0.46, acCoolR, acCoolG, acCoolB, isLight ? 0.20 : 0.34 };
		blooms[2] = (DiffusedBloom){ (double)mx + w * 0.46, (double)my + h * 0.48, w * 0.64, h * 0.58, acWarmR, acWarmG, acWarmB, isLight ? 0.14 : 0.20 };
	}

	int spanW = x1 - x0;
	double *glassY[3] = { NULL, NULL, NULL };
	if (preset == VEIL_WALLPAPER_DUSK || preset == VEIL_WALLPAPER_MIST)
	{
		for (int layer = 0; layer < 3; layer++)
		{
			glassY[layer] = malloc((size_t)spanW * sizeof(double));
			if (glassY[layer] != NULL)
			{
				double baseY = (double)my + h * (0.44 + (double)layer * 0.18);
				double c1x = 0.28 + (double)layer * 0.08;
				double c1y = baseY - h * (0.20 - (double)layer * 0.04);
				double c2x = 0.68 - (double)layer * 0.07;
				double c2y = baseY + h * (0.14 - (double)layer * 0.02);
				double endY = baseY - h * (0.12 - (double)layer * 0.03);
				for (int ix = 0; ix < spanW; ix++)
				{
					double xn = ((double)(x0 + ix - mx) + 0.5) / w;
					glassY[layer][ix] = evalCubicBezierY(xn, c1x, c1y, c2x, c2y, baseY, endY);
				}
			}
		}
	}

	double gdx = 0.38 * w;
	double gdy = h;
	double gLen2 = gdx * gdx + gdy * gdy;

	for (int y = y0; y < y1; y++)
	{
		uint32_t *row = dst->pixels + (size_t)y * (size_t)dst->width;
		double ly = (double)(y - my) + 0.5;
		int ixBase = 0;
		for (int x = x0; x < x1; x++, ixBase++)
		{
			double lx = (double)(x - mx) + 0.5;
			double gradT = clamp01((lx * gdx + ly * gdy) / gLen2);
			double r = 0.0;
			double g = 0.0;
			double b = 0.0;
			evalStops(stops, 3, gradT, &r, &g, &b);

			for (int bi = 0; bi < 3; bi++)
			{
				double dx = ((double)x + 0.5 - blooms[bi].cx) / blooms[bi].rx;
				double dy = ((double)y + 0.5 - blooms[bi].cy) / blooms[bi].ry;
				double d2 = dx * dx + dy * dy;
				if (d2 < 4.5)
				{
					double falloff = exp(-d2 * 1.35) * blooms[bi].intensity;
					if (isLight)
					{
						r = r * (1.0 - falloff) + blooms[bi].r * falloff;
						g = g * (1.0 - falloff) + blooms[bi].g * falloff;
						b = b * (1.0 - falloff) + blooms[bi].b * falloff;
					}
					else
					{
						r += blooms[bi].r * falloff;
						g += blooms[bi].g * falloff;
						b += blooms[bi].b * falloff;
					}
				}
			}

			if (preset == VEIL_WALLPAPER_ALPINE)
			{
				double nx = lx / w;
				double ny = ly / h;
				double plane0 = (ny - (0.72 - nx * 0.58)) * h;
				double plane1 = (ny - (0.18 + nx * 0.44)) * h;
				double plane2 = (ny - (0.86 - nx * 0.34)) * h;
				applyGlassLayer(plane0, 0, false, acR, acG, acB, &r, &g, &b);
				applyGlassLayer(plane1, 1, false, acCoolR, acCoolG, acCoolB, &r, &g, &b);
				applyGlassLayer(plane2, 2, false, acWarmR, acWarmG, acWarmB, &r, &g, &b);
			}
			else if (preset == VEIL_WALLPAPER_COAST)
			{
				double cx0 = w * 0.78;
				double cy0 = h * 0.46;
				double d0 = sqrt((lx - cx0) * (lx - cx0) + (ly - cy0) * (ly - cy0));
				double orb0 = (h * 0.62) - d0;
				double orb1 = (h * 0.40) - d0;
				double cx2 = w * 0.16;
				double cy2 = h * 0.88;
				double d2 = sqrt((lx - cx2) * (lx - cx2) + (ly - cy2) * (ly - cy2));
				double orb2 = (h * 0.54) - d2;
				applyGlassLayer(orb0, 0, false, acR, acG, acB, &r, &g, &b);
				applyGlassLayer(orb1, 1, false, acWarmR, acWarmG, acWarmB, &r, &g, &b);
				applyGlassLayer(orb2, 2, false, acCoolR, acCoolG, acCoolB, &r, &g, &b);
			}
			else
			{
				for (int layer = 0; layer < 3; layer++)
				{
					if (glassY[layer] != NULL)
					{
						double signedDist = ((double)y + 0.5) - glassY[layer][ixBase];
						applyGlassLayer(signedDist, layer, isLight, acR, acG, acB, &r, &g, &b);
					}
				}
			}

			double vigX = ((lx / w) - 0.5) * 2.0;
			double vigY = ((ly / h) - 0.5) * 2.0;
			double vig = 1.0 - (vigX * vigX + vigY * vigY) * (isLight ? 0.06 : 0.18);
			if (vig < 0.72)
			{
				vig = 0.72;
			}
			r *= vig;
			g *= vig;
			b *= vig;

			row[x] = veilWallpaperPackRgbDithered(r, g, b, x, y);
		}
	}

	for (int layer = 0; layer < 3; layer++)
	{
		free(glassY[layer]);
	}
}

static uint32_t sampleBilinearRgb(const VeilImage *img, double sx, double sy)
{
	if (sx < 0.0)
	{
		sx = 0.0;
	}
	if (sy < 0.0)
	{
		sy = 0.0;
	}
	if (sx > (double)(img->width - 1))
	{
		sx = (double)(img->width - 1);
	}
	if (sy > (double)(img->height - 1))
	{
		sy = (double)(img->height - 1);
	}

	int x0 = (int)sx;
	int y0 = (int)sy;
	int x1 = x0 + 1 < img->width ? x0 + 1 : x0;
	int y1 = y0 + 1 < img->height ? y0 + 1 : y0;
	double fx = sx - (double)x0;
	double fy = sy - (double)y0;
	double w00 = (1.0 - fx) * (1.0 - fy);
	double w10 = fx * (1.0 - fy);
	double w01 = (1.0 - fx) * fy;
	double w11 = fx * fy;

	uint32_t p00 = img->pixels[(size_t)y0 * (size_t)img->width + (size_t)x0];
	uint32_t p10 = img->pixels[(size_t)y0 * (size_t)img->width + (size_t)x1];
	uint32_t p01 = img->pixels[(size_t)y1 * (size_t)img->width + (size_t)x0];
	uint32_t p11 = img->pixels[(size_t)y1 * (size_t)img->width + (size_t)x1];

	uint32_t r = (uint32_t)(((p00 >> 16) & 0xFFu) * w00 + ((p10 >> 16) & 0xFFu) * w10 + ((p01 >> 16) & 0xFFu) * w01 + ((p11 >> 16) & 0xFFu) * w11 + 0.5);
	uint32_t g = (uint32_t)(((p00 >> 8) & 0xFFu) * w00 + ((p10 >> 8) & 0xFFu) * w10 + ((p01 >> 8) & 0xFFu) * w01 + ((p11 >> 8) & 0xFFu) * w11 + 0.5);
	uint32_t b = (uint32_t)((p00 & 0xFFu) * w00 + (p10 & 0xFFu) * w10 + (p01 & 0xFFu) * w01 + (p11 & 0xFFu) * w11 + 0.5);
	return 0xFF000000u | ((r & 0xFFu) << 16) | ((g & 0xFFu) << 8) | (b & 0xFFu);
}

void veilWallpaperDrawImageMonitor(VeilImage *dst, const VeilImage *img, VeilWallpaperFit fit, int mx, int my, int mw, int mh)
{
	if (dst == NULL || img == NULL || img->width <= 0 || img->height <= 0 || mw <= 0 || mh <= 0)
	{
		return;
	}

	int x0 = mx < 0 ? 0 : mx;
	int y0 = my < 0 ? 0 : my;
	int x1 = mx + mw > dst->width ? dst->width : mx + mw;
	int y1 = my + mh > dst->height ? dst->height : my + mh;
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}

	if (fit == VEIL_WALLPAPER_FIT_TILE)
	{
		for (int y = y0; y < y1; y++)
		{
			uint32_t *row = dst->pixels + (size_t)y * (size_t)dst->width;
			int sy = (y - my) % img->height;
			if (sy < 0)
			{
				sy += img->height;
			}
			const uint32_t *srcRow = img->pixels + (size_t)sy * (size_t)img->width;
			for (int x = x0; x < x1; x++)
			{
				int sx = (x - mx) % img->width;
				if (sx < 0)
				{
					sx += img->width;
				}
				row[x] = srcRow[sx];
			}
		}
		return;
	}

	double scaleX = 1.0;
	double scaleY = 1.0;
	if (fit == VEIL_WALLPAPER_FIT_STRETCH)
	{
		scaleX = (double)mw / (double)img->width;
		scaleY = (double)mh / (double)img->height;
	}
	else if (fit == VEIL_WALLPAPER_FIT_CENTER)
	{
		scaleX = 1.0;
		scaleY = 1.0;
	}
	else
	{
		double sx = (double)mw / (double)img->width;
		double sy = (double)mh / (double)img->height;
		double scale = (fit == VEIL_WALLPAPER_FIT_FIT) ? (sx < sy ? sx : sy) : (sx > sy ? sx : sy);
		scaleX = scale;
		scaleY = scale;
	}

	double drawW = (double)img->width * scaleX;
	double drawH = (double)img->height * scaleY;
	double ox = (double)mx + ((double)mw - drawW) * 0.5;
	double oy = (double)my + ((double)mh - drawH) * 0.5;

	for (int y = y0; y < y1; y++)
	{
		uint32_t *row = dst->pixels + (size_t)y * (size_t)dst->width;
		double srcY = ((double)y + 0.5 - oy) / scaleY - 0.5;
		bool inY = (srcY >= -0.5 && srcY <= (double)img->height - 0.5);
		for (int x = x0; x < x1; x++)
		{
			double srcX = ((double)x + 0.5 - ox) / scaleX - 0.5;
			if (!inY || srcX < -0.5 || srcX > (double)img->width - 0.5)
			{
				continue;
			}
			row[x] = sampleBilinearRgb(img, srcX, srcY);
		}
	}
}

VeilImage *veilWallpaperRenderPreview(VeilWallpaperPreset preset, VeilColor accent, int width, int height)
{
	if (width <= 0 || height <= 0)
	{
		return NULL;
	}

	VeilImage *img = veilImageCreate(width, height);
	if (img == NULL)
	{
		return NULL;
	}

	veilWallpaperDrawPresetMonitor(img, preset, accent, 0, 0, width, height);
	return img;
}

VeilImage *veilWallpaperRenderCustomPreview(const VeilImage *src, VeilWallpaperFit fit, int width, int height)
{
	if (src == NULL || width <= 0 || height <= 0)
	{
		return NULL;
	}

	VeilImage *img = veilImageCreate(width, height);
	if (img == NULL)
	{
		return NULL;
	}

	uint32_t bg = veilWallpaperPackRgbDithered(0.014, 0.018, 0.028, 0, 0);
	size_t total = (size_t)width * (size_t)height;
	for (size_t i = 0; i < total; i++)
	{
		img->pixels[i] = bg;
	}
	veilWallpaperDrawImageMonitor(img, src, fit, 0, 0, width, height);
	return img;
}
