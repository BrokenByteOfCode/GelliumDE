#include "wm/comp/wmCompInternal.h"

#include <X11/Xutil.h>
#include <math.h>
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

static void testAnimations(void)
{
	WmCompAnim anim;
	wmCompAnimStart(&anim, WM_COMP_ANIM_OPEN, 10.0, false);
	check(wmCompAnimIsActive(&anim, 10.0), "open anim active at start");
	check(wmCompAnimIsActive(&anim, 10.1), "open anim active mid-way");
	check(!wmCompAnimIsActive(&anim, 10.3), "open anim inactive after duration");

	float scale = 0.0f;
	float offY = 0.0f;
	float op = 0.0f;
	wmCompAnimSample(&anim, 10.0, &scale, &offY, &op);
	check(fabsf(scale - 0.93f) < 0.01f && fabsf(offY - 14.0f) < 0.1f && fabsf(op) < 0.01f, "open anim start values");

	wmCompAnimSample(&anim, 10.11, &scale, &offY, &op);
	check(scale > 0.93f && scale < 1.0f && offY < 14.0f && offY > 0.0f && op > 0.0f && op < 1.0f, "open anim mid values");

	wmCompAnimSample(&anim, 10.5, &scale, &offY, &op);
	check(fabsf(scale - 1.0f) < 0.001f && fabsf(offY) < 0.001f && fabsf(op - 1.0f) < 0.001f, "open anim end values");

	wmCompAnimStart(&anim, WM_COMP_ANIM_HIDE, 20.0, false);
	wmCompAnimSample(&anim, 20.5, &scale, &offY, &op);
	check(fabsf(scale - 0.72f) < 0.01f && fabsf(offY - 110.0f) < 0.5f && fabsf(op) < 0.01f, "hide anim end values");

	wmCompAnimStart(&anim, WM_COMP_ANIM_OPEN, 30.0, true);
	check(!wmCompAnimIsActive(&anim, 30.0), "reduced motion disables open anim");

	WmComp comp;
	memset(&comp, 0, sizeof(comp));
	comp.ghosts[0].active = true;
	comp.ghosts[0].anchorWin = 101;
	comp.ghosts[1].active = true;
	comp.ghosts[1].anchorWin = 202;
	wmCompGhostCancelForWindow(&comp, 101);
	check(!comp.ghosts[0].active && comp.ghosts[1].active, "cancel ghost for remapped window only");
}

static void runBackendResizeCycle(Display *dpy, int screen, Window root, Window win, const WmCompBackend *backend)
{
	WmComp comp;
	memset(&comp, 0, sizeof(comp));
	comp.display = dpy;
	comp.screen = screen;
	comp.root = root;
	comp.rootW = 160;
	comp.rootH = 120;
	comp.outputWin = win;

	if (!backend->init(&comp, dpy, screen, win, 160, 120))
	{
		return;
	}

	printf("compositor smoke: backend=%s\n", backend->name);
	Pixmap pix = XCreatePixmap(dpy, root, 64, 64, (unsigned int)DefaultDepth(dpy, screen));
	GC gc = XCreateGC(dpy, pix, 0, NULL);
	XSetForeground(dpy, gc, 0x336699);
	XFillRectangle(dpy, pix, gc, 0, 0, 64, 64);
	XFreeGC(dpy, gc);
	XSync(dpy, False);

	void *tex = backend->createTex(&comp, pix, 64, 64, DefaultDepth(dpy, screen));
	check(tex != NULL, "createTex from X11 pixmap");

	if (tex != NULL)
	{
		backend->updateTex(&comp, tex, pix, 64, 64, DefaultDepth(dpy, screen));

		WmCompDrawItem item;
		memset(&item, 0, sizeof(item));
		item.texHandle = tex;
		item.x = 24.0f;
		item.y = 20.0f;
		item.w = 64.0f;
		item.h = 64.0f;
		item.opacity = 0.85f;
		item.cornerRadius = 12.0f;
		item.hasAlpha = false;
		item.hasShadow = true;
		item.blurBackground = true;
		item.blurX = 28.0f;
		item.blurY = 24.0f;
		item.blurW = 56.0f;
		item.blurH = 56.0f;
		item.blurRadius = 10.0f;
		item.shadowRadius = 22.0f;
		item.shadowOpacity = 0.38f;
		item.shadowOffsetX = 0.0f;
		item.shadowOffsetY = 8.0f;
		item.shadowClipX = 0.0f;
		item.shadowClipY = 0.0f;
		item.shadowClipW = 160.0f;
		item.shadowClipH = 120.0f;
		item.borderWidth = 2.0f;
		item.borderR = 0.2f;
		item.borderG = 0.6f;
		item.borderB = 1.0f;
		item.borderA = 0.9f;

		WmCompDrawItem overlay;
		memset(&overlay, 0, sizeof(overlay));
		overlay.isOverlay = true;
		overlay.x = 12.0f;
		overlay.y = 12.0f;
		overlay.w = 88.0f;
		overlay.h = 72.0f;
		overlay.opacity = 0.85f;
		overlay.cornerRadius = 12.0f;
		overlay.hasAlpha = true;
		overlay.fillR = 0.15f;
		overlay.fillG = 0.45f;
		overlay.fillB = 0.90f;
		overlay.fillA = 0.24f;
		overlay.borderWidth = 2.0f;
		overlay.borderR = 0.40f;
		overlay.borderG = 0.72f;
		overlay.borderB = 1.0f;
		overlay.borderA = 0.92f;

		WmCompDrawItem pair[2] = { item, overlay };
		backend->renderFrame(&comp, pair, 2, tex, 64, 64);
		XMoveResizeWindow(dpy, win, -320, -240, 240, 180);
		XSync(dpy, False);
		comp.rootW = 240;
		comp.rootH = 180;
		backend->resize(&comp, 240, 180);
		backend->renderFrame(&comp, pair, 2, tex, 64, 64);
		XMoveResizeWindow(dpy, win, -320, -240, 180, 220);
		XSync(dpy, False);
		comp.rootW = 180;
		comp.rootH = 220;
		backend->resize(&comp, 180, 220);
		backend->renderFrame(&comp, pair, 2, tex, 64, 64);
		backend->destroyTex(&comp, tex);
	}

	XFreePixmap(dpy, pix);
	backend->shutdown(&comp);
}

static void testLiveVulkanCompositorSmoke(void)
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
	Window root = RootWindow(dpy, screen);
	XSetWindowAttributes attrs;
	memset(&attrs, 0, sizeof(attrs));
	attrs.override_redirect = True;
	attrs.background_pixmap = None;

	Window win = XCreateWindow(
		dpy,
		root,
		-320,
		-240,
		160,
		120,
		0,
		DefaultDepth(dpy, screen),
		InputOutput,
		DefaultVisual(dpy, screen),
		CWOverrideRedirect | CWBackPixmap,
		&attrs
	);
	XSync(dpy, False);

	runBackendResizeCycle(dpy, screen, root, win, &kWmCompVulkanBackend);
	runBackendResizeCycle(dpy, screen, root, win, &kWmCompGlxBackend);
	runBackendResizeCycle(dpy, screen, root, win, &kWmCompSoftwareBackend);

	XDestroyWindow(dpy, win);
	XCloseDisplay(dpy);
}

int main(void)
{
	testAnimations();
	testLiveVulkanCompositorSmoke();

	if (gFailures > 0)
	{
		fprintf(stderr, "compositor: %d tests failed\n", gFailures);
		return 1;
	}

	printf("compositor: all tests passed\n");
	return 0;
}
