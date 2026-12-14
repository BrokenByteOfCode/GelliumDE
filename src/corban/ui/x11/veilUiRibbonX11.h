#ifndef VEIL_UI_RIBBON_X11_H
#define VEIL_UI_RIBBON_X11_H

#include "ui/veilUiRibbon.h"

#include <X11/Xlib.h>
#include <stdbool.h>

bool veilUiRibbonX11WmSupported(Display *dpy, Window root);
void veilUiRibbonX11Sync(Display *dpy, Window root, Window win, VeilUiRibbon *ribbon);
bool veilUiRibbonX11HandleClientMessage(
	VeilUiRibbon *ribbon,
	Display *dpy,
	const XClientMessageEvent *ev,
	bool reducedMotion,
	int *outEventKind,
	int *outValue
);

#endif
