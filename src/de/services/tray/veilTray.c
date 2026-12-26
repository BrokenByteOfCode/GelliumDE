#include "services/tray/veilTray.h"
#include "state/veilState.h"
#include "renderer/veilImage.h"
#include "services/x11/veilX11Internal.h"
#include "ui/corbanColor.h"
#include "ui/veilUi.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/Xdamage.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TRAY_MAX_ICONS 24
#define TRAY_ICON_SIZE 16
#define TRAY_ICON_STEP 23
#define SYSTEM_TRAY_REQUEST_DOCK 0
#define XEMBED_EMBEDDED_NOTIFY 0
#define XEMBED_MAPPED (1 << 0)

typedef struct
{
	Window win;
	Damage damage;
	VeilImage *image;
	int posX;
	int posY;
	bool redirected;
	bool dirty;
	bool mapped;
} TrayIconEntry;

static Window gManagerWin = None;
static Window gHostBarWin = None;
static Atom gSelectionAtom = None;
static Atom gOpcodeAtom = None;
static Atom gXembedAtom = None;
static Atom gXembedInfoAtom = None;
static TrayIconEntry gIcons[TRAY_MAX_ICONS];
static int gIconCount = 0;
static int gRightEdgeX = 0;
static int gBarHeight = 32;
static bool gHasComposite = false;
static bool gHasDamage = false;
static int gDamageEventBase = 0;
static VeilColor gLastTint = { 0.0, 0.0, 0.0, 0.0 };

static int silentTrayErrorHandler(Display *dpy, XErrorEvent *ev)
{
	(void)dpy;
	(void)ev;
	return 0;
}

static void sendXembedEmbedded(Display *dpy, Window iconWin, Window embedder)
{
	XEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.xclient.type = ClientMessage;
	ev.xclient.window = iconWin;
	ev.xclient.message_type = gXembedAtom;
	ev.xclient.format = 32;
	ev.xclient.data.l[0] = CurrentTime;
	ev.xclient.data.l[1] = XEMBED_EMBEDDED_NOTIFY;
	ev.xclient.data.l[2] = 0;
	ev.xclient.data.l[3] = (long)embedder;
	ev.xclient.data.l[4] = 0;
	XSendEvent(dpy, iconWin, False, NoEventMask, &ev);
}

static int gTopY = 0;

static void layoutIcons(VeilState *state)
{
	if (gHostBarWin == None || state->display == NULL)
	{
		return;
	}

	int relY = (gBarHeight - TRAY_ICON_SIZE) / 2;
	if (relY < 2)
	{
		relY = 2;
	}
	int y = gTopY + relY;

	int totalW = veilTrayGetWidth();
	int startX = gRightEdgeX - totalW + 4;

	for (int i = 0; i < gIconCount; i++)
	{
		int x = startX + i * TRAY_ICON_STEP;
		gIcons[i].posX = x;
		gIcons[i].posY = y;
		XMoveResizeWindow(state->display, gIcons[i].win, x, y, TRAY_ICON_SIZE, TRAY_ICON_SIZE);
		if (gIcons[i].mapped)
		{
			XMapRaised(state->display, gIcons[i].win);
		}
	}

	XFlush(state->display);
}

static int findIconIndex(Window win)
{
	for (int i = 0; i < gIconCount; i++)
	{
		if (gIcons[i].win == win)
		{
			return i;
		}
	}

	return -1;
}

static void releaseIconEntry(VeilState *state, TrayIconEntry *entry)
{
	if (entry->image != NULL)
	{
		veilImageDestroy(entry->image);
		entry->image = NULL;
	}
	if (state != NULL && state->display != NULL)
	{
		if (entry->damage != None)
		{
			XDamageDestroy(state->display, entry->damage);
			entry->damage = None;
		}
		if (entry->redirected && entry->win != None)
		{
			int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(silentTrayErrorHandler);
			XCompositeUnredirectWindow(state->display, entry->win, CompositeRedirectManual);
			XSetErrorHandler(prev);
			entry->redirected = false;
		}
	}
}

