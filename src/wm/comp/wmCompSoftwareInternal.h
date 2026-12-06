#ifndef WM_COMP_SOFTWARE_INTERNAL_H
#define WM_COMP_SOFTWARE_INTERNAL_H

#include "wm/comp/wmCompInternal.h"

#include <X11/extensions/XShm.h>
#include <math.h>
#include <stdint.h>

#define SW_SHADOW_PAD 10

typedef struct
{
	int width;
	int height;
	int depth;
	bool isFullyOpaque;
	uint32_t *pixels;
} CompSwTex;

typedef struct
{
	Display *display;
	int screen;
	Window outputWin;
	int width;
	int height;
	GC gc;
	bool hasShm;
	bool usingShm;
	XShmSegmentInfo shmInfo;
	XImage *outImage;
	uint32_t *outPixels;

	bool readShmReady;
	int readShmW;
	int readShmH;
	int readShmDepth;
	XShmSegmentInfo readShmInfo;
	XImage *readShmImage;
} CompSwContext;

static inline uint32_t compSwBlendPremulFast(uint32_t dst, uint32_t src, uint32_t alpha255)
{
	if (alpha255 == 0u)
	{
		return dst;
	}
	if (alpha255 >= 255u)
	{
		return src | 0xFF000000u;
	}
	uint32_t inv = 256u - alpha255;
	uint32_t drb = (((dst & 0x00FF00FFu) * inv) >> 8) & 0x00FF00FFu;
	uint32_t dg = (((dst & 0x0000FF00u) * inv) >> 8) & 0x0000FF00u;
	uint32_t srb = src & 0x00FF00FFu;
	uint32_t sg = src & 0x0000FF00u;
	uint32_t rb = drb + srb;
	uint32_t g = dg + sg;
	if (rb & 0x01000000u)
	{
		rb = (rb & 0x0000FFFFu) | 0x00FF0000u;
	}
	if (rb & 0x00000100u)
	{
		rb = (rb & 0x00FF0000u) | 0x000000FFu;
	}
	if (g & 0x00010000u)
	{
		g = 0x0000FF00u;
	}
	return 0xFF000000u | (rb & 0x00FF00FFu) | (g & 0x0000FF00u);
}

static inline uint32_t compSwBlendStraightFast(uint32_t dst, uint32_t src, uint32_t alpha255)
{
	if (alpha255 == 0u)
	{
		return dst;
	}
	if (alpha255 >= 255u)
	{
		return src | 0xFF000000u;
	}
	uint32_t a = alpha255 + 1u;
	uint32_t inv = 256u - a;
	uint32_t rb = ((((src & 0x00FF00FFu) * a) + ((dst & 0x00FF00FFu) * inv)) >> 8) & 0x00FF00FFu;
	uint32_t g = ((((src & 0x0000FF00u) * a) + ((dst & 0x0000FF00u) * inv)) >> 8) & 0x0000FF00u;
	return 0xFF000000u | rb | g;
}

static inline uint32_t compSwDarkenFast(uint32_t dst, uint32_t inv256)
{
	uint32_t rb = (((dst & 0x00FF00FFu) * inv256) >> 8) & 0x00FF00FFu;
	uint32_t g = (((dst & 0x0000FF00u) * inv256) >> 8) & 0x0000FF00u;
	return 0xFF000000u | rb | g;
}

static inline float compSwSdRoundedBox(float px, float py, float halfW, float halfH, float r)
{
	float qx = fabsf(px) - halfW + r;
	float qy = fabsf(py) - halfH + r;
	float ox = qx > 0.0f ? qx : 0.0f;
	float oy = qy > 0.0f ? qy : 0.0f;
	float inside = qx > qy ? qx : qy;
	if (inside > 0.0f)
	{
		inside = 0.0f;
	}
	return inside + sqrtf(ox * ox + oy * oy) - r;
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
);

void compSwBlurRegion(CompSwContext *ctx, int stride, const WmCompDrawItem *it, int x0, int y0, int x1, int y1);
void compSwDrawItemInClipRect(CompSwContext *ctx, int stride, const WmCompDrawItem *it, int dX0, int dY0, int dX1, int dY1);

void compSwRenderFrame(
	WmComp *comp,
	const WmCompDrawItem *items,
	int itemCount,
	void *wallpaperTex,
	int wallW,
	int wallH
);

#endif
