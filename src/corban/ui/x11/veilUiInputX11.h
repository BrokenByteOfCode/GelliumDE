#ifndef VEIL_UI_INPUT_X11_H
#define VEIL_UI_INPUT_X11_H

#include "ui/veilUiInput.h"

#include <X11/Xlib.h>
#include <stdbool.h>

void veilInputX11Shutdown(void);
void veilInputX11ForgetWindow(Window win);
unsigned int veilInputX11Modifiers(unsigned int xState);
void veilInputX11SetClipboard(Display *dpy, Window win, const char *text, Time evTime);

VeilInputAction veilInputX11HandleKeyEvent(
	Display *dpy,
	Window win,
	VeilInput *in,
	const XKeyEvent *kev,
	double nowSec
);

bool veilInputX11HandleSelectionEvent(
	Display *dpy,
	const XEvent *ev,
	VeilInput *activeInput,
	double nowSec,
	bool *changedOut
);

#endif
