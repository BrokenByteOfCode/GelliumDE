#ifndef VEIL_X11_H
#define VEIL_X11_H

#include "state/veilStateFwd.h"

#include <X11/Xlib.h>
#include <stdbool.h>

typedef enum
{
	VEIL_WINTYPE_DOCK = 0,
	VEIL_WINTYPE_DIALOG,
	VEIL_WINTYPE_NOTIFICATION,
	VEIL_WINTYPE_NORMAL,
	VEIL_WINTYPE_POPUP
} VeilWindowType;

typedef enum
{
	VEIL_CURSOR_DEFAULT = 0,
	VEIL_CURSOR_HAND,
	VEIL_CURSOR_TEXT,
	VEIL_CURSOR_GRAB,
	VEIL_CURSOR_GRABBING,
	VEIL_CURSOR_COUNT
} VeilCursorKind;

bool veilX11Init(VeilState *state);
void veilX11Shutdown(VeilState *state);
void veilX11RefreshMonitors(VeilState *state);
void veilX11RefreshWindows(VeilState *state);
void veilX11RefreshWindowGeometries(VeilState *state);
bool veilX11RefreshClientByWindow(VeilState *state, Window win);
void veilX11UpdatePointer(VeilState *state);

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
);

void veilX11SetStrutTop(VeilState *state, Window win, const VeilMonitor *mon, int barHeight);
void veilX11SetStrutBottom(VeilState *state, Window win, const VeilMonitor *mon, int reservedHeight);
void veilX11ClearStrut(VeilState *state, Window win);
void veilX11ActivateWindow(VeilState *state, Window win);
void veilX11MinimizeWindow(VeilState *state, Window win);
void veilX11CloseWindow(VeilState *state, Window win);
void veilX11SetRootCursor(VeilState *state);
void veilX11SetWindowCursor(VeilState *state, Window win, VeilCursorKind kind);
bool veilX11HandleRootEvent(VeilState *state, const XEvent *ev);

typedef void (*VeilX11WindowEventHandler)(VeilState *state, const XEvent *ev, void *userData);
Window veilX11EventWindow(const XEvent *ev);
bool veilX11EventMatchesWindow(const XEvent *ev, Window win);
void veilX11PumpWindowEvents(VeilState *state, Window win, VeilX11WindowEventHandler handler, void *userData);
void veilX11BroadcastThemeChange(Display *dpy, Window root);
void veilX11WatchThemeChanges(Display *dpy, Window root);

#endif
