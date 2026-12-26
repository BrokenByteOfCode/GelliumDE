#define _POSIX_C_SOURCE 200809L

#include "services/x11/veilX11.h"
#include "state/veilState.h"
#include "services/x11/veilX11Internal.h"

#include <X11/Xatom.h>
#include <X11/XKBlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/Xrender.h>
#include <stdio.h>
#include <string.h>

static int veilXErrorHandler(Display *dpy, XErrorEvent *ev)
{
	(void)dpy;
	(void)ev;
	return 0;
}

Atom veilX11InternAtom(Display *dpy, const char *name)
{
	return XInternAtom(dpy, name, False);
}

bool veilX11GetCardinals(Display *dpy, Window win, Atom prop, unsigned long **outData, unsigned long *outCount)
{
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long bytesAfter = 0;
	unsigned char *raw = NULL;

	int status = XGetWindowProperty(
		dpy,
		win,
		prop,
		0,
		65536,
		False,
		AnyPropertyType,
		&actualType,
		&actualFormat,
		outCount,
		&bytesAfter,
		&raw
	);

	if (status != Success || raw == NULL || *outCount == 0 || actualFormat != 32)
	{
		if (raw != NULL)
		{
			XFree(raw);
		}

		*outData = NULL;
		*outCount = 0;
		return false;
	}

	*outData = (unsigned long *)raw;
	return true;
}

bool veilX11HasAtomInProperty(Display *dpy, Window win, Atom prop, Atom target)
{
	unsigned long *data = NULL;
	unsigned long count = 0;
	if (!veilX11GetCardinals(dpy, win, prop, &data, &count))
	{
		return false;
	}

	bool found = false;
	for (unsigned long i = 0; i < count; i++)
	{
		if ((Atom)data[i] == target)
		{
			found = true;
			break;
		}
	}

	XFree(data);
	return found;
}

static bool findArgbVisual(VeilState *state)
{
	XVisualInfo tmpl;
	memset(&tmpl, 0, sizeof(tmpl));
	tmpl.screen = state->screen;
	tmpl.depth = 32;
	tmpl.class = TrueColor;

	int count = 0;
	XVisualInfo *list = XGetVisualInfo(state->display, VisualScreenMask | VisualDepthMask | VisualClassMask, &tmpl, &count);
	if (list == NULL || count <= 0)
	{
		return false;
	}

	for (int i = 0; i < count; i++)
	{
		XRenderPictFormat *fmt = XRenderFindVisualFormat(state->display, list[i].visual);
		if (fmt != NULL && fmt->type == PictTypeDirect && fmt->direct.alphaMask != 0)
		{
			state->argbVisual = list[i].visual;
			state->argbColormap = XCreateColormap(state->display, state->root, state->argbVisual, AllocNone);
			XFree(list);
			return true;
		}
	}

	XFree(list);
	return false;
}

static Cursor gCursors[VEIL_CURSOR_COUNT];

static void initCursors(Display *dpy)
{
	gCursors[VEIL_CURSOR_DEFAULT] = XCreateFontCursor(dpy, XC_left_ptr);
	gCursors[VEIL_CURSOR_HAND] = XCreateFontCursor(dpy, XC_hand2);
	gCursors[VEIL_CURSOR_TEXT] = XCreateFontCursor(dpy, XC_xterm);
	gCursors[VEIL_CURSOR_GRAB] = XCreateFontCursor(dpy, XC_hand1);
	gCursors[VEIL_CURSOR_GRABBING] = XCreateFontCursor(dpy, XC_fleur);
}

static void freeCursors(Display *dpy)
{
	for (int i = 0; i < VEIL_CURSOR_COUNT; i++)
	{
		if (gCursors[i] != None)
		{
			XFreeCursor(dpy, gCursors[i]);
			gCursors[i] = None;
		}
	}
}

void veilX11SetWindowCursor(VeilState *state, Window win, VeilCursorKind kind)
{
	if (state == NULL || state->display == NULL || win == None)
	{
		return;
	}

	int idx = (int)kind;
	if (idx < 0 || idx >= VEIL_CURSOR_COUNT)
	{
		idx = VEIL_CURSOR_DEFAULT;
	}

	if (gCursors[idx] != None)
	{
		XDefineCursor(state->display, win, gCursors[idx]);
	}
}

