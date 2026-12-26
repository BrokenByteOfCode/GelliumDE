#include "renderer/veilSoftwareInternal.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

#define TWO_PI 6.28318530717958647692f

static float clampf(float v, float lo, float hi)
{
	if (v < lo)
	{
		return lo;
	}
	if (v > hi)
	{
		return hi;
	}
	return v;
}

uint32_t veilSoftwarePackPremul(float r, float g, float b, float a)
{
	uint32_t oa = (uint32_t)(clampf(a, 0.0f, 1.0f) * 255.0f + 0.5f);
	uint32_t or_ = (uint32_t)(clampf(r, 0.0f, 1.0f) * 255.0f + 0.5f);
	uint32_t og = (uint32_t)(clampf(g, 0.0f, 1.0f) * 255.0f + 0.5f);
	uint32_t ob = (uint32_t)(clampf(b, 0.0f, 1.0f) * 255.0f + 0.5f);
	return (oa << 24) | (or_ << 16) | (og << 8) | ob;
}

static void blendPixelPremul(uint32_t *dst, float sr, float sg, float sb, float sa)
{
	if (sa <= 0.001f)
	{
		return;
	}

	if (sa >= 0.999f)
	{
		*dst = veilSoftwarePackPremul(sr, sg, sb, 1.0f);
		return;
	}

	uint32_t d = *dst;
	float inv = 1.0f - sa;
	float da = (float)((d >> 24) & 0xFFu) * (1.0f / 255.0f);
	float dr = (float)((d >> 16) & 0xFFu) * (1.0f / 255.0f);
	float dg = (float)((d >> 8) & 0xFFu) * (1.0f / 255.0f);
	float db = (float)(d & 0xFFu) * (1.0f / 255.0f);
	*dst = veilSoftwarePackPremul(sr + dr * inv, sg + dg * inv, sb + db * inv, sa + da * inv);
}

static float sdRoundedBox(float px, float py, float bx, float by, float r)
{
	float qx = fabsf(px) - bx + r;
	float qy = fabsf(py) - by + r;
	float ox = qx > 0.0f ? qx : 0.0f;
	float oy = qy > 0.0f ? qy : 0.0f;
	float inside = qx > qy ? qx : qy;
	if (inside > 0.0f)
	{
		inside = 0.0f;
	}
	return inside + sqrtf(ox * ox + oy * oy) - r;
}

static float sdSegment(float px, float py, float ax, float ay, float bx, float by)
{
	float pax = px - ax;
	float pay = py - ay;
	float bax = bx - ax;
	float bay = by - ay;
	float denom = bax * bax + bay * bay;
	float h = denom > 1e-6f ? clampf((pax * bax + pay * bay) / denom, 0.0f, 1.0f) : 0.0f;
	float dx = pax - bax * h;
	float dy = pay - bay * h;
	return sqrtf(dx * dx + dy * dy);
}

