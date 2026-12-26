#define _POSIX_C_SOURCE 200809L

#include "renderer/veilImage.h"
#include "state/veilState.h"
#include "services/x11/veilX11.h"
#include "services/x11/veilX11Internal.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static bool hasCardinalFlag(Display *dpy, Window win, Atom prop)
{
	unsigned long *data = NULL;
	unsigned long count = 0;
	if (!veilX11GetCardinals(dpy, win, prop, &data, &count))
	{
		return false;
	}
	bool set = (count > 0 && data != NULL && data[0] != 0);
	if (data != NULL)
	{
		XFree(data);
	}
	return set;
}

static void readWindowTitle(Display *dpy, Window win, char *out, int outSize)
{
	out[0] = '\0';
	Atom netWmName = veilX11InternAtom(dpy, "_NET_WM_NAME");
	Atom utf8String = veilX11InternAtom(dpy, "UTF8_STRING");
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long nitems = 0;
	unsigned long bytesAfter = 0;
	unsigned char *raw = NULL;

	if (XGetWindowProperty(dpy, win, netWmName, 0, 256, False, utf8String, &actualType, &actualFormat, &nitems, &bytesAfter, &raw) == Success && raw != NULL && nitems > 0)
	{
		snprintf(out, (size_t)outSize, "%.*s", (int)nitems, (const char *)raw);
		XFree(raw);
		return;
	}

	if (raw != NULL)
	{
		XFree(raw);
	}

	XTextProperty textProp;
	if (XGetWMName(dpy, win, &textProp) && textProp.value != NULL)
	{
		snprintf(out, (size_t)outSize, "%s", (const char *)textProp.value);
		XFree(textProp.value);
	}
}

static void readWindowClass(Display *dpy, Window win, char *out, int outSize)
{
	out[0] = '\0';
	XClassHint hint;
	memset(&hint, 0, sizeof(hint));
	if (XGetClassHint(dpy, win, &hint) != 0)
	{
		if (hint.res_class != NULL && hint.res_class[0] != '\0')
		{
			snprintf(out, (size_t)outSize, "%s", hint.res_class);
		}
		else if (hint.res_name != NULL)
		{
			snprintf(out, (size_t)outSize, "%s", hint.res_name);
		}

		if (hint.res_name != NULL)
		{
			XFree(hint.res_name);
		}

		if (hint.res_class != NULL)
		{
			XFree(hint.res_class);
		}
	}
}

static VeilImage *readWindowIcon(Display *dpy, Window win)
{
	Atom netWmIcon = veilX11InternAtom(dpy, "_NET_WM_ICON");
	unsigned long *data = NULL;
	unsigned long count = 0;
	if (!veilX11GetCardinals(dpy, win, netWmIcon, &data, &count))
	{
		return NULL;
	}

	unsigned long bestOffset = 0;
	unsigned long bestW = 0;
	unsigned long bestH = 0;
	int bestScore = 1000000;

	unsigned long idx = 0;
	while (idx + 2 < count)
	{
		unsigned long w = data[idx];
		unsigned long h = data[idx + 1];
		if (w == 0 || h == 0 || w > 512 || h > 512 || idx + 2 + w * h > count)
		{
			break;
		}

		int diff = (int)w - 64;
		if (diff < 0)
		{
			diff = -diff * 2;
		}

		if (diff < bestScore)
		{
			bestScore = diff;
			bestOffset = idx + 2;
			bestW = w;
			bestH = h;
		}

		idx += 2 + w * h;
	}

	VeilImage *img = NULL;
	if (bestW > 0 && bestH > 0)
	{
		img = veilImageCreate((int)bestW, (int)bestH);
		if (img != NULL)
		{
			for (unsigned long y = 0; y < bestH; y++)
			{
				uint32_t *row = img->pixels + y * bestW;
				for (unsigned long x = 0; x < bestW; x++)
				{
					uint32_t argb = (uint32_t)data[bestOffset + y * bestW + x];
					uint32_t a = (argb >> 24) & 0xFFu;
					uint32_t r = (((argb >> 16) & 0xFFu) * a + 127u) / 255u;
					uint32_t g = (((argb >> 8) & 0xFFu) * a + 127u) / 255u;
					uint32_t b = ((argb & 0xFFu) * a + 127u) / 255u;
					row[x] = (a << 24) | (r << 16) | (g << 8) | b;
				}
			}
		}
	}

	XFree(data);
	return img;
}