bool veilX11Init(VeilState *state)
{
	XSetErrorHandler(veilXErrorHandler);
	state->display = XOpenDisplay(NULL);
	if (state->display == NULL)
	{
		fprintf(stderr, "gellium-shell: failed to open X11 display\n");
		return false;
	}

	state->screen = DefaultScreen(state->display);
	state->root = RootWindow(state->display, state->screen);
	state->rootWidth = DisplayWidth(state->display, state->screen);
	state->rootHeight = DisplayHeight(state->display, state->screen);

	if (!findArgbVisual(state))
	{
		state->argbVisual = DefaultVisual(state->display, state->screen);
		state->argbColormap = DefaultColormap(state->display, state->screen);
	}

	if (XRRQueryExtension(state->display, &state->randrEventBase, &state->randrErrorBase))
	{
		XRRSelectInput(
			state->display,
			state->root,
			RRScreenChangeNotifyMask | RRCrtcChangeNotifyMask | RROutputChangeNotifyMask
		);
	}

	int xkbOp = 0;
	int xkbErr = 0;
	int xkbMaj = XkbMajorVersion;
	int xkbMin = XkbMinorVersion;
	if (XkbQueryExtension(state->display, &xkbOp, &state->xkbEventBase, &xkbErr, &xkbMaj, &xkbMin))
	{
		XkbSelectEvents(state->display, XkbUseCoreKbd, XkbStateNotifyMask | XkbNamesNotifyMask, XkbStateNotifyMask | XkbNamesNotifyMask);
	}

	XSelectInput(state->display, state->root, PropertyChangeMask | StructureNotifyMask);

	initCursors(state->display);
	veilX11SetRootCursor(state);
	veilX11RefreshMonitors(state);
	veilX11RefreshWindows(state);
	veilX11UpdatePointer(state);
	return true;
}

void veilX11Shutdown(VeilState *state)
{
	if (state->display != NULL)
	{
		freeCursors(state->display);
		if (state->argbColormap != None && state->argbColormap != DefaultColormap(state->display, state->screen))
		{
			XFreeColormap(state->display, state->argbColormap);
		}

		XCloseDisplay(state->display);
		state->display = NULL;
	}
}

void veilX11SetRootCursor(VeilState *state)
{
	Cursor cursor = XCreateFontCursor(state->display, XC_left_ptr);
	if (cursor != None)
	{
		XDefineCursor(state->display, state->root, cursor);
		XFreeCursor(state->display, cursor);
	}
}