static void removeIconAt(VeilState *state, int idx)
{
	if (idx < 0 || idx >= gIconCount)
	{
		return;
	}

	releaseIconEntry(state, &gIcons[idx]);

	for (int i = idx; i < gIconCount - 1; i++)
	{
		gIcons[i] = gIcons[i + 1];
	}

	gIconCount--;
	layoutIcons(state);
	state->needsRedraw = true;
}

static void captureIconImage(VeilState *state, TrayIconEntry *entry, VeilColor tint)
{
	if (state->display == NULL || entry->win == None || !entry->redirected || !entry->mapped)
	{
		return;
	}

	int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(silentTrayErrorHandler);
	Pixmap pix = XCompositeNameWindowPixmap(state->display, entry->win);
	if (pix == None)
	{
		XSetErrorHandler(prev);
		return;
	}

	Window rootRet = None;
	int px = 0;
	int py = 0;
	unsigned int pw = 0;
	unsigned int ph = 0;
	unsigned int border = 0;
	unsigned int depth = 0;
	if (!XGetGeometry(state->display, pix, &rootRet, &px, &py, &pw, &ph, &border, &depth) || pw == 0 || ph == 0)
	{
		XFreePixmap(state->display, pix);
		XSetErrorHandler(prev);
		return;
	}

	XImage *ximg = XGetImage(state->display, pix, 0, 0, pw, ph, AllPlanes, ZPixmap);
	XFreePixmap(state->display, pix);
	XSetErrorHandler(prev);
	if (ximg == NULL)
	{
		return;
	}

	int w = (int)pw;
	int h = (int)ph;
	uint32_t *src = malloc((size_t)w * (size_t)h * sizeof(uint32_t));
	if (src == NULL)
	{
		XDestroyImage(ximg);
		return;
	}

	for (int y = 0; y < h; y++)
	{
		for (int x = 0; x < w; x++)
		{
			src[y * w + x] = (uint32_t)XGetPixel(ximg, x, y);
		}
	}
	XDestroyImage(ximg);

	VeilImage *nextImg = veilImageCreate(w, h);
	if (nextImg != NULL)
	{
		corbanCol2Mono(src, nextImg->pixels, w, h, depth == 32, tint);
		if (entry->image != NULL)
		{
			veilImageDestroy(entry->image);
		}
		entry->image = nextImg;
	}

	free(src);
}

static void dockIconWindow(VeilState *state, Window iconWin)
{
	if (iconWin == None || gHostBarWin == None || gIconCount >= TRAY_MAX_ICONS)
	{
		return;
	}

	if (findIconIndex(iconWin) >= 0)
	{
		layoutIcons(state);
		return;
	}

	XWindowAttributes attrs;
	if (!XGetWindowAttributes(state->display, iconWin, &attrs))
	{
		return;
	}

	XSelectInput(state->display, iconWin, StructureNotifyMask | PropertyChangeMask);
	XAddToSaveSet(state->display, iconWin);
	XSetWindowBorderWidth(state->display, iconWin, 0);
	XReparentWindow(state->display, iconWin, gHostBarWin, 0, 0);
	XResizeWindow(state->display, iconWin, TRAY_ICON_SIZE, TRAY_ICON_SIZE);
	sendXembedEmbedded(state->display, iconWin, gHostBarWin);

	TrayIconEntry *entry = &gIcons[gIconCount++];
	memset(entry, 0, sizeof(*entry));
	entry->win = iconWin;
	entry->damage = None;
	entry->mapped = true;
	entry->dirty = true;

	if (gHasComposite && gHasDamage)
	{
		int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(silentTrayErrorHandler);
		XCompositeRedirectWindow(state->display, iconWin, CompositeRedirectManual);
		entry->damage = XDamageCreate(state->display, iconWin, XDamageReportNonEmpty);
		XSync(state->display, False);
		XSetErrorHandler(prev);
		entry->redirected = (entry->damage != None);
	}

	layoutIcons(state);
	state->needsRedraw = true;
}

