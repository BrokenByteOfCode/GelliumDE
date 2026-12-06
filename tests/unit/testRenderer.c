#include "renderer/veilCanvas.h"
#include "renderer/veilImage.h"
#include "renderer/veilFont.h"
#include "renderer/veilRenderer.h"

#include <fontconfig/fontconfig.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int gFailures = 0;

static void check(bool cond, const char *name)
{
	if (!cond)
	{
		fprintf(stderr, "FAIL: %s\n", name);
		gFailures++;
	}
}

static bool fontconfigHasGlyph(uint32_t codepoint)
{
	FcPattern *pattern = FcNameParse((const FcChar8 *)"sans-serif");
	FcCharSet *charset = FcCharSetCreate();
	if (pattern == NULL || charset == NULL)
	{
		if (pattern != NULL)
		{
			FcPatternDestroy(pattern);
		}
		if (charset != NULL)
		{
			FcCharSetDestroy(charset);
		}
		return false;
	}

	bool hasGlyph = false;
	if (FcCharSetAddChar(charset, (FcChar32)codepoint) && FcPatternAddCharSet(pattern, FC_CHARSET, charset))
	{
		FcConfigSubstitute(NULL, pattern, FcMatchPattern);
		FcDefaultSubstitute(pattern);
		FcResult result = FcResultNoMatch;
		FcPattern *match = FcFontMatch(NULL, pattern, &result);
		FcCharSet *matchedCharset = NULL;
		if (match != NULL)
		{
			hasGlyph = FcPatternGetCharSet(match, FC_CHARSET, 0, &matchedCharset) == FcResultMatch &&
				FcCharSetHasChar(matchedCharset, (FcChar32)codepoint);
			FcPatternDestroy(match);
		}
	}

	FcCharSetDestroy(charset);
	FcPatternDestroy(pattern);
	return hasGlyph;
}

static void testSoftwareDeviceDetection(void)
{
	check(veilRendererIsSoftwareDeviceName("llvmpipe (LLVM 19.1.7, 256 bits)"), "detects llvmpipe");
	check(veilRendererIsSoftwareDeviceName("lavapipe"), "detects lavapipe");
	check(veilRendererIsSoftwareDeviceName("SwiftShader Device (Subzero)"), "detects swiftshader");
	check(veilRendererIsSoftwareDeviceName("softpipe"), "detects softpipe");
	check(veilRendererIsSoftwareDeviceName("Mesa CPU Rasterizer"), "detects cpu rasterizer");
	check(!veilRendererIsSoftwareDeviceName("AMD Radeon RX 560 Series (RADV POLARIS11)"), "allows discrete AMD GPU");
	check(!veilRendererIsSoftwareDeviceName("Intel(R) UHD Graphics 630 (CFL GT2)"), "allows integrated Intel GPU");
	check(!veilRendererIsSoftwareDeviceName("NVIDIA GeForce RTX 4070"), "allows discrete NVIDIA GPU");
}

static void testGpuPrioritySelection(void)
{
	VeilGpuCandidate mix[3] =
	{
		{ "llvmpipe (LLVM 19.1.7, 256 bits)", VEIL_GPU_CPU, true, true },
		{ "Intel(R) Iris(R) Xe Graphics", VEIL_GPU_INTEGRATED, true, true },
		{ "AMD Radeon RX 560 Series (RADV POLARIS11)", VEIL_GPU_DISCRETE, true, true }
	};
	check(veilRendererSelectGpuIndex(mix, 3) == 2, "prefers discrete over integrated and skips llvmpipe");

	VeilGpuCandidate igpuAndCpu[2] =
	{
		{ "llvmpipe (LLVM 19.1.7, 256 bits)", VEIL_GPU_CPU, true, true },
		{ "AMD Radeon Vega 8 (RADV RAVEN)", VEIL_GPU_INTEGRATED, true, true }
	};
	check(veilRendererSelectGpuIndex(igpuAndCpu, 2) == 1, "falls back to integrated when no discrete exists");

	VeilGpuCandidate cpuOnly[2] =
	{
		{ "llvmpipe (LLVM 19.1.7, 256 bits)", VEIL_GPU_CPU, true, true },
		{ "SwiftShader", VEIL_GPU_OTHER, true, true }
	};
	check(veilRendererSelectGpuIndex(cpuOnly, 2) == -1, "rejects llvmpipe and swiftshader completely");

	VeilGpuCandidate noPresent[2] =
	{
		{ "AMD Radeon RX 560 Series", VEIL_GPU_DISCRETE, true, false },
		{ "Intel UHD Graphics", VEIL_GPU_INTEGRATED, true, true }
	};
	check(veilRendererSelectGpuIndex(noPresent, 2) == 1, "requires present support");
}

static void testCanvasCommandsAndClip(void)
{
	VeilCanvas canvas;
	veilCanvasInit(&canvas, NULL);
	veilCanvasReset(&canvas, 400, 300);
	veilCanvasClear(&canvas, (VeilColor){ 0.1, 0.2, 0.3, 1.0 });

	veilCanvasPushClip(&canvas, 20.0, 30.0, 100.0, 80.0);
	veilCanvasPushClip(&canvas, 50.0, 40.0, 200.0, 100.0);
	veilCanvasFillRect(&canvas, 0.0, 0.0, 200.0, 200.0, 8.0, (VeilColor){ 1.0, 0.0, 0.0, 1.0 });
	veilCanvasPopClip(&canvas);
	veilCanvasPopClip(&canvas);

	check(canvas.cmdCount == 1, "records rect command");
	check(canvas.cmds[0].clip.x == 50.0f && canvas.cmds[0].clip.y == 40.0f, "intersects clip origin");
	check(canvas.cmds[0].clip.w == 70.0f && canvas.cmds[0].clip.h == 70.0f, "intersects clip size");

	veilCanvasDestroy(&canvas);
}

