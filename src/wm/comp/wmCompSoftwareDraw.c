#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompSoftwareInternal.h"

#include <string.h>

static void drawFastShadowSw(CompSwContext *ctx, const WmCompDrawItem *it, int dX0, int dY0, int dX1, int dY1)
{
	int pad = SW_SHADOW_PAD;
	int bx0 = (int)floorf(it->x + it->shadowOffsetX);
	int by0 = (int)floorf(it->y + it->shadowOffsetY * 0.5f);
	int bx1 = (int)ceilf(it->x + it->shadowOffsetX + it->w);
	int by1 = (int)ceilf(it->y + it->shadowOffsetY * 0.5f + it->h);

	int cx0 = (int)floorf(it->shadowClipX);
	int cy0 = (int)floorf(it->shadowClipY);
	int cx1 = (int)ceilf(it->shadowClipX + it->shadowClipW);
	int cy1 = (int)ceilf(it->shadowClipY + it->shadowClipH);

	int x0 = bx0 - pad;
	int y0 = by0 - pad;
	int x1 = bx1 + pad;
	int y1 = by1 + pad;

	if (x0 < cx0)
	{
		x0 = cx0;
	}
	if (y0 < cy0)
	{
		y0 = cy0;
	}
	if (x1 > cx1)
	{
		x1 = cx1;
	}
	if (y1 > cy1)
	{
		y1 = cy1;
	}
	if (x0 < dX0)
	{
		x0 = dX0;
	}
	if (y0 < dY0)
	{
		y0 = dY0;
	}
	if (x1 > dX1)
	{
		x1 = dX1;
	}
	if (y1 > dY1)
	{
		y1 = dY1;
	}
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}

	int maxAlpha = (int)(it->shadowOpacity * it->opacity * 170.0f);
	if (maxAlpha <= 1)
	{
		return;
	}

	int rInt = (int)ceilf(it->cornerRadius);
	bool skipInner = (!it->hasAlpha && it->opacity >= 0.995f);
	int ix0 = (int)ceilf(it->x) + rInt;
	int iy0 = (int)ceilf(it->y) + rInt;
	int ix1 = (int)floorf(it->x + it->w) - rInt;
	int iy1 = (int)floorf(it->y + it->h) - rInt;
	int stride = ctx->outImage->bytes_per_line / 4;

	for (int y = y0; y < y1; y++)
	{
		int dy = 0;
		if (y < by0)
		{
			dy = by0 - y;
		}
		else if (y >= by1)
		{
			dy = y - by1 + 1;
		}
		uint32_t *row = ctx->outPixels + (size_t)y * (size_t)stride;
		bool inInnerY = skipInner && y >= iy0 && y < iy1;

		for (int x = x0; x < x1; x++)
		{
			if (inInnerY && x >= ix0 && x < ix1)
			{
				x = ix1 - 1;
				continue;
			}
			int dx = 0;
			if (x < bx0)
			{
				dx = bx0 - x;
			}
			else if (x >= bx1)
			{
				dx = x - bx1 + 1;
			}
			int dist = dx > dy ? dx + (dy >> 1) : dy + (dx >> 1);
			if (dist >= pad)
			{
				continue;
			}
			int rem = pad - dist;
			uint32_t a = (uint32_t)((maxAlpha * rem * rem) / (pad * pad));
			if (a > 0u)
			{
				row[x] = compSwDarkenFast(row[x], 256u - a);
			}
		}
	}
}