void veilTrayInit(VeilState *state)
{
	gIconCount = 0;
	gHostBarWin = None;
	gManagerWin = None;
	gHasComposite = false;
	gHasDamage = false;
	gDamageEventBase = 0;
	memset(&gLastTint, 0, sizeof(gLastTint));

	if (state->display != NULL)
	{
		int compEv = 0;
		int compErr = 0;
		int dmgErr = 0;
		gHasComposite = XCompositeQueryExtension(state->display, &compEv, &compErr) != 0;
		gHasDamage = XDamageQueryExtension(state->display, &gDamageEventBase, &dmgErr) != 0;
	}

	char selName[64];
	snprintf(selName, sizeof(selName), "_NET_SYSTEM_TRAY_S%d", state->screen);
	gSelectionAtom = veilX11InternAtom(state->display, selName);
	gOpcodeAtom = veilX11InternAtom(state->display, "_NET_SYSTEM_TRAY_OPCODE");
	gXembedAtom = veilX11InternAtom(state->display, "_XEMBED");
	gXembedInfoAtom = veilX11InternAtom(state->display, "_XEMBED_INFO");

	gManagerWin = XCreateSimpleWindow(state->display, state->root, -1, -1, 1, 1, 0, 0, 0);
	if (gManagerWin == None)
	{
		return;
	}

	unsigned long orient = 0;
	Atom orientAtom = veilX11InternAtom(state->display, "_NET_SYSTEM_TRAY_ORIENTATION");
	XChangeProperty(state->display, gManagerWin, orientAtom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&orient, 1);

	VisualID visId = XVisualIDFromVisual(state->argbVisual);
	Atom visAtom = veilX11InternAtom(state->display, "_NET_SYSTEM_TRAY_VISUAL");
	XChangeProperty(state->display, gManagerWin, visAtom, XA_VISUALID, 32, PropModeReplace, (const unsigned char *)&visId, 1);

	XSetSelectionOwner(state->display, gSelectionAtom, gManagerWin, CurrentTime);
	if (XGetSelectionOwner(state->display, gSelectionAtom) != gManagerWin)
	{
		return;
	}

	XEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.xclient.type = ClientMessage;
	ev.xclient.window = state->root;
	ev.xclient.message_type = veilX11InternAtom(state->display, "MANAGER");
	ev.xclient.format = 32;
	ev.xclient.data.l[0] = CurrentTime;
	ev.xclient.data.l[1] = (long)gSelectionAtom;
	ev.xclient.data.l[2] = (long)gManagerWin;
	ev.xclient.data.l[3] = 0;
	ev.xclient.data.l[4] = 0;
	XSendEvent(state->display, state->root, False, StructureNotifyMask, &ev);
	XFlush(state->display);
}

void veilTrayAttachToBar(VeilState *state, Window barWin, int rightEdgeX, int barHeight)
{
	gHostBarWin = barWin;
	gRightEdgeX = rightEdgeX;
	gBarHeight = barHeight;

	if (barWin == None)
	{
		return;
	}

	for (int i = 0; i < gIconCount; i++)
	{
		XReparentWindow(state->display, gIcons[i].win, barWin, 0, 0);
		sendXembedEmbedded(state->display, gIcons[i].win, barWin);
		gIcons[i].dirty = true;
	}

	layoutIcons(state);
}

void veilTrayUpdateLayout(VeilState *state, int rightEdgeX, int topY, int barHeight)
{
	if (rightEdgeX == gRightEdgeX && topY == gTopY && barHeight == gBarHeight)
	{
		return;
	}

	gRightEdgeX = rightEdgeX;
	gTopY = topY;
	gBarHeight = barHeight;
	layoutIcons(state);
}

int veilTrayGetWidth(void)
{
	if (gIconCount <= 0)
	{
		return 0;
	}

	return gIconCount * TRAY_ICON_STEP + 8;
}

