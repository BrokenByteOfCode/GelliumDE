#include "ui/x11/veilUiRibbonX11.h"

#include <X11/Xatom.h>
#include <string.h>

bool veilUiRibbonX11WmSupported(Display *dpy, Window root)
{
	if (dpy == NULL || root == None)
	{
		return false;
	}
	Atom netSupported = XInternAtom(dpy, "_NET_SUPPORTED", False);
	Atom ribbonSup = XInternAtom(dpy, "_GELLIUM_RIBBON_SUPPORTED", False);

	Atom actualType = None;
	int actualFormat = 0;
	unsigned long itemCount = 0;
	unsigned long bytesAfter = 0;
	unsigned char *data = NULL;
	if (XGetWindowProperty(dpy, root, netSupported, 0, 256, False, XA_ATOM, &actualType, &actualFormat, &itemCount, &bytesAfter, &data) != Success)
	{
		return false;
	}
	bool found = false;
	if (data != NULL && actualType == XA_ATOM && actualFormat == 32)
	{
		const Atom *atoms = (const Atom *)data;
		for (unsigned long i = 0; i < itemCount; i++)
		{
			if (atoms[i] == ribbonSup)
			{
				found = true;
				break;
			}
		}
	}
	if (data != NULL)
	{
		XFree(data);
	}
	return found;
}

void veilUiRibbonX11Sync(Display *dpy, Window root, Window win, VeilUiRibbon *ribbon)
{
	if (dpy == NULL || root == None || win == None || ribbon == NULL)
	{
		return;
	}
	bool supported = veilUiRibbonX11WmSupported(dpy, root);
	ribbon->wmManagedStrip = supported;

	Atom prop = XInternAtom(dpy, "_GELLIUM_RIBBON_STRIP", False);
	if (!supported)
	{
		if (ribbon->lastPublishedStrip[0] != '\0')
		{
			XDeleteProperty(dpy, win, prop);
			ribbon->lastPublishedStrip[0] = '\0';
		}
		return;
	}

	char buf[1024];
	int len = veilUiRibbonSerializeStrip(ribbon, buf, sizeof(buf));
	if (len > 0 && strcmp(buf, ribbon->lastPublishedStrip) != 0)
	{
		Atom utf8 = XInternAtom(dpy, "UTF8_STRING", False);
		XChangeProperty(dpy, win, prop, utf8, 8, PropModeReplace, (const unsigned char *)buf, len);
		memcpy(ribbon->lastPublishedStrip, buf, (size_t)len + 1);
	}
}

bool veilUiRibbonX11HandleClientMessage(
	VeilUiRibbon *ribbon,
	Display *dpy,
	const XClientMessageEvent *ev,
	bool reducedMotion,
	int *outEventKind,
	int *outValue
)
{
	if (ribbon == NULL || dpy == NULL || ev == NULL)
	{
		return false;
	}
	Atom ribbonEv = XInternAtom(dpy, "_GELLIUM_RIBBON_EVENT", False);
	if (ev->message_type != ribbonEv)
	{
		return false;
	}
	int kind = (int)ev->data.l[0];
	int val = (int)ev->data.l[1];
	if (kind == VEIL_RIBBON_EV_TAB && val >= 0 && val < ribbon->tabCount)
	{
		veilUiRibbonSetActiveTab(ribbon, val, reducedMotion);
	}
	else if (kind == VEIL_RIBBON_EV_COLLAPSE)
	{
		veilUiRibbonSetCollapsed(ribbon, val != 0, reducedMotion);
	}
	if (outEventKind != NULL)
	{
		*outEventKind = kind;
	}
	if (outValue != NULL)
	{
		*outValue = val;
	}
	return true;
}
