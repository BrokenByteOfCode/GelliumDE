#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompSoftwareInternal.h"

#include <stdlib.h>

#define SW_MAX_REGION_RECTS 32

void compSwBlurRegion(CompSwContext *ctx, int stride, const WmCompDrawItem *it, int x0, int y0, int x1, int y1)
{
	int bx0 = (int)floorf(it->x + it->blurX);
	int by0 = (int)floorf(it->y + it->blurY);
	int bx1 = (int)ceilf(it->x + it->blurX + it->blurW);
	int by1 = (int)ceilf(it->y + it->blurY + it->blurH);
	if (bx0 < x0)
	{
		bx0 = x0;
	}
	if (by0 < y0)
	{
		by0 = y0;
	}
	if (bx1 > x1)
	{
		bx1 = x1;
	}
	if (by1 > y1)
	{
		by1 = y1;
	}
	if (bx0 >= bx1 || by0 >= by1)
	{
		return;
	}

	int bw = bx1 - bx0;
	int bh = by1 - by0;
	int dw = (bw + 3) / 4;
	int dh = (bh + 3) / 4;
	if (dw < 2 || dh < 2)
	{
		return;
	}

	size_t count = (size_t)dw * (size_t)dh;
	uint32_t *bufA = malloc(count * sizeof(uint32_t));
	uint32_t *bufB = malloc(count * sizeof(uint32_t));
	if (bufA == NULL || bufB == NULL)
	{
		free(bufA);
		free(bufB);
		return;
	}

	for (int dy = 0; dy < dh; dy++)
	{
		int sy = by0 + dy * 4 + 2;
		if (sy >= by1)
		{
			sy = by1 - 1;
		}
		const uint32_t *src = ctx->outPixels + sy * stride;
		uint32_t *dst = bufA + dy * dw;
		for (int dx = 0; dx < dw; dx++)
		{
			int sx = bx0 + dx * 4 + 2;
			if (sx >= bx1)
			{
				sx = bx1 - 1;
			}
			dst[dx] = src[sx];
		}
	}

	int rad = 4;
	for (int dy = 0; dy < dh; dy++)
	{
		const uint32_t *src = bufA + dy * dw;
		uint32_t *dst = bufB + dy * dw;
		for (int dx = 0; dx < dw; dx++)
		{
			int sr = 0;
			int sg = 0;
			int sb = 0;
			int n = 0;
			int k0 = dx - rad;
			int k1 = dx + rad;
			if (k0 < 0)
			{
				k0 = 0;
			}
			if (k1 >= dw)
			{
				k1 = dw - 1;
			}
			for (int k = k0; k <= k1; k++)
			{
				uint32_t px = src[k];
				sr += (int)((px >> 16) & 0xFFu);
				sg += (int)((px >> 8) & 0xFFu);
				sb += (int)(px & 0xFFu);
				n++;
			}
			dst[dx] = 0xFF000000u | ((uint32_t)(sr / n) << 16) | ((uint32_t)(sg / n) << 8) | (uint32_t)(sb / n);
		}
	}

	for (int dx = 0; dx < dw; dx++)
	{
		for (int dy = 0; dy < dh; dy++)
		{
			int sr = 0;
			int sg = 0;
			int sb = 0;
			int n = 0;
			int k0 = dy - rad;
			int k1 = dy + rad;
			if (k0 < 0)
			{
				k0 = 0;
			}
			if (k1 >= dh)
			{
				k1 = dh - 1;
			}
			for (int k = k0; k <= k1; k++)
			{
				uint32_t px = bufB[k * dw + dx];
				sr += (int)((px >> 16) & 0xFFu);
				sg += (int)((px >> 8) & 0xFFu);
				sb += (int)(px & 0xFFu);
				n++;
			}
			bufA[dy * dw + dx] = 0xFF000000u | ((uint32_t)(sr / n) << 16) | ((uint32_t)(sg / n) << 8) | (uint32_t)(sb / n);
		}
	}

	for (int y = by0; y < by1; y++)
	{
		float fy = (float)(y - by0) * 0.25f - 0.5f;
		int y0i = (int)floorf(fy);
		float ty = fy - (float)y0i;
		if (y0i < 0)
		{
			y0i = 0;
			ty = 0.0f;
		}
		int y1i = y0i + 1 < dh ? y0i + 1 : dh - 1;
		const uint32_t *r0 = bufA + y0i * dw;
		const uint32_t *r1 = bufA + y1i * dw;
		uint32_t *dst = ctx->outPixels + y * stride;
		for (int x = bx0; x < bx1; x++)
		{
			float fx = (float)(x - bx0) * 0.25f - 0.5f;
			int x0i = (int)floorf(fx);
			float tx = fx - (float)x0i;
			if (x0i < 0)
			{
				x0i = 0;
				tx = 0.0f;
			}
			int x1i = x0i + 1 < dw ? x0i + 1 : dw - 1;

			uint32_t p00 = r0[x0i];
			uint32_t p10 = r0[x1i];
			uint32_t p01 = r1[x0i];
			uint32_t p11 = r1[x1i];
			float w00 = (1.0f - tx) * (1.0f - ty);
			float w10 = tx * (1.0f - ty);
			float w01 = (1.0f - tx) * ty;
			float w11 = tx * ty;

			uint32_t rr = (uint32_t)((float)((p00 >> 16) & 0xFFu) * w00 + (float)((p10 >> 16) & 0xFFu) * w10 + (float)((p01 >> 16) & 0xFFu) * w01 + (float)((p11 >> 16) & 0xFFu) * w11);
			uint32_t gg = (uint32_t)((float)((p00 >> 8) & 0xFFu) * w00 + (float)((p10 >> 8) & 0xFFu) * w10 + (float)((p01 >> 8) & 0xFFu) * w01 + (float)((p11 >> 8) & 0xFFu) * w11);
			uint32_t bb = (uint32_t)((float)(p00 & 0xFFu) * w00 + (float)(p10 & 0xFFu) * w10 + (float)(p01 & 0xFFu) * w01 + (float)(p11 & 0xFFu) * w11);
			dst[x] = 0xFF000000u | (rr << 16) | (gg << 8) | bb;
		}
	}

	free(bufA);
	free(bufB);
}