void compSwDrawWallpaperRect(
	CompSwContext *ctx,
	int stride,
	const CompSwTex *wt,
	int wallW,
	int wallH,
	int dX0,
	int dY0,
	int dX1,
	int dY1
)
{
	int copyW = dX1 - dX0;
	if (copyW <= 0 || dY0 >= dY1)
	{
		return;
	}
	if (wt != NULL && wt->pixels != NULL && wallW == ctx->width && wallH == ctx->height)
	{
		for (int y = dY0; y < dY1; y++)
		{
			memcpy(
				ctx->outPixels + (size_t)y * (size_t)stride + dX0,
				wt->pixels + (size_t)y * (size_t)wallW + dX0,
				(size_t)copyW * 4u
			);
		}
	}
	else if (wt != NULL && wt->pixels != NULL && wallW > 0 && wallH > 0)
	{
		for (int y = dY0; y < dY1; y++)
		{
			int sy = (y * wallH) / ctx->height;
			const uint32_t *srcRow = wt->pixels + (size_t)sy * (size_t)wallW;
			uint32_t *dstRow = ctx->outPixels + (size_t)y * (size_t)stride;
			for (int x = dX0; x < dX1; x++)
			{
				dstRow[x] = srcRow[(x * wallW) / ctx->width] | 0xFF000000u;
			}
		}
	}
	else
	{
		for (int y = dY0; y < dY1; y++)
		{
			uint32_t *dstRow = ctx->outPixels + (size_t)y * (size_t)stride;
			for (int x = dX0; x < dX1; x++)
			{
				dstRow[x] = 0xFF0F141Cu;
			}
		}
	}
}