void veilX11RefreshMonitors(VeilState *state)
{
	state->rootWidth = DisplayWidth(state->display, state->screen);
	state->rootHeight = DisplayHeight(state->display, state->screen);
	state->monitorCount = 0;

	int rrMaj = 0;
	int rrMin = 0;
	if (XRRQueryVersion(state->display, &rrMaj, &rrMin) && (rrMaj > 1 || (rrMaj == 1 && rrMin >= 5)))
	{
		int count = 0;
		XRRMonitorInfo *infos = XRRGetMonitors(state->display, state->root, True, &count);
		if (infos != NULL)
		{
			for (int i = 0; i < count && state->monitorCount < VEIL_MAX_MONITORS; i++)
			{
				if (infos[i].width <= 0 || infos[i].height <= 0)
				{
					continue;
				}

				VeilMonitor *mon = &state->monitors[state->monitorCount];
				char *atomName = XGetAtomName(state->display, infos[i].name);
				if (atomName != NULL)
				{
					snprintf(mon->name, sizeof(mon->name), "%s", atomName);
					XFree(atomName);
				}
				else
				{
					snprintf(mon->name, sizeof(mon->name), "Display-%d", i + 1);
				}

				mon->x = infos[i].x;
				mon->y = infos[i].y;
				mon->width = infos[i].width;
				mon->height = infos[i].height;
				mon->isPrimary = infos[i].primary != 0;
				state->monitorCount++;
			}

			XRRFreeMonitors(infos);
		}
	}

	if (state->monitorCount == 0)
	{
		XRRScreenResources *res = XRRGetScreenResourcesCurrent(state->display, state->root);
		if (res != NULL)
		{
			RROutput primaryOut = XRRGetOutputPrimary(state->display, state->root);
			for (int i = 0; i < res->noutput && state->monitorCount < VEIL_MAX_MONITORS; i++)
			{
				XRROutputInfo *outInfo = XRRGetOutputInfo(state->display, res, res->outputs[i]);
				if (outInfo == NULL)
				{
					continue;
				}

				if (outInfo->connection == RR_Connected && outInfo->crtc != None)
				{
					XRRCrtcInfo *crtc = XRRGetCrtcInfo(state->display, res, outInfo->crtc);
					if (crtc != NULL && crtc->width > 0 && crtc->height > 0)
					{
						VeilMonitor *mon = &state->monitors[state->monitorCount];
						snprintf(mon->name, sizeof(mon->name), "%s", outInfo->name != NULL ? outInfo->name : "Display");
						mon->x = crtc->x;
						mon->y = crtc->y;
						mon->width = (int)crtc->width;
						mon->height = (int)crtc->height;
						mon->isPrimary = res->outputs[i] == primaryOut;
						state->monitorCount++;
					}

					if (crtc != NULL)
					{
						XRRFreeCrtcInfo(crtc);
					}
				}

				XRRFreeOutputInfo(outInfo);
			}

			XRRFreeScreenResources(res);
		}
	}

	if (state->monitorCount == 0)
	{
		VeilMonitor *mon = &state->monitors[0];
		snprintf(mon->name, sizeof(mon->name), "Screen-0");
		mon->x = 0;
		mon->y = 0;
		mon->width = state->rootWidth;
		mon->height = state->rootHeight;
		mon->isPrimary = true;
		state->monitorCount = 1;
	}

	state->primaryMonitorIndex = veilStateResolvePrimaryMonitor(state);
	state->uiScale = veilStateComputeDisplayScale(state);
	if (state->cursorMonitorIndex >= state->monitorCount)
	{
		state->cursorMonitorIndex = state->primaryMonitorIndex;
	}

	if (state->activeMonitorIndex >= state->monitorCount)
	{
		state->activeMonitorIndex = state->primaryMonitorIndex;
	}
}