Window veilX11CreateArgbWindow(
	VeilState *state,
	int x,
	int y,
	int width,
	int height,
	bool overrideRedirect,
	VeilWindowType winType,
	const char *instanceName,
	const char *title,
	long eventMask
)
{
	int depth = (state->argbVisual == DefaultVisual(state->display, state->screen)) ? DefaultDepth(state->display, state->screen) : 32;

	XSetWindowAttributes attrs;
	memset(&attrs, 0, sizeof(attrs));
	attrs.colormap = state->argbColormap;
	attrs.background_pixmap = None;
	attrs.border_pixel = 0;
	attrs.bit_gravity = NorthWestGravity;
	attrs.win_gravity = NorthWestGravity;
	attrs.override_redirect = overrideRedirect ? True : False;
	attrs.event_mask = eventMask;

	unsigned long mask = CWColormap | CWBackPixmap | CWBorderPixel | CWBitGravity | CWWinGravity | CWOverrideRedirect | CWEventMask;
	Window win = XCreateWindow(
		state->display,
		state->root,
		x,
		y,
		(unsigned int)(width > 0 ? width : 1),
		(unsigned int)(height > 0 ? height : 1),
		0,
		depth,
		InputOutput,
		state->argbVisual,
		mask,
		&attrs
	);

	XClassHint classHint;
	classHint.res_name = (char *)(instanceName != NULL ? instanceName : "veilShell");
	classHint.res_class = (char *)"GelliumShell";
	XSetClassHint(state->display, win, &classHint);

	XSizeHints sizeHints;
	memset(&sizeHints, 0, sizeof(sizeHints));
	sizeHints.flags = USPosition | PPosition | USSize | PSize | PWinGravity;
	sizeHints.x = x;
	sizeHints.y = y;
	sizeHints.width = width > 0 ? width : 1;
	sizeHints.height = height > 0 ? height : 1;
	sizeHints.win_gravity = StaticGravity;
	XSetWMNormalHints(state->display, win, &sizeHints);

	if (title != NULL && title[0] != '\0')
	{
		XStoreName(state->display, win, title);
		Atom netWmName = veilX11InternAtom(state->display, "_NET_WM_NAME");
		Atom utf8 = veilX11InternAtom(state->display, "UTF8_STRING");
		XChangeProperty(state->display, win, netWmName, utf8, 8, PropModeReplace, (const unsigned char *)title, (int)strlen(title));
	}

	Atom typeAtom = veilX11InternAtom(state->display, "_NET_WM_WINDOW_TYPE_NORMAL");
	if (winType == VEIL_WINTYPE_DOCK)
	{
		typeAtom = veilX11InternAtom(state->display, "_NET_WM_WINDOW_TYPE_DOCK");
	}
	else if (winType == VEIL_WINTYPE_DIALOG)
	{
		typeAtom = veilX11InternAtom(state->display, "_NET_WM_WINDOW_TYPE_DIALOG");
	}
	else if (winType == VEIL_WINTYPE_NOTIFICATION)
	{
		typeAtom = veilX11InternAtom(state->display, "_NET_WM_WINDOW_TYPE_NOTIFICATION");
	}
	else if (winType == VEIL_WINTYPE_POPUP)
	{
		typeAtom = veilX11InternAtom(state->display, "_NET_WM_WINDOW_TYPE_POPUP_MENU");
	}

	Atom netWmType = veilX11InternAtom(state->display, "_NET_WM_WINDOW_TYPE");
	XChangeProperty(state->display, win, netWmType, XA_ATOM, 32, PropModeReplace, (const unsigned char *)&typeAtom, 1);

	if (winType != VEIL_WINTYPE_NORMAL)
	{
		Atom states[4];
		int sc = 0;
		states[sc++] = veilX11InternAtom(state->display, "_NET_WM_STATE_STICKY");
		states[sc++] = veilX11InternAtom(state->display, "_NET_WM_STATE_SKIP_TASKBAR");
		states[sc++] = veilX11InternAtom(state->display, "_NET_WM_STATE_SKIP_PAGER");
		if (winType == VEIL_WINTYPE_DOCK || winType == VEIL_WINTYPE_NOTIFICATION || winType == VEIL_WINTYPE_POPUP)
		{
			states[sc++] = veilX11InternAtom(state->display, "_NET_WM_STATE_ABOVE");
		}

		Atom netWmState = veilX11InternAtom(state->display, "_NET_WM_STATE");
		XChangeProperty(state->display, win, netWmState, XA_ATOM, 32, PropModeReplace, (const unsigned char *)states, sc);

		unsigned long allDesktops = 0xFFFFFFFFUL;
		Atom netWmDesktop = veilX11InternAtom(state->display, "_NET_WM_DESKTOP");
		XChangeProperty(state->display, win, netWmDesktop, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&allDesktops, 1);
	}

	return win;
}

static bool hasMonitorAbove(const VeilState *state, const VeilMonitor *mon)
{
	for (int i = 0; i < state->monitorCount; i++)
	{
		const VeilMonitor *other = &state->monitors[i];
		if (other == mon)
		{
			continue;
		}

		bool overlapX = (other->x < mon->x + mon->width) && (mon->x < other->x + other->width);
		if (overlapX && other->y + other->height <= mon->y)
		{
			return true;
		}
	}

	return false;
}

static bool hasMonitorBelow(const VeilState *state, const VeilMonitor *mon)
{
	for (int i = 0; i < state->monitorCount; i++)
	{
		const VeilMonitor *other = &state->monitors[i];
		if (other == mon)
		{
			continue;
		}

		bool overlapX = (other->x < mon->x + mon->width) && (mon->x < other->x + other->width);
		if (overlapX && other->y >= mon->y + mon->height)
		{
			return true;
		}
	}

	return false;
}

void veilX11SetStrutTop(VeilState *state, Window win, const VeilMonitor *mon, int barHeight)
{
	if (hasMonitorAbove(state, mon))
	{
		veilX11ClearStrut(state, win);
		return;
	}

	unsigned long strutPartial[12];
	memset(strutPartial, 0, sizeof(strutPartial));
	strutPartial[2] = (unsigned long)(mon->y + barHeight);
	strutPartial[8] = (unsigned long)mon->x;
	strutPartial[9] = (unsigned long)(mon->x + mon->width - 1);

	Atom propPartial = veilX11InternAtom(state->display, "_NET_WM_STRUT_PARTIAL");
	XChangeProperty(state->display, win, propPartial, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)strutPartial, 12);

	unsigned long strut[4] = { 0, 0, (unsigned long)barHeight, 0 };
	Atom prop = veilX11InternAtom(state->display, "_NET_WM_STRUT");
	XChangeProperty(state->display, win, prop, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)strut, 4);
}