typedef struct
{
	int x0;
	int y0;
	int x1;
	int y1;
} SwRect;

typedef struct
{
	SwRect rects[SW_MAX_REGION_RECTS];
	int count;
} SwRegion;

static void swRegionPush(SwRegion *reg, int x0, int y0, int x1, int y1)
{
	if (x0 >= x1 || y0 >= y1)
	{
		return;
	}
	if (reg->count < SW_MAX_REGION_RECTS)
	{
		reg->rects[reg->count++] = (SwRect){ x0, y0, x1, y1 };
		return;
	}
	SwRect *last = &reg->rects[reg->count - 1];
	if (x0 < last->x0)
	{
		last->x0 = x0;
	}
	if (y0 < last->y0)
	{
		last->y0 = y0;
	}
	if (x1 > last->x1)
	{
		last->x1 = x1;
	}
	if (y1 > last->y1)
	{
		last->y1 = y1;
	}
}

static void swRegionSubtractRect(SwRegion *reg, SwRect hole)
{
	if (reg->count <= 0 || hole.x0 >= hole.x1 || hole.y0 >= hole.y1)
	{
		return;
	}

	SwRegion out;
	out.count = 0;

	for (int i = 0; i < reg->count; i++)
	{
		SwRect r = reg->rects[i];
		if (r.x1 <= hole.x0 || r.x0 >= hole.x1 || r.y1 <= hole.y0 || r.y0 >= hole.y1)
		{
			swRegionPush(&out, r.x0, r.y0, r.x1, r.y1);
			continue;
		}

		int ix0 = r.x0 > hole.x0 ? r.x0 : hole.x0;
		int iy0 = r.y0 > hole.y0 ? r.y0 : hole.y0;
		int ix1 = r.x1 < hole.x1 ? r.x1 : hole.x1;
		int iy1 = r.y1 < hole.y1 ? r.y1 : hole.y1;

		swRegionPush(&out, r.x0, r.y0, r.x1, iy0);
		swRegionPush(&out, r.x0, iy1, r.x1, r.y1);
		swRegionPush(&out, r.x0, iy0, ix0, iy1);
		swRegionPush(&out, ix1, iy0, r.x1, iy1);
	}

	*reg = out;
}

static void swRegionClipToBounds(const SwRegion *src, SwRect bounds, SwRegion *dst)
{
	dst->count = 0;
	if (bounds.x0 >= bounds.x1 || bounds.y0 >= bounds.y1)
	{
		return;
	}
	for (int i = 0; i < src->count; i++)
	{
		SwRect r = src->rects[i];
		int x0 = r.x0 > bounds.x0 ? r.x0 : bounds.x0;
		int y0 = r.y0 > bounds.y0 ? r.y0 : bounds.y0;
		int x1 = r.x1 < bounds.x1 ? r.x1 : bounds.x1;
		int y1 = r.y1 < bounds.y1 ? r.y1 : bounds.y1;
		if (x0 < x1 && y0 < y1)
		{
			swRegionPush(dst, x0, y0, x1, y1);
		}
	}
}