static void syncClientFrameAndExtents(Display *dpy, Window root, VeilClientWindow *client)
{
	if (dpy == NULL || client == NULL || client->xid == None)
	{
		return;
	}

	client->frameTop = 0;
	unsigned long *extData = NULL;
	unsigned long extCount = 0;
	if (veilX11GetCardinals(dpy, client->xid, veilX11InternAtom(dpy, "_NET_FRAME_EXTENTS"), &extData, &extCount))
	{
		if (extCount >= 3 && (long)extData[2] > 0)
		{
			client->frameTop = (int)extData[2];
		}
		XFree(extData);
	}

	Window rootRet = None;
	Window parentRet = None;
	Window *children = NULL;
	unsigned int childCount = 0;
	if (XQueryTree(dpy, client->xid, &rootRet, &parentRet, &children, &childCount))
	{
		if (children != NULL)
		{
			XFree(children);
		}
		if (parentRet != None && parentRet != root)
		{
			if (client->frameXid != parentRet)
			{
				client->frameXid = parentRet;
				XWindowAttributes fAttrs;
				if (XGetWindowAttributes(dpy, parentRet, &fAttrs))
				{
					long wantMask = fAttrs.your_event_mask | StructureNotifyMask;
					if (wantMask != fAttrs.your_event_mask)
					{
						XSelectInput(dpy, parentRet, wantMask);
					}
				}
			}
		}
		else
		{
			client->frameXid = None;
		}
	}
}

void veilX11RefreshWindows(VeilState *state)
{
	for (int i = 0; i < state->clientCount; i++)
	{
		if (state->clients[i].iconImage != NULL)
		{
			veilImageDestroy(state->clients[i].iconImage);
			state->clients[i].iconImage = NULL;
		}
	}

	state->clientCount = 0;
	state->activeWindow = None;
	state->activeTitle[0] = '\0';
	state->activeClass[0] = '\0';

	unsigned long *activeData = NULL;
	unsigned long activeCount = 0;
	if (veilX11GetCardinals(state->display, state->root, veilX11InternAtom(state->display, "_NET_ACTIVE_WINDOW"), &activeData, &activeCount))
	{
		state->activeWindow = (Window)activeData[0];
		XFree(activeData);
	}

	Atom netClientList = veilX11InternAtom(state->display, "_NET_CLIENT_LIST");
	Atom netWmState = veilX11InternAtom(state->display, "_NET_WM_STATE");
	Atom stateSkipTaskbar = veilX11InternAtom(state->display, "_NET_WM_STATE_SKIP_TASKBAR");
	Atom stateHidden = veilX11InternAtom(state->display, "_NET_WM_STATE_HIDDEN");
	Atom stateMaxHorz = veilX11InternAtom(state->display, "_NET_WM_STATE_MAXIMIZED_HORZ");
	Atom stateMaxVert = veilX11InternAtom(state->display, "_NET_WM_STATE_MAXIMIZED_VERT");
	Atom stateFullscreen = veilX11InternAtom(state->display, "_NET_WM_STATE_FULLSCREEN");
	Atom netWmType = veilX11InternAtom(state->display, "_NET_WM_WINDOW_TYPE");
	Atom typeDock = veilX11InternAtom(state->display, "_NET_WM_WINDOW_TYPE_DOCK");
	Atom typeDesktop = veilX11InternAtom(state->display, "_NET_WM_WINDOW_TYPE_DESKTOP");

	unsigned long *listData = NULL;
	unsigned long listCount = 0;
	if (!veilX11GetCardinals(state->display, state->root, netClientList, &listData, &listCount))
	{
		return;
	}

	for (unsigned long i = 0; i < listCount && state->clientCount < VEIL_MAX_WINDOWS; i++)
	{
		Window win = (Window)listData[i];
		if (win == None)
		{
			continue;
		}

		if (veilX11HasAtomInProperty(state->display, win, netWmType, typeDock) ||
			veilX11HasAtomInProperty(state->display, win, netWmType, typeDesktop) ||
			veilX11HasAtomInProperty(state->display, win, netWmState, stateSkipTaskbar))
		{
			continue;
		}

		char wmClass[128];
		readWindowClass(state->display, win, wmClass, (int)sizeof(wmClass));
		if (strcmp(wmClass, "GelliumShell") == 0)
		{
			char titleBuf[256];
			readWindowTitle(state->display, win, titleBuf, (int)sizeof(titleBuf));
			if (strcmp(titleBuf, "Gellium Settings") != 0)
			{
				continue;
			}
		}

		VeilClientWindow *client = &state->clients[state->clientCount];
		memset(client, 0, sizeof(*client));
		client->xid = win;
		snprintf(client->wmClass, sizeof(client->wmClass), "%s", wmClass);
		readWindowTitle(state->display, win, client->title, (int)sizeof(client->title));
		if (client->title[0] == '\0')
		{
			snprintf(client->title, sizeof(client->title), "%s", wmClass[0] != '\0' ? wmClass : "Window");
		}

		client->minimized = veilX11HasAtomInProperty(state->display, win, netWmState, stateHidden);
		client->fullscreen = veilX11HasAtomInProperty(state->display, win, netWmState, stateFullscreen);
		bool maxH = veilX11HasAtomInProperty(state->display, win, netWmState, stateMaxHorz);
		bool maxV = veilX11HasAtomInProperty(state->display, win, netWmState, stateMaxVert);
		Atom snappedAtom = veilX11InternAtom(state->display, "_GELLIUM_WM_SNAPPED");
		bool hasSnapped = hasCardinalFlag(state->display, win, snappedAtom);
		client->maximized = !client->fullscreen && maxH && maxV;
		client->snapped = !client->fullscreen && (maxV || hasSnapped);
		client->active = (win == state->activeWindow);

		XWindowAttributes attrs;
		if (XGetWindowAttributes(state->display, win, &attrs))
		{
			Window child = None;
			int rx = 0;
			int ry = 0;
			XTranslateCoordinates(state->display, win, state->root, 0, 0, &rx, &ry, &child);
			client->x = rx;
			client->y = ry;
			client->width = attrs.width;
			client->height = attrs.height;
			client->viewable = (attrs.map_state == IsViewable);
			long wantMask = attrs.your_event_mask | PropertyChangeMask | StructureNotifyMask;
			if (wantMask != attrs.your_event_mask)
			{
				XSelectInput(state->display, win, wantMask);
			}
		}

		client->iconImage = readWindowIcon(state->display, win);
		syncClientFrameAndExtents(state->display, state->root, client);

		if (client->active)
		{
			snprintf(state->activeTitle, sizeof(state->activeTitle), "%s", client->title);
			snprintf(state->activeClass, sizeof(state->activeClass), "%s", client->wmClass);
			int cx = client->x + client->width / 2;
			int cy = client->y + client->height / 2;
			state->activeMonitorIndex = veilStateMonitorAtPoint(state, cx, cy);
		}

		state->clientCount++;
	}

	XFree(listData);
}

