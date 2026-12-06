#include "ui/corbanColor.h"

#include <stdint.h>
#include <stdio.h>

static int gFailures = 0;

static void check(bool cond, const char *msg)
{
	if (!cond)
	{
		fprintf(stderr, "FAIL: %s\n", msg);
		gFailures++;
	}
}

static uint32_t argb(uint8_t a, uint8_t r, uint8_t g, uint8_t b)
{
	uint32_t pr = ((uint32_t)r * (uint32_t)a + 127u) / 255u;
	uint32_t pg = ((uint32_t)g * (uint32_t)a + 127u) / 255u;
	uint32_t pb = ((uint32_t)b * (uint32_t)a + 127u) / 255u;
	return ((uint32_t)a << 24) | (pr << 16) | (pg << 8) | pb;
}

static void testCornerBackgroundRemoval(void)
{
	uint32_t src[16];
	uint32_t dst[16];
	uint32_t bg = argb(255, 24, 32, 48);
	uint32_t fg = argb(255, 255, 255, 255);
	for (int i = 0; i < 16; i++)
	{
		src[i] = bg;
	}
	src[5] = fg;
	src[6] = fg;
	src[9] = fg;
	src[10] = fg;

	VeilColor white = { 1.0, 1.0, 1.0, 1.0 };
	corbanCol2Mono(src, dst, 4, 4, false, white);

	check((dst[0] >> 24) == 0, "corner background pixel becomes transparent");
	check((dst[5] >> 24) == 255, "foreground pixel stays 100% opaque white");
}

static void testTelegramPlaneWithUnreadDot(void)
{
	uint32_t src[36];
	uint32_t dst[36];
	for (int i = 0; i < 36; i++)
	{
		src[i] = 0u;
	}

	uint32_t whitePlane = argb(255, 255, 255, 255);
	uint32_t greyDot = argb(255, 135, 140, 150);
	for (int y = 1; y <= 4; y++)
	{
		for (int x = 1; x <= 4; x++)
		{
			src[y * 6 + x] = whitePlane;
		}
	}
	src[4 * 6 + 1] = greyDot;
	src[4 * 6 + 2] = greyDot;

	VeilColor white = { 1.0, 1.0, 1.0, 1.0 };
	corbanCol2Mono(src, dst, 6, 6, true, white);

	uint32_t aPlane = dst[2 * 6 + 2] >> 24;
	uint32_t aDot = dst[4 * 6 + 1] >> 24;
	check(aPlane == 255, "Telegram white paper plane stays 100% pure white");
	check(aDot >= 100 && aDot <= 140, "Telegram unread dot stays clearly visible as mid-tone");
}

static void testFlameshotBadgeAndMultiToneFlame(void)
{
	uint32_t src[36];
	uint32_t dst[36];
	uint32_t purpleCircle = argb(255, 130, 0, 180);
	uint32_t magentaFlame = argb(255, 230, 20, 110);
	uint32_t orangeFlame = argb(255, 255, 130, 20);
	uint32_t yellowTip = argb(255, 255, 230, 50);

	for (int i = 0; i < 36; i++)
	{
		src[i] = purpleCircle;
	}
	src[0] = 0u;
	src[5] = 0u;
	src[30] = 0u;
	src[35] = 0u;

	src[2 * 6 + 1] = magentaFlame;
	src[2 * 6 + 2] = orangeFlame;
	src[2 * 6 + 3] = orangeFlame;
	src[3 * 6 + 2] = yellowTip;
	src[3 * 6 + 3] = yellowTip;

	VeilColor white = { 1.0, 1.0, 1.0, 1.0 };
	corbanCol2Mono(src, dst, 6, 6, true, white);

	uint32_t aCircle = dst[1] >> 24;
	uint32_t aMagenta = dst[2 * 6 + 1] >> 24;
	uint32_t aOrange = dst[2 * 6 + 2] >> 24;
	uint32_t aYellow = dst[3 * 6 + 2] >> 24;
	check(aCircle == 0, "Flameshot colored purple circle background is removed");
	check(aMagenta >= 200, "Flameshot magenta/red flame tongue stays bright crisp white");
	check(aOrange >= 240, "Flameshot orange flame body stays bright crisp white");
	check(aYellow == 255, "Flameshot yellow flame tip is 100% white");
}