static void drawOverlayInClipRectSw(CompSwContext *ctx, int stride, const WmCompDrawItem *it, int dX0, int dY0, int dX1, int dY1)
{
	if (it->w <= 0.5f || it->h <= 0.5f || it->opacity <= 0.004f)
	{
		return;
	}

	int x0 = (int)floorf(it->x);
	int y0 = (int)floorf(it->y);
	int x1 = (int)ceilf(it->x + it->w);
	int y1 = (int)ceilf(it->y + it->h);
	int fullX0 = x0;
	int fullY0 = y0;
	int fullX1 = x1;
	int fullY1 = y1;

	if (x0 < dX0)
	{
		x0 = dX0;
	}
	if (y0 < dY0)
	{
		y0 = dY0;
	}
	if (x1 > dX1)
	{
		x1 = dX1;
	}
	if (y1 > dY1)
	{
		y1 = dY1;
	}
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}

	if (it->blurBackground && it->opacity > 0.01f && it->blurW > 0.5f && it->blurH > 0.5f)
	{
		compSwBlurRegion(ctx, stride, it, x0, y0, x1, y1);
	}

	float halfW = it->w * 0.5f;
	float halfH = it->h * 0.5f;
	float cx = it->x + halfW;
	float cy = it->y + halfH;
	float r = it->cornerRadius;
	float minHalf = halfW < halfH ? halfW : halfH;
	if (r > minHalf)
	{
		r = minHalf;
	}

	int rInt = (int)ceilf(r) + 1;
	bool hasBorder = (it->borderWidth > 0.05f && it->borderA > 0.005f);
	int bInt = hasBorder ? (int)ceilf(it->borderWidth) + 2 : 0;
	int bandInt = rInt > bInt ? rInt : bInt;
	float invH = 1.0f / (it->h > 1.0f ? it->h : 1.0f);
	float topR = it->fillR + 0.18f;
	float topG = it->fillG + 0.18f;
	float topB = it->fillB + 0.18f;
	if (topR > 1.0f)
	{
		topR = 1.0f;
	}
	if (topG > 1.0f)
	{
		topG = 1.0f;
	}
	if (topB > 1.0f)
	{
		topB = 1.0f;
	}

	for (int y = y0; y < y1; y++)
	{
		float gradT = ((float)y + 0.5f - it->y) * invH;
		if (gradT < 0.0f)
		{
			gradT = 0.0f;
		}
		if (gradT > 1.0f)
		{
			gradT = 1.0f;
		}
		float fR = topR + (it->fillR - topR) * gradT;
		float fG = topG + (it->fillG - topG) * gradT;
		float fB = topB + (it->fillB - topB) * gradT;
		float fA = (it->fillA * (1.25f - 0.53f * gradT)) * it->opacity;
		if (fA > 1.0f)
		{
			fA = 1.0f;
		}

		uint32_t rowFa = (uint32_t)(fA * 255.0f + 0.5f);
		uint32_t rowFr = (uint32_t)(fR * fA * 255.0f + 0.5f);
		uint32_t rowFg = (uint32_t)(fG * fA * 255.0f + 0.5f);
		uint32_t rowFb = (uint32_t)(fB * fA * 255.0f + 0.5f);
		uint32_t rowFillPx = (rowFa << 24) | (rowFr << 16) | (rowFg << 8) | rowFb;

		uint32_t *dstRow = ctx->outPixels + (size_t)y * (size_t)stride;
		bool inBandY = (y - fullY0 < bandInt) || (fullY1 - 1 - y < bandInt);

		for (int x = x0; x < x1; x++)
		{
			bool needSdf = inBandY || (x - fullX0 < bandInt) || (fullX1 - 1 - x < bandInt);
			if (!needSdf)
			{
				if (rowFa > 0u)
				{
					dstRow[x] = compSwBlendPremulFast(dstRow[x], rowFillPx, rowFa);
				}
				continue;
			}

			float d = compSwSdRoundedBox((float)x + 0.5f - cx, (float)y + 0.5f - cy, halfW, halfH, r);
			if (d > 0.65f)
			{
				continue;
			}

			float mask = 1.0f;
			if (d > -0.65f)
			{
				mask = (0.65f - d) * (1.0f / 1.3f);
				if (mask < 0.0f)
				{
					mask = 0.0f;
				}
				if (mask > 1.0f)
				{
					mask = 1.0f;
				}
			}

			uint32_t outPx = dstRow[x];
			float pxFa = fA * mask;
			if (pxFa > 0.004f)
			{
				uint32_t fa = (uint32_t)(pxFa * 255.0f + 0.5f);
				uint32_t fr = (uint32_t)(fR * pxFa * 255.0f + 0.5f);
				uint32_t fg = (uint32_t)(fG * pxFa * 255.0f + 0.5f);
				uint32_t fb = (uint32_t)(fB * pxFa * 255.0f + 0.5f);
				uint32_t fPremul = (fa << 24) | (fr << 16) | (fg << 8) | fb;
				outPx = compSwBlendPremulFast(outPx, fPremul, fa);
			}

			if (hasBorder && d > -it->borderWidth - 0.65f)
			{
				float inner = (d - (-it->borderWidth - 0.65f)) * (1.0f / 1.3f);
				if (inner < 0.0f)
				{
					inner = 0.0f;
				}
				if (inner > 1.0f)
				{
					inner = 1.0f;
				}
				float borderCov = mask * inner * it->borderA * it->opacity;
				if (borderCov > 0.004f)
				{
					uint32_t ba = (uint32_t)(borderCov * 255.0f + 0.5f);
					uint32_t br = (uint32_t)(it->borderR * borderCov * 255.0f + 0.5f);
					uint32_t bg = (uint32_t)(it->borderG * borderCov * 255.0f + 0.5f);
					uint32_t bb = (uint32_t)(it->borderB * borderCov * 255.0f + 0.5f);
					uint32_t bPremul = (ba << 24) | (br << 16) | (bg << 8) | bb;
					outPx = compSwBlendPremulFast(outPx, bPremul, ba);
				}
			}

			dstRow[x] = outPx;
		}
	}
}

