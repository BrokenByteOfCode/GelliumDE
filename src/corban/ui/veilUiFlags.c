#include "ui/veilUiFlags.h"
#include "ui/veilUiFlagAtlas.h"
#include "ui/veilUiPrimitives.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static VeilImage *gFlagAtlas = NULL;
static bool gAtlasLoaded = false;

static void ensureFlagAtlas(void)
{
	if (gAtlasLoaded)
	{
		return;
	}
	gAtlasLoaded = true;

	char path[1024];
	const char *xdg = getenv("XDG_DATA_HOME");
	const char *home = getenv("HOME");
	if (xdg != NULL && xdg[0] != '\0')
	{
		snprintf(path, sizeof(path), "%s/gellium/icons/flags.png", xdg);
		gFlagAtlas = veilImageLoadPng(path);
	}
	else if (home != NULL && home[0] != '\0')
	{
		snprintf(path, sizeof(path), "%s/.local/share/gellium/icons/flags.png", home);
		gFlagAtlas = veilImageLoadPng(path);
	}

#ifdef GELLIUM_ICONS_DIR
	if (gFlagAtlas == NULL)
	{
		snprintf(path, sizeof(path), "%s/flags.png", GELLIUM_ICONS_DIR);
		gFlagAtlas = veilImageLoadPng(path);
	}
#endif
#ifdef GELLIUM_SOURCE_ICONS_DIR
	if (gFlagAtlas == NULL)
	{
		snprintf(path, sizeof(path), "%s/flags.png", GELLIUM_SOURCE_ICONS_DIR);
		gFlagAtlas = veilImageLoadPng(path);
	}
#endif
}

static void resolveFlagCode(const char *code, char out[8])
{
	memset(out, 0, 8);
	if (code == NULL)
	{
		return;
	}
	for (int i = 0; i < 7 && code[i] != '\0'; i++)
	{
		out[i] = (char)toupper((unsigned char)code[i]);
	}
	if (strcmp(out, "EN") == 0)
	{
		snprintf(out, 8, "US");
	}
	else if (strcmp(out, "UK") == 0)
	{
		snprintf(out, 8, "UA");
	}
}

static int findFlagIndex(const char *normCode)
{
	int lo = 0;
	int hi = VEIL_FLAG_ATLAS_COUNT - 1;
	while (lo <= hi)
	{
		int mid = lo + (hi - lo) / 2;
		int cmp = strcmp(normCode, kFlagAtlasCodes[mid]);
		if (cmp == 0)
		{
			return mid;
		}
		if (cmp < 0)
		{
			hi = mid - 1;
		}
		else
		{
			lo = mid + 1;
		}
	}
	return -1;
}

bool veilUiDrawFlag(VeilCanvas *c, const VeilTokens *t, const char *code, double x, double y, double w, double h, double radius)
{
	if (c == NULL || t == NULL || w <= 1.0 || h <= 1.0)
	{
		return false;
	}

	ensureFlagAtlas();

	char norm[8];
	resolveFlagCode(code, norm);
	int idx = (gFlagAtlas != NULL) ? findFlagIndex(norm) : -1;

	if (idx >= 0)
	{
		int row = idx / VEIL_FLAG_ATLAS_COLS;
		int col = idx % VEIL_FLAG_ATLAS_COLS;
		double u0 = (double)col / (double)VEIL_FLAG_ATLAS_COLS;
		double v0 = (double)row / (double)VEIL_FLAG_ATLAS_ROWS;
		double u1 = (double)(col + 1) / (double)VEIL_FLAG_ATLAS_COLS;
		double v1 = (double)(row + 1) / (double)VEIL_FLAG_ATLAS_ROWS;
		veilCanvasImageSub(c, gFlagAtlas, u0, v0, u1, v1, x, y, w, h, radius, 1.0);
		veilCanvasStrokeRect(c, x, y, w, h, radius, 1.0, t->border);
		return true;
	}

	veilCanvasFillRect(c, x, y, w, h, radius, t->controlSurface);
	double tw = veilDrawMeasureTextPlain(c, t->monoFamily, 9.5, true, norm);
	veilDrawTextPlain(c, t->monoFamily, 9.5, true, t->textSecondary, x + (w - tw) * 0.5, y + h * 0.5 + 3.5, norm);
	veilCanvasStrokeRect(c, x, y, w, h, radius, 1.0, t->border);
	return false;
}
