#include "components/osd/veilOsdInternal.h"
#include "state/veilState.h"
#include "ui/veilUi.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static void applyRoundedCorners(VeilImage *img, double radius)
{
	if (img == NULL || img->pixels == NULL || img->width <= 0 || img->height <= 0)
	{
		return;
	}
	double halfW = (double)img->width * 0.5;
	double halfH = (double)img->height * 0.5;
	for (int y = 0; y < img->height; y++)
	{
		double py = ((double)y + 0.5) - halfH;
		uint32_t *row = img->pixels + (size_t)y * (size_t)img->width;
		for (int x = 0; x < img->width; x++)
		{
			double px = ((double)x + 0.5) - halfW;
			double qx = fabs(px) - halfW + radius;
			double qy = fabs(py) - halfH + radius;
			double ox = qx > 0.0 ? qx : 0.0;
			double oy = qy > 0.0 ? qy : 0.0;
			double inside = qx > qy ? qx : qy;
			if (inside > 0.0)
			{
				inside = 0.0;
			}
			double d = inside + sqrt(ox * ox + oy * oy) - radius;
			if (d > 0.5)
			{
				row[x] = 0;
			}
			else if (d > -0.5)
			{
				double cov = 0.5 - d;
				uint32_t p = row[x];
				uint32_t a = (uint32_t)((double)((p >> 24) & 0xFFu) * cov + 0.5);
				uint32_t r = (uint32_t)((double)((p >> 16) & 0xFFu) * cov + 0.5);
				uint32_t g = (uint32_t)((double)((p >> 8) & 0xFFu) * cov + 0.5);
				uint32_t b = (uint32_t)((double)(p & 0xFFu) * cov + 0.5);
				row[x] = (a << 24) | (r << 16) | (g << 8) | b;
			}
		}
	}
}

void veilOsdRefreshArtImage(void)
{
	if (!gOsd.mediaInfo.active)
	{
		if (gOsd.artImage != NULL)
		{
			veilImageDestroy(gOsd.artImage);
			gOsd.artImage = NULL;
		}
		gOsd.artLoadedPath[0] = '\0';
		gOsd.artOwnerTitle[0] = '\0';
		return;
	}

	if (gOsd.mediaInfo.artPath[0] == '\0')
	{
		if (gOsd.artImage != NULL && gOsd.artOwnerTitle[0] != '\0' && strcmp(gOsd.artOwnerTitle, gOsd.mediaInfo.title) == 0)
		{
			return;
		}
		if (gOsd.artImage != NULL)
		{
			veilImageDestroy(gOsd.artImage);
			gOsd.artImage = NULL;
		}
		gOsd.artLoadedPath[0] = '\0';
		gOsd.artOwnerTitle[0] = '\0';
		return;
	}

	if (gOsd.artImage != NULL && strcmp(gOsd.artLoadedPath, gOsd.mediaInfo.artPath) == 0)
	{
		snprintf(gOsd.artOwnerTitle, sizeof(gOsd.artOwnerTitle), "%s", gOsd.mediaInfo.title);
		return;
	}

	VeilImage *raw = veilImageLoadFile(gOsd.mediaInfo.artPath);
	if (raw != NULL)
	{
		VeilImage *scaled = veilImageCreateScaled(raw, 46, 46);
		veilImageDestroy(raw);
		if (scaled != NULL)
		{
			applyRoundedCorners(scaled, 10.0);
			if (gOsd.artImage != NULL)
			{
				veilImageDestroy(gOsd.artImage);
			}
			gOsd.artImage = scaled;
			snprintf(gOsd.artLoadedPath, sizeof(gOsd.artLoadedPath), "%s", gOsd.mediaInfo.artPath);
			snprintf(gOsd.artOwnerTitle, sizeof(gOsd.artOwnerTitle), "%s", gOsd.mediaInfo.title);
		}
	}
}

void veilOsdComputeVolumeRowGeom(double *muteX, double *muteY, double *muteS, double *slX, double *slY, double *slW, double *slH)
{
	double rowY = gOsd.mediaInfo.active ? 86.0 : 14.0;
	*muteX = 14.0;
	*muteY = rowY;
	*muteS = 36.0;
	*slX = 58.0;
	*slY = rowY + 6.0;
	*slW = (double)gOsd.width - 118.0;
	*slH = 24.0;
}