void veilX11RefreshWindowGeometries(VeilState *state)
{
	Atom netWmState = veilX11InternAtom(state->display, "_NET_WM_STATE");
	Atom stateHidden = veilX11InternAtom(state->display, "_NET_WM_STATE_HIDDEN");
	Atom stateMaxHorz = veilX11InternAtom(state->display, "_NET_WM_STATE_MAXIMIZED_HORZ");
	Atom stateMaxVert = veilX11InternAtom(state->display, "_NET_WM_STATE_MAXIMIZED_VERT");
	Atom stateFullscreen = veilX11InternAtom(state->display, "_NET_WM_STATE_FULLSCREEN");

	for (int i = 0; i < state->clientCount; i++)
	{
		VeilClientWindow *client = &state->clients[i];
		if (client->xid == None)
		{
			continue;
		}

		client->minimized = veilX11HasAtomInProperty(state->display, client->xid, netWmState, stateHidden);
		client->fullscreen = veilX11HasAtomInProperty(state->display, client->xid, netWmState, stateFullscreen);
		bool maxH = veilX11HasAtomInProperty(state->display, client->xid, netWmState, stateMaxHorz);
		bool maxV = veilX11HasAtomInProperty(state->display, client->xid, netWmState, stateMaxVert);
		Atom snappedAtom = veilX11InternAtom(state->display, "_GELLIUM_WM_SNAPPED");
		bool hasSnapped = hasCardinalFlag(state->display, client->xid, snappedAtom);
		client->maximized = !client->fullscreen && maxH && maxV;
		client->snapped = !client->fullscreen && (maxV || hasSnapped);

		XWindowAttributes attrs;
		if (XGetWindowAttributes(state->display, client->xid, &attrs))
		{
			Window child = None;
			int rx = 0;
			int ry = 0;
			XTranslateCoordinates(state->display, client->xid, state->root, 0, 0, &rx, &ry, &child);
			client->x = rx;
			client->y = ry;
			client->width = attrs.width;
			client->height = attrs.height;
			client->viewable = (attrs.map_state == IsViewable);
			syncClientFrameAndExtents(state->display, state->root, client);
		}
		else
		{
			client->viewable = false;
		}
	}
}