static void computeBounds(const VeilDrawCmd *cmd, int imgW, int imgH, int *x0Out, int *y0Out, int *x1Out, int *y1Out)
{
	float bx0 = cmd->x;
	float by0 = cmd->y;
	float bx1 = cmd->x + cmd->w;
	float by1 = cmd->y + cmd->h;

	if (cmd->kind == VEIL_CMD_LINE)
	{
		float pad = cmd->strokeWidth * 0.5f + 2.0f;
		bx0 = (cmd->x < cmd->w ? cmd->x : cmd->w) - pad;
		by0 = (cmd->y < cmd->h ? cmd->y : cmd->h) - pad;
		bx1 = (cmd->x > cmd->w ? cmd->x : cmd->w) + pad;
		by1 = (cmd->y > cmd->h ? cmd->y : cmd->h) + pad;
	}
	else if (cmd->kind == VEIL_CMD_RECT || cmd->kind == VEIL_CMD_CIRCLE)
	{
		float pad = cmd->strokeWidth * 0.5f + 2.0f;
		bx0 -= pad;
		by0 -= pad;
		bx1 += pad;
		by1 += pad;
	}
	else if (cmd->kind == VEIL_CMD_IMAGE && fabsf(cmd->angleRad) > 1e-4f)
	{
		float hw = cmd->w * 0.5f;
		float hh = cmd->h * 0.5f;
		float cx = cmd->x + hw;
		float cy = cmd->y + hh;
		float ca = fabsf(cosf(cmd->angleRad));
		float sa = fabsf(sinf(cmd->angleRad));
		float rx = hw * ca + hh * sa + 1.0f;
		float ry = hw * sa + hh * ca + 1.0f;
		bx0 = cx - rx;
		by0 = cy - ry;
		bx1 = cx + rx;
		by1 = cy + ry;
	}

	float cx0 = cmd->clip.x;
	float cy0 = cmd->clip.y;
	float cx1 = cmd->clip.x + cmd->clip.w;
	float cy1 = cmd->clip.y + cmd->clip.h;

	if (bx0 < cx0)
	{
		bx0 = cx0;
	}
	if (by0 < cy0)
	{
		by0 = cy0;
	}
	if (bx1 > cx1)
	{
		bx1 = cx1;
	}
	if (by1 > cy1)
	{
		by1 = cy1;
	}

	int ix0 = (int)floorf(bx0);
	int iy0 = (int)floorf(by0);
	int ix1 = (int)ceilf(bx1);
	int iy1 = (int)ceilf(by1);

	if (ix0 < 0)
	{
		ix0 = 0;
	}
	if (iy0 < 0)
	{
		iy0 = 0;
	}
	if (ix1 > imgW)
	{
		ix1 = imgW;
	}
	if (iy1 > imgH)
	{
		iy1 = imgH;
	}

	*x0Out = ix0;
	*y0Out = iy0;
	*x1Out = ix1;
	*y1Out = iy1;
}