void veilOsdComputeMediaBtnRect(int idx, double *bx, double *by, double *bs)
{
	double size = 28.0;
	double gap = 4.0;
	double totalW = size * 3.0 + gap * 2.0;
	double startX = (double)gOsd.width - 14.0 - totalW;
	*bx = startX + (double)idx * (size + gap);
	*by = 24.0;
	*bs = size;
}

OsdHitZone veilOsdHitTest(double mx, double my)
{
	double muteX = 0.0;
	double muteY = 0.0;
	double muteS = 0.0;
	double slX = 0.0;
	double slY = 0.0;
	double slW = 0.0;
	double slH = 0.0;
	veilOsdComputeVolumeRowGeom(&muteX, &muteY, &muteS, &slX, &slY, &slW, &slH);

	if (mx >= muteX && mx <= muteX + muteS && my >= muteY && my <= muteY + muteS)
	{
		return OSD_HIT_MUTE;
	}
	if (mx >= slX - 8.0 && mx <= slX + slW + 8.0 && my >= slY - 8.0 && my <= slY + slH + 8.0)
	{
		return OSD_HIT_SLIDER;
	}

	if (gOsd.mediaInfo.active && gOsd.mediaInfo.isMpris)
	{
		for (int i = 0; i < 3; i++)
		{
			double bx = 0.0;
			double by = 0.0;
			double bs = 0.0;
			veilOsdComputeMediaBtnRect(i, &bx, &by, &bs);
			if (mx >= bx && mx <= bx + bs && my >= by && my <= by + bs)
			{
				return (OsdHitZone)(OSD_HIT_PREV + i);
			}
		}
	}

	return OSD_HIT_NONE;
}