static void testSteamDarkPistonOnLightCircle(void)
{
	uint32_t src[36];
	uint32_t dst[36];
	uint32_t lightCircle = argb(255, 200, 210, 225);
	uint32_t darkPiston = argb(255, 22, 28, 38);

	for (int i = 0; i < 36; i++)
	{
		src[i] = lightCircle;
	}
	src[0] = 0u;
	src[5] = 0u;
	src[30] = 0u;
	src[35] = 0u;

	src[2 * 6 + 2] = darkPiston;
	src[2 * 6 + 3] = darkPiston;
	src[3 * 6 + 2] = darkPiston;

	VeilColor white = { 1.0, 1.0, 1.0, 1.0 };
	corbanCol2Mono(src, dst, 6, 6, true, white);

	uint32_t aCircle = dst[1] >> 24;
	uint32_t aPiston = dst[2 * 6 + 2] >> 24;
	check(aCircle >= 40 && aCircle <= 60, "Steam light outer circle becomes subtle halo");
	check(aPiston == 255, "Steam dark inner piston becomes 100% crisp white");
}

static void testSteamLightPistonOnDarkCircle(void)
{
	uint32_t src[36];
	uint32_t dst[36];
	uint32_t darkNavy = argb(255, 24, 42, 72);
	uint32_t whitePiston = argb(255, 240, 245, 255);

	for (int i = 0; i < 36; i++)
	{
		src[i] = darkNavy;
	}
	src[0] = 0u;
	src[5] = 0u;
	src[30] = 0u;
	src[35] = 0u;

	src[2 * 6 + 2] = whitePiston;
	src[2 * 6 + 3] = whitePiston;
	src[3 * 6 + 2] = whitePiston;

	VeilColor white = { 1.0, 1.0, 1.0, 1.0 };
	corbanCol2Mono(src, dst, 6, 6, true, white);

	uint32_t aCircle = dst[1] >> 24;
	uint32_t aPiston = dst[2 * 6 + 2] >> 24;
	check(aCircle == 0, "Steam dark navy circle background is removed");
	check(aPiston == 255, "Steam light inner piston stays 100% crisp white");
}

static void testFlatMonochromeWithAntiAliasing(void)
{
	uint32_t src[16];
	uint32_t dst[16];
	for (int i = 0; i < 16; i++)
	{
		src[i] = 0u;
	}
	src[1] = argb(64, 245, 245, 245);
	src[5] = argb(255, 255, 255, 255);
	src[6] = argb(255, 255, 255, 255);
	src[9] = argb(255, 255, 255, 255);

	VeilColor white = { 1.0, 1.0, 1.0, 1.0 };
	corbanCol2Mono(src, dst, 4, 4, true, white);

	check((dst[1] >> 24) == 64, "anti-aliased edge alpha preserved");
	check((dst[5] >> 24) == 255, "flat monochrome core stays 100% white");
}

static void testSmallGlyphUpscaleAndCenter(void)
{
	uint32_t src[20 * 20];
	uint32_t dst[20 * 20];
	uint32_t purpleCircle = argb(255, 130, 0, 180);
	uint32_t yellowFlame = argb(255, 255, 225, 45);

	for (int y = 0; y < 20; y++)
	{
		for (int x = 0; x < 20; x++)
		{
			int dx = x - 10;
			int dy = y - 10;
			src[y * 20 + x] = (dx * dx + dy * dy <= 81) ? purpleCircle : 0u;
		}
	}

	for (int y = 7; y <= 12; y++)
	{
		for (int x = 7; x <= 12; x++)
		{
			src[y * 20 + x] = yellowFlame;
		}
	}

	VeilColor white = { 1.0, 1.0, 1.0, 1.0 };
	corbanCol2Mono(src, dst, 20, 20, true, white);

	int minX = 20;
	int maxX = -1;
	for (int y = 0; y < 20; y++)
	{
		for (int x = 0; x < 20; x++)
		{
			if ((dst[y * 20 + x] >> 24) > 24u)
			{
				if (x < minX)
				{
					minX = x;
				}
				if (x > maxX)
				{
					maxX = x;
				}
			}
		}
	}

	int span = maxX - minX + 1;
	check(span >= 16, "small 6x6 inner glyph upscaled to fill 20x20 tray box");
	check((dst[0] >> 24) == 0, "outer margin stays transparent after upscale");
}

int main(void)
{
	testCornerBackgroundRemoval();
	testTelegramPlaneWithUnreadDot();
	testFlameshotBadgeAndMultiToneFlame();
	testSteamDarkPistonOnLightCircle();
	testSteamLightPistonOnDarkCircle();
	testFlatMonochromeWithAntiAliasing();
	testSmallGlyphUpscaleAndCenter();

	if (gFailures > 0)
	{
		fprintf(stderr, "tray_monochrome: %d failures\n", gFailures);
		return 1;
	}

	printf("tray_monochrome: all tests passed\n");
	return 0;
}