void veilSoftwareRasterRect(uint32_t *pixels, int stridePx, int imgW, int imgH, const VeilDrawCmd *cmd)
{
	int x0 = 0;
	int y0 = 0;
	int x1 = 0;
	int y1 = 0;
	computeBounds(cmd, imgW, imgH, &x0, &y0, &x1, &y1);
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}

	float halfW = cmd->w * 0.5f;
	float halfH = cmd->h * 0.5f;
	float cx = cmd->x + halfW;
	float cy = cmd->y + halfH;
	float r = cmd->radius;
	float minHalf = halfW < halfH ? halfW : halfH;
	if (r > minHalf)
	{
		r = minHalf;
	}

	bool hasGrad = cmd->v1 > 0.5f;
	bool diagGrad = cmd->v1 > 1.5f;
	bool hasStroke = (!hasGrad && cmd->strokeWidth > 0.001f && cmd->color1.a > 0.001);
	bool dashed = hasStroke && cmd->u1 > 0.5f;

	if (!hasGrad && !hasStroke && r <= 0.01f && cmd->color0.a >= 0.999 &&
		cmd->x == floorf(cmd->x) && cmd->y == floorf(cmd->y) &&
		cmd->w == floorf(cmd->w) && cmd->h == floorf(cmd->h))
	{
		float fx0 = cmd->x > cmd->clip.x ? cmd->x : cmd->clip.x;
		float fy0 = cmd->y > cmd->clip.y ? cmd->y : cmd->clip.y;
		float fx1 = (cmd->x + cmd->w) < (cmd->clip.x + cmd->clip.w) ? (cmd->x + cmd->w) : (cmd->clip.x + cmd->clip.w);
		float fy1 = (cmd->y + cmd->h) < (cmd->clip.y + cmd->clip.h) ? (cmd->y + cmd->h) : (cmd->clip.y + cmd->clip.h);
		int sx0 = (int)ceilf(fx0);
		int sy0 = (int)ceilf(fy0);
		int sx1 = (int)floorf(fx1);
		int sy1 = (int)floorf(fy1);
		if (sx0 < 0)
		{
			sx0 = 0;
		}
		if (sy0 < 0)
		{
			sy0 = 0;
		}
		if (sx1 > imgW)
		{
			sx1 = imgW;
		}
		if (sy1 > imgH)
		{
			sy1 = imgH;
		}
		uint32_t solid = veilSoftwarePackPremul((float)cmd->color0.r, (float)cmd->color0.g, (float)cmd->color0.b, 1.0f);
		for (int y = sy0; y < sy1; y++)
		{
			uint32_t *row = pixels + y * stridePx;
			for (int x = sx0; x < sx1; x++)
			{
				row[x] = solid;
			}
		}
		return;
	}

	bool hasInteriorFastPath = (!hasGrad && cmd->color0.a > 0.001);
	int ix0 = 0;
	int iy0 = 0;
	int ix1 = 0;
	int iy1 = 0;
	uint32_t innerPremul = 0;
	uint32_t innerAlpha255 = 0;
	if (hasInteriorFastPath)
	{
		float inset = r + (hasStroke ? cmd->strokeWidth : 0.0f) + 2.0f;
		float fx0 = (cmd->x + inset) > cmd->clip.x ? (cmd->x + inset) : cmd->clip.x;
		float fy0 = (cmd->y + inset) > cmd->clip.y ? (cmd->y + inset) : cmd->clip.y;
		float fx1 = (cmd->x + cmd->w - inset) < (cmd->clip.x + cmd->clip.w) ? (cmd->x + cmd->w - inset) : (cmd->clip.x + cmd->clip.w);
		float fy1 = (cmd->y + cmd->h - inset) < (cmd->clip.y + cmd->clip.h) ? (cmd->y + cmd->h - inset) : (cmd->clip.y + cmd->clip.h);
		ix0 = (int)ceilf(fx0);
		iy0 = (int)ceilf(fy0);
		ix1 = (int)floorf(fx1);
		iy1 = (int)floorf(fy1);
		if (ix0 < x0)
		{
			ix0 = x0;
		}
		if (iy0 < y0)
		{
			iy0 = y0;
		}
		if (ix1 > x1)
		{
			ix1 = x1;
		}
		if (iy1 > y1)
		{
			iy1 = y1;
		}
		if (ix0 >= ix1 || iy0 >= iy1)
		{
			hasInteriorFastPath = false;
		}
		else
		{
			float fa = (float)cmd->color0.a;
			innerPremul = veilSoftwarePackPremul((float)cmd->color0.r * fa, (float)cmd->color0.g * fa, (float)cmd->color0.b * fa, fa);
			innerAlpha255 = innerPremul >> 24;
		}
	}

	for (int y = y0; y < y1; y++)
	{
		float py = (float)y + 0.5f;
		uint32_t *row = pixels + y * stridePx;
		bool rowHasInner = hasInteriorFastPath && y >= iy0 && y < iy1;
		for (int x = x0; x < x1; x++)
		{
			if (rowHasInner && x == ix0)
			{
				if (innerAlpha255 >= 255u)
				{
					for (int kx = ix0; kx < ix1; kx++)
					{
						row[kx] = innerPremul;
					}
				}
				else if (innerAlpha255 > 0u)
				{
					uint32_t inv = 256u - innerAlpha255;
					uint32_t srb = innerPremul & 0x00FF00FFu;
					uint32_t sag = (innerPremul >> 8) & 0x00FF00FFu;
					for (int kx = ix0; kx < ix1; kx++)
					{
						uint32_t d = row[kx];
						uint32_t drb = (((d & 0x00FF00FFu) * inv) >> 8) & 0x00FF00FFu;
						uint32_t dag = ((((d >> 8) & 0x00FF00FFu) * inv) >> 8) & 0x00FF00FFu;
						uint32_t rb = drb + srb;
						uint32_t ag = dag + sag;
						if (rb & 0x01000000u)
						{
							rb = (rb & 0x0000FFFFu) | 0x00FF0000u;
						}
						if (rb & 0x00000100u)
						{
							rb = (rb & 0x00FF0000u) | 0x000000FFu;
						}
						if (ag & 0x01000000u)
						{
							ag = (ag & 0x0000FFFFu) | 0x00FF0000u;
						}
						if (ag & 0x00000100u)
						{
							ag = (ag & 0x00FF0000u) | 0x000000FFu;
						}
						row[kx] = (rb & 0x00FF00FFu) | ((ag & 0x00FF00FFu) << 8);
					}
				}
				x = ix1 - 1;
				continue;
			}

			float px = (float)x + 0.5f;
			float d = sdRoundedBox(px - cx, py - cy, halfW, halfH, r);

			float fr = (float)cmd->color0.r;
			float fg = (float)cmd->color0.g;
			float fb = (float)cmd->color0.b;
			float fa = (float)cmd->color0.a;

			if (hasGrad)
			{
				float ux = clampf((px - cmd->x) / (cmd->w > 1.0f ? cmd->w : 1.0f), 0.0f, 1.0f);
				float uy = clampf((py - cmd->y) / (cmd->h > 1.0f ? cmd->h : 1.0f), 0.0f, 1.0f);
				float t = diagGrad ? clampf((ux + uy) * 0.5f, 0.0f, 1.0f) : uy;
				float inv = 1.0f - t;
				fr = fr * inv + (float)cmd->color1.r * t;
				fg = fg * inv + (float)cmd->color1.g * t;
				fb = fb * inv + (float)cmd->color1.b * t;
				fa = fa * inv + (float)cmd->color1.a * t;
			}

			float ar = 0.0f;
			float ag = 0.0f;
			float ab = 0.0f;
			float aa = 0.0f;

			if (fa > 0.001f)
			{
				float cov = clampf(0.5f - d, 0.0f, 1.0f);
				aa = fa * cov;
				ar = fr * aa;
				ag = fg * aa;
				ab = fb * aa;
			}

			if (hasStroke)
			{
				float bd = fabsf(d + cmd->strokeWidth * 0.5f) - cmd->strokeWidth * 0.5f;
				float cov = clampf(0.5f - bd, 0.0f, 1.0f);
				if (dashed && cov > 0.0f)
				{
					float perim = fabsf(px - cmd->x) + fabsf(py - cmd->y);
					float phase = fmodf(perim, cmd->u1 * 2.0f);
					if (phase > cmd->u1)
					{
						cov = 0.0f;
					}
				}
				float ba = (float)cmd->color1.a * cov;
				if (ba > 0.001f)
				{
					float invB = 1.0f - ba;
					ar = (float)cmd->color1.r * ba + ar * invB;
					ag = (float)cmd->color1.g * ba + ag * invB;
					ab = (float)cmd->color1.b * ba + ab * invB;
					aa = ba + aa * invB;
				}
			}

			blendPixelPremul(&row[x], ar, ag, ab, aa);
		}
	}
}