void compSwDrawItemInClipRect(CompSwContext *ctx, int stride, const WmCompDrawItem *it, int dX0, int dY0, int dX1, int dY1)
{
	if (it->isOverlay)
	{
		drawOverlayInClipRectSw(ctx, stride, it, dX0, dY0, dX1, dY1);
		return;
	}

	const CompSwTex *tex = (const CompSwTex *)it->texHandle;
	if (tex == NULL || tex->pixels == NULL || it->w <= 0.5f || it->h <= 0.5f)
	{
		return;
	}

	if (it->hasShadow)
	{
		drawFastShadowSw(ctx, it, dX0, dY0, dX1, dY1);
	}

	int x0 = (int)floorf(it->x);
	int y0 = (int)floorf(it->y);
	int x1 = (int)ceilf(it->x + it->w);
	int y1 = (int)ceilf(it->y + it->h);
	int fullX0 = x0;
	int fullY0 = y0;
	int fullX1 = x1;
	int fullY1 = y1;

	if (x0 < dX0)
	{
		x0 = dX0;
	}
	if (y0 < dY0)
	{
		y0 = dY0;
	}
	if (x1 > dX1)
	{
		x1 = dX1;
	}
	if (y1 > dY1)
	{
		y1 = dY1;
	}
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}

	if (it->blurBackground && it->opacity > 0.01f && it->blurW > 0.5f && it->blurH > 0.5f)
	{
		compSwBlurRegion(ctx, stride, it, x0, y0, x1, y1);
	}

	float halfW = it->w * 0.5f;
	float halfH = it->h * 0.5f;
	float cx = it->x + halfW;
	float cy = it->y + halfH;
	float r = it->cornerRadius;
	float minHalf = halfW < halfH ? halfW : halfH;
	if (r > minHalf)
	{
		r = minHalf;
	}

	bool unscaled = (fabsf(it->w - (float)tex->width) < 0.5f && fabsf(it->h - (float)tex->height) < 0.5f);
	float scaleX = (float)tex->width / it->w;
	float scaleY = (float)tex->height / it->h;
	int origX = (int)floorf(it->x + 0.5f);
	int origY = (int)floorf(it->y + 0.5f);
	int rInt = (int)ceilf(r) + 1;
	bool hasBorder = (it->borderWidth > 0.05f && it->borderA > 0.005f);
	int bInt = hasBorder ? (int)ceilf(it->borderWidth) + 2 : 0;
	int bandInt = rInt > bInt ? rInt : bInt;
	bool effHasAlpha = it->hasAlpha && !tex->isFullyOpaque;
	bool fullOpaque = (!effHasAlpha && it->opacity >= 0.995f && !hasBorder);
	bool fullAlphaWin = (effHasAlpha && it->opacity >= 0.995f && !hasBorder);
	uint32_t op255 = (uint32_t)(it->opacity * 255.0f + 0.5f);

	for (int y = y0; y < y1; y++)
	{
		int sy = unscaled ? (y - origY) : (int)(((float)y + 0.5f - it->y) * scaleY);
		if (sy < 0)
		{
			sy = 0;
		}
		if (sy >= tex->height)
		{
			sy = tex->height - 1;
		}
		const uint32_t *srcRow = tex->pixels + (size_t)sy * (size_t)tex->width;
		uint32_t *dstRow = ctx->outPixels + (size_t)y * (size_t)stride;
		bool inCornerBandY = (r > 0.5f) && ((y - fullY0 < rInt) || (fullY1 - 1 - y < rInt));
		bool inBorderBandY = hasBorder && ((y - fullY0 < bandInt) || (fullY1 - 1 - y < bandInt));

		if (unscaled && !inCornerBandY && !hasBorder)
		{
			int sx0 = x0 - origX;
			int copyW = x1 - x0;
			if (sx0 >= 0 && sx0 + copyW <= tex->width)
			{
				const uint32_t *sp = srcRow + sx0;
				uint32_t *dp = dstRow + x0;
				if (fullOpaque)
				{
					memcpy(dp, sp, (size_t)copyW * 4u);
					continue;
				}
				if (fullAlphaWin)
				{
					int k = 0;
					while (k < copyW)
					{
						while (k + 3 < copyW && (sp[k] | sp[k + 1] | sp[k + 2] | sp[k + 3]) == 0u)
						{
							k += 4;
						}
						if (k >= copyW)
						{
							break;
						}
						uint32_t px = sp[k];
						uint32_t sa = px >> 24;
						if (sa != 0u)
						{
							dp[k] = (sa == 255u) ? px : compSwBlendPremulFast(dp[k], px, sa);
						}
						k++;
					}
					continue;
				}
				if (!it->hasAlpha)
				{
					for (int k = 0; k < copyW; k++)
					{
						dp[k] = compSwBlendStraightFast(dp[k], sp[k], op255);
					}
					continue;
				}
			}
		}

		for (int x = x0; x < x1; x++)
		{
			float mask = 1.0f;
			float borderCov = 0.0f;
			bool needSdf = (inCornerBandY && ((x - fullX0 < rInt) || (fullX1 - 1 - x < rInt))) ||
				(hasBorder && (inBorderBandY || (x - fullX0 < bandInt) || (fullX1 - 1 - x < bandInt)));
			if (needSdf)
			{
				float d = compSwSdRoundedBox((float)x + 0.5f - cx, (float)y + 0.5f - cy, halfW, halfH, r);
				if (d > 0.65f)
				{
					continue;
				}
				if (d > -0.65f)
				{
					mask = (0.65f - d) * (1.0f / 1.3f);
					if (mask < 0.0f)
					{
						mask = 0.0f;
					}
					if (mask > 1.0f)
					{
						mask = 1.0f;
					}
				}
				if (hasBorder && d > -it->borderWidth - 0.65f)
				{
					float inner = (d - (-it->borderWidth - 0.65f)) * (1.0f / 1.3f);
					if (inner < 0.0f)
					{
						inner = 0.0f;
					}
					if (inner > 1.0f)
					{
						inner = 1.0f;
					}
					borderCov = mask * inner * it->borderA * it->opacity;
				}
			}

			int sx = unscaled ? (x - origX) : (int)(((float)x + 0.5f - it->x) * scaleX);
			if (sx < 0)
			{
				sx = 0;
			}
			if (sx >= tex->width)
			{
				sx = tex->width - 1;
			}

			uint32_t spx = srcRow[sx];
			float effOp = it->opacity * mask;
			uint32_t outPx = dstRow[x];
			if (it->hasAlpha)
			{
				uint32_t sa = spx >> 24;
				if (sa != 0u)
				{
					if (effOp >= 0.995f)
					{
						outPx = compSwBlendPremulFast(outPx, spx, sa);
					}
					else
					{
						uint32_t scale256 = (uint32_t)(effOp * 256.0f + 0.5f);
						uint32_t rb = (((spx & 0x00FF00FFu) * scale256) >> 8) & 0x00FF00FFu;
						uint32_t ag = ((((spx >> 8) & 0x00FF00FFu) * scale256)) & 0xFF00FF00u;
						uint32_t scaled = rb | ag;
						outPx = compSwBlendPremulFast(outPx, scaled, scaled >> 24);
					}
				}
			}
			else
			{
				uint32_t a255 = (uint32_t)(effOp * 255.0f + 0.5f);
				outPx = compSwBlendStraightFast(outPx, spx, a255);
			}

			if (borderCov > 0.004f)
			{
				uint32_t ba = (uint32_t)(borderCov * 255.0f + 0.5f);
				uint32_t br = (uint32_t)(it->borderR * borderCov * 255.0f + 0.5f);
				uint32_t bg = (uint32_t)(it->borderG * borderCov * 255.0f + 0.5f);
				uint32_t bb = (uint32_t)(it->borderB * borderCov * 255.0f + 0.5f);
				uint32_t bPremul = (ba << 24) | (br << 16) | (bg << 8) | bb;
				outPx = compSwBlendPremulFast(outPx, bPremul, ba);
			}

			dstRow[x] = outPx;
		}
	}
}