void veilX11SetStrutBottom(VeilState *state, Window win, const VeilMonitor *mon, int reservedHeight)
{
	if (hasMonitorBelow(state, mon))
	{
		veilX11ClearStrut(state, win);
		return;
	}

	int bottomGap = state->rootHeight - (mon->y + mon->height);
	if (bottomGap < 0)
	{
		bottomGap = 0;
	}

	unsigned long strutPartial[12];
	memset(strutPartial, 0, sizeof(strutPartial));
	strutPartial[3] = (unsigned long)(bottomGap + reservedHeight);
	strutPartial[10] = (unsigned long)mon->x;
	strutPartial[11] = (unsigned long)(mon->x + mon->width - 1);

	Atom propPartial = veilX11InternAtom(state->display, "_NET_WM_STRUT_PARTIAL");
	XChangeProperty(state->display, win, propPartial, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)strutPartial, 12);

	if (state->monitorCount == 1)
	{
		unsigned long strut[4] = { 0, 0, 0, (unsigned long)reservedHeight };
		Atom prop = veilX11InternAtom(state->display, "_NET_WM_STRUT");
		XChangeProperty(state->display, win, prop, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)strut, 4);
	}
	else
	{
		XDeleteProperty(state->display, win, veilX11InternAtom(state->display, "_NET_WM_STRUT"));
	}
}

void veilX11ClearStrut(VeilState *state, Window win)
{
	XDeleteProperty(state->display, win, veilX11InternAtom(state->display, "_NET_WM_STRUT_PARTIAL"));
	XDeleteProperty(state->display, win, veilX11InternAtom(state->display, "_NET_WM_STRUT"));
}