void veilSoftwareRasterCircle(uint32_t *pixels, int stridePx, int imgW, int imgH, const VeilDrawCmd *cmd)
{
	int x0 = 0;
	int y0 = 0;
	int x1 = 0;
	int y1 = 0;
	computeBounds(cmd, imgW, imgH, &x0, &y0, &x1, &y1);
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}

	float cx = cmd->x + cmd->w * 0.5f;
	float cy = cmd->y + cmd->h * 0.5f;
	float r = cmd->radius;
	float sw = cmd->strokeWidth;
	float span = cmd->v0 - cmd->u0;
	bool isArc = (sw > 0.0f && span > 0.001f && span < 6.28f);
	float p0x = cosf(cmd->u0) * r;
	float p0y = sinf(cmd->u0) * r;
	float p1x = cosf(cmd->v0) * r;
	float p1y = sinf(cmd->v0) * r;

	for (int y = y0; y < y1; y++)
	{
		float ry = (float)y + 0.5f - cy;
		uint32_t *row = pixels + y * stridePx;
		for (int x = x0; x < x1; x++)
		{
			float rx = (float)x + 0.5f - cx;
			float dist = sqrtf(rx * rx + ry * ry);
			float d = 0.0f;
			if (sw <= 0.0f)
			{
				d = dist - r;
			}
			else
			{
				d = fabsf(dist - r) - sw * 0.5f;
				if (isArc)
				{
					float ang = atan2f(ry, rx);
					float rel = fmodf(ang - cmd->u0, TWO_PI);
					if (rel < 0.0f)
					{
						rel += TWO_PI;
					}
					if (rel > span)
					{
						float d0 = sqrtf((rx - p0x) * (rx - p0x) + (ry - p0y) * (ry - p0y)) - sw * 0.5f;
						float d1 = sqrtf((rx - p1x) * (rx - p1x) + (ry - p1y) * (ry - p1y)) - sw * 0.5f;
						d = d0 < d1 ? d0 : d1;
					}
				}
			}

			float cov = clampf(0.5f - d, 0.0f, 1.0f);
			float a = (float)cmd->color0.a * cov;
			blendPixelPremul(&row[x], (float)cmd->color0.r * a, (float)cmd->color0.g * a, (float)cmd->color0.b * a, a);
		}
	}
}