static void testImageScale(void)
{
	VeilImage *src = veilImageCreate(4, 4);
	check(src != NULL, "veilImageCreate");
	if (src == NULL)
	{
		return;
	}

	for (int i = 0; i < 16; i++)
	{
		src->pixels[i] = 0xFF112233u;
	}

	VeilImage *scaled = veilImageCreateScaled(src, 8, 8);
	check(scaled != NULL && scaled->width == 8 && scaled->height == 8, "veilImageCreateScaled size");
	if (scaled != NULL)
	{
		check(scaled->pixels[0] == 0xFF112233u && scaled->pixels[63] == 0xFF112233u, "veilImageCreateScaled solid color");
		veilImageDestroy(scaled);
	}

	veilImageDestroy(src);
}

static void testCjkGlyphFallback(void)
{
	if (!fontconfigHasGlyph(0x4E2D))
	{
		return;
	}

	VeilFont *font = veilFontCreate();
	check(font != NULL, "veilFontCreate for CJK fallback");
	if (font == NULL)
	{
		return;
	}

	const VeilGlyphInfo *glyph = veilFontGetGlyph(font, "sans-serif", 16.0, false, 0x4E2D);
	const VeilGlyphInfo *missing = veilFontGetGlyph(font, "sans-serif", 16.0, false, 0x10FFFF);
	check(glyph != NULL && missing != NULL, "loads Chinese and missing-codepoint glyphs");
	check(glyph != NULL && missing != NULL &&
		(glyph->width != missing->width || glyph->height != missing->height || glyph->advance != missing->advance),
		"Chinese glyph differs from FreeType missing-glyph box");
	veilFontDestroy(font);
}

static void testLiveRendererSmoke(void)
{
	const char *dpyEnv = getenv("DISPLAY");
	if (dpyEnv == NULL || dpyEnv[0] == '\0')
	{
		return;
	}

	Display *dpy = XOpenDisplay(NULL);
	if (dpy == NULL)
	{
		return;
	}

	int screen = DefaultScreen(dpy);
	VeilRenderer *sw = veilRendererCreate(dpy, screen, VEIL_RENDER_SOFTWARE);
	check(sw != NULL, "software renderer creates cleanly");
	if (sw != NULL)
	{
		check(veilRendererGetBackend(sw) == VEIL_BACKEND_SOFTWARE, "software mode selects software backend");
		veilRendererDestroy(sw);
	}

	VeilRenderer *autoR = veilRendererCreate(dpy, screen, VEIL_RENDER_AUTO);
	check(autoR != NULL, "auto renderer creates cleanly");
	if (autoR != NULL)
	{
		const char *dev = veilRendererGetDeviceName(autoR);
		check(!veilRendererIsSoftwareDeviceName(dev), "auto renderer never selects llvmpipe");
		printf("renderer smoke: backend=%s device=%s\n", veilRendererBackendLabel(veilRendererGetBackend(autoR)), dev);

		Window root = RootWindow(dpy, screen);
		XSetWindowAttributes attrs;
		memset(&attrs, 0, sizeof(attrs));
		attrs.override_redirect = True;
		attrs.border_pixel = 0;
		attrs.background_pixel = 0;
		Window win = XCreateWindow(
			dpy,
			root,
			-400,
			-400,
			240,
			120,
			0,
			DefaultDepth(dpy, screen),
			InputOutput,
			DefaultVisual(dpy, screen),
			CWOverrideRedirect | CWBorderPixel | CWBackPixel,
			&attrs
		);
		XSync(dpy, False);

		VeilRenderTarget *target = veilRenderTargetCreate(autoR, win, DefaultVisual(dpy, screen), DefaultDepth(dpy, screen), 240, 120);
		check(target != NULL, "render target creates cleanly");
		if (target != NULL)
		{
			VeilCanvas *c = veilRenderTargetBegin(target);
			check(c != NULL, "render target begin succeeds");
			if (c != NULL)
			{
				veilCanvasClear(c, (VeilColor){ 0.1, 0.14, 0.22, 1.0 });
				veilCanvasFillStrokeRect(c, 8.0, 8.0, 120.0, 40.0, 8.0, (VeilColor){ 0.2, 0.4, 0.8, 1.0 }, 1.5, (VeilColor){ 1.0, 1.0, 1.0, 0.5 });
				veilCanvasText(c, "sans-serif", 13.0, true, (VeilColor){ 1.0, 1.0, 1.0, 1.0 }, 16.0, 32.0, "Gellium");
				check(veilRenderTargetEnd(target, c), "render target frame 1 submits cleanly");
			}

			XResizeWindow(dpy, win, 320, 160);
			check(veilRenderTargetResize(target, 320, 160), "render target resize succeeds");
			c = veilRenderTargetBegin(target);
			if (c != NULL)
			{
				veilCanvasClear(c, (VeilColor){ 0.12, 0.16, 0.24, 1.0 });
				check(veilRenderTargetEnd(target, c), "render target frame 2 after resize submits cleanly");
			}
			veilRenderTargetDestroy(target);
		}
		XDestroyWindow(dpy, win);
		veilRendererDestroy(autoR);
	}

	XCloseDisplay(dpy);
}

int main(void)
{
	testSoftwareDeviceDetection();
	testGpuPrioritySelection();
	testCanvasCommandsAndClip();
	testImageScale();
	testCjkGlyphFallback();
	testLiveRendererSmoke();

	if (gFailures > 0)
	{
		fprintf(stderr, "renderer: %d failures\n", gFailures);
		return 1;
	}

	printf("renderer: all tests passed\n");
	return 0;
}