void veilTrayRender(VeilCanvas *c, VeilState *state)
{
	if (c == NULL || state == NULL || !gHasComposite || gIconCount <= 0)
	{
		return;
	}

	VeilColor tint = state->tokens.textPrimary;
	bool tintChanged = fabs(tint.r - gLastTint.r) > 0.01 ||
		fabs(tint.g - gLastTint.g) > 0.01 ||
		fabs(tint.b - gLastTint.b) > 0.01;
	if (tintChanged)
	{
		gLastTint = tint;
	}

	for (int i = 0; i < gIconCount; i++)
	{
		TrayIconEntry *entry = &gIcons[i];
		if (!entry->mapped || !entry->redirected)
		{
			continue;
		}
		if (entry->dirty || tintChanged || entry->image == NULL)
		{
			captureIconImage(state, entry, tint);
			entry->dirty = false;
		}
		if (entry->image != NULL)
		{
			veilDrawImageScaled(c, entry->image, (double)entry->posX, (double)entry->posY, (double)TRAY_ICON_SIZE);
		}
	}
}

bool veilTrayHandleEvent(VeilState *state, const XEvent *ev)
{
	if (gHasDamage && ev->type == gDamageEventBase + XDamageNotify)
	{
		const XDamageNotifyEvent *dev = (const XDamageNotifyEvent *)ev;
		int idx = findIconIndex(dev->drawable);
		if (idx >= 0)
		{
			if (gIcons[idx].damage != None)
			{
				int (*prev)(Display *, XErrorEvent *) = XSetErrorHandler(silentTrayErrorHandler);
				XDamageSubtract(state->display, gIcons[idx].damage, None, None);
				XSetErrorHandler(prev);
			}
			gIcons[idx].dirty = true;
			state->needsRedraw = true;
			return true;
		}
	}

	if (ev->type == ClientMessage && ev->xclient.window == gManagerWin && ev->xclient.message_type == gOpcodeAtom)
	{
		long opcode = ev->xclient.data.l[1];
		if (opcode == SYSTEM_TRAY_REQUEST_DOCK)
		{
			Window iconWin = (Window)ev->xclient.data.l[2];
			dockIconWindow(state, iconWin);
			return true;
		}
	}

	if (ev->type == DestroyNotify)
	{
		int idx = findIconIndex(ev->xdestroywindow.window);
		if (idx >= 0)
		{
			removeIconAt(state, idx);
			return true;
		}
	}

	if (ev->type == ReparentNotify)
	{
		int idx = findIconIndex(ev->xreparent.window);
		if (idx >= 0 && ev->xreparent.parent != gHostBarWin)
		{
			removeIconAt(state, idx);
			return true;
		}
	}

	if (ev->type == ConfigureNotify)
	{
		int idx = findIconIndex(ev->xconfigure.window);
		if (idx >= 0)
		{
			gIcons[idx].dirty = true;
			state->needsRedraw = true;
			return true;
		}
	}

	if (ev->type == PropertyNotify && ev->xproperty.atom == gXembedInfoAtom)
	{
		int idx = findIconIndex(ev->xproperty.window);
		if (idx >= 0)
		{
			unsigned long *info = NULL;
			unsigned long count = 0;
			if (veilX11GetCardinals(state->display, gIcons[idx].win, gXembedInfoAtom, &info, &count))
			{
				if (count >= 2)
				{
					if (info[1] & XEMBED_MAPPED)
					{
						gIcons[idx].mapped = true;
						XMapRaised(state->display, gIcons[idx].win);
					}
					else
					{
						gIcons[idx].mapped = false;
						XUnmapWindow(state->display, gIcons[idx].win);
					}
					gIcons[idx].dirty = true;
					state->needsRedraw = true;
				}

				XFree(info);
			}

			return true;
		}
	}

	return false;
}

void veilTrayShutdown(VeilState *state)
{
	if (state->display != NULL)
	{
		for (int i = 0; i < gIconCount; i++)
		{
			releaseIconEntry(state, &gIcons[i]);
			XUnmapWindow(state->display, gIcons[i].win);
			XReparentWindow(state->display, gIcons[i].win, state->root, 0, 0);
			XRemoveFromSaveSet(state->display, gIcons[i].win);
		}

		if (gSelectionAtom != None && gManagerWin != None)
		{
			XSetSelectionOwner(state->display, gSelectionAtom, None, CurrentTime);
		}

		if (gManagerWin != None)
		{
			XDestroyWindow(state->display, gManagerWin);
			gManagerWin = None;
		}

		XFlush(state->display);
	}

	gIconCount = 0;
	gHostBarWin = None;
}