void veilSoftwareRasterLine(uint32_t *pixels, int stridePx, int imgW, int imgH, const VeilDrawCmd *cmd)
{
	int x0 = 0;
	int y0 = 0;
	int x1 = 0;
	int y1 = 0;
	computeBounds(cmd, imgW, imgH, &x0, &y0, &x1, &y1);
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}

	float halfW = cmd->strokeWidth * 0.5f;
	for (int y = y0; y < y1; y++)
	{
		float py = (float)y + 0.5f;
		uint32_t *row = pixels + y * stridePx;
		for (int x = x0; x < x1; x++)
		{
			float px = (float)x + 0.5f;
			float d = sdSegment(px, py, cmd->x, cmd->y, cmd->w, cmd->h) - halfW;
			float cov = clampf(0.5f - d, 0.0f, 1.0f);
			float a = (float)cmd->color0.a * cov;
			blendPixelPremul(&row[x], (float)cmd->color0.r * a, (float)cmd->color0.g * a, (float)cmd->color0.b * a, a);
		}
	}
}

void veilSoftwareRasterGlyph(uint32_t *pixels, int stridePx, int imgW, int imgH, const VeilDrawCmd *cmd, const uint8_t *atlas, int atlasSize)
{
	if (atlas == NULL)
	{
		return;
	}

	int x0 = 0;
	int y0 = 0;
	int x1 = 0;
	int y1 = 0;
	computeBounds(cmd, imgW, imgH, &x0, &y0, &x1, &y1);
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}

	int ax0 = (int)(cmd->u0 * (float)atlasSize + 0.5f);
	int ay0 = (int)(cmd->v0 * (float)atlasSize + 0.5f);
	int gx0 = (int)floorf(cmd->x);
	int gy0 = (int)floorf(cmd->y);
	int gw = (int)cmd->w;
	int gh = (int)cmd->h;

	for (int y = y0; y < y1; y++)
	{
		int sy = y - gy0;
		if (sy < 0 || sy >= gh || ay0 + sy >= atlasSize)
		{
			continue;
		}
		const uint8_t *atlasRow = atlas + (ay0 + sy) * atlasSize + ax0;
		uint32_t *row = pixels + y * stridePx;
		for (int x = x0; x < x1; x++)
		{
			int sx = x - gx0;
			if (sx < 0 || sx >= gw || ax0 + sx >= atlasSize)
			{
				continue;
			}
			uint8_t covByte = atlasRow[sx];
			if (covByte == 0)
			{
				continue;
			}
			float a = (float)cmd->color0.a * ((float)covByte * (1.0f / 255.0f));
			blendPixelPremul(&row[x], (float)cmd->color0.r * a, (float)cmd->color0.g * a, (float)cmd->color0.b * a, a);
		}
	}
}