bool veilX11RefreshClientByWindow(VeilState *state, Window win)
{
	if (state == NULL || state->display == NULL || win == None)
	{
		return false;
	}

	VeilClientWindow *client = NULL;
	for (int i = 0; i < state->clientCount; i++)
	{
		if (state->clients[i].xid == win || state->clients[i].frameXid == win)
		{
			client = &state->clients[i];
			break;
		}
	}
	if (client == NULL)
	{
		return false;
	}

	Window clientWin = client->xid;
	Atom netWmState = veilX11InternAtom(state->display, "_NET_WM_STATE");
	Atom stateHidden = veilX11InternAtom(state->display, "_NET_WM_STATE_HIDDEN");
	Atom stateMaxHorz = veilX11InternAtom(state->display, "_NET_WM_STATE_MAXIMIZED_HORZ");
	Atom stateMaxVert = veilX11InternAtom(state->display, "_NET_WM_STATE_MAXIMIZED_VERT");
	Atom stateFullscreen = veilX11InternAtom(state->display, "_NET_WM_STATE_FULLSCREEN");

	client->minimized = veilX11HasAtomInProperty(state->display, clientWin, netWmState, stateHidden);
	client->fullscreen = veilX11HasAtomInProperty(state->display, clientWin, netWmState, stateFullscreen);
	bool maxH = veilX11HasAtomInProperty(state->display, clientWin, netWmState, stateMaxHorz);
	bool maxV = veilX11HasAtomInProperty(state->display, clientWin, netWmState, stateMaxVert);
	Atom snappedAtom = veilX11InternAtom(state->display, "_GELLIUM_WM_SNAPPED");
	bool hasSnapped = hasCardinalFlag(state->display, clientWin, snappedAtom);
	client->maximized = !client->fullscreen && maxH && maxV;
	client->snapped = !client->fullscreen && (maxV || hasSnapped);

	XWindowAttributes attrs;
	if (XGetWindowAttributes(state->display, clientWin, &attrs))
	{
		Window child = None;
		int rx = 0;
		int ry = 0;
		XTranslateCoordinates(state->display, clientWin, state->root, 0, 0, &rx, &ry, &child);
		client->x = rx;
		client->y = ry;
		client->width = attrs.width;
		client->height = attrs.height;
		client->viewable = (attrs.map_state == IsViewable);
		syncClientFrameAndExtents(state->display, state->root, client);
	}
	else
	{
		client->viewable = false;
	}

	if (client->active)
	{
		readWindowTitle(state->display, clientWin, client->title, (int)sizeof(client->title));
		if (client->title[0] != '\0')
		{
			snprintf(state->activeTitle, sizeof(state->activeTitle), "%s", client->title);
		}
		int cx = client->x + client->width / 2;
		int cy = client->y + client->height / 2;
		state->activeMonitorIndex = veilStateMonitorAtPoint(state, cx, cy);
	}

	return true;
}

void veilX11UpdatePointer(VeilState *state)
{
	Window rootRet = None;
	Window childRet = None;
	int rootX = 0;
	int rootY = 0;
	int winX = 0;
	int winY = 0;
	unsigned int mask = 0;

	if (XQueryPointer(state->display, state->root, &rootRet, &childRet, &rootX, &rootY, &winX, &winY, &mask))
	{
		state->pointerX = rootX;
		state->pointerY = rootY;
		state->cursorMonitorIndex = veilStateMonitorAtPoint(state, rootX, rootY);
	}
}