static void sendRootClientMessage(VeilState *state, Window target, const char *atomName, long d0, long d1, long d2, long d3, long d4)
{
	XEvent ev;
	memset(&ev, 0, sizeof(ev));
	ev.xclient.type = ClientMessage;
	ev.xclient.window = target;
	ev.xclient.message_type = veilX11InternAtom(state->display, atomName);
	ev.xclient.format = 32;
	ev.xclient.data.l[0] = d0;
	ev.xclient.data.l[1] = d1;
	ev.xclient.data.l[2] = d2;
	ev.xclient.data.l[3] = d3;
	ev.xclient.data.l[4] = d4;

	XSendEvent(state->display, state->root, False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
	XFlush(state->display);
}

void veilX11ActivateWindow(VeilState *state, Window win)
{
	if (win == None)
	{
		return;
	}

	sendRootClientMessage(state, win, "_NET_ACTIVE_WINDOW", 2, CurrentTime, 0, 0, 0);
	XMapRaised(state->display, win);
	XFlush(state->display);
}

void veilX11MinimizeWindow(VeilState *state, Window win)
{
	if (win == None)
	{
		return;
	}

	XIconifyWindow(state->display, win, state->screen);
	XFlush(state->display);
}

void veilX11CloseWindow(VeilState *state, Window win)
{
	if (win == None)
	{
		return;
	}

	sendRootClientMessage(state, win, "_NET_CLOSE_WINDOW", CurrentTime, 2, 0, 0, 0);
}

bool veilX11HandleRootEvent(VeilState *state, const XEvent *ev)
{
	if (state->randrEventBase > 0 &&
		(ev->type == state->randrEventBase + RRScreenChangeNotify || ev->type == state->randrEventBase + RRNotify))
	{
		XRRUpdateConfiguration((XEvent *)ev);
		veilX11RefreshMonitors(state);
		state->needsLayoutRebuild = true;
		state->needsWallpaperApply = true;
		state->needsRedraw = true;
		return true;
	}

	if (ev->type == PropertyNotify && ev->xproperty.window == state->root)
	{
		Atom prop = ev->xproperty.atom;
		if (prop == veilX11InternAtom(state->display, "_NET_CLIENT_LIST") ||
			prop == veilX11InternAtom(state->display, "_NET_ACTIVE_WINDOW"))
		{
			veilX11RefreshWindows(state);
			state->needsRedraw = true;
			return true;
		}
	}

	if (ev->type == PropertyNotify && ev->xproperty.window != state->root)
	{
		Atom prop = ev->xproperty.atom;
		if (prop == veilX11InternAtom(state->display, "_NET_WM_STATE") ||
			prop == veilX11InternAtom(state->display, "_GELLIUM_WM_SNAPPED") ||
			prop == veilX11InternAtom(state->display, "_NET_WM_NAME") ||
			prop == XA_WM_NAME)
		{
			if (veilX11RefreshClientByWindow(state, ev->xproperty.window))
			{
				state->needsRedraw = true;
				return true;
			}
		}
	}

	if ((ev->type == ConfigureNotify || ev->type == MapNotify || ev->type == UnmapNotify) &&
		ev->xany.window != state->root)
	{
		Window targetWin = ev->type == ConfigureNotify ? ev->xconfigure.window
			: (ev->type == MapNotify ? ev->xmap.window : ev->xunmap.window);
		if (veilX11RefreshClientByWindow(state, targetWin))
		{
			state->needsRedraw = true;
			return true;
		}
	}

	return false;
}

Window veilX11EventWindow(const XEvent *ev)
{
	if (ev == NULL)
	{
		return None;
	}
	switch (ev->type)
	{
		case ConfigureNotify:
			return ev->xconfigure.window;
		case MapNotify:
			return ev->xmap.window;
		case UnmapNotify:
			return ev->xunmap.window;
		case DestroyNotify:
			return ev->xdestroywindow.window;
		case ReparentNotify:
			return ev->xreparent.window;
		case GravityNotify:
			return ev->xgravity.window;
		case CirculateNotify:
			return ev->xcirculate.window;
		case SelectionRequest:
			return ev->xselectionrequest.owner;
		case SelectionNotify:
			return ev->xselection.requestor;
		case SelectionClear:
			return ev->xselectionclear.window;
		case MappingNotify:
			return None;
		default:
			return ev->xany.window;
	}
}

bool veilX11EventMatchesWindow(const XEvent *ev, Window win)
{
	if (ev == NULL || win == None)
	{
		return false;
	}
	if (ev->type == SelectionRequest)
	{
		return ev->xselectionrequest.owner == win;
	}
	if (ev->type == SelectionNotify)
	{
		return ev->xselection.requestor == win;
	}
	if (ev->type == SelectionClear)
	{
		return ev->xselectionclear.window == win;
	}
	if (ev->type == ConfigureNotify)
	{
		return ev->xany.window == win && ev->xconfigure.window == win;
	}
	return ev->xany.window == win && veilX11EventWindow(ev) == win;
}

void veilX11BroadcastThemeChange(Display *dpy, Window root)
{
	if (dpy == NULL || root == None)
	{
		return;
	}
	static Atom themeSerialAtom = None;
	if (themeSerialAtom == None)
	{
		themeSerialAtom = XInternAtom(dpy, "_GELLIUM_THEME_SERIAL", False);
	}
	unsigned long nextSerial = 1;
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long nitems = 0;
	unsigned long bytesAfter = 0;
	unsigned char *prop = NULL;
	if (XGetWindowProperty(dpy, root, themeSerialAtom, 0, 1, False, XA_CARDINAL, &actualType, &actualFormat, &nitems, &bytesAfter, &prop) == Success && prop != NULL)
	{
		if (actualType == XA_CARDINAL && actualFormat == 32 && nitems == 1)
		{
			nextSerial = (*(const unsigned long *)prop) + 1;
		}
		XFree(prop);
	}
	XChangeProperty(dpy, root, themeSerialAtom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&nextSerial, 1);
	XFlush(dpy);
}

void veilX11WatchThemeChanges(Display *dpy, Window root)
{
	if (dpy == NULL || root == None)
	{
		return;
	}
	XWindowAttributes attr;
	if (XGetWindowAttributes(dpy, root, &attr))
	{
		XSelectInput(dpy, root, attr.your_event_mask | PropertyChangeMask);
	}
}

void veilX11PumpWindowEvents(VeilState *state, Window win, VeilX11WindowEventHandler handler, void *userData)
{
	if (state == NULL || state->display == NULL || handler == NULL)
	{
		return;
	}
	static Atom themeSerialAtom = None;
	if (themeSerialAtom == None)
	{
		themeSerialAtom = XInternAtom(state->display, "_GELLIUM_THEME_SERIAL", False);
	}
	while (XPending(state->display) > 0)
	{
		XEvent ev;
		XNextEvent(state->display, &ev);
		if (ev.type == PropertyNotify && ev.xproperty.window == state->root && ev.xproperty.atom == themeSerialAtom)
		{
			state->needsThemeApply = true;
			continue;
		}
		if (veilX11EventMatchesWindow(&ev, win))
		{
			handler(state, &ev, userData);
		}
	}
}