static void renderDirtyRectSw(
	CompSwContext *ctx,
	int stride,
	int dX0,
	int dY0,
	int dX1,
	int dY1,
	const WmCompDrawItem *items,
	int itemCount,
	const CompSwTex *wt,
	int wallW,
	int wallH
)
{
	if (dX0 < 0)
	{
		dX0 = 0;
	}
	if (dY0 < 0)
	{
		dY0 = 0;
	}
	if (dX1 > ctx->width)
	{
		dX1 = ctx->width;
	}
	if (dY1 > ctx->height)
	{
		dY1 = ctx->height;
	}
	if (dX0 >= dX1 || dY0 >= dY1)
	{
		return;
	}

	SwRegion visible;
	visible.count = 1;
	visible.rects[0] = (SwRect){ dX0, dY0, dX1, dY1 };

	SwRegion itemClips[WM_COMP_MAX_WINDOWS + WM_COMP_MAX_GHOSTS + 1];
	int clampedCount = itemCount > (WM_COMP_MAX_WINDOWS + WM_COMP_MAX_GHOSTS + 1)
		? (WM_COMP_MAX_WINDOWS + WM_COMP_MAX_GHOSTS + 1)
		: itemCount;

	for (int i = clampedCount - 1; i >= 0; i--)
	{
		const WmCompDrawItem *it = &items[i];
		int pad = it->hasShadow ? (SW_SHADOW_PAD + (int)ceilf(fabsf(it->shadowOffsetX)) + (int)ceilf(fabsf(it->shadowOffsetY)) + 2) : 2;
		SwRect bounds = {
			(int)floorf(it->x) - pad,
			(int)floorf(it->y) - pad,
			(int)ceilf(it->x + it->w) + pad,
			(int)ceilf(it->y + it->h) + pad
		};
		swRegionClipToBounds(&visible, bounds, &itemClips[i]);

		const CompSwTex *itTex = (const CompSwTex *)it->texHandle;
		bool effOpaque = (!it->isOverlay && (!it->hasAlpha || (itTex != NULL && itTex->isFullyOpaque)) && it->opacity >= 0.995f);
		if (itemClips[i].count > 0 && effOpaque && it->w > 2.0f && it->h > 2.0f)
		{
			int rPad = it->cornerRadius > 0.5f ? (int)ceilf(it->cornerRadius) + 1 : 0;
			int ox0 = (int)ceilf(it->x);
			int oy0 = (int)ceilf(it->y);
			int ox1 = (int)floorf(it->x + it->w);
			int oy1 = (int)floorf(it->y + it->h);
			if (rPad == 0)
			{
				swRegionSubtractRect(&visible, (SwRect){ ox0, oy0, ox1, oy1 });
			}
			else
			{
				swRegionSubtractRect(&visible, (SwRect){ ox0 + rPad, oy0, ox1 - rPad, oy1 });
				swRegionSubtractRect(&visible, (SwRect){ ox0, oy0 + rPad, ox1, oy1 - rPad });
			}
		}
	}

	for (int r = 0; r < visible.count; r++)
	{
		SwRect rc = visible.rects[r];
		compSwDrawWallpaperRect(ctx, stride, wt, wallW, wallH, rc.x0, rc.y0, rc.x1, rc.y1);
	}

	for (int i = 0; i < clampedCount; i++)
	{
		for (int r = 0; r < itemClips[i].count; r++)
		{
			SwRect rc = itemClips[i].rects[r];
			compSwDrawItemInClipRect(ctx, stride, &items[i], rc.x0, rc.y0, rc.x1, rc.y1);
		}
	}

	int putW = dX1 - dX0;
	int putH = dY1 - dY0;
	if (ctx->usingShm)
	{
		XShmPutImage(ctx->display, ctx->outputWin, ctx->gc, ctx->outImage, dX0, dY0, dX0, dY0, (unsigned int)putW, (unsigned int)putH, False);
	}
	else
	{
		XPutImage(ctx->display, ctx->outputWin, ctx->gc, ctx->outImage, dX0, dY0, dX0, dY0, (unsigned int)putW, (unsigned int)putH);
	}
}

void compSwRenderFrame(
	WmComp *comp,
	const WmCompDrawItem *items,
	int itemCount,
	void *wallpaperTex,
	int wallW,
	int wallH
)
{
	if (comp == NULL || comp->backendData == NULL)
	{
		return;
	}
	CompSwContext *ctx = (CompSwContext *)comp->backendData;
	if (ctx->outPixels == NULL || ctx->outImage == NULL)
	{
		return;
	}

	int stride = ctx->outImage->bytes_per_line / 4;
	const CompSwTex *wt = (const CompSwTex *)wallpaperTex;

	if (comp->dirtyRectCount > 0)
	{
		for (int i = 0; i < comp->dirtyRectCount; i++)
		{
			WmCompRect dr = comp->dirtyRects[i];
			renderDirtyRectSw(ctx, stride, dr.x0, dr.y0, dr.x1, dr.y1, items, itemCount, wt, wallW, wallH);
		}
	}
	else
	{
		int dX0 = comp->hasDirtyRect ? comp->dirtyX0 : 0;
		int dY0 = comp->hasDirtyRect ? comp->dirtyY0 : 0;
		int dX1 = comp->hasDirtyRect ? comp->dirtyX1 : ctx->width;
		int dY1 = comp->hasDirtyRect ? comp->dirtyY1 : ctx->height;
		renderDirtyRectSw(ctx, stride, dX0, dY0, dX1, dY1, items, itemCount, wt, wallW, wallH);
	}

	if (ctx->usingShm)
	{
		XSync(ctx->display, False);
	}
	else
	{
		XFlush(ctx->display);
	}
}
