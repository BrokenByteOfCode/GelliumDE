#ifndef VEIL_STATE_WINDOWS_H
#define VEIL_STATE_WINDOWS_H

#include "state/veilStateFwd.h"
#include "renderer/veilImage.h"

#include <X11/Xlib.h>
#include <stdbool.h>

#define VEIL_MAX_WINDOWS 128

struct VeilClientWindow
{
	Window xid;
	Window frameXid;
	int frameTop;
	char title[256];
	char wmClass[128];
	bool minimized;
	bool maximized;
	bool snapped;
	bool fullscreen;
	bool viewable;
	bool active;
	int x;
	int y;
	int width;
	int height;
	VeilImage *iconImage;
};

#endif