void veilSoftwareRasterImage(uint32_t *pixels, int stridePx, int imgW, int imgH, const VeilDrawCmd *cmd)
{
	const VeilImage *src = cmd->image;
	if (src == NULL || src->pixels == NULL || cmd->w <= 0.0f || cmd->h <= 0.0f)
	{
		return;
	}

	int x0 = 0;
	int y0 = 0;
	int x1 = 0;
	int y1 = 0;
	computeBounds(cmd, imgW, imgH, &x0, &y0, &x1, &y1);
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}

	float halfW = cmd->w * 0.5f;
	float halfH = cmd->h * 0.5f;
	float cx = cmd->x + halfW;
	float cy = cmd->y + halfH;
	float r = cmd->radius;
	float minHalf = halfW < halfH ? halfW : halfH;
	if (r > minHalf)
	{
		r = minHalf;
	}

	float u0 = cmd->u0;
	float v0 = cmd->v0;
	float u1 = (cmd->u1 > u0) ? cmd->u1 : 1.0f;
	float v1 = (cmd->v1 > v0) ? cmd->v1 : 1.0f;
	float srcX0 = u0 * (float)src->width;
	float srcY0 = v0 * (float)src->height;
	float srcW = (u1 - u0) * (float)src->width;
	float srcH = (v1 - v0) * (float)src->height;
	float srcXMax = srcX0 + srcW - 1.0f;
	float srcYMax = srcY0 + srcH - 1.0f;
	if (srcXMax < srcX0)
	{
		srcXMax = srcX0;
	}
	if (srcYMax < srcY0)
	{
		srcYMax = srcY0;
	}
	float sxScale = srcW / cmd->w;
	float syScale = srcH / cmd->h;
	float alphaMod = (float)cmd->color0.a;
	bool rotated = fabsf(cmd->angleRad) > 1e-4f;
	float cosA = rotated ? cosf(-cmd->angleRad) : 1.0f;
	float sinA = rotated ? sinf(-cmd->angleRad) : 0.0f;

	for (int y = y0; y < y1; y++)
	{
		float py = (float)y + 0.5f;
		uint32_t *row = pixels + y * stridePx;

		if (rotated)
		{
			float dy = py - cy;
			for (int x = x0; x < x1; x++)
			{
				float px = (float)x + 0.5f;
				float dx = px - cx;
				float lx = dx * cosA - dy * sinA;
				float ly = dx * sinA + dy * cosA;
				if (lx < -halfW - 0.5f || lx > halfW + 0.5f || ly < -halfH - 0.5f || ly > halfH + 0.5f)
				{
					continue;
				}
				float d = sdRoundedBox(lx, ly, halfW, halfH, r);
				float mask = clampf(0.5f - d, 0.0f, 1.0f);
				if (mask <= 0.001f)
				{
					continue;
				}

				float fy = srcY0 + (ly + halfH) * syScale - 0.5f;
				if (fy < srcY0)
				{
					fy = srcY0;
				}
				if (fy > srcYMax)
				{
					fy = srcYMax;
				}
				int sy0 = (int)fy;
				int sy1 = (float)(sy0 + 1) <= srcYMax ? sy0 + 1 : sy0;
				float wy = clampf(fy - (float)sy0, 0.0f, 1.0f);

				float fx = srcX0 + (lx + halfW) * sxScale - 0.5f;
				if (fx < srcX0)
				{
					fx = srcX0;
				}
				if (fx > srcXMax)
				{
					fx = srcXMax;
				}
				int sx0 = (int)fx;
				int sx1 = (float)(sx0 + 1) <= srcXMax ? sx0 + 1 : sx0;
				float wx = clampf(fx - (float)sx0, 0.0f, 1.0f);

				uint32_t c00 = src->pixels[sy0 * src->width + sx0];
				uint32_t c10 = src->pixels[sy0 * src->width + sx1];
				uint32_t c01 = src->pixels[sy1 * src->width + sx0];
				uint32_t c11 = src->pixels[sy1 * src->width + sx1];

				float w00 = (1.0f - wx) * (1.0f - wy);
				float w10 = wx * (1.0f - wy);
				float w01 = (1.0f - wx) * wy;
				float w11 = wx * wy;

				float sa = (((c00 >> 24) & 0xFFu) * w00 + ((c10 >> 24) & 0xFFu) * w10 + ((c01 >> 24) & 0xFFu) * w01 + ((c11 >> 24) & 0xFFu) * w11) * (1.0f / 255.0f);
				float sr = (((c00 >> 16) & 0xFFu) * w00 + ((c10 >> 16) & 0xFFu) * w10 + ((c01 >> 16) & 0xFFu) * w01 + ((c11 >> 16) & 0xFFu) * w11) * (1.0f / 255.0f);
				float sg = (((c00 >> 8) & 0xFFu) * w00 + ((c10 >> 8) & 0xFFu) * w10 + ((c01 >> 8) & 0xFFu) * w01 + ((c11 >> 8) & 0xFFu) * w11) * (1.0f / 255.0f);
				float sb = ((c00 & 0xFFu) * w00 + (c10 & 0xFFu) * w10 + (c01 & 0xFFu) * w01 + (c11 & 0xFFu) * w11) * (1.0f / 255.0f);

				float scale = alphaMod * mask;
				blendPixelPremul(&row[x], sr * scale, sg * scale, sb * scale, sa * scale);
			}
			continue;
		}

		float fy = srcY0 + (py - cmd->y) * syScale - 0.5f;
		if (fy < srcY0)
		{
			fy = srcY0;
		}
		if (fy > srcYMax)
		{
			fy = srcYMax;
		}
		int sy0 = (int)fy;
		int sy1 = (float)(sy0 + 1) <= srcYMax ? sy0 + 1 : sy0;
		float wy = clampf(fy - (float)sy0, 0.0f, 1.0f);

		for (int x = x0; x < x1; x++)
		{
			float px = (float)x + 0.5f;
			float mask = 1.0f;
			if (r > 0.0f)
			{
				float d = sdRoundedBox(px - cx, py - cy, halfW, halfH, r);
				mask = clampf(0.5f - d, 0.0f, 1.0f);
				if (mask <= 0.001f)
				{
					continue;
				}
			}

			float fx = srcX0 + (px - cmd->x) * sxScale - 0.5f;
			if (fx < srcX0)
			{
				fx = srcX0;
			}
			if (fx > srcXMax)
			{
				fx = srcXMax;
			}
			int sx0 = (int)fx;
			int sx1 = (float)(sx0 + 1) <= srcXMax ? sx0 + 1 : sx0;
			float wx = clampf(fx - (float)sx0, 0.0f, 1.0f);

			uint32_t c00 = src->pixels[sy0 * src->width + sx0];
			uint32_t c10 = src->pixels[sy0 * src->width + sx1];
			uint32_t c01 = src->pixels[sy1 * src->width + sx0];
			uint32_t c11 = src->pixels[sy1 * src->width + sx1];

			float w00 = (1.0f - wx) * (1.0f - wy);
			float w10 = wx * (1.0f - wy);
			float w01 = (1.0f - wx) * wy;
			float w11 = wx * wy;

			float sa = (((c00 >> 24) & 0xFFu) * w00 + ((c10 >> 24) & 0xFFu) * w10 + ((c01 >> 24) & 0xFFu) * w01 + ((c11 >> 24) & 0xFFu) * w11) * (1.0f / 255.0f);
			float sr = (((c00 >> 16) & 0xFFu) * w00 + ((c10 >> 16) & 0xFFu) * w10 + ((c01 >> 16) & 0xFFu) * w01 + ((c11 >> 16) & 0xFFu) * w11) * (1.0f / 255.0f);
			float sg = (((c00 >> 8) & 0xFFu) * w00 + ((c10 >> 8) & 0xFFu) * w10 + ((c01 >> 8) & 0xFFu) * w01 + ((c11 >> 8) & 0xFFu) * w11) * (1.0f / 255.0f);
			float sb = ((c00 & 0xFFu) * w00 + (c10 & 0xFFu) * w10 + (c01 & 0xFFu) * w01 + (c11 & 0xFFu) * w11) * (1.0f / 255.0f);

			float scale = alphaMod * mask;
			blendPixelPremul(&row[x], sr * scale, sg * scale, sb * scale, sa * scale);
		}
	}
}