void veilOsdRender(VeilState *state)
{
	if (!gOsd.mapped || gOsd.target == NULL)
	{
		return;
	}

	VeilCanvas *c = veilRenderTargetBegin(gOsd.target);
	if (c == NULL)
	{
		return;
	}

	const VeilTokens *t = &state->tokens;
	double radius = 20.0;
	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });
	veilDrawGlassPanel(c, t, 0.0, 0.0, (double)gOsd.width, (double)gOsd.height, radius, veilColorAlpha(t->dockSurface, 0.88));

	if (gOsd.mediaInfo.active)
	{
		double artX = 14.0;
		double artY = 14.0;
		double artSize = 46.0;

		if (gOsd.artImage != NULL)
		{
			veilCanvasFillRect(c, artX, artY, artSize, artSize, 10.0, t->cardSurface);
			veilDrawImageScaled(c, gOsd.artImage, artX, artY, artSize);
			veilCanvasStrokeRect(c, artX, artY, artSize, artSize, 10.0, 1.0, t->border);
		}
		else
		{
			veilCanvasFillRect(c, artX, artY, artSize, artSize, 11.0, veilColorAlpha(t->accent, 0.22));
			veilCanvasStrokeRect(c, artX, artY, artSize, artSize, 11.0, 1.0, veilColorAlpha(t->accent, 0.45));

			double bars[4] = { 0.45, 0.85, 0.60, 0.72 };
			for (int b = 0; b < 4; b++)
			{
				double amp = bars[b];
				if (gOsd.mediaInfo.isPlaying && !state->config.reducedMotion)
				{
					amp = 0.30 + 0.55 * (0.5 + 0.5 * sin(gOsd.wavePhase + (double)b * 1.35));
				}
				else if (!gOsd.mediaInfo.isPlaying)
				{
					amp = 0.28 + (double)(b % 2) * 0.14;
				}
				double bh = 22.0 * amp;
				double bx = artX + 12.0 + (double)b * 6.5;
				double by = artY + (artSize - bh) * 0.5;
				veilCanvasFillRect(c, bx, by, 3.6, bh, 1.8, t->accent);
			}
		}

		double controlsW = gOsd.mediaInfo.isMpris ? 104.0 : 8.0;
		double textX = artX + artSize + 12.0;
		double textMaxW = (double)gOsd.width - textX - controlsW - 10.0;
		if (textMaxW < 60.0)
		{
			textMaxW = 60.0;
		}

		veilDrawTextEllipsizedPlain(c, t->fontFamily, 13.5, true, t->textPrimary, textX, 34.0, textMaxW, gOsd.mediaInfo.title);

		char sub[512];
		if (gOsd.mediaInfo.artist[0] != '\0' && gOsd.mediaInfo.appName[0] != '\0' && strcmp(gOsd.mediaInfo.artist, gOsd.mediaInfo.appName) != 0)
		{
			snprintf(sub, sizeof(sub), "%s · %s", gOsd.mediaInfo.artist, gOsd.mediaInfo.appName);
		}
		else if (gOsd.mediaInfo.artist[0] != '\0')
		{
			snprintf(sub, sizeof(sub), "%s", gOsd.mediaInfo.artist);
		}
		else if (gOsd.mediaInfo.appName[0] != '\0')
		{
			snprintf(sub, sizeof(sub), "%s · %s", gOsd.mediaInfo.appName, corbanI18nGetCurrent(gOsd.mediaInfo.isPlaying ? "Playing" : "Paused"));
		}
		else
		{
			snprintf(sub, sizeof(sub), "%s", corbanI18nGetCurrent(gOsd.mediaInfo.isPlaying ? "Playing" : "Paused"));
		}
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, false, t->textSecondary, textX, 53.0, textMaxW, sub);

		if (gOsd.mediaInfo.isMpris)
		{
			static const VeilIconKind mediaIcons[3] = { VEIL_ICON_MEDIA_PREV, VEIL_ICON_MEDIA_PLAY, VEIL_ICON_MEDIA_NEXT };
			for (int i = 0; i < 3; i++)
			{
				double bx = 0.0;
				double by = 0.0;
				double bs = 0.0;
				veilOsdComputeMediaBtnRect(i, &bx, &by, &bs);
				bool hov = (gOsd.hovered == (OsdHitZone)(OSD_HIT_PREV + i));
				VeilIconKind icon = (i == 1 && gOsd.mediaInfo.isPlaying) ? VEIL_ICON_MEDIA_PAUSE : mediaIcons[i];
				veilUiDrawIconButton(c, t, (VeilRect){ bx, by, bs, bs }, icon, 11.0, hov, i == 1, true);
			}
		}

		veilCanvasLine(c, 14.0, 74.0, (double)gOsd.width - 14.0, 74.0, 1.0, veilColorAlpha(t->border, 0.7));
	}

	double muteX = 0.0;
	double muteY = 0.0;
	double muteS = 0.0;
	double slX = 0.0;
	double slY = 0.0;
	double slW = 0.0;
	double slH = 0.0;
	veilOsdComputeVolumeRowGeom(&muteX, &muteY, &muteS, &slX, &slY, &slW, &slH);

	if (gOsd.hovered == OSD_HIT_MUTE)
	{
		veilCanvasFillRect(c, muteX, muteY, muteS, muteS, 10.0, veilColorAlpha(t->cardSurface, 0.9));
	}
	veilDrawVolumeIcon(
		c,
		muteX + muteS * 0.5,
		muteY + muteS * 0.5,
		18.0,
		state->metrics.volumePercent,
		state->metrics.volumeMuted,
		t->textPrimary,
		t->textSecondary,
		t->accent
	);

	double fillFrac = gOsd.volumeSpring.value;
	if (fillFrac < 0.0)
	{
		fillFrac = 0.0;
	}
	if (fillFrac > 1.0)
	{
		fillFrac = 1.0;
	}
	veilDrawSlider(c, t, slX, slY, slW, slH, fillFrac);

	char pctBuf[16];
	if (state->metrics.volumeMuted)
	{
		snprintf(pctBuf, sizeof(pctBuf), "Mute");
	}
	else
	{
		snprintf(pctBuf, sizeof(pctBuf), "%d%%", state->metrics.volumePercent);
	}
	double pctW = veilDrawMeasureText(c, t->fontFamily, 12.5, true, pctBuf);
	veilDrawText(
		c,
		t->fontFamily,
		12.5,
		true,
		state->metrics.volumeMuted ? t->textSecondary : t->textPrimary,
		(double)gOsd.width - 16.0 - pctW,
		muteY + 23.0,
		pctBuf
	);

	veilRenderTargetEnd(gOsd.target, c);
}