VeilImage *veilCanvasRasterizeToImage(const VeilCanvas *canvas)
{
	if (canvas == NULL || canvas->width <= 0 || canvas->height <= 0)
	{
		return NULL;
	}

	VeilImage *img = veilImageCreate(canvas->width, canvas->height);
	if (img == NULL || img->pixels == NULL)
	{
		return NULL;
	}

	float ca = (float)canvas->clearColor.a;
	uint32_t clearPx = veilSoftwarePackPremul(
		(float)canvas->clearColor.r * ca,
		(float)canvas->clearColor.g * ca,
		(float)canvas->clearColor.b * ca,
		ca
	);
	int total = img->width * img->height;
	for (int i = 0; i < total; i++)
	{
		img->pixels[i] = clearPx;
	}

	const uint8_t *atlas = NULL;
	int atlasSize = 0;
	if (canvas->font != NULL)
	{
		atlas = veilFontAtlasData(canvas->font, &atlasSize, NULL);
	}

	for (int i = 0; i < canvas->cmdCount; i++)
	{
		const VeilDrawCmd *cmd = &canvas->cmds[i];
		switch (cmd->kind)
		{
			case VEIL_CMD_RECT:
				veilSoftwareRasterRect(img->pixels, img->width, img->width, img->height, cmd);
				break;
			case VEIL_CMD_CIRCLE:
				veilSoftwareRasterCircle(img->pixels, img->width, img->width, img->height, cmd);
				break;
			case VEIL_CMD_LINE:
				veilSoftwareRasterLine(img->pixels, img->width, img->width, img->height, cmd);
				break;
			case VEIL_CMD_GLYPH:
				veilSoftwareRasterGlyph(img->pixels, img->width, img->width, img->height, cmd, atlas, atlasSize);
				break;
			case VEIL_CMD_IMAGE:
				veilSoftwareRasterImage(img->pixels, img->width, img->width, img->height, cmd);
				break;
			default:
				break;
		}
	}

	return img;
}
